// Copyright Epic Games, Inc. All Rights Reserved.

#include "MotionLightHazard.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The generator's door panel is 8 cm thick, standing out from the front wall. */
	constexpr float RealDoorThickness = 8.0f;
	constexpr float FakeStepDepth = 120.0f;
}

AMotionLightHazard::AMotionLightHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeCube = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(HazardRoot);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (CubeMesh.Succeeded())
		{
			Mesh->SetStaticMesh(CubeMesh.Object);
		}
		return Mesh;
	};
	FakeDoor = MakeCube(TEXT("FakeDoor"));
	FakeStep = MakeCube(TEXT("FakeStep"));

	// Asset: Content/Python/configure_yard_gates_assets.py. Pivot on the wall, X out of it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SensorMesh(TEXT("/Game/Neighborhood/YardGates/SM_MotionSensor.SM_MotionSensor"));
	Sensor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sensor"));
	Sensor->SetupAttachment(HazardRoot);
	Sensor->SetStaticMesh(SensorMesh.Object);
	Sensor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AMotionLightHazard::ApplyHazardLevel(int32 Level)
{
	OffDelay = FMath::Max(0.0f, OffDelayByLevel.Get(Level));
}

void AMotionLightHazard::BeginPlay()
{
	// Root on the ground at the middle of the house's front wall, facing the road.
	if (HasAuthority() && HasYard())
	{
		SetActorLocationAndRotation(YardToWorld(FVector(HouseFrontOffset, 0.0f, 0.0f)), YardFrame.GetRotation());
	}
	Super::BeginPlay();

	const float Side = (HouseNumber % 2 == 0) ? 1.0f : -1.0f;
	const float FakeY = Side * FakeDoorOffset;
	auto Place = [](UStaticMeshComponent* Mesh, const FVector& Center, const FVector& Size)
	{
		Mesh->SetRelativeLocation(Center);
		Mesh->SetRelativeScale3D(Size / 100.0f);
	};
	Place(FakeDoor, FVector(RealDoorThickness * 0.5f, FakeY, PorchHeight + DoorSize.Y * 0.5f),
		FVector(RealDoorThickness, DoorSize.X, DoorSize.Y));
	Place(FakeStep, FVector(FakeStepDepth * 0.5f, FakeY, PorchHeight * 0.5f),
		FVector(FakeStepDepth, DoorSize.X + 40.0f, PorchHeight));
	Sensor->SetRelativeLocation(FVector(0.0f, -Side * SensorPlace.X, SensorPlace.Y));
	const int32 LedSlot = Sensor->GetMaterialIndex(TEXT("SensorLed"));
	if (LedSlot != INDEX_NONE)
	{
		LedMaterial = Sensor->CreateDynamicMaterialInstance(LedSlot);
	}

	// Match the house the generator built.
	FLinearColor DoorColor(0.25f, 0.14f, 0.07f);
	FLinearColor StepColor(0.45f, 0.44f, 0.42f);
	if (IsValid(Generator))
	{
		DoorColor = Generator->HouseDoorColor;
		StepColor = Generator->PathColor;
	}
	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		auto Paint = [this, BaseMaterial](UStaticMeshComponent* Mesh, const FLinearColor& Color)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Mesh->SetMaterial(0, Material);
		};
		Paint(FakeDoor, DoorColor);
		Paint(FakeStep, StepColor);
	}
	ApplyLightState();
}

void AMotionLightHazard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Generator) && HasYard())
	{
		Generator->SetHouseDoorHidden(HouseIndex, false);
	}
	Super::EndPlay(EndPlayReason);
}

void AMotionLightHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasYard())
	{
		return;
	}
	// Clients may get the state before the generator or its houses; keep trying until it lands.
	if (AppliedDoorHidden != (bLightOn ? 1 : 0))
	{
		ApplyRealDoorState();
	}
	if (!HasAuthority())
	{
		return;
	}

	bool bNewLightOn = bLightOn;
	if (IsAnyWatchedPlayerMoving())
	{
		StillTime = 0.0f;
		bNewLightOn = true;
	}
	else
	{
		StillTime += DeltaSeconds;
		if (StillTime >= OffDelay)
		{
			bNewLightOn = false;
		}
	}
	if (bNewLightOn != bLightOn)
	{
		bLightOn = bNewLightOn;
		OnRep_LightOn();
		ForceNetUpdate();
	}
}

bool AMotionLightHazard::IsAnyWatchedPlayerMoving() const
{
	const FVector SensorLocation = GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (!Pawn || !IsInsideYard(Pawn->GetActorLocation())
			|| FVector::Dist(Pawn->GetActorLocation(), SensorLocation) > DetectDistance)
		{
			continue;
		}
		if (Pawn->GetVelocity().Size() > MoveSpeedThreshold)
		{
			return true;
		}
	}
	return false;
}

bool AMotionLightHazard::ApplyRealDoorState()
{
	if (!HasYard() || !IsValid(Generator) || !Generator->Houses.IsValidIndex(HouseIndex))
	{
		return false;
	}
	Generator->SetHouseDoorHidden(HouseIndex, bLightOn);
	AppliedDoorHidden = bLightOn ? 1 : 0;
	return true;
}

void AMotionLightHazard::ApplyLightState()
{
	ApplyRealDoorState();
	FakeDoor->SetVisibility(bLightOn);
	FakeStep->SetVisibility(bLightOn);
	if (LedMaterial)
	{
		LedMaterial->SetVectorParameterValue(TEXT("Glow"), bLightOn ? FLinearColor(1.5f, 0.0f, 0.0f) : FLinearColor::Black);
	}
}

void AMotionLightHazard::OnRep_LightOn()
{
	ApplyLightState();
	BP_OnLightSwitched(bLightOn);
}

void AMotionLightHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMotionLightHazard, bLightOn);
}
