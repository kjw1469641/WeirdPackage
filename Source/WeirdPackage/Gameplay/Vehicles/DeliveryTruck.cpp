// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryTruck.h"

#include "DeliveryTruckAnimInstance.h"
#include "DeliveryTruckWheel.h"

#include "Camera/CameraComponent.h"
#include "ChaosVehicleMovementComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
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
	CargoRoot->SetRelativeLocation(FVector(-95.0f, 0.0f, 75.0f));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetMesh());
	CameraBoom->SetRelativeLocation(FVector(-20.0f, 0.0f, 230.0f));
	CameraBoom->SetRelativeRotation(FRotator(-12.0f, 0.0f, 0.0f));
	CameraBoom->TargetArmLength = 650.0f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 8.0f;

	VehicleCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("VehicleCamera"));
	VehicleCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	VehicleCamera->bUsePawnControlRotation = false;

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(GetMesh());
	DriverSeat->SetRelativeLocation(FVector(105.0f, -48.0f, 105.0f));

	EntryPoint = CreateDefaultSubobject<USceneComponent>(TEXT("EntryPoint"));
	EntryPoint->SetupAttachment(GetMesh());
	EntryPoint->SetRelativeLocation(FVector(100.0f, -155.0f, 80.0f));

	PassengerSeat1 = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat1"));
	PassengerSeat1->SetupAttachment(GetMesh());
	PassengerSeat1->SetRelativeLocation(FVector(105.0f, 48.0f, 105.0f));

	PassengerSeat2 = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat2"));
	PassengerSeat2->SetupAttachment(GetMesh());
	PassengerSeat2->SetRelativeLocation(FVector(-95.0f, -48.0f, 100.0f));

	PassengerSeat3 = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat3"));
	PassengerSeat3->SetupAttachment(GetMesh());
	PassengerSeat3->SetRelativeLocation(FVector(-95.0f, 48.0f, 100.0f));

	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(GetMesh());
	ExitPoint->SetRelativeLocation(FVector(100.0f, -155.0f, 110.0f));

	PassengerExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerExitPoint"));
	PassengerExitPoint->SetupAttachment(GetMesh());
	PassengerExitPoint->SetRelativeLocation(FVector(100.0f, 155.0f, 110.0f));

	CargoExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CargoExitPoint"));
	CargoExitPoint->SetupAttachment(GetMesh());
	CargoExitPoint->SetRelativeLocation(FVector(-400.0f, 0.0f, 110.0f));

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
	ApplyCoastingBrake();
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
	ClearDrivingInput();
}

void ADeliveryTruck::PawnClientRestart()
{
	Super::PawnClientRestart();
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
}

void ADeliveryTruck::SetOccupantPresentation(AWeirdPackageCharacter* Character, bool bRiding) const
{
	if (!IsValid(Character))
	{
		return;
	}

	Character->SetActorHiddenInGame(bRiding);
	Character->SetActorEnableCollision(!bRiding);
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

	if (FMath::Abs(VehicleMovement->GetForwardSpeed()) <= ParkSpeedThreshold)
	{
		VehicleMovement->SetParked(true);
		GetWorldTimerManager().ClearTimer(ParkCheckTimerHandle);
	}
}

void ADeliveryTruck::ApplyCoastingBrake()
{
	UChaosVehicleMovementComponent* VehicleMovement = GetVehicleMovementComponent();
	if (!VehicleMovement)
	{
		return;
	}

	// IdleBrakeInput is protected with no setter, so write it through reflection.
	static FFloatProperty* IdleBrakeProperty = FindFProperty<FFloatProperty>(UChaosVehicleMovementComponent::StaticClass(), TEXT("IdleBrakeInput"));
	if (IdleBrakeProperty)
	{
		IdleBrakeProperty->SetPropertyValue_InContainer(VehicleMovement, FMath::Clamp(CoastingBrakeInput, 0.0f, 1.0f));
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
}
