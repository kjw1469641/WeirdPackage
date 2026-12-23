// Copyright Epic Games, Inc. All Rights Reserved.

#include "DownpourHazard.h"

#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Cloud puffs are roughly this far apart (cm). */
	constexpr float CloudPuffSpacing = 260.0f;
	constexpr float CloudPuffThickness = 90.0f;
	constexpr float RainStreakLength = 70.0f;
	constexpr float RainStreakWidth = 1.2f;
	/** After the rain stops the cloud lightens over this many seconds. */
	constexpr float ClearingFadeTime = 1.5f;
}

ADownpourHazard::ADownpourHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	CloudPuffs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CloudPuffs"));
	CloudPuffs->SetupAttachment(HazardRoot);
	CloudPuffs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CloudPuffs->SetCanEverAffectNavigation(false);
	if (SphereMesh.Succeeded())
	{
		CloudPuffs->SetStaticMesh(SphereMesh.Object);
	}

	RainStreaks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RainStreaks"));
	RainStreaks->SetupAttachment(HazardRoot);
	RainStreaks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RainStreaks->SetCanEverAffectNavigation(false);
	RainStreaks->SetCastShadow(false);
	RainStreaks->SetVisibility(false);
	if (CylinderMesh.Succeeded())
	{
		RainStreaks->SetStaticMesh(CylinderMesh.Object);
	}
}

void ADownpourHazard::ApplyHazardLevel(int32 Level)
{
	DryDuration = FMath::Max(0.0f, DryDurationByLevel.Get(Level));
	RainDuration = FMath::Max(0.1f, RainDurationByLevel.Get(Level));
}

void ADownpourHazard::BeginPlay()
{
	// Root on the ground in the middle of the front yard, between the house front wall and the fence, facing the road.
	if (HasYard())
	{
		if (HasAuthority())
		{
			SetActorLocationAndRotation(YardToWorld(FVector((HouseFrontOffset + YardHalfSize) * 0.5f, 0.0f, 0.0f)), YardFrame.GetRotation());
		}
		AreaHalfSize = FVector2D(
			FMath::Max((YardHalfSize - HouseFrontOffset) * 0.5f - AreaInset, 50.0f),
			FMath::Max(YardHalfSize - AreaInset, 50.0f));
	}
	Super::BeginPlay();

	if (HasAuthority())
	{
		// Start somewhere random in the cycle so neighbouring houses do not rain in step.
		const float Cycle = DryDuration + GatheringDuration + RainDuration;
		float Offset = FMath::FRandRange(0.0f, Cycle);
		EDownpourState StartState = EDownpourState::Dry;
		for (const EDownpourState State : {EDownpourState::Dry, EDownpourState::Gathering, EDownpourState::Raining})
		{
			const float Duration = GetStateDuration(State);
			if (Offset < Duration || State == EDownpourState::Raining)
			{
				StartState = State;
				break;
			}
			Offset -= Duration;
		}
		RainState = StartState;
		StateTimeLeft = FMath::Max(GetStateDuration(StartState) - Offset, 0.1f);
	}

	BuildCloud();
	OnRep_RainState();
	// Joining mid-state (or becoming relevant again) shows the settled look, not the start of a fade.
	LocalStateTime = 100.0f;

	RainSound = UGameSoundSet::MakeLoop(this, &UGameSoundSet::RainLoop, HazardRoot, FVector(0.0f, 0.0f, CloudHeight * 0.5f));
	if (RainSound)
	{
		// Even all over the yard and from no direction.
		FSoundAttenuationSettings Reach;
		Reach.bAttenuate = true;
		Reach.bSpatialize = false;
		Reach.AttenuationShape = EAttenuationShape::Box;
		Reach.AttenuationShapeExtents = FVector(AreaHalfSize.X, AreaHalfSize.Y, CloudHeight * 0.5f);
		Reach.FalloffDistance = FMath::Max(UGameSoundSet::Get(this)->RainFade, 1.0f);
		RainSound->bOverrideAttenuation = true;
		RainSound->AttenuationOverrides = Reach;
	}
}

void ADownpourHazard::UpdateRainSound()
{
	if (RainState == HeardState)
	{
		return;
	}
	HeardState = RainState;
	if (RainState == EDownpourState::Gathering)
	{
		UGameSoundSet::Play(this, &UGameSoundSet::Thunder, GetActorLocation() + FVector(0.0f, 0.0f, CloudHeight));
	}
	if (RainSound)
	{
		UE_LOG(LogWPSound, Verbose, TEXT("%s rain %s"), *GetName(), IsRaining() ? TEXT("on") : TEXT("off"));
		if (IsRaining())
		{
			RainSound->FadeIn(0.6f);
		}
		else
		{
			RainSound->FadeOut(1.0f, 0.0f);
		}
	}
}

void ADownpourHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LocalStateTime += DeltaSeconds;
	UpdateRainSound();

	if (HasAuthority())
	{
		StateTimeLeft -= DeltaSeconds;
		if (StateTimeLeft <= 0.0f)
		{
			const EDownpourState Next = RainState == EDownpourState::Dry ? EDownpourState::Gathering
				: (RainState == EDownpourState::Gathering ? EDownpourState::Raining : EDownpourState::Dry);
			SetRainState(Next);
		}
		if (IsRaining())
		{
			ExposureAccumulator += DeltaSeconds;
			if (ExposureAccumulator >= ExposureCheckInterval)
			{
				SoakExposedPackages(ExposureAccumulator);
				ExposureAccumulator = 0.0f;
			}
		}
		else
		{
			ExposureAccumulator = 0.0f;
		}
	}

	if (bVisualsBuilt)
	{
		UpdateCloudColor();
		if (IsRaining())
		{
			UpdateRainStreaks(DeltaSeconds);
		}
	}
}

void ADownpourHazard::SetRainState(EDownpourState NewState)
{
	RainState = NewState;
	StateTimeLeft = GetStateDuration(NewState);
	OnRep_RainState();
	ForceNetUpdate();
}

float ADownpourHazard::GetStateDuration(EDownpourState State) const
{
	switch (State)
	{
	case EDownpourState::Gathering: return FMath::Max(GatheringDuration, 0.0f);
	case EDownpourState::Raining: return FMath::Max(RainDuration, 0.1f);
	default: return FMath::Max(DryDuration, 0.0f);
	}
}

void ADownpourHazard::OnRep_RainState()
{
	LocalStateTime = 0.0f;
	if (bVisualsBuilt)
	{
		RainStreaks->SetVisibility(IsRaining());
		UpdateCloudColor();
	}
	BP_OnRainStateChanged(RainState);
}

bool ADownpourHazard::IsInRainArea(const FVector& WorldLocation) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	return FMath::Abs(Local.X) <= AreaHalfSize.X && FMath::Abs(Local.Y) <= AreaHalfSize.Y
		&& Local.Z > -100.0f && Local.Z < CloudHeight;
}

void ADownpourHazard::SoakExposedPackages(float DeltaSeconds)
{
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		ADeliveryPackage* Package = *It;
		if (!IsValid(Package) || !Package->IsWaterSensitive() || Package->IsHidden()
			|| !IsInRainArea(Package->GetActorLocation()) || !HasOpenSkyAbove(Package))
		{
			continue;
		}
		Package->AddRainExposure(DeltaSeconds);
	}
}

bool ADownpourHazard::HasOpenSkyAbove(const AActor* Package) const
{
	FVector Origin;
	FVector Extent;
	Package->GetActorBounds(true, Origin, Extent);
	const FVector Start = Origin + FVector(0.0f, 0.0f, Extent.Z + 2.0f);
	const FVector End(Start.X, Start.Y, GetActorLocation().Z + CloudHeight);
	if (End.Z <= Start.Z)
	{
		return true;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DownpourSky), false, this);
	Params.AddIgnoredActor(Package);
	if (const ADeliveryPackage* DeliveryPackage = Cast<ADeliveryPackage>(Package))
	{
		// The carrier's own head does not count as cover.
		Params.AddIgnoredActor(DeliveryPackage->HoldingCharacter);
	}
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
}

void ADownpourHazard::BuildCloud()
{
	if (bVisualsBuilt || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bVisualsBuilt = true;

	FRandomStream Random(HouseIndex * 7919 + 17);

	// Cloud: a grid of overlapping flattened spheres a bit larger than the rain area.
	const int32 CountX = FMath::Max(2, FMath::CeilToInt(AreaHalfSize.X * 2.0f / CloudPuffSpacing));
	const int32 CountY = FMath::Max(2, FMath::CeilToInt(AreaHalfSize.Y * 2.0f / CloudPuffSpacing));
	const float StepX = AreaHalfSize.X * 2.0f / CountX;
	const float StepY = AreaHalfSize.Y * 2.0f / CountY;
	for (int32 IndexX = 0; IndexX < CountX; ++IndexX)
	{
		for (int32 IndexY = 0; IndexY < CountY; ++IndexY)
		{
			const FVector Location(
				-AreaHalfSize.X + StepX * (IndexX + 0.5f) + Random.FRandRange(-0.2f, 0.2f) * StepX,
				-AreaHalfSize.Y + StepY * (IndexY + 0.5f) + Random.FRandRange(-0.2f, 0.2f) * StepY,
				CloudHeight + CloudPuffThickness * 0.5f + Random.FRandRange(0.0f, 40.0f));
			const float Size = FMath::Max(StepX, StepY) * Random.FRandRange(1.5f, 1.9f);
			CloudPuffs->AddInstance(FTransform(FRotator(0.0f, Random.FRandRange(0.0f, 360.0f), 0.0f), Location,
				FVector(Size, Size * 0.85f, CloudPuffThickness * Random.FRandRange(0.9f, 1.3f)) / 100.0f));
		}
	}

	StreakLocations.Reset(RainStreakCount);
	TArray<FTransform> StreakTransforms;
	for (int32 Index = 0; Index < RainStreakCount; ++Index)
	{
		const FVector Location(
			FMath::FRandRange(-AreaHalfSize.X, AreaHalfSize.X),
			FMath::FRandRange(-AreaHalfSize.Y, AreaHalfSize.Y),
			FMath::FRandRange(0.0f, CloudHeight));
		StreakLocations.Add(Location);
		StreakTransforms.Add(FTransform(FRotator::ZeroRotator, Location,
			FVector(RainStreakWidth, RainStreakWidth, RainStreakLength) / 100.0f));
	}
	RainStreaks->AddInstances(StreakTransforms, false);

	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		CloudMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		CloudPuffs->SetMaterial(0, CloudMaterial);
		UMaterialInstanceDynamic* RainMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		RainMaterial->SetVectorParameterValue(TEXT("Color"), RainColor);
		RainStreaks->SetMaterial(0, RainMaterial);
	}
	RainStreaks->SetVisibility(IsRaining());
	UpdateCloudColor();
}

void ADownpourHazard::UpdateCloudColor()
{
	if (!CloudMaterial)
	{
		return;
	}
	float Darkness = 0.0f;
	switch (RainState)
	{
	case EDownpourState::Gathering:
		Darkness = GatheringDuration > 0.0f ? FMath::Clamp(LocalStateTime / GatheringDuration, 0.0f, 1.0f) : 1.0f;
		break;
	case EDownpourState::Raining:
		Darkness = 1.0f;
		break;
	default:
		Darkness = 1.0f - FMath::Clamp(LocalStateTime / ClearingFadeTime, 0.0f, 1.0f);
		break;
	}
	CloudMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(DryCloudColor, RainCloudColor, Darkness));
}

void ADownpourHazard::UpdateRainStreaks(float DeltaSeconds)
{
	if (StreakLocations.IsEmpty())
	{
		return;
	}
	TArray<FTransform> StreakTransforms;
	StreakTransforms.Reserve(StreakLocations.Num());
	const FVector Scale = FVector(RainStreakWidth, RainStreakWidth, RainStreakLength) / 100.0f;
	for (FVector& Location : StreakLocations)
	{
		Location.Z -= RainFallSpeed * DeltaSeconds;
		if (Location.Z < RainStreakLength * 0.5f)
		{
			Location = FVector(
				FMath::FRandRange(-AreaHalfSize.X, AreaHalfSize.X),
				FMath::FRandRange(-AreaHalfSize.Y, AreaHalfSize.Y),
				CloudHeight - FMath::FRandRange(0.0f, 80.0f));
		}
		StreakTransforms.Add(FTransform(FRotator::ZeroRotator, Location, Scale));
	}
	RainStreaks->BatchUpdateInstancesTransforms(0, StreakTransforms, false, true, false);
}

void ADownpourHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADownpourHazard, RainState);
}
