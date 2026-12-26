// Copyright Epic Games, Inc. All Rights Reserved.

#include "DownpourHazard.h"

#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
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
	/** The baked cloud reaches this far past the rain area, and this far below and above the cloud height (cm). */
	constexpr float CloudMargin = 60.0f;
	constexpr float CloudBelow = 30.0f;
	constexpr float CloudAbove = 220.0f;
	/** Half thickness of the wet ground decals: the lawn at 0 up to the porch at 15 cm. */
	constexpr float WetDepth = 20.0f;
	/** The drops come and go with the rain sound (UpdateRainSound). */
	constexpr float RainInTime = 0.6f;
	constexpr float RainOutTime = 1.0f;
	/** After the rain stops the cloud lightens over this many seconds. */
	constexpr float ClearingFadeTime = 1.5f;
}

ADownpourHazard::ADownpourHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	// Low ragged rain cloud (진우 chose A, 2026-12-26). Assets: Content/Python/configure_rain_cloud_assets.py.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BoxMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StreakMesh(TEXT("/Game/Neighborhood/RainCloud/SM_RainStreaks.SM_RainStreaks"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SplashMesh(TEXT("/Game/Neighborhood/RainCloud/SM_RainSplashes.SM_RainSplashes"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CloudLook(TEXT("/Game/Neighborhood/RainCloud/M_RainCloud.M_RainCloud"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WetLook(TEXT("/Game/Neighborhood/RainCloud/M_RainWet.M_RainWet"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShineLook(TEXT("/Game/Neighborhood/RainCloud/M_RainShine.M_RainShine"));

	// Pure looks: no collision (the open-sky trace must not hit them), no shadows, not seen by ray traced light.
	auto MakeMesh = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(HazardRoot);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->bAffectDistanceFieldLighting = false;
		Part->bVisibleInRayTracing = false;
		return Part;
	};
	Cloud = MakeMesh(TEXT("Cloud"), BoxMesh.Object);
	Cloud->SetMaterial(0, CloudLook.Object);
	RainStreaks = MakeMesh(TEXT("RainStreaks"), StreakMesh.Object);
	RainStreaks->SetVisibility(false);
	RainStreaks->SetBoundsScale(1.2f);
	RainSplashes = MakeMesh(TEXT("RainSplashes"), SplashMesh.Object);
	RainSplashes->SetVisibility(false);
	RainSplashes->SetBoundsScale(1.2f);

	auto MakeDecal = [this](const TCHAR* Name, UMaterialInterface* Look)
	{
		UDecalComponent* Decal = CreateDefaultSubobject<UDecalComponent>(Name);
		Decal->SetupAttachment(HazardRoot);
		Decal->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
		Decal->SetDecalMaterial(Look);
		Decal->SetVisibility(false);
		return Decal;
	};
	WetGround = MakeDecal(TEXT("WetGround"), WetLook.Object);
	WetShine = MakeDecal(TEXT("WetShine"), ShineLook.Object);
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
		UpdateVisuals(DeltaSeconds);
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

	Cloud->SetRelativeLocation(FVector(0.0f, 0.0f, CloudHeight + (CloudAbove - CloudBelow) * 0.5f));
	Cloud->SetRelativeScale3D(FVector((AreaHalfSize.X + CloudMargin) * 2.0f, (AreaHalfSize.Y + CloudMargin) * 2.0f, CloudAbove + CloudBelow) / 100.0f);
	CloudMaterial = Cloud->CreateDynamicMaterialInstance(0);
	if (CloudMaterial)
	{
		// Every other house gets the mirrored cloud.
		CloudMaterial->SetVectorParameterValue(TEXT("Flip"), FLinearColor(0.0f, HouseIndex % 2 != 0 ? 1.0f : 0.0f, 0.0f));
	}

	for (UStaticMeshComponent* Part : {RainStreaks.Get(), RainSplashes.Get()})
	{
		if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("AreaHalf"), FLinearColor(AreaHalfSize.X, AreaHalfSize.Y, 0.0f));
			Material->SetScalarParameterValue(TEXT("Height"), CloudHeight);
			RainMaterials.Add(Material);
		}
	}
	for (UDecalComponent* Decal : {WetGround.Get(), WetShine.Get()})
	{
		// Pitched down, the decal's own Z lies along the yard's X.
		Decal->DecalSize = FVector(WetDepth, AreaHalfSize.Y, AreaHalfSize.X);
		if (UMaterialInstanceDynamic* Material = Decal->CreateDynamicMaterialInstance())
		{
			WetMaterials.Add(Material);
		}
	}

	// Joining while it rains shows the rain and the wet ground at once.
	RainShown = GroundWetness = IsRaining() ? 1.0f : 0.0f;
	UpdateVisuals(0.0f);
}

float ADownpourHazard::GetCloudDarkness() const
{
	switch (RainState)
	{
	case EDownpourState::Gathering: return GatheringDuration > 0.0f ? FMath::Clamp(LocalStateTime / GatheringDuration, 0.0f, 1.0f) : 1.0f;
	case EDownpourState::Raining: return 1.0f;
	default: return 1.0f - FMath::Clamp(LocalStateTime / ClearingFadeTime, 0.0f, 1.0f);
	}
}

void ADownpourHazard::UpdateVisuals(float DeltaSeconds)
{
	const bool bRaining = IsRaining();
	RainShown = FMath::Clamp(RainShown + (bRaining ? DeltaSeconds / RainInTime : -DeltaSeconds / RainOutTime), 0.0f, 1.0f);
	GroundWetness = FMath::Clamp(GroundWetness + (bRaining ? DeltaSeconds / FMath::Max(GroundWetTime, 0.1f) : -DeltaSeconds / FMath::Max(GroundDryTime, 0.1f)), 0.0f, 1.0f);

	if (CloudMaterial)
	{
		CloudMaterial->SetScalarParameterValue(TEXT("Rain"), GetCloudDarkness());
	}
	for (UMaterialInstanceDynamic* Material : RainMaterials)
	{
		Material->SetScalarParameterValue(TEXT("Rain"), RainShown);
	}
	for (UMaterialInstanceDynamic* Material : WetMaterials)
	{
		Material->SetScalarParameterValue(TEXT("Wet"), GroundWetness);
	}
	RainStreaks->SetVisibility(RainShown > 0.0f);
	RainSplashes->SetVisibility(RainShown > 0.0f);
	WetGround->SetVisibility(GroundWetness > 0.0f);
	WetShine->SetVisibility(GroundWetness > 0.0f);
}

void ADownpourHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADownpourHazard, RainState);
}
