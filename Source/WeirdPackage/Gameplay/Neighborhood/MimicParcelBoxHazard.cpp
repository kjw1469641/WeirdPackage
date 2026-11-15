// Copyright Epic Games, Inc. All Rights Reserved.

#include "MimicParcelBoxHazard.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Box blockout size in cm: depth (X), width (Y), height (Z). */
	const FVector MimicBoxSize(70.0f, 90.0f, 80.0f);
	constexpr float LidThickness = 6.0f;
	constexpr float ChompDuration = 0.45f;
	constexpr float ChompOpenPitch = 35.0f;
	constexpr float RattlePitch = 5.0f;
}

AMimicParcelBoxHazard::AMimicParcelBoxHazard()
{
	PrimaryActorTick.bCanEverTick = true;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeCube = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& Location, const FVector& Size)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetRelativeLocation(Location);
		Mesh->SetRelativeScale3D(Size / 100.0f);
		return Mesh;
	};

	BoxBody = MakeCube(TEXT("BoxBody"), HazardRoot, FVector(0.0f, 0.0f, MimicBoxSize.Z * 0.5f), MimicBoxSize);
	BoxBody->SetCollisionProfileName(TEXT("BlockAll"));

	LidHinge = CreateDefaultSubobject<USceneComponent>(TEXT("LidHinge"));
	LidHinge->SetupAttachment(HazardRoot);
	LidHinge->SetRelativeLocation(FVector(-MimicBoxSize.X * 0.5f, 0.0f, MimicBoxSize.Z));

	Lid = MakeCube(TEXT("Lid"), LidHinge, FVector(MimicBoxSize.X * 0.5f + 2.0f, 0.0f, LidThickness * 0.5f),
		FVector(MimicBoxSize.X + 4.0f, MimicBoxSize.Y + 4.0f, LidThickness));
	Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NumberPlate = MakeCube(TEXT("NumberPlate"), HazardRoot, FVector(MimicBoxSize.X * 0.5f + 0.75f, 0.0f, MimicBoxSize.Z * 0.62f),
		FVector(1.5f, 34.0f, 18.0f));
	NumberPlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NumberText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NumberText"));
	NumberText->SetupAttachment(HazardRoot);
	NumberText->SetRelativeLocation(FVector(MimicBoxSize.X * 0.5f + 1.8f, 0.0f, MimicBoxSize.Z * 0.62f));
	NumberText->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	NumberText->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
	NumberText->SetWorldSize(14.0f);
	NumberText->SetTextRenderColor(FColor(245, 245, 245));
	NumberText->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (CubeMesh.Succeeded())
	{
		for (UStaticMeshComponent* Mesh : {BoxBody.Get(), Lid.Get(), NumberPlate.Get()})
		{
			Mesh->SetStaticMesh(CubeMesh.Object);
		}
	}

	SwallowZone = CreateDefaultSubobject<UBoxComponent>(TEXT("SwallowZone"));
	SwallowZone->SetupAttachment(HazardRoot);
	SwallowZone->SetRelativeLocation(FVector(0.0f, 0.0f, MimicBoxSize.Z + 35.0f));
	SwallowZone->SetBoxExtent(FVector(MimicBoxSize.X * 0.5f + 5.0f, MimicBoxSize.Y * 0.5f + 5.0f, 35.0f));
	SwallowZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SwallowZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	SwallowZone->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
}

void AMimicParcelBoxHazard::ApplyHazardLevel(int32 Level)
{
	SwallowDelay = FMath::Max(0.0f, SwallowDelayByLevel.Get(Level));
	RecoverWindow = FMath::Max(0.0f, RecoverWindowByLevel.Get(Level));
	ReactDistance = FMath::Max(0.0f, ReactDistanceByLevel.Get(Level));
	FakeChance = FMath::Clamp(FakeChanceByLevel.Get(Level), 0.0f, 1.0f);
}

void AMimicParcelBoxHazard::BeginPlay()
{
	// Sit beside the porch, facing the road, before anything else reads the location.
	if (HasAuthority() && HasYard())
	{
		const FVector YardLocation(HouseFrontOffset + PlacementFromHouseFront.X, PlacementFromHouseFront.Y, 0.0f);
		SetActorLocationAndRotation(YardToWorld(YardLocation), YardFrame.GetRotation());
	}
	Super::BeginPlay();
	// Generated boxes are real or mimics at random; the level's FakeChance was applied in Super::BeginPlay.
	if (HasAuthority() && HasYard())
	{
		bIsMimic = FMath::FRand() < FakeChance;
		ForceNetUpdate();
	}

	ApplyColors();
	NumberText->SetText(HouseNumber > 0 ? UWeirdPackageGameInstance::MakeUnitPlateText(HouseNumber) : FText::GetEmpty());
}

void AMimicParcelBoxHazard::ApplyColors()
{
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMaterial)
	{
		return;
	}
	auto Paint = [this, BaseMaterial](UStaticMeshComponent* Mesh, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, Material);
	};
	Paint(BoxBody, BoxColor);
	Paint(Lid, BoxColor * 0.85f);
	Paint(NumberPlate, PlateColor);
}

void AMimicParcelBoxHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		UpdatePlayerNearby();
		UpdateRestingPackages(DeltaSeconds);
		UpdateSwallowedPackages(DeltaSeconds);
	}
	UpdateLid(DeltaSeconds);
}

void AMimicParcelBoxHazard::UpdatePlayerNearby()
{
	bool bNearby = false;
	const FVector BoxLocation = GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); bIsMimic && ReactDistance > 0.0f && It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (Pawn && FVector::Dist(Pawn->GetActorLocation(), BoxLocation) <= ReactDistance)
		{
			bNearby = true;
			break;
		}
	}
	if (bNearby != bPlayerNearby)
	{
		bPlayerNearby = bNearby;
		OnRep_PlayerNearby();
		ForceNetUpdate();
	}
}

void AMimicParcelBoxHazard::UpdateRestingPackages(float DeltaSeconds)
{
	TArray<AActor*> Overlapping;
	SwallowZone->GetOverlappingActors(Overlapping, ADeliveryPackage::StaticClass());

	TMap<TWeakObjectPtr<ADeliveryPackage>, float> StillResting;
	for (AActor* Actor : Overlapping)
	{
		ADeliveryPackage* Package = Cast<ADeliveryPackage>(Actor);
		if (!IsValid(Package) || IsValid(Package->HoldingCharacter) || Package->IsSwallowed() || Package->bIsLost
			|| Package->bIsDelivered || Package->IsStoredInCargo())
		{
			continue;
		}
		const float* PreviousTime = RestingTimes.Find(Package);
		float RestTime = PreviousTime ? *PreviousTime : 0.0f;
		RestTime = Package->GetVelocity().Size() <= RestingSpeed ? RestTime + DeltaSeconds : 0.0f;
		if (RestTime < SwallowDelay)
		{
			StillResting.Add(Package, RestTime);
			continue;
		}
		if (Package->Swallow(this))
		{
			SwallowedTimes.Add(Package, 0.0f);
			SetManifestInParcelBox(Package, true);
			MulticastChomp();
			MulticastPackageSwallowed(Package);
		}
	}
	RestingTimes = MoveTemp(StillResting);
}

void AMimicParcelBoxHazard::UpdateSwallowedPackages(float DeltaSeconds)
{
	for (auto It = SwallowedTimes.CreateIterator(); It; ++It)
	{
		ADeliveryPackage* Package = It->Key.Get();
		if (!IsValid(Package) || Package->SwallowedBy != this)
		{
			It.RemoveCurrent();
			continue;
		}
		It->Value += DeltaSeconds;
		if (bIsMimic && It->Value >= RecoverWindow)
		{
			SetManifestInParcelBox(Package, false);
			Package->MarkLost();
			MulticastPackageDigested(Package);
			It.RemoveCurrent();
		}
	}
	if (SwallowedPackageCount != SwallowedTimes.Num())
	{
		SwallowedPackageCount = SwallowedTimes.Num();
		ForceNetUpdate();
	}
}

void AMimicParcelBoxHazard::SpitOutPackages()
{
	const FTransform BoxTransform = GetActorTransform();
	int32 SpatCount = 0;
	for (const TPair<TWeakObjectPtr<ADeliveryPackage>, float>& Swallowed : SwallowedTimes)
	{
		ADeliveryPackage* Package = Swallowed.Key.Get();
		if (!IsValid(Package))
		{
			continue;
		}
		// Spread several packages sideways so they do not spawn inside each other.
		const float Side = (SpatCount - (SwallowedTimes.Num() - 1) * 0.5f) * 45.0f;
		const FVector Location = BoxTransform.TransformPosition(FVector(MimicBoxSize.X * 0.5f + 45.0f, Side, MimicBoxSize.Z + 30.0f));
		if (Package->ReleaseFromSwallow(Location, BoxTransform.TransformVector(SpitVelocity)))
		{
			SetManifestInParcelBox(Package, false);
			++SpatCount;
		}
	}
	SwallowedTimes.Reset();
	RestingTimes.Reset();
	SwallowedPackageCount = 0;
	ForceNetUpdate();
	if (SpatCount > 0)
	{
		MulticastChomp();
		MulticastPackagesSpat();
	}
}

void AMimicParcelBoxHazard::UpdateLid(float DeltaSeconds)
{
	float Pitch = 0.0f;
	if (ChompTimeLeft > 0.0f)
	{
		ChompTimeLeft = FMath::Max(0.0f, ChompTimeLeft - DeltaSeconds);
		Pitch = FMath::Sin((1.0f - ChompTimeLeft / ChompDuration) * PI) * ChompOpenPitch;
	}
	else if (bPlayerNearby)
	{
		// Short twitches with pauses, like something breathing inside.
		RattleTime += DeltaSeconds;
		const float Cycle = FMath::Fmod(RattleTime, 1.6f);
		Pitch = Cycle < 0.35f ? FMath::Abs(FMath::Sin(Cycle * 40.0f)) * RattlePitch : 0.0f;
	}
	else if (WindRattleTimeLeft > 0.0f)
	{
		// Wind shakes real and mimic lids alike, so a single rattle proves nothing.
		WindRattleTimeLeft = FMath::Max(0.0f, WindRattleTimeLeft - DeltaSeconds);
		Pitch = FMath::Abs(FMath::Sin(WindRattleTimeLeft * 40.0f)) * RattlePitch * 0.8f;
	}

	const float WindInterval = WindRattleIntervalByLevel.Get(HazardLevel);
	if (WindInterval > 0.0f)
	{
		NextWindRattle -= DeltaSeconds;
		if (NextWindRattle <= 0.0f)
		{
			WindRattleTimeLeft = ChompTimeLeft > 0.0f || bPlayerNearby ? 0.0f : 0.35f;
			NextWindRattle = FMath::FRandRange(WindInterval * 0.5f, WindInterval * 1.5f);
		}
	}

	// A mimic's lid never quite shuts.
	const float RestPitch = bIsMimic ? FMath::Max(0.0f, LidGapByLevel.Get(HazardLevel)) : 0.0f;
	LidHinge->SetRelativeRotation(FRotator(FMath::Max(Pitch, RestPitch), 0.0f, 0.0f));
}

void AMimicParcelBoxHazard::OnRep_PlayerNearby()
{
	RattleTime = 0.0f;
	BP_OnPlayerNearbyChanged(bPlayerNearby);
}

bool AMimicParcelBoxHazard::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return true;
}

FText AMimicParcelBoxHazard::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return HasSwallowedPackages()
		? NSLOCTEXT("MimicParcelBox", "PromptTakeOut", "택배함에서 꺼내기")
		: NSLOCTEXT("MimicParcelBox", "PromptKnock", "택배함 두드리기");
}

void AMimicParcelBoxHazard::SetManifestInParcelBox(ADeliveryPackage* Package, bool bInBox) const
{
	if (AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr)
	{
		DeliveryGameState->SetPackageInParcelBoxForManifest(Package, bInBox);
	}
}

void AMimicParcelBoxHazard::SettleStoredDeliveries()
{
	if (!HasAuthority() || bIsMimic || DeliveryAddressId.IsNone())
	{
		return;
	}
	AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	for (const TPair<TWeakObjectPtr<ADeliveryPackage>, float>& Stored : SwallowedTimes)
	{
		ADeliveryPackage* Package = Stored.Key.Get();
		if (!IsValid(Package) || Package->SwallowedBy != this || Package->DeliveryAddressId != DeliveryAddressId
			|| !Package->MarkDelivered())
		{
			continue;
		}
		if (DeliveryGameState)
		{
			DeliveryGameState->AddRoundRatingDelta(Package->DeliveryRatingReward);
			DeliveryGameState->RegisterDeliveredPackage(Package);
			DeliveryGameState->SetPackageInParcelBoxForManifest(Package, false);
			DeliveryGameState->SetPackageDeliveredForManifest(Package, true);
		}
	}
}

void AMimicParcelBoxHazard::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority())
	{
		return;
	}
	if (SwallowedTimes.IsEmpty())
	{
		MulticastHitEmpty();
		return;
	}
	SpitOutPackages();
}

void AMimicParcelBoxHazard::MulticastChomp_Implementation()
{
	ChompTimeLeft = ChompDuration;
}

void AMimicParcelBoxHazard::MulticastPackageSwallowed_Implementation(ADeliveryPackage* Package)
{
	BP_OnPackageSwallowed(Package);
}

void AMimicParcelBoxHazard::MulticastPackagesSpat_Implementation()
{
	BP_OnPackagesSpat();
}

void AMimicParcelBoxHazard::MulticastPackageDigested_Implementation(ADeliveryPackage* Package)
{
	BP_OnPackageDigested(Package);
}

void AMimicParcelBoxHazard::MulticastHitEmpty_Implementation()
{
	ChompTimeLeft = ChompDuration * 0.5f;
	BP_OnHitEmpty();
}

void AMimicParcelBoxHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMimicParcelBoxHazard, bPlayerNearby);
	DOREPLIFETIME(AMimicParcelBoxHazard, SwallowedPackageCount);
	DOREPLIFETIME(AMimicParcelBoxHazard, bIsMimic);
}
