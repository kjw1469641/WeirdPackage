// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryTruck.h"

#include "DeliveryTruckAnimInstance.h"
#include "DeliveryTruckWheel.h"

#include "Camera/CameraComponent.h"
#include "ChaosVehicleMovementComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "WeirdPackage/Core/Data/DispatchPackageSnapshot.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "EnhancedInputComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

ADeliveryTruck::ADeliveryTruck(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bReplicates = true;
	SetReplicateMovement(true);
	Tags.Add(TEXT("FloorSteel"));  // footsteps in the cargo bay and on the ramp (UGameSoundSet::FloorFootsteps)

	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UDeliveryTruckAnimInstance::StaticClass());

	if (UChaosWheeledVehicleMovementComponent* VehicleMovement = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		VehicleMovement->WheelSetups.SetNum(4);
		VehicleMovement->WheelSetups[0].WheelClass = UDeliveryTruckFrontWheel::StaticClass();
		VehicleMovement->WheelSetups[0].BoneName = TEXT("PhysWheel_FL");
		VehicleMovement->WheelSetups[1].WheelClass = UDeliveryTruckFrontWheel::StaticClass();
		VehicleMovement->WheelSetups[1].BoneName = TEXT("PhysWheel_FR");
		VehicleMovement->WheelSetups[2].WheelClass = UDeliveryTruckRearWheel::StaticClass();
		VehicleMovement->WheelSetups[2].BoneName = TEXT("PhysWheel_BL");
		VehicleMovement->WheelSetups[3].WheelClass = UDeliveryTruckRearWheel::StaticClass();
		VehicleMovement->WheelSetups[3].BoneName = TEXT("PhysWheel_BR");

		// Only the rear wheels are engine-driven (see UDeliveryTruckRearWheel).
		VehicleMovement->DifferentialSetup.DifferentialType = EVehicleDifferential::RearWheelDrive;
	}

	CargoRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CargoRoot"));
	CargoRoot->SetupAttachment(GetMesh());
	CargoRoot->SetRelativeLocation(FVector(-119.0f, 0.0f, 96.0f));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetMesh());
	CameraBoom->SetRelativeLocation(FVector(-25.0f, 0.0f, 288.0f));
	CameraBoom->SetRelativeRotation(FRotator(-12.0f, 0.0f, 0.0f));
	CameraBoom->TargetArmLength = 800.0f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 8.0f;

	VehicleCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("VehicleCamera"));
	VehicleCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	VehicleCamera->bUsePawnControlRotation = false;

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(GetMesh());
	DriverSeat->SetRelativeLocation(FVector(131.0f, -60.0f, 131.0f));

	EntryPoint = CreateDefaultSubobject<USceneComponent>(TEXT("EntryPoint"));
	EntryPoint->SetupAttachment(GetMesh());
	EntryPoint->SetRelativeLocation(FVector(125.0f, -194.0f, 100.0f));

	PassengerSeat1 = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat1"));
	PassengerSeat1->SetupAttachment(GetMesh());
	PassengerSeat1->SetRelativeLocation(FVector(131.0f, 60.0f, 131.0f));

	PassengerSeat2 = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat2"));
	PassengerSeat2->SetupAttachment(GetMesh());
	PassengerSeat2->SetRelativeLocation(FVector(-25.0f, -85.0f, 140.0f));

	PassengerSeat3 = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat3"));
	PassengerSeat3->SetupAttachment(GetMesh());
	PassengerSeat3->SetRelativeLocation(FVector(-25.0f, 85.0f, 140.0f));

	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(GetMesh());
	ExitPoint->SetRelativeLocation(FVector(125.0f, -210.0f, 110.0f));

	PassengerExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerExitPoint"));
	PassengerExitPoint->SetupAttachment(GetMesh());
	PassengerExitPoint->SetRelativeLocation(FVector(125.0f, 210.0f, 110.0f));

	CargoExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CargoExitPoint"));
	CargoExitPoint->SetupAttachment(GetMesh());
	CargoExitPoint->SetRelativeLocation(FVector(-680.0f, 0.0f, 110.0f));

	// Door, ramp and shelves collide through separate kinematic shapes. They are not welded to the
	// vehicle body (welded shapes would change the chassis mass and moving ones would re-weld) and
	// ignore the vehicle channel so they never push the truck itself.
	auto ConfigureCargoCollision = [](UPrimitiveComponent* Primitive)
	{
		Primitive->BodyInstance.bAutoWeld = false;
		Primitive->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Primitive->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		Primitive->SetCanEverAffectNavigation(false);
		if (UBoxComponent* Box = Cast<UBoxComponent>(Primitive))
		{
			Box->SetHiddenInGame(true);
		}
	};

	CargoDoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoDoorMesh"));
	CargoDoorMesh->SetupAttachment(GetMesh());
	CargoDoorMesh->SetRelativeLocation(FVector(-344.15f, 0.0f, 289.17f));
	CargoDoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CargoDoorMesh->SetCanEverAffectNavigation(false);

	CargoDoorCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("CargoDoorCollision"));
	CargoDoorCollision->SetupAttachment(CargoDoorMesh);
	CargoDoorCollision->SetRelativeLocation(FVector(-10.5f, 0.0f, -96.8f));
	CargoDoorCollision->SetBoxExtent(FVector(10.5f, 84.0f, 96.8f));
	ConfigureCargoCollision(CargoDoorCollision);

	// The deck reuses the ramp mesh scaled along X; its collision box inherits that scale.
	CargoDeckMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoDeckMesh"));
	CargoDeckMesh->SetupAttachment(GetMesh());
	CargoDeckMesh->SetRelativeLocation(CargoRampHinge + FVector(CargoDeckLength + CargoRampLength, 0.0f, 0.0f));
	CargoDeckMesh->SetRelativeScale3D(FVector(CargoDeckLength / CargoRampLength, 1.0f, 1.0f));
	CargoDeckMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CargoDeckMesh->SetCanEverAffectNavigation(false);
	CargoDeckMesh->SetVisibility(false);

	CargoDeckCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("CargoDeckCollision"));
	CargoDeckCollision->SetupAttachment(CargoDeckMesh);
	CargoDeckCollision->SetRelativeLocation(FVector(-110.0f, 0.0f, -2.0f));
	CargoDeckCollision->SetBoxExtent(FVector(110.0f, 70.0f, 2.0f));
	ConfigureCargoCollision(CargoDeckCollision);
	CargoDeckCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CargoRampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoRampMesh"));
	CargoRampMesh->SetupAttachment(GetMesh());
	CargoRampMesh->SetRelativeLocation(CargoRampHinge + FVector(CargoRampLength, 0.0f, 0.0f));
	CargoRampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CargoRampMesh->SetCanEverAffectNavigation(false);
	CargoRampMesh->SetVisibility(false);

	CargoRampCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("CargoRampCollision"));
	CargoRampCollision->SetupAttachment(CargoRampMesh);
	CargoRampCollision->SetRelativeLocation(FVector(-110.0f, 0.0f, -2.0f));
	CargoRampCollision->SetBoxExtent(FVector(110.0f, 70.0f, 2.0f));
	ConfigureCargoCollision(CargoRampCollision);
	CargoRampCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CargoDoorFinder(TEXT("/Game/Vehicles/DeliveryTruck/SM_DeliveryTruck_CargoDoor.SM_DeliveryTruck_CargoDoor"));
	if (CargoDoorFinder.Succeeded())
	{
		CargoDoorMesh->SetStaticMesh(CargoDoorFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CargoRampFinder(TEXT("/Game/Vehicles/DeliveryTruck/SM_DeliveryTruck_Ramp.SM_DeliveryTruck_Ramp"));
	if (CargoRampFinder.Succeeded())
	{
		CargoDeckMesh->SetStaticMesh(CargoRampFinder.Object);
		CargoRampMesh->SetStaticMesh(CargoRampFinder.Object);
	}

	CargoShelfLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoShelfLeft"));
	CargoShelfLeft->SetupAttachment(GetMesh());
	CargoShelfLeft->SetRelativeLocation(FVector(-225.0f, -125.0f, 95.6f));
	ConfigureCargoCollision(CargoShelfLeft);

	CargoShelfRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoShelfRight"));
	CargoShelfRight->SetupAttachment(GetMesh());
	CargoShelfRight->SetRelativeLocationAndRotation(FVector(-225.0f, 125.0f, 95.6f), FRotator(0.0f, 180.0f, 0.0f));
	ConfigureCargoCollision(CargoShelfRight);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CargoShelfFinder(TEXT("/Game/Vehicles/DeliveryTruck/SM_DeliveryTruck_Shelf.SM_DeliveryTruck_Shelf"));
	if (CargoShelfFinder.Succeeded())
	{
		CargoShelfLeft->SetStaticMesh(CargoShelfFinder.Object);
		CargoShelfRight->SetStaticMesh(CargoShelfFinder.Object);
	}

	// Seats sit on the 95.6 cm floor level. The seat mesh (real-world size, 67x53x105 cm) faces +X with
	// its pivot at the floor centre. All four are drawn 1.5x; the cab seats sit against the partition.
	CabSeatDriver = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CabSeatDriver"));
	CabSeatDriver->SetupAttachment(GetMesh());
	CabSeatDriver->SetRelativeLocation(FVector(100.0f, -60.0f, 95.6f));
	CabSeatDriver->SetRelativeScale3D(FVector(1.5f));
	CabSeatDriver->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CabSeatDriver->SetCanEverAffectNavigation(false);

	CabSeatPassenger = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CabSeatPassenger"));
	CabSeatPassenger->SetupAttachment(GetMesh());
	CabSeatPassenger->SetRelativeLocation(FVector(100.0f, 60.0f, 95.6f));
	CabSeatPassenger->SetRelativeScale3D(FVector(1.5f));
	CabSeatPassenger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CabSeatPassenger->SetCanEverAffectNavigation(false);

	// Dashboard and wheel transforms were tuned by hand in BP_DeliveryTruck. The truck mesh has a firewall
	// at x ~201 (windshield bottom edge) that hides the dashboard front and the hood cavity.
	CabDashboard = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CabDashboard"));
	CabDashboard->SetupAttachment(GetMesh());
	CabDashboard->SetRelativeLocation(FVector(207.0f, 0.0f, 173.0f));
	CabDashboard->SetRelativeScale3D(FVector(3.031f, 1.931f, 1.75f));
	CabDashboard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CabDashboard->SetCanEverAffectNavigation(false);

	CabSteeringWheel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CabSteeringWheel"));
	CabSteeringWheel->SetupAttachment(GetMesh());
	CabSteeringWheel->SetRelativeLocationAndRotation(FVector(182.0f, -60.0f, 174.0f), FRotator(0.0f, 0.0f, -10.0f));
	CabSteeringWheel->SetRelativeScale3D(FVector(1.5f));
	CabSteeringWheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CabSteeringWheel->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> DashboardFinder(TEXT("/Game/Vehicles/DeliveryTruck/SM_DeliveryTruck_Dashboard.SM_DeliveryTruck_Dashboard"));
	if (DashboardFinder.Succeeded())
	{
		CabDashboard->SetStaticMesh(DashboardFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SteeringWheelFinder(TEXT("/Game/Vehicles/DeliveryTruck/SM_DeliveryTruck_SteeringWheel.SM_DeliveryTruck_SteeringWheel"));
	if (SteeringWheelFinder.Succeeded())
	{
		CabSteeringWheel->SetStaticMesh(SteeringWheelFinder.Object);
	}

	CargoSeatLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoSeatLeft"));
	CargoSeatLeft->SetupAttachment(GetMesh());
	CargoSeatLeft->SetRelativeLocationAndRotation(FVector(-25.0f, -74.6f, 95.6f), FRotator(0.0f, 90.0f, 0.0f));
	CargoSeatLeft->SetRelativeScale3D(FVector(1.5f));
	ConfigureCargoCollision(CargoSeatLeft);

	CargoSeatRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoSeatRight"));
	CargoSeatRight->SetupAttachment(GetMesh());
	CargoSeatRight->SetRelativeLocationAndRotation(FVector(-25.0f, 74.6f, 95.6f), FRotator(0.0f, -90.0f, 0.0f));
	CargoSeatRight->SetRelativeScale3D(FVector(1.5f));
	ConfigureCargoCollision(CargoSeatRight);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SeatFinder(TEXT("/Game/Vehicles/DeliveryTruck/SM_DeliveryTruck_Seat.SM_DeliveryTruck_Seat"));
	if (SeatFinder.Succeeded())
	{
		CabSeatDriver->SetStaticMesh(SeatFinder.Object);
		CabSeatPassenger->SetStaticMesh(SeatFinder.Object);
		CargoSeatLeft->SetStaticMesh(SeatFinder.Object);
		CargoSeatRight->SetStaticMesh(SeatFinder.Object);
	}

	CargoSlotPreview = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CargoSlotPreview"));
	CargoSlotPreview->SetupAttachment(GetMesh());
	CargoSlotPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CargoSlotPreview->SetCanEverAffectNavigation(false);
	CargoSlotPreview->SetCastShadow(false);
	CargoSlotPreview->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CargoSlotPreviewMaterialFinder(TEXT("/Game/Vehicles/DeliveryTruck/M_CargoSlotPreview.M_CargoSlotPreview"));
	if (CargoSlotPreviewMaterialFinder.Succeeded())
	{
		CargoSlotPreviewMaterial = CargoSlotPreviewMaterialFinder.Object;
	}

	CargoSlotPackages.SetNum(GetCargoSlotCount());

	PrimaryActorTick.bCanEverTick = true;

	PassengerCharacters.SetNum(3);

	static ConstructorHelpers::FObjectFinder<UInputAction> DriveActionFinder(TEXT("/Game/EnhancedInput/IA_Move.IA_Move"));
	if (DriveActionFinder.Succeeded())
	{
		DriveAction = DriveActionFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> LookActionFinder(TEXT("/Game/EnhancedInput/IA_Look.IA_Look"));
	if (LookActionFinder.Succeeded())
	{
		LookAction = LookActionFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> HandbrakeActionFinder(TEXT("/Game/EnhancedInput/IA_Jump.IA_Jump"));
	if (HandbrakeActionFinder.Succeeded())
	{
		HandbrakeAction = HandbrakeActionFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> ExitActionFinder(TEXT("/Game/EnhancedInput/IA_Interact.IA_Interact"));
	if (ExitActionFinder.Succeeded())
	{
		ExitAction = ExitActionFinder.Object;
	}
}

void ADeliveryTruck::BeginPlay()
{
	Super::BeginPlay();
	// Wheels find the ground with traces. Packages (PhysicsBody) are not ground: a box pushed under a wheel used to
	// lift the whole truck. The chassis still collides with packages physically.
	if (UChaosWheeledVehicleMovementComponent* VehicleMovement = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		VehicleMovement->SetWheelTraceResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	}
	// A truck nobody has driven yet parks like one a driver just left. Before, it was never braked (Chaos skips
	// inputs without a controller), so a player or a carried box rolled it around. Getting in unparks it.
	if (HasAuthority() && !GetController())
	{
		ApplyUnoccupiedBrake();
	}
	ApplyCoastingBrake(GetController() != nullptr);
	CargoAnimProgress = bCargoOpen ? 2.0f : 0.0f;
	ApplyCargoPose();
	if (HasAuthority())
	{
		// Blueprint defaults may change the shelf layout after construction.
		CargoSlotPackages.SetNum(GetCargoSlotCount());
	}
	EngineSound = UGameSoundSet::MakeLoop(this, &UGameSoundSet::TruckEngine, GetMesh(), FVector(200.0f, 0.0f, 100.0f));
}

void ADeliveryTruck::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		UpdateCargoOpenState(DeltaSeconds);
	}
	UpdateCargoAnimation(DeltaSeconds);
	UpdateEngineSound(DeltaSeconds);
}

void ADeliveryTruck::UpdateEngineSound(float DeltaSeconds)
{
	const UGameSoundSet* Sounds = EngineSound ? UGameSoundSet::Get(this) : nullptr;
	if (!Sounds)
	{
		return;
	}
	const bool bRun = IsValid(DriverCharacter);
	if (bRun != bEngineRunning)
	{
		bEngineRunning = bRun;
		UE_LOG(LogWPSound, Verbose, TEXT("%s engine %s"), *GetName(), bRun ? TEXT("on") : TEXT("off"));
		if (bRun)
		{
			EnginePitch = Sounds->TruckEnginePitch.X;
			EngineSound->SetPitchMultiplier(EnginePitch);
			EngineSound->FadeIn(0.25f);
		}
		else
		{
			EngineSound->FadeOut(0.5f, 0.0f);
		}
	}
	if (bRun)
	{
		const float Wanted = FMath::GetMappedRangeValueClamped(FVector2D(0.0, Sounds->TruckEngineTopSpeed), Sounds->TruckEnginePitch, GetVelocity().Size());
		EnginePitch = FMath::FInterpTo(EnginePitch, Wanted, DeltaSeconds, 4.0f);
		EngineSound->SetPitchMultiplier(EnginePitch);
	}
}

void ADeliveryTruck::UpdateCargoOpenState(float DeltaSeconds)
{
	const UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent();
	const float Speed = VehicleMovement ? FMath::Abs(VehicleMovement->GetForwardSpeed()) : 0.0f;

	bool bShouldOpen = bCargoOpen;
	if (IsValid(DriverCharacter) || Speed > CargoCloseSpeed)
	{
		CargoOpenTimer = 0.0f;
		bShouldOpen = false;
	}
	else if (Speed <= CargoOpenSpeed)
	{
		CargoOpenTimer += DeltaSeconds;
		bShouldOpen = bShouldOpen || CargoOpenTimer >= CargoOpenDelay;
	}
	else
	{
		CargoOpenTimer = 0.0f;
	}

	if (bShouldOpen != bCargoOpen)
	{
		bCargoOpen = bShouldOpen;
		ForceNetUpdate();
	}
}

void ADeliveryTruck::UpdateCargoAnimation(float DeltaSeconds)
{
	bHasBeenDriven |= IsValid(DriverCharacter);
	const float Target = bCargoOpen ? 2.0f : 0.0f;
	if (FMath::IsNearlyEqual(CargoAnimProgress, Target))
	{
		CargoSoundStage = INDEX_NONE;
		return;
	}

	// Opening runs door then ramp; closing runs ramp then door. Each stage stops at the
	// boundary for this frame so the two stages keep their own durations.
	const bool bOpening = Target > CargoAnimProgress;
	const bool bDoorStage = bOpening ? CargoAnimProgress < 1.0f : CargoAnimProgress <= 1.0f;
	const int32 Stage = (bOpening ? 0 : 2) + (bDoorStage ? 0 : 1);
	if (Stage != CargoSoundStage)
	{
		CargoSoundStage = Stage;
		// The truck parked at the start of a map opens by itself; nobody did that, so it stays quiet.
		if (bHasBeenDriven)
		{
			UGameSoundSet::Play(this, &UGameSoundSet::CargoDoor, CargoDoorMesh ? CargoDoorMesh->GetComponentLocation() : GetActorLocation());
		}
	}
	const float StageDuration = bDoorStage ? CargoDoorDuration : CargoRampDuration;
	const float StageLimit = bOpening ? (bDoorStage ? 1.0f : 2.0f) : (bDoorStage ? 0.0f : 1.0f);
	CargoAnimProgress = FMath::FInterpConstantTo(CargoAnimProgress, StageLimit, DeltaSeconds, 1.0f / FMath::Max(StageDuration, KINDA_SMALL_NUMBER));
	ApplyCargoPose();
}

void ADeliveryTruck::ApplyCargoPose()
{
	const float DoorAlpha = FMath::Clamp(CargoAnimProgress, 0.0f, 1.0f);
	const float RampAlpha = FMath::Clamp(CargoAnimProgress - 1.0f, 0.0f, 1.0f);

	if (CargoDoorMesh)
	{
		CargoDoorMesh->SetRelativeRotation(FRotator(CargoDoorOpenPitch * FMath::SmoothStep(0.0f, 1.0f, DoorAlpha), 0.0f, 0.0f));
	}
	if (CargoDoorCollision)
	{
		CargoDoorCollision->SetCollisionEnabled(DoorAlpha <= 0.0f ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}

	// Deck and ramp stow end to end under the floor. First 60%: both slide out flat (sunk slightly
	// to avoid z-fighting with the floor). Rest: the ramp tilts down from the deck's outer edge.
	const float Slide = FMath::SmoothStep(0.0f, 0.6f, RampAlpha);
	const float Tilt = FMath::SmoothStep(0.6f, 1.0f, RampAlpha);
	const FVector DeckPivot = CargoRampHinge + FVector((CargoDeckLength + CargoRampLength) * (1.0f - Slide), 0.0f, -5.0f * (1.0f - Slide));
	const ECollisionEnabled::Type RampCollision = RampAlpha >= 1.0f ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;

	if (CargoDeckMesh)
	{
		CargoDeckMesh->SetRelativeLocation(DeckPivot);
		CargoDeckMesh->SetVisibility(RampAlpha > 0.0f);
	}
	if (CargoDeckCollision)
	{
		CargoDeckCollision->SetCollisionEnabled(RampCollision);
	}
	if (CargoRampMesh)
	{
		CargoRampMesh->SetRelativeLocation(DeckPivot - FVector(CargoDeckLength, 0.0f, 0.0f));
		CargoRampMesh->SetRelativeRotation(FRotator(CargoRampDeployedPitch * Tilt, 0.0f, 0.0f));
		CargoRampMesh->SetVisibility(RampAlpha > 0.0f);
	}
	if (CargoRampCollision)
	{
		CargoRampCollision->SetCollisionEnabled(RampCollision);
	}
}

void ADeliveryTruck::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	ClearDrivingInput();

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (DriveAction)
		{
			EnhancedInputComponent->BindAction(DriveAction, ETriggerEvent::Triggered, this, &ADeliveryTruck::Drive);
			EnhancedInputComponent->BindAction(DriveAction, ETriggerEvent::Completed, this, &ADeliveryTruck::StopDriving);
			EnhancedInputComponent->BindAction(DriveAction, ETriggerEvent::Canceled, this, &ADeliveryTruck::StopDriving);
		}
		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADeliveryTruck::Look);
		}
		if (HandbrakeAction)
		{
			EnhancedInputComponent->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &ADeliveryTruck::StartHandbrake);
			EnhancedInputComponent->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &ADeliveryTruck::StopHandbrake);
			EnhancedInputComponent->BindAction(HandbrakeAction, ETriggerEvent::Canceled, this, &ADeliveryTruck::StopHandbrake);
		}
		if (ExitAction)
		{
			EnhancedInputComponent->BindAction(ExitAction, ETriggerEvent::Started, this, &ADeliveryTruck::RequestExitVehicle);
		}
	}
}

void ADeliveryTruck::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	GetWorldTimerManager().ClearTimer(ParkCheckTimerHandle);
	if (UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent())
	{
		VehicleMovement->SetRequiresControllerForInputs(true);
		VehicleMovement->SetParked(false);
	}
	SetParkedDamping(false);
	ApplyCoastingBrake(true);
	ClearDrivingInput();
}

void ADeliveryTruck::PawnClientRestart()
{
	Super::PawnClientRestart();
	ApplyCoastingBrake(true);
	ClearDrivingInput();
}

void ADeliveryTruck::UnPossessed()
{
	ApplyUnoccupiedBrake();
	Super::UnPossessed();
}

bool ADeliveryTruck::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (!IsValid(InteractingCharacter))
	{
		return false;
	}

	if (FindPassengerIndex(InteractingCharacter) != INDEX_NONE)
	{
		return true;
	}

	if (InteractingCharacter->HasHeldPackage()
		|| (InteractingCharacter->HealthComponent && InteractingCharacter->HealthComponent->bIsDowned)
		|| IsValid(InteractingCharacter->GetAttachParentActor()))
	{
		return false;
	}

	const FVector InteractionLocation = EntryPoint ? EntryPoint->GetComponentLocation() : GetActorLocation();
	if (FVector::DistSquared(InteractingCharacter->GetActorLocation(), InteractionLocation) > FMath::Square(EnterDistance))
	{
		return false;
	}

	return !IsValid(DriverCharacter) || FindAvailablePassengerSeatIndex() != INDEX_NONE;
}

FText ADeliveryTruck::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (FindPassengerIndex(InteractingCharacter) != INDEX_NONE)
	{
		return NSLOCTEXT("DeliveryTruck", "ExitPassengerPrompt", "하차 [E]");
	}

	return NSLOCTEXT("DeliveryTruck", "EnterVehiclePrompt", "탑승 [E]");
}

void ADeliveryTruck::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !CanInteract_Implementation(InteractingCharacter))
	{
		return;
	}

	if (FindPassengerIndex(InteractingCharacter) != INDEX_NONE)
	{
		ExitPassenger(InteractingCharacter);
	}
	else if (!IsValid(DriverCharacter))
	{
		EnterVehicle(InteractingCharacter);
	}
	else
	{
		EnterPassenger(InteractingCharacter);
	}
}

void ADeliveryTruck::EnterVehicle(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !CanInteract_Implementation(InteractingCharacter))
	{
		return;
	}

	AController* DriverController = InteractingCharacter->GetController();
	if (!DriverController)
	{
		return;
	}

	DriverCharacter = InteractingCharacter;
	InteractingCharacter->GetCharacterMovement()->StopMovementImmediately();
	InteractingCharacter->GetCharacterMovement()->DisableMovement();
	InteractingCharacter->AttachToComponent(DriverSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	MulticastSetOccupantPresentation(InteractingCharacter, true);
	DriverController->Possess(this);
}

void ADeliveryTruck::EnterPassenger(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !CanInteract_Implementation(InteractingCharacter) || !IsValid(DriverCharacter))
	{
		return;
	}

	const int32 PassengerIndex = FindAvailablePassengerSeatIndex();
	USceneComponent* PassengerSeat = GetPassengerSeat(PassengerIndex);
	if (PassengerIndex == INDEX_NONE || !PassengerSeat || !InteractingCharacter->GetController())
	{
		return;
	}

	PassengerCharacters[PassengerIndex] = InteractingCharacter;
	InteractingCharacter->GetCharacterMovement()->StopMovementImmediately();
	InteractingCharacter->GetCharacterMovement()->DisableMovement();
	InteractingCharacter->AttachToComponent(PassengerSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	MulticastSetOccupantPresentation(InteractingCharacter, true);
	ForceNetUpdate();
}

void ADeliveryTruck::RequestExitVehicle(const FInputActionValue& Value)
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (HasAuthority())
	{
		ExitVehicle();
	}
	else
	{
		ServerRequestExitVehicle();
	}
}

void ADeliveryTruck::ServerRequestExitVehicle_Implementation()
{
	ExitVehicle();
}

bool ADeliveryTruck::ExitVehicle()
{
	if (!HasAuthority() || !IsValid(DriverCharacter) || !GetController())
	{
		return false;
	}

	FVector ExitLocation;
	if (!FindExitLocation(DriverCharacter, ExitPoint, ExitLocation))
	{
		return false;
	}

	AController* DriverController = GetController();
	AWeirdPackageCharacter* ExitingCharacter = DriverCharacter;
	DriverCharacter = nullptr;

	ClearDrivingInput();
	RestoreCharacterAtExit(ExitingCharacter, ExitLocation);
	DriverController->Possess(ExitingCharacter);
	ApplyUnsafeExit(ExitingCharacter, DriverController, ExitLocation);
	ForceNetUpdate();
	return true;
}

bool ADeliveryTruck::ExitPassenger(AWeirdPackageCharacter* PassengerCharacter)
{
	if (!HasAuthority() || !IsValid(PassengerCharacter) || !PassengerCharacter->GetController())
	{
		return false;
	}

	const int32 PassengerIndex = FindPassengerIndex(PassengerCharacter);
	if (PassengerIndex == INDEX_NONE)
	{
		return false;
	}

	FVector ExitLocation;
	if (!FindExitLocation(PassengerCharacter, GetPassengerExitPoint(PassengerIndex), ExitLocation))
	{
		return false;
	}

	AController* PassengerController = PassengerCharacter->GetController();
	PassengerCharacters[PassengerIndex] = nullptr;
	RestoreCharacterAtExit(PassengerCharacter, ExitLocation);
	ApplyUnsafeExit(PassengerCharacter, PassengerController, ExitLocation);
	ForceNetUpdate();
	return true;
}

AWeirdPackageCharacter* ADeliveryTruck::ReleaseOccupantForLeavingController(AController* LeavingController)
{
	if (!HasAuthority() || !LeavingController)
	{
		return nullptr;
	}

	AWeirdPackageCharacter* ReleasedCharacter = nullptr;

	if (GetController() == LeavingController && IsValid(DriverCharacter))
	{
		ReleasedCharacter = DriverCharacter;
		DriverCharacter = nullptr;
		ClearDrivingInput();

		// Hand the truck back before the engine destroys the leaving controller's pawn.
		// UnPossessed() applies the unoccupied brake.
		LeavingController->UnPossess();
	}
	else
	{
		for (int32 Index = 0; Index < PassengerCharacters.Num(); ++Index)
		{
			AWeirdPackageCharacter* Passenger = PassengerCharacters[Index].Get();
			if (IsValid(Passenger) && Passenger->GetController() == LeavingController)
			{
				ReleasedCharacter = Passenger;
				PassengerCharacters[Index] = nullptr;
				break;
			}
		}
	}

	if (ReleasedCharacter)
	{
		ReleasedCharacter->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		ForceNetUpdate();
	}

	return ReleasedCharacter;
}

void ADeliveryTruck::RestoreCharacterAtExit(AWeirdPackageCharacter* ExitingCharacter, const FVector& ExitLocation)
{
	if (!IsValid(ExitingCharacter))
	{
		return;
	}

	ExitingCharacter->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	ExitingCharacter->SetActorLocationAndRotation(
		ExitLocation,
		FRotator(0.0f, GetActorRotation().Yaw, 0.0f),
		false,
		nullptr,
		ETeleportType::TeleportPhysics);
	MulticastSetOccupantPresentation(ExitingCharacter, false);
	ExitingCharacter->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void ADeliveryTruck::ApplyUnsafeExit(AWeirdPackageCharacter* ExitingCharacter, AController* ExitingController, const FVector& ExitLocation)
{
	if (!IsValid(ExitingCharacter))
	{
		return;
	}

	const FVector VehicleVelocity = GetVelocity();
	const float ExitSpeed = VehicleVelocity.Size2D();
	const float UnsafeSpeed = FMath::Max(0.0f, ExitSpeed - SafeExitSpeed);
	if (UnsafeSpeed <= 0.0f)
	{
		return;
	}

	const FVector ExitSideDirection = (ExitLocation - GetActorLocation()).GetSafeNormal2D();
	const FVector LaunchVelocity = (VehicleVelocity * ExitVelocityMultiplier)
		+ (ExitSideDirection * UnsafeExitSideVelocity)
		+ (FVector::UpVector * UnsafeExitUpwardVelocity);
	ExitingCharacter->LaunchCharacter(LaunchVelocity, true, true);

	const float ExitDamage = FMath::Clamp((UnsafeSpeed / 100.0f) * ExitDamagePer100Speed, 0.0f, MaximumExitDamage);
	if (ExitDamage > 0.0f)
	{
		FDamageEvent ExitDamageEvent;
		ExitingCharacter->TakeDamage(ExitDamage, ExitDamageEvent, ExitingController, this);
	}
	// Tumbling out of a moving truck: the body goes limp with the launch, then gets up.
	ExitingCharacter->PlayRagdoll(ExitingCharacter->ImpactRagdollTime, LaunchVelocity, true);
}

bool ADeliveryTruck::FindExitLocation(const AWeirdPackageCharacter* ExitingCharacter, const USceneComponent* PreferredExitPoint, FVector& OutExitLocation) const
{
	if (!IsValid(ExitingCharacter) || !GetWorld())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = ExitingCharacter->GetCapsuleComponent();
	if (!Capsule)
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(DeliveryTruckExit), false, this);
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(ExitingCharacter);
	const FCollisionShape CharacterShape = FCollisionShape::MakeCapsule(
		Capsule->GetScaledCapsuleRadius(),
		Capsule->GetScaledCapsuleHalfHeight());

	// Preferred door first; the other exits are fallbacks when that side is blocked.
	const USceneComponent* Candidates[] = { PreferredExitPoint, ExitPoint, PassengerExitPoint, CargoExitPoint };
	for (const USceneComponent* Candidate : Candidates)
	{
		if (!Candidate)
		{
			continue;
		}

		const FVector CandidateLocation = Candidate->GetComponentLocation();
		if (!GetWorld()->OverlapBlockingTestByChannel(CandidateLocation, FQuat::Identity, ECC_Pawn, CharacterShape, QueryParams))
		{
			OutExitLocation = CandidateLocation;
			return true;
		}
	}

	return false;
}

USceneComponent* ADeliveryTruck::GetPassengerExitPoint(int32 PassengerIndex) const
{
	// PassengerSeat1 is the front passenger seat; the remaining seats sit in the cargo area.
	return PassengerIndex == 0 ? PassengerExitPoint.Get() : CargoExitPoint.Get();
}

int32 ADeliveryTruck::FindPassengerIndex(const AWeirdPackageCharacter* Character) const
{
	for (int32 Index = 0; Index < PassengerCharacters.Num(); ++Index)
	{
		if (PassengerCharacters[Index].Get() == Character)
		{
			return Index;
		}
	}

	return INDEX_NONE;
}

int32 ADeliveryTruck::FindAvailablePassengerSeatIndex() const
{
	const int32 EnabledSeatCount = FMath::Clamp(MaximumPassengerCount, 0, 3);
	for (int32 Index = 0; Index < EnabledSeatCount && Index < PassengerCharacters.Num(); ++Index)
	{
		if (!IsValid(PassengerCharacters[Index].Get()) && GetPassengerSeat(Index))
		{
			return Index;
		}
	}

	return INDEX_NONE;
}

USceneComponent* ADeliveryTruck::GetPassengerSeat(int32 PassengerIndex) const
{
	switch (PassengerIndex)
	{
	case 0:
		return PassengerSeat1;
	case 1:
		return PassengerSeat2;
	case 2:
		return PassengerSeat3;
	default:
		return nullptr;
	}
}

void ADeliveryTruck::MulticastSetOccupantPresentation_Implementation(AWeirdPackageCharacter* Character, bool bRiding)
{
	SetOccupantPresentation(Character, bRiding);
	if (IsValid(Character))
	{
		UGameSoundSet::Play(this, &UGameSoundSet::TruckDoor, Character->GetActorLocation());
	}
}

void ADeliveryTruck::SetOccupantPresentation(AWeirdPackageCharacter* Character, bool bRiding) const
{
	if (!IsValid(Character))
	{
		return;
	}

	Character->SetActorHiddenInGame(bRiding);
	Character->SetActorEnableCollision(!bRiding);
	if (Character->HasAuthority())
	{
		// Hidden with no collision would make the engine stop replicating the rider to other players.
		Character->bAlwaysRelevant = bRiding;
	}
}

void ADeliveryTruck::OnRep_DriverCharacter()
{
	if (IsValid(DriverCharacter))
	{
		SetOccupantPresentation(DriverCharacter, true);
	}
}

void ADeliveryTruck::OnRep_PassengerCharacters()
{
	for (const TObjectPtr<AWeirdPackageCharacter>& PassengerCharacter : PassengerCharacters)
	{
		if (IsValid(PassengerCharacter.Get()))
		{
			SetOccupantPresentation(PassengerCharacter.Get(), true);
		}
	}
}

void ADeliveryTruck::Drive(const FInputActionValue& Value)
{
	if (!IsLocallyControlled())
	{
		return;
	}

	const FVector2D DriveInput = Value.Get<FVector2D>();
	if (UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent())
	{
		VehicleMovement->SetSteeringInput(FMath::Clamp(DriveInput.X, -1.0f, 1.0f));
		const float ThrottleInput = FMath::Clamp(DriveInput.Y, 0.0f, 1.0f);
		const float ReverseBrakeInput = FMath::Clamp(-DriveInput.Y, 0.0f, 1.0f);
		VehicleMovement->SetThrottleInput(ThrottleInput);
		// Released input leaves brake at zero so the movement component applies IdleBrakeInput.
		VehicleMovement->SetBrakeInput(ReverseBrakeInput);
	}
}

void ADeliveryTruck::StopDriving(const FInputActionValue& Value)
{
	if (UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent())
	{
		VehicleMovement->SetThrottleInput(0.0f);
		VehicleMovement->SetSteeringInput(0.0f);
		VehicleMovement->SetBrakeInput(0.0f);
	}
}

void ADeliveryTruck::Look(const FInputActionValue& Value)
{
	const FVector2D LookInput = Value.Get<FVector2D>();
	AddControllerYawInput(LookInput.X);
	AddControllerPitchInput(LookInput.Y);
}

void ADeliveryTruck::StartHandbrake(const FInputActionValue& Value)
{
	if (UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent())
	{
		VehicleMovement->SetHandbrakeInput(true);
	}
}

void ADeliveryTruck::StopHandbrake(const FInputActionValue& Value)
{
	if (UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent())
	{
		VehicleMovement->SetHandbrakeInput(false);
	}
}

void ADeliveryTruck::ApplyUnoccupiedBrake()
{
	ClearDrivingInput();

	UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent();
	if (!HasAuthority() || !VehicleMovement)
	{
		return;
	}

	// Without a controller Chaos skips input processing entirely, so IdleBrakeInput would never apply.
	// Only the server runs inputs here; clients keep requiring a controller so they do not send input RPCs.
	VehicleMovement->SetRequiresControllerForInputs(false);
	ApplyCoastingBrake(false);
	GetWorldTimerManager().SetTimer(ParkCheckTimerHandle, this, &ADeliveryTruck::TryParkUnoccupied, ParkCheckInterval, true);
}

void ADeliveryTruck::TryParkUnoccupied()
{
	UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent();
	if (!VehicleMovement || GetController())
	{
		GetWorldTimerManager().ClearTimer(ParkCheckTimerHandle);
		return;
	}

	// Settled on its wheels too: parked damping would otherwise slow a truck that is still dropping onto the ground.
	if (FMath::Abs(VehicleMovement->GetForwardSpeed()) <= ParkSpeedThreshold && FMath::Abs(GetVelocity().Z) <= 15.0f)
	{
		VehicleMovement->SetParked(true);
		SetParkedDamping(true);
		GetWorldTimerManager().ClearTimer(ParkCheckTimerHandle);
	}
}

void ADeliveryTruck::SetParkedDamping(bool bParked)
{
	// Parked Chaos tyres still slide sideways under a steady push (a player pressing a carried box against the side
	// crept the truck about 10 cm/s). Heavy damping while parked makes it feel planted; driving uses the asset's own.
	UPrimitiveComponent* Body = GetMesh();
	if (!Body || !HasAuthority())
	{
		return;
	}
	if (bParked && !bParkedDampingApplied)
	{
		DrivingLinearDamping = Body->GetLinearDamping();
		DrivingAngularDamping = Body->GetAngularDamping();
		Body->SetLinearDamping(FMath::Max(ParkedLinearDamping, DrivingLinearDamping));
		Body->SetAngularDamping(FMath::Max(ParkedAngularDamping, DrivingAngularDamping));
		bParkedDampingApplied = true;
	}
	else if (!bParked && bParkedDampingApplied)
	{
		Body->SetLinearDamping(DrivingLinearDamping);
		Body->SetAngularDamping(DrivingAngularDamping);
		bParkedDampingApplied = false;
	}
}

void ADeliveryTruck::ApplyCoastingBrake(bool bOccupied)
{
	UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent();
	if (!VehicleMovement)
	{
		return;
	}

	// With a driver, releasing the throttle coasts (no brake). Only an empty truck gets the light brake that
	// stops it before it parks.
	// IdleBrakeInput is protected with no setter, so write it through reflection.
	static FFloatProperty* IdleBrakeProperty = FindFProperty<FFloatProperty>(UChaosVehicleMovementComponent::StaticClass(), TEXT("IdleBrakeInput"));
	if (IdleBrakeProperty)
	{
		IdleBrakeProperty->SetPropertyValue_InContainer(VehicleMovement, bOccupied ? 0.0f : FMath::Clamp(CoastingBrakeInput, 0.0f, 1.0f));
	}
}

void ADeliveryTruck::ClearDrivingInput()
{
	if (UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent())
	{
		VehicleMovement->SetThrottleInput(0.0f);
		VehicleMovement->SetBrakeInput(0.0f);
		VehicleMovement->SetSteeringInput(0.0f);
		VehicleMovement->SetHandbrakeInput(false);
	}
}

void ADeliveryTruck::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADeliveryTruck, DriverCharacter);
	DOREPLIFETIME(ADeliveryTruck, PassengerCharacters);
	DOREPLIFETIME(ADeliveryTruck, bCargoOpen);
	DOREPLIFETIME(ADeliveryTruck, CargoSlotPackages);
	DOREPLIFETIME(ADeliveryTruck, LoadedPackageCount);
	DOREPLIFETIME(ADeliveryTruck, LoadedRequiredPackageCount);
}

int32 ADeliveryTruck::GetCargoSlotCount() const
{
	return 2 * CargoSlotColumnOffsets.Num() * CargoSlotLevelHeights.Num();
}

UStaticMeshComponent* ADeliveryTruck::GetCargoShelfForSlot(int32 SlotIndex) const
{
	const int32 SlotsPerShelf = CargoSlotColumnOffsets.Num() * CargoSlotLevelHeights.Num();
	if (SlotsPerShelf <= 0 || SlotIndex < 0 || SlotIndex >= GetCargoSlotCount())
	{
		return nullptr;
	}
	return SlotIndex < SlotsPerShelf ? CargoShelfLeft.Get() : CargoShelfRight.Get();
}

FTransform ADeliveryTruck::GetCargoSlotLocalTransform(int32 SlotIndex) const
{
	const int32 Columns = CargoSlotColumnOffsets.Num();
	const int32 SlotsPerShelf = Columns * CargoSlotLevelHeights.Num();
	if (SlotsPerShelf <= 0 || SlotIndex < 0 || SlotIndex >= GetCargoSlotCount())
	{
		return FTransform::Identity;
	}
	const int32 ShelfSlot = SlotIndex % SlotsPerShelf;
	return FTransform(FVector(
		CargoSlotColumnOffsets[ShelfSlot % Columns],
		CargoSlotDepth,
		CargoSlotLevelHeights[ShelfSlot / Columns]));
}

FTransform ADeliveryTruck::GetCargoSlotTransform(int32 SlotIndex) const
{
	const UStaticMeshComponent* Shelf = GetCargoShelfForSlot(SlotIndex);
	if (!Shelf)
	{
		return GetActorTransform();
	}
	FTransform SlotTransform = GetCargoSlotLocalTransform(SlotIndex) * Shelf->GetComponentTransform();
	SlotTransform.SetScale3D(FVector::OneVector);
	return SlotTransform;
}

FTransform ADeliveryTruck::GetCargoSlotMeshTransform(int32 SlotIndex, const ADeliveryPackage* Package) const
{
	const FTransform SlotTransform = GetCargoSlotTransform(SlotIndex);
	const UStaticMeshComponent* PackageMesh = Package ? Package->PackageMesh.Get() : nullptr;
	// Every size is seated at the small scale, so a large box fits one slot like any other.
	const FVector Scale = Package ? Package->GetBaseMeshScale() : FVector::OneVector;
	const UStaticMesh* PackageStaticMesh = PackageMesh ? PackageMesh->GetStaticMesh() : nullptr;
	const FVector PivotToCentre = PackageStaticMesh ? PackageStaticMesh->GetBounds().Origin * Scale : FVector::ZeroVector;
	return FTransform(
		SlotTransform.GetRotation(),
		SlotTransform.GetLocation() - SlotTransform.GetRotation().RotateVector(PivotToCentre),
		Scale);
}

bool ADeliveryTruck::IsCargoSlotFree(int32 SlotIndex) const
{
	return CargoSlotPackages.IsValidIndex(SlotIndex) && !IsValid(CargoSlotPackages[SlotIndex]);
}

int32 ADeliveryTruck::FindFreeCargoSlotInView(const FVector& ViewLocation, const FVector& ViewDirection, float MaxDistance, const AActor* Viewer, const AActor* HeldActor) const
{
	UWorld* World = GetWorld();
	const FVector Direction = ViewDirection.GetSafeNormal();
	if (!World || Direction.IsNearlyZero())
	{
		return INDEX_NONE;
	}

	int32 BestSlot = INDEX_NONE;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 SlotIndex = 0; SlotIndex < CargoSlotPackages.Num(); ++SlotIndex)
	{
		if (!IsCargoSlotFree(SlotIndex))
		{
			continue;
		}

		const FVector SlotLocation = GetCargoSlotTransform(SlotIndex).GetLocation();
		const float AlongRay = FVector::DotProduct(SlotLocation - ViewLocation, Direction);
		if (AlongRay <= 0.0f || AlongRay > MaxDistance)
		{
			continue;
		}

		const float OffRay = FVector::Dist(SlotLocation, ViewLocation + Direction * AlongRay);
		if (OffRay > CargoSlotFocusRadius)
		{
			continue;
		}

		// Truck walls block the slot; shelves, stored packages and the held package do not.
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CargoSlotVisibility), false, Viewer);
		QueryParams.AddIgnoredActor(HeldActor);
		QueryParams.AddIgnoredComponent(CargoShelfLeft.Get());
		QueryParams.AddIgnoredComponent(CargoShelfRight.Get());
		for (const ADeliveryPackage* StoredPackage : CargoSlotPackages)
		{
			if (StoredPackage)
			{
				QueryParams.AddIgnoredActor(StoredPackage);
			}
		}
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, ViewLocation, SlotLocation, ECC_Visibility, QueryParams))
		{
			continue;
		}

		const float Score = OffRay + AlongRay * 0.05f;
		if (Score < BestScore)
		{
			BestScore = Score;
			BestSlot = SlotIndex;
		}
	}
	return BestSlot;
}

bool ADeliveryTruck::StorePackageInCargoSlot(ADeliveryPackage* Package, int32 SlotIndex, bool bAnimate)
{
	UStaticMeshComponent* Shelf = GetCargoShelfForSlot(SlotIndex);
	if (!HasAuthority() || !IsValid(Package) || !Package->PackageMesh || !Shelf
		|| !IsCargoSlotFree(SlotIndex) || Package->IsStoredInCargo())
	{
		return false;
	}

	UStaticMeshComponent* PackageMesh = Package->PackageMesh;
	PackageMesh->SetSimulatePhysics(false);
	// The stored package rides as a kinematic shape and must not push the truck it sits in.
	PackageMesh->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);

	const FTransform MeshTransform = GetCargoSlotMeshTransform(SlotIndex, Package);
	if (bAnimate)
	{
		// Attached where it was held; it then slides (and a bigger box shrinks) into the slot.
		Package->AttachToComponent(Shelf, FAttachmentTransformRules(EAttachmentRule::KeepWorld, false));
		Package->StartCargoInsertAnimation(MeshTransform.GetRelativeTransform(Shelf->GetComponentTransform()));
	}
	else
	{
		PackageMesh->SetWorldScale3D(MeshTransform.GetScale3D());
		Package->SetActorLocationAndRotation(MeshTransform.GetLocation(), MeshTransform.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Package->AttachToComponent(Shelf, FAttachmentTransformRules(EAttachmentRule::KeepWorld, false));
	}

	CargoSlotPackages[SlotIndex] = Package;
	Package->SetStoredInTruck(this);
	SetPackageLoadedForDispatch(Package, true);
	RefreshCargoCounts();
	Package->ForceNetUpdate();
	ForceNetUpdate();
	return true;
}

bool ADeliveryTruck::RemovePackageFromCargo(ADeliveryPackage* Package)
{
	const int32 SlotIndex = CargoSlotPackages.Find(Package);
	if (!HasAuthority() || !IsValid(Package) || SlotIndex == INDEX_NONE)
	{
		return false;
	}

	CargoSlotPackages[SlotIndex] = nullptr;
	Package->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	if (UStaticMeshComponent* PackageMesh = Package->PackageMesh)
	{
		PackageMesh->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
		PackageMesh->SetSimulatePhysics(true);
	}
	Package->SetStoredInTruck(nullptr);
	Package->StartCargoExitAnimation();
	SetPackageLoadedForDispatch(Package, false);
	RefreshCargoCounts();
	Package->ForceNetUpdate();
	ForceNetUpdate();
	return true;
}

void ADeliveryTruck::SetPackageLoadedForDispatch(ADeliveryPackage* Package, bool bLoaded) const
{
	// Only loading counts. Taking a package off the shelf in the delivery map must not unload it.
	AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!DeliveryGameState || DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
	{
		return;
	}
	Package->SetLoadedForDispatch(bLoaded);
	DeliveryGameState->SetPackageLoadedForManifest(Package, bLoaded);
}

void ADeliveryTruck::RefreshCargoCounts()
{
	LoadedPackageCount = 0;
	LoadedRequiredPackageCount = 0;
	for (const ADeliveryPackage* Package : CargoSlotPackages)
	{
		if (IsValid(Package) && !Package->bIsLost)
		{
			++LoadedPackageCount;
			LoadedRequiredPackageCount += Package->bRequiredForRound ? 1 : 0;
		}
	}
	OnCargoLoadChanged.Broadcast(LoadedPackageCount, LoadedRequiredPackageCount);
}

void ADeliveryTruck::OnRep_CargoCounts()
{
	OnCargoLoadChanged.Broadcast(LoadedPackageCount, LoadedRequiredPackageCount);
}

bool ADeliveryTruck::AreRequiredPackagesLoaded() const
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	return DeliveryGameState
		&& DeliveryGameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch
		&& LoadedRequiredPackageCount >= DeliveryGameState->RequiredPackageCount;
}

bool ADeliveryTruck::TryBeginDelivery()
{
	if (!HasAuthority() || !AreRequiredPackagesLoaded())
	{
		return false;
	}

	AWeirdPackageGameMode* DeliveryGameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>();
	return DeliveryGameMode && DeliveryGameMode->BeginDispatchFromTruck(this);
}

bool ADeliveryTruck::IsInCargoArea(const FVector& WorldLocation) const
{
	// Truck space (unscaled): the cargo floor is at z 95.6 (shelf pivots), the rear door at x -344, the cargo seats
	// at x -25, the walls at y +-125.
	const FVector Local = FTransform(GetActorQuat(), GetActorLocation()).InverseTransformPosition(WorldLocation);
	return Local.X > -350.0 && Local.X < -40.0 && FMath::Abs(Local.Y) < 125.0 && Local.Z > 70.0 && Local.Z < 150.0;
}

void ADeliveryTruck::BuildLoadedPackageSnapshots(TArray<FDispatchPackageSnapshot>& OutSnapshots) const
{
	OutSnapshots.Reset();
	if (!HasAuthority())
	{
		return;
	}

	// Truck actor scale must not leak into the saved package transform.
	const FTransform UnscaledTruckTransform(GetActorQuat(), GetActorLocation(), FVector::OneVector);
	for (int32 SlotIndex = 0; SlotIndex < CargoSlotPackages.Num(); ++SlotIndex)
	{
		const ADeliveryPackage* Package = CargoSlotPackages[SlotIndex];
		if (!IsValid(Package) || Package->bIsLost)
		{
			continue;
		}

		FDispatchPackageSnapshot& Snapshot = OutSnapshots.AddDefaulted_GetRef();
		Snapshot.PackageClass = Package->GetClass();
		Snapshot.PackageDefinition = Package->PackageDefinition;
		Snapshot.RelativeToTruck = Package->GetActorTransform().GetRelativeTransform(UnscaledTruckTransform);
		Snapshot.RelativeToTruck.SetScale3D(FVector::OneVector);
		Snapshot.CargoSlotIndex = SlotIndex;
		Snapshot.PackageMeshWorldScale = Package->GetBaseMeshScale();
		Snapshot.PackageSize = Package->PackageSize;
		Snapshot.DeliveryAddressId = Package->DeliveryAddressId;
		Snapshot.DeliveryOrderId = Package->DeliveryOrderId;
		Snapshot.RecipientName = Package->RecipientName;
		Snapshot.DisplayAddress = Package->DisplayAddress;
		Snapshot.bRequiredForRound = Package->bRequiredForRound;
		Snapshot.DeliveryRatingReward = Package->DeliveryRatingReward;
		Snapshot.bCushioned = Package->bCushioned;
		Snapshot.CushionImpactScale = Package->CushionImpactScale;
	}
}

void ADeliveryTruck::ShowCargoSlotPreview(int32 SlotIndex, const ADeliveryPackage* Package)
{
	if (!CargoSlotPreview || !IsValid(Package) || !Package->PackageMesh || !GetCargoShelfForSlot(SlotIndex))
	{
		HideCargoSlotPreview();
		return;
	}

	UStaticMesh* PackageStaticMesh = Package->PackageMesh->GetStaticMesh();
	if (CargoSlotPreview->GetStaticMesh() != PackageStaticMesh)
	{
		CargoSlotPreview->SetStaticMesh(PackageStaticMesh);
		for (int32 MaterialIndex = 0; MaterialIndex < CargoSlotPreview->GetNumMaterials(); ++MaterialIndex)
		{
			CargoSlotPreview->SetMaterial(MaterialIndex, CargoSlotPreviewMaterial);
		}
	}
	CargoSlotPreview->SetWorldTransform(GetCargoSlotMeshTransform(SlotIndex, Package));
	CargoSlotPreview->SetVisibility(true);
}

void ADeliveryTruck::HideCargoSlotPreview()
{
	if (CargoSlotPreview)
	{
		CargoSlotPreview->SetVisibility(false);
	}
}
