// Copyright Epic Games, Inc. All Rights Reserved.

#include "FaultyGateHazard.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Panel thickness, and how far inside the fence line it runs so it can slide behind the fence. */
	constexpr float GatePanelThickness = 8.0f;
	constexpr float GatePanelInset = 14.0f;
	/** The open panel slides past the gate post on +Y. */
	constexpr float GateOpenExtra = 40.0f;
}

AFaultyGateHazard::AFaultyGateHazard()
{
	PrimaryActorTick.bCanEverTick = true;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	GatePanel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GatePanel"));
	GatePanel->SetupAttachment(HazardRoot);
	GatePanel->SetCollisionProfileName(TEXT("BlockAll"));

	StatusLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatusLamp"));
	StatusLamp->SetupAttachment(GatePanel);
	StatusLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StatusLamp->SetCastShadow(false);

	if (CubeMesh.Succeeded())
	{
		GatePanel->SetStaticMesh(CubeMesh.Object);
		StatusLamp->SetStaticMesh(CubeMesh.Object);
	}
}

void AFaultyGateHazard::ApplyHazardLevel(int32 Level)
{
	LockChance = FMath::Clamp(LockChanceByLevel.Get(Level), 0.0f, 1.0f);
	SlamChance = FMath::Clamp(SlamChanceByLevel.Get(Level), 0.0f, 1.0f);
}

void AFaultyGateHazard::BeginPlay()
{
	// Stand in the fence gap, facing the road (+X).
	if (HasAuthority() && HasYard())
	{
		SetActorLocationAndRotation(YardToWorld(FVector(YardHalfSize, 0.0f, 0.0f)), YardFrame.GetRotation());
	}
	Super::BeginPlay();

	GateWidth = GetGateWidth();
	const FVector PanelSize(GatePanelThickness, GateWidth + 10.0f, PanelHeight);
	GatePanel->SetRelativeScale3D(PanelSize / 100.0f);
	// The lamp is a child of the scaled panel: its location is in cube-mesh units (faces at +-50) and its scale is
	// relative to the panel's. Road-side face, near the top corner, about 12 cm square.
	StatusLamp->SetRelativeLocation(FVector(55.0f, 38.0f, 42.0f));
	StatusLamp->SetRelativeScale3D(FVector(4.0f / GatePanelThickness, 12.0f / PanelSize.Y, 12.0f / PanelSize.Z));

	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* PanelMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		PanelMaterial->SetVectorParameterValue(TEXT("Color"), PanelColor);
		GatePanel->SetMaterial(0, PanelMaterial);
		LampMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		StatusLamp->SetMaterial(0, LampMaterial);
	}

	PanelOffset = bOpen ? GateWidth + GateOpenExtra : 0.0f;
	UpdatePanel(0.0f);
	UpdateLampColor();
}

float AFaultyGateHazard::GetGateWidth() const
{
	return IsValid(Generator) ? Generator->GateWidth : FallbackGateWidth;
}

void AFaultyGateHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		UpdateGateLogic(DeltaSeconds);
	}
	UpdatePanel(DeltaSeconds);
}

void AFaultyGateHazard::UpdateGateLogic(float DeltaSeconds)
{
	if (bLocked)
	{
		LockTimeLeft -= DeltaSeconds;
		if (LockTimeLeft > 0.0f)
		{
			return;
		}
		// The lock ran out: the next approach opens without another lock roll.
		bSkipLockRoll = true;
		Cooldown = 0.0f;
		SetGateState(false, false);
	}

	Cooldown = FMath::Max(0.0f, Cooldown - DeltaSeconds);
	const bool bAnyoneNear = IsAnyPlayerNear();
	if (!bOpen)
	{
		if (bAnyoneNear && Cooldown <= 0.0f)
		{
			if (!bSkipLockRoll && FMath::FRand() < LockChance)
			{
				LockTimeLeft = LockDuration;
				SetGateState(false, true);
			}
			else
			{
				IdleTime = 0.0f;
				SlamTimer = 0.0f;
				SetGateState(true, false);
			}
			bSkipLockRoll = false;
		}
		return;
	}

	IdleTime = bAnyoneNear ? 0.0f : IdleTime + DeltaSeconds;
	if (IdleTime >= CloseDelay)
	{
		Cooldown = ReopenDelay;
		SetGateState(false, false);
		return;
	}
	SlamTimer += DeltaSeconds;
	if (SlamTimer >= SlamCheckInterval)
	{
		SlamTimer = 0.0f;
		if (FMath::FRand() < SlamChance)
		{
			Slam();
		}
	}
}

void AFaultyGateHazard::SetGateState(bool bNewOpen, bool bNewLocked)
{
	if (bOpen == bNewOpen && bLocked == bNewLocked)
	{
		return;
	}
	bOpen = bNewOpen;
	bLocked = bNewLocked;
	if (bOpen)
	{
		bSlamming = false;
	}
	OnRep_GateState();
	ForceNetUpdate();
}

void AFaultyGateHazard::Slam()
{
	Cooldown = ReopenDelay;
	SetGateState(false, false);
	ShoveGatewayOccupants();
	MulticastSlam();
}

void AFaultyGateHazard::ShoveGatewayOccupants()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FTransform GateTransform = GetActorTransform();
	const FVector Center = GateTransform.TransformPosition(FVector(0.0f, 0.0f, PanelHeight * 0.5f));
	const FVector HalfExtent(80.0f, GateWidth * 0.5f + 10.0f, PanelHeight * 0.5f);
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_Pawn);
	ObjectTypes.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FaultyGateSlam), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, GateTransform.GetRotation(), ObjectTypes,
		FCollisionShape::MakeBox(HalfExtent), QueryParams);

	TSet<AActor*> Shoved;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!IsValid(Actor) || Shoved.Contains(Actor))
		{
			continue;
		}
		Shoved.Add(Actor);
		// Push to whichever side of the gate line it is on (road side is +X).
		const float Side = GateTransform.InverseTransformPosition(Actor->GetActorLocation()).X >= 0.0f ? 1.0f : -1.0f;
		const FVector Away = GateTransform.GetRotation().GetForwardVector() * Side;
		if (ADeliveryPackage* Package = Cast<ADeliveryPackage>(Actor))
		{
			if (!IsValid(Package->HoldingCharacter) && Package->PackageMesh && Package->PackageMesh->IsSimulatingPhysics())
			{
				Package->PackageMesh->AddImpulse(Away * SlamPackageSpeed + FVector::UpVector * 200.0f, NAME_None, true);
			}
		}
		else if (ACharacter* Character = Cast<ACharacter>(Actor))
		{
			Character->LaunchCharacter(Away * SlamPlayerSpeed + FVector::UpVector * 200.0f, true, true);
		}
	}
}

bool AFaultyGateHazard::IsAnyPlayerNear() const
{
	const FVector GateLocation = GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (Pawn && FVector::Dist2D(Pawn->GetActorLocation(), GateLocation) <= OpenDistance + GateWidth * 0.5f)
		{
			return true;
		}
	}
	return false;
}

void AFaultyGateHazard::UpdatePanel(float DeltaSeconds)
{
	const float Target = bOpen ? GateWidth + GateOpenExtra : 0.0f;
	const float Speed = (!bOpen && bSlamming) ? SlamSpeed : SlideSpeed;
	PanelOffset = FMath::FInterpConstantTo(PanelOffset, Target, DeltaSeconds, Speed);
	if (FMath::IsNearlyEqual(PanelOffset, Target))
	{
		bSlamming = false;
	}
	GatePanel->SetRelativeLocation(FVector(-GatePanelInset, PanelOffset, PanelHeight * 0.5f));
}

void AFaultyGateHazard::UpdateLampColor()
{
	if (!LampMaterial)
	{
		return;
	}
	const FLinearColor Color = bLocked ? FLinearColor(1.0f, 0.05f, 0.03f)
		: bOpen ? FLinearColor(0.1f, 1.0f, 0.15f)
		: FLinearColor(0.25f, 0.22f, 0.05f);
	LampMaterial->SetVectorParameterValue(TEXT("Color"), Color);
}

void AFaultyGateHazard::OnRep_GateState()
{
	UpdateLampColor();
	BP_OnGateStateChanged(bOpen, bLocked);
}

void AFaultyGateHazard::MulticastSlam_Implementation()
{
	bSlamming = true;
	BP_OnGateSlammed();
}

bool AFaultyGateHazard::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return !bOpen;
}

FText AFaultyGateHazard::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return bLocked
		? NSLOCTEXT("FaultyGate", "PromptLocked", "잠긴 대문 두드리기")
		: NSLOCTEXT("FaultyGate", "PromptKnock", "대문 두드리기");
}

void AFaultyGateHazard::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || bOpen)
	{
		return;
	}
	// Knocking always gets the gate open, even through a lock or the reopen delay.
	LockTimeLeft = 0.0f;
	IdleTime = 0.0f;
	SlamTimer = 0.0f;
	Cooldown = 0.0f;
	bSkipLockRoll = false;
	SetGateState(true, false);
}

void AFaultyGateHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFaultyGateHazard, bOpen);
	DOREPLIFETIME(AFaultyGateHazard, bLocked);
}
