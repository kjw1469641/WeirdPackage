// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/WidgetComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "PlayerHealthComponent.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "Engine/OverlapResult.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "WeirdPackage/UI/InteractionPromptWidget.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"

AWeirdPackageCharacter::AWeirdPackageCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	HealthComponent = CreateDefaultSubobject<UPlayerHealthComponent>(TEXT("HealthComponent"));
	HealthComponent->OnDowned.AddDynamic(this, &AWeirdPackageCharacter::HandlePlayerDowned);
	PackagePhysicsHandle = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("PackagePhysicsHandle"));
	// Retained only so pre-existing Blueprint assets referencing this component remain valid.
	// Actual carrying is DriveHeldPackage (bounded force toward PackageCarryAnchor), not this handle.
	PackagePhysicsHandle->LinearStiffness = 12000.0f;
	PackagePhysicsHandle->LinearDamping = 3000.0f;
	PackagePhysicsHandle->AngularStiffness = 8000.0f;
	PackagePhysicsHandle->AngularDamping = 2000.0f;
	PackagePhysicsHandle->InterpolationSpeed = 50.0f;
	PackageCarryAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("PackageCarryAnchor"));
	PackageCarryAnchor->SetupAttachment(GetRootComponent());
	InteractionPromptWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("InteractionPromptWidget"));
	InteractionPromptWidget->SetupAttachment(GetRootComponent());
	InteractionPromptWidget->SetWidgetSpace(EWidgetSpace::Screen);
	InteractionPromptWidget->SetDrawSize(FVector2D(150.0f, 42.0f));
	InteractionPromptWidget->SetVisibility(false);
	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(GetRootComponent());
	Flashlight->SetVisibility(false);
	Flashlight->SetIntensity(6000.0f);
	Flashlight->SetAttenuationRadius(2500.0f);
	Flashlight->SetInnerConeAngle(18.0f);
	Flashlight->SetOuterConeAngle(32.0f);
	Flashlight->SetCastShadows(true);

	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	// A walking body pushes physics objects with this force regardless of their mass. The engine default (750000,
	// i.e. 7500 N) let a player walk the parked truck 1.3 m; 1500 N matches HeldPackageMaxForce.
	GetCharacterMovement()->PushForceFactor = 150000.0f;

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MappingContextFinder(TEXT("/Game/EnhancedInput/IMC_Player.IMC_Player"));
	if (MappingContextFinder.Succeeded())
	{
		PlayerMappingContext = MappingContextFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> LookActionFinder(TEXT("/Game/EnhancedInput/IA_Look.IA_Look"));
	if (LookActionFinder.Succeeded())
	{
		LookAction = LookActionFinder.Object;
	}

}

void AWeirdPackageCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Focus is only a local presentation/input aid. Authority still validates pickup later.
	if (IsLocallyControlled())
	{
		AActor* AttachedParent = GetAttachParentActor();
		if (IsValid(AttachedParent) && AttachedParent->GetClass()->ImplementsInterface(UInteractable::StaticClass()))
		{
			FocusedPackage = nullptr;
			FocusedInteractable = nullptr;
			ClearCargoSlotFocus();
			if (InteractionPromptWidget)
			{
				InteractionPromptWidget->SetVisibility(false);
			}
			return;
		}

		UpdatePackageFocus();
		UpdateWorldInteractionFocus();
		UpdateCargoSlotFocus();
		UpdateInteractionPromptWidget();
		UpdateHeldPackageTarget(DeltaSeconds);
		UpdateHeldPackageInspection();
	}

	if (HasAuthority() && HasHeldPackage())
	{
		DriveHeldPackage(DeltaSeconds);
	}
}

void AWeirdPackageCharacter::DriveHeldPackage(float DeltaSeconds)
{
	UPrimitiveComponent* HeldComponent = NetworkHeldComponent;
	if (!IsValid(HeldComponent) || !bHasHeldTarget || !HeldComponent->IsSimulatingPhysics() || DeltaSeconds <= 0.0f)
	{
		return;
	}

	HeldPackageHoldTime += DeltaSeconds;

	// Snagged: the box stayed behind (door frame, shelf edge) while the carrier walked on, so it slips out of the hands.
	// Being pushed back toward the body by a wall never counts, because only distance beyond the hold point does.
	if (HeldPackageBreakDistance > 0.0f && HeldPackageHoldTime > 0.5f)
	{
		const float MaxReach = FVector::Dist(GetPawnViewLocation(), HeldTargetLocation) + HeldPackageBreakDistance;
		if (FVector::Dist(GetPawnViewLocation(), HeldComponent->GetComponentLocation()) > MaxReach)
		{
			ReleaseHeldPackage();
			return;
		}
	}

	// Linear drive: aim for a velocity that closes the gap (plus the carrier's own motion), then reach it. In free
	// air every box follows equally fast whatever it weighs. Only while it presses against something (wall, truck,
	// another box) is the push limited to HeldPackageMaxForce, so a heavy box cannot shove the truck or fling boxes.
	const float Mass = FMath::Max(HeldComponent->GetMass(), 0.1f);
	const float FollowRate = FMath::Min(HeldPackageFollowRate, 1.0f / DeltaSeconds);
	const FVector Velocity = HeldComponent->GetPhysicsLinearVelocity();
	const FVector DesiredVelocity = ((HeldTargetLocation - HeldComponent->GetComponentLocation()) * FollowRate + GetVelocity())
		.GetClampedToMaxSize(HeldPackageMaxSpeed);
	// Touching anything (within a few cm, carrier excluded) counts as pressing. A sweep along the desired velocity
	// missed contacts the solver keeps slightly apart, and the box then pushed with full acceleration (167 kg x 60 m/s^2).
	bool bPressing = false;
	{
		const FVector Extent = HeldComponent->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, HeldComponent->GetComponentScale())).BoxExtent;
		FCollisionQueryParams ContactParams(SCENE_QUERY_STAT(HeldPackageContact), false, this);
		ContactParams.AddIgnoredActor(HeldComponent->GetOwner());
		bPressing = GetWorld()->OverlapBlockingTestByChannel(HeldComponent->GetComponentLocation(), HeldComponent->GetComponentQuat(),
			HeldComponent->GetCollisionObjectType(), FCollisionShape::MakeBox(Extent + FVector(4.0f)), ContactParams,
			FCollisionResponseParams(HeldComponent->GetCollisionResponseToChannels()));
	}
	const float MaxAcceleration = bPressing ? FMath::Min(HeldPackageMaxAcceleration, HeldPackageMaxForce / Mass) : HeldPackageMaxAcceleration;
	HeldComponent->AddImpulse((DesiredVelocity - Velocity).GetClampedToMaxSize(MaxAcceleration * DeltaSeconds), NAME_None, true);

	// Angular drive back to the carry rotation (level, facing the view), also bounded so contacts can tilt it.
	FQuat Delta = HeldTargetRotation.Quaternion() * HeldComponent->GetComponentQuat().Inverse();
	Delta.EnforceShortestArcWith(FQuat::Identity);
	FVector Axis;
	float Angle;
	Delta.ToAxisAndAngle(Axis, Angle);
	const float RotationRate = FMath::Min(HeldPackageRotationRate, 1.0f / DeltaSeconds);
	const FVector DesiredAngularVelocity = (Axis * Angle * RotationRate).GetClampedToMaxSize(4.0f * UE_PI);
	const FVector AngularVelocity = HeldComponent->GetPhysicsAngularVelocityInRadians();
	HeldComponent->AddAngularImpulseInRadians(
		(DesiredAngularVelocity - AngularVelocity).GetClampedToMaxSize(HeldPackageMaxAngularAcceleration * DeltaSeconds), NAME_None, true);

	if (AActor* HeldActor = HeldComponent->GetOwner())
	{
		HeldActor->ForceNetUpdate();
	}
}

FVector AWeirdPackageCharacter::KeepHoldPointClearOfBody(const FVector& TargetLocation) const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Capsule || !IsValid(NetworkHeldComponent))
	{
		return TargetLocation;
	}

	// Box size in its own frame: it is carried level and facing the view, so X is its depth toward the body.
	const FVector Extent = NetworkHeldComponent->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, NetworkHeldComponent->GetComponentScale())).BoxExtent;
	const FVector Base = GetActorLocation();
	if (FMath::Abs(TargetLocation.Z - Base.Z) >= Capsule->GetScaledCapsuleHalfHeight() + Extent.Z)
	{
		return TargetLocation;
	}

	const float MinDistance = Capsule->GetScaledCapsuleRadius() + FMath::Max(Extent.X, Extent.Y) + HeldPackageBodyClearance;
	FVector Horizontal = TargetLocation - Base;
	Horizontal.Z = 0.0f;
	if (Horizontal.SizeSquared() >= FMath::Square(MinDistance))
	{
		return TargetLocation;
	}
	const FVector Direction = Horizontal.GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector().GetSafeNormal2D());
	return FVector(Base.X, Base.Y, TargetLocation.Z) + Direction * MinDistance;
}

bool AWeirdPackageCharacter::HasFocusedPackage() const
{
	return IsValid(FocusedPackage)
		&& !FocusedPackage->bIsDelivered
		&& !FocusedPackage->bIsDetonated
		&& !FocusedPackage->bIsLost;
}

bool AWeirdPackageCharacter::HasHeldPackage() const
{
	return IsValid(NetworkHeldComponent);
}

bool AWeirdPackageCharacter::IsInspectingHeldPackage() const
{
	return IsValid(InspectedPackage) && InspectedPackage == (NetworkHeldComponent ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr);
}

void AWeirdPackageCharacter::ForceReleasePackage(ADeliveryPackage* Package)
{
	if (!HasAuthority() || !IsValid(Package) || !NetworkHeldComponent)
	{
		return;
	}

	if (NetworkHeldComponent->GetOwner() == Package)
	{
		ReleaseHeldPackage();
	}
}

void AWeirdPackageCharacter::TryThrow()
{
	if (!IsLocallyControlled() || !HasHeldPackage())
	{
		return;
	}

	AController* PlayerController = GetController();
	if (!PlayerController)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ThrowDirection = ViewRotation.Vector();

	if (HasAuthority())
	{
		ThrowHeldPackage(ThrowDirection);
	}
	else
	{
		ServerThrowHeldPackage(ThrowDirection);
	}
}

void AWeirdPackageCharacter::SetSprinting(bool bNewSprinting)
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (HealthComponent && HealthComponent->bIsDowned)
	{
		bNewSprinting = false;
	}

	// Apply locally for responsive movement; the server remains the final authority.
	bIsSprinting = bNewSprinting;
	ApplyMovementSpeed();

	if (HasAuthority())
	{
		return;
	}

	ServerSetSprinting(bNewSprinting);
}

void AWeirdPackageCharacter::ToggleFlashlight()
{
	if (!IsLocallyControlled() || (HealthComponent && HealthComponent->bIsDowned))
	{
		return;
	}

	bFlashlightOn = !bFlashlightOn;
	ApplyFlashlightState();

	if (HasAuthority())
	{
		ForceNetUpdate();
	}
	else
	{
		ServerSetFlashlight(bFlashlightOn);
	}
}

void AWeirdPackageCharacter::TryInteract()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	AActor* AttachedParent = GetAttachParentActor();
	if (IsValid(AttachedParent) && AttachedParent->GetClass()->ImplementsInterface(UInteractable::StaticClass()))
	{
		if (HasAuthority())
		{
			if (IInteractable::Execute_CanInteract(AttachedParent, this))
			{
				IInteractable::Execute_Interact(AttachedParent, this);
			}
		}
		else
		{
			ServerInteractWithActor(AttachedParent);
		}
		return;
	}

	if (HasHeldPackage())
	{
		if (IsValid(FocusedCargoTruck) && FocusedCargoSlot != INDEX_NONE)
		{
			if (HasAuthority())
			{
				ServerStoreHeldPackageInCargo_Implementation(FocusedCargoTruck, FocusedCargoSlot);
			}
			else
			{
				ServerStoreHeldPackageInCargo(FocusedCargoTruck, FocusedCargoSlot);
			}
			ClearCargoSlotFocus();
			return;
		}

		if (IsValid(FocusedInteractable))
		{
			if (HasAuthority())
			{
				ServerInteractWithActor_Implementation(FocusedInteractable);
			}
			else
			{
				ServerInteractWithActor(FocusedInteractable);
			}
			return;
		}

		if (HasAuthority())
		{
			ReleaseHeldPackage();
		}
		else
		{
			ServerReleasePackage();
		}
		return;
	}

	if (IsValid(FocusedInteractable) && FocusedInteractable->GetClass()->ImplementsInterface(UInteractable::StaticClass()))
	{
		if (HasAuthority())
		{
			IInteractable::Execute_Interact(FocusedInteractable, this);
		}
		else
		{
			ServerInteractWithActor(FocusedInteractable);
		}
		return;
	}

	if (!HasFocusedPackage())
	{
		return;
	}

	if (HasAuthority())
	{
		ServerRequestGrabPackage_Implementation(FocusedPackage);
	}
	else
	{
		ServerRequestGrabPackage(FocusedPackage);
	}
}

void AWeirdPackageCharacter::TeleportWithHeldPackage(const FTransform& DestinationTransform)
{
	if (!HasAuthority())
	{
		return;
	}

	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		MovementComponent->StopMovementImmediately();
	}

	SetActorLocationAndRotation(
		DestinationTransform.GetLocation(),
		DestinationTransform.Rotator(),
		false,
		nullptr,
		ETeleportType::TeleportPhysics);

	if (IsValid(NetworkHeldComponent) && IsValid(PackageCarryAnchor))
	{
		NetworkHeldComponent->SetPhysicsLinearVelocity(FVector::ZeroVector);
		NetworkHeldComponent->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		NetworkHeldComponent->SetWorldLocationAndRotation(
			PackageCarryAnchor->GetComponentLocation(),
			PackageCarryAnchor->GetComponentRotation(),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);
		// The anchor moved with the capsule; keep the drive aiming there until the next hold point arrives.
		HeldTargetLocation = PackageCarryAnchor->GetComponentLocation();
		HeldTargetRotation = PackageCarryAnchor->GetComponentRotation();
		bHasHeldTarget = true;
		if (AActor* HeldOwner = NetworkHeldComponent->GetOwner())
		{
			HeldOwner->ForceNetUpdate();
		}
	}

	ForceNetUpdate();
}

float AWeirdPackageCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	return HealthComponent ? HealthComponent->ApplyDamage(DamageAmount) : 0.0f;
}

void AWeirdPackageCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyMovementSpeed();

	TArray<UCameraComponent*> Cameras;
	GetComponents(Cameras);
	for (UCameraComponent* Camera : Cameras)
	{
		Camera->bUsePawnControlRotation = true;
	}
	if (Flashlight && Cameras.Num() > 0)
	{
		Flashlight->AttachToComponent(Cameras[0], FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Flashlight->SetRelativeLocation(FVector(15.0f, 0.0f, -8.0f));
	}
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn, true);
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
			{
				if (PlayerMappingContext)
				{
					InputSubsystem->AddMappingContext(PlayerMappingContext, 0);
				}
			}
		}
	}
}

void AWeirdPackageCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AWeirdPackageCharacter::Look);
		}
		if (FlashlightAction)
		{
			EnhancedInputComponent->BindAction(FlashlightAction, ETriggerEvent::Started, this, &AWeirdPackageCharacter::HandleFlashlightInput);
		}
	}
}

void AWeirdPackageCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	AddControllerYawInput(LookAxisVector.X);
	AddControllerPitchInput(LookAxisVector.Y);
}

void AWeirdPackageCharacter::HandleFlashlightInput(const FInputActionValue& Value)
{
	ToggleFlashlight();
}

void AWeirdPackageCharacter::UpdatePackageFocus()
{
	ADeliveryPackage* NewFocusedPackage = nullptr;
	AController* PlayerController = GetController();
	UWorld* World = GetWorld();
	if (!HasHeldPackage() && PlayerController && World)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FVector ViewForward = ViewRotation.Vector();

		FCollisionObjectQueryParams ObjectQuery;
		ObjectQuery.AddObjectTypesToQuery(ECC_PhysicsBody);

		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PackageFocus), false, this);
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(
			Overlaps,
			ViewLocation,
			FQuat::Identity,
			ObjectQuery,
			FCollisionShape::MakeSphere(PackageFocusDistance),
			QueryParams);

		float BestScore = -BIG_NUMBER;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			ADeliveryPackage* Package = Cast<ADeliveryPackage>(Overlap.GetActor());
			UPrimitiveComponent* Primitive = Overlap.GetComponent();
			if (!Package || !Primitive || Package->bIsDelivered || Package->bIsDetonated)
			{
				continue;
			}

			FVector ClosestPoint;
			const float SurfaceDistance = Primitive->GetClosestPointOnCollision(ViewLocation, ClosestPoint);
			if (SurfaceDistance < 0.0f || SurfaceDistance > PackageFocusDistance)
			{
				continue;
			}

			const FVector ToPackage = (ClosestPoint - ViewLocation).GetSafeNormal();
			const float ViewDot = FVector::DotProduct(ViewForward, ToPackage);
			if (ViewDot < PackageFocusMinimumDot)
			{
				continue;
			}

			FHitResult VisibilityHit;
			FCollisionQueryParams VisibilityParams(SCENE_QUERY_STAT(PackageFocusVisibility), false, this);
			VisibilityParams.AddIgnoredActor(this);
			const bool bBlocked = World->LineTraceSingleByChannel(VisibilityHit, ViewLocation, ClosestPoint, ECC_Visibility, VisibilityParams);
			if (bBlocked && VisibilityHit.GetActor() != Package)
			{
				continue;
			}

			// Centered, close packages win. This remains stable enough for an interaction prompt.
			const float Score = (ViewDot * 1000.0f) - SurfaceDistance;
			if (Score > BestScore)
			{
				BestScore = Score;
				NewFocusedPackage = Package;
			}
		}
	}

	FocusedPackage = NewFocusedPackage;
}

void AWeirdPackageCharacter::UpdateWorldInteractionFocus()
{
	FocusedInteractable = nullptr;
	AActor* HeldActor = NetworkHeldComponent ? NetworkHeldComponent->GetOwner() : nullptr;

	AController* PlayerController = GetController();
	UWorld* World = GetWorld();
	if (!PlayerController || !World)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);

	FHitResult InteractionHit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(WorldInteractionFocus), false, this);
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(HeldActor);
	const FVector TraceEnd = ViewLocation + (ViewRotation.Vector() * WorldInteractionDistance);
	if (World->LineTraceSingleByChannel(InteractionHit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams))
	{
		AActor* HitActor = InteractionHit.GetActor();
		// While carrying, only devices that allow it (villa doors) can be focused.
		if (IsValid(HitActor)
			&& HitActor->GetClass()->ImplementsInterface(UInteractable::StaticClass())
			&& (!HeldActor || IInteractable::Execute_CanInteractWhileCarrying(HitActor, this))
			&& IInteractable::Execute_CanInteract(HitActor, this))
		{
			FocusedInteractable = HitActor;
		}
	}
}

void AWeirdPackageCharacter::UpdateCargoSlotFocus()
{
	ADeliveryTruck* NewTruck = nullptr;
	int32 NewSlot = INDEX_NONE;
	ADeliveryPackage* HeldPackage = NetworkHeldComponent ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	AController* PlayerController = GetController();
	UWorld* World = GetWorld();
	if (IsValid(HeldPackage) && PlayerController && World)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FVector ViewDirection = ViewRotation.Vector();

		// The view ray has to land on a truck (shelf, wall or floor) or on a package stored in one.
		FHitResult Hit;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CargoSlotFocus), false, this);
		QueryParams.AddIgnoredActor(HeldPackage);
		const FVector TraceEnd = ViewLocation + (ViewDirection * WorldInteractionDistance);
		if (World->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams))
		{
			ADeliveryTruck* Truck = Cast<ADeliveryTruck>(Hit.GetActor());
			if (const ADeliveryPackage* HitPackage = Cast<ADeliveryPackage>(Hit.GetActor()))
			{
				Truck = HitPackage->StoredInTruck;
			}
			if (IsValid(Truck))
			{
				NewSlot = Truck->FindFreeCargoSlotInView(ViewLocation, ViewDirection, WorldInteractionDistance, this, HeldPackage);
				NewTruck = NewSlot != INDEX_NONE ? Truck : nullptr;
			}
		}
	}

	if (IsValid(FocusedCargoTruck) && FocusedCargoTruck != NewTruck)
	{
		FocusedCargoTruck->HideCargoSlotPreview();
	}
	FocusedCargoTruck = NewTruck;
	FocusedCargoSlot = NewSlot;
	if (IsValid(FocusedCargoTruck))
	{
		FocusedCargoTruck->ShowCargoSlotPreview(FocusedCargoSlot, HeldPackage);
	}
}

void AWeirdPackageCharacter::ClearCargoSlotFocus()
{
	if (IsValid(FocusedCargoTruck))
	{
		FocusedCargoTruck->HideCargoSlotPreview();
	}
	FocusedCargoTruck = nullptr;
	FocusedCargoSlot = INDEX_NONE;
}

void AWeirdPackageCharacter::UpdateInteractionPromptWidget()
{
	if (!InteractionPromptWidget)
	{
		return;
	}

	FText PromptText;
	FVector PromptLocation = FVector::ZeroVector;
	bool bShouldShowPrompt = false;

	if (IsValid(FocusedCargoTruck) && FocusedCargoSlot != INDEX_NONE)
	{
		PromptLocation = FocusedCargoTruck->GetCargoSlotTransform(FocusedCargoSlot).GetLocation() + FVector(0.0f, 0.0f, 40.0f);
		PromptText = NSLOCTEXT("WeirdPackageCharacter", "StoreInCargoPrompt", "선반에 넣기 [E]");
		bShouldShowPrompt = true;
	}
	else if (IsValid(FocusedInteractable) && FocusedInteractable->GetClass()->ImplementsInterface(UInteractable::StaticClass()))
	{
		FVector BoundsOrigin;
		FVector BoundsExtent;
		FocusedInteractable->GetActorBounds(true, BoundsOrigin, BoundsExtent);
		PromptLocation = BoundsOrigin + FVector(0.0f, 0.0f, BoundsExtent.Z + 20.0f);
		PromptText = IInteractable::Execute_GetInteractionPrompt(FocusedInteractable, this);
		bShouldShowPrompt = true;
	}
	else if (IsValid(FocusedPackage) && HasFocusedPackage() && !HasHeldPackage())
	{
		PromptLocation = FocusedPackage->GetActorLocation() + InteractionPromptWorldOffset;
		PromptText = NSLOCTEXT("WeirdPackageCharacter", "PickupPrompt", "잡기 [E]");
		bShouldShowPrompt = true;
	}

	InteractionPromptWidget->SetVisibility(bShouldShowPrompt);
	if (bShouldShowPrompt)
	{
		InteractionPromptWidget->SetWorldLocation(PromptLocation);
		SetInteractionPromptText(PromptText);
	}
}

void AWeirdPackageCharacter::SetInteractionPromptText(const FText& PromptText)
{
	InteractionPromptWidget->InitWidget();
	if (UInteractionPromptWidget* PromptWidget = Cast<UInteractionPromptWidget>(InteractionPromptWidget->GetUserWidgetObject()))
	{
		PromptWidget->SetPromptText(PromptText);
	}
}

void AWeirdPackageCharacter::UpdateHeldPackageInspection()
{
	ADeliveryPackage* NewInspectedPackage = nullptr;
	ADeliveryPackage* HeldPackage = NetworkHeldComponent ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	AController* PlayerController = GetController();
	UWorld* World = GetWorld();
	if (HeldPackage && PlayerController && World)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const FVector ViewForward = ViewRotation.Vector();
		const float DownwardDot = FVector::DotProduct(ViewForward, FVector::DownVector);
		if (DownwardDot < PackageInspectionMinimumDownwardDot)
		{
			if (InspectedPackage != nullptr)
			{
				InspectedPackage = nullptr;
				OnHeldPackageInspectionChanged.Broadcast(nullptr, false);
			}
			return;
		}

		FHitResult InspectionHit;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(HeldPackageInspection), false, this);
		QueryParams.AddIgnoredActor(this);
		const FVector TraceEnd = ViewLocation + (ViewForward * PackageInspectionTraceDistance);
		if (World->LineTraceSingleByChannel(InspectionHit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams)
			&& InspectionHit.GetActor() == HeldPackage)
		{
			NewInspectedPackage = HeldPackage;
		}
	}

	if (InspectedPackage != NewInspectedPackage)
	{
		InspectedPackage = NewInspectedPackage;
		OnHeldPackageInspectionChanged.Broadcast(InspectedPackage, IsValid(InspectedPackage));
	}
}

bool AWeirdPackageCharacter::GetHeldPackageHandIKTargets(FTransform& LeftHandTarget, FTransform& RightHandTarget) const
{
	LeftHandTarget = FTransform::Identity;
	RightHandTarget = FTransform::Identity;
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	if (!IsValid(Package) || !GetMesh() || (HealthComponent && HealthComponent->bIsDowned)
		|| !Package->GetHandGripWorldTransforms(LeftHandTarget, RightHandTarget))
	{
		return false;
	}
	const FTransform& MeshWorld = GetMesh()->GetComponentTransform();
	LeftHandTarget = LeftHandTarget.GetRelativeTransform(MeshWorld);
	RightHandTarget = RightHandTarget.GetRelativeTransform(MeshWorld);
	LeftHandTarget.SetScale3D(FVector::OneVector);
	RightHandTarget.SetScale3D(FVector::OneVector);
	return true;
}

void AWeirdPackageCharacter::GetEffectiveCarryOffsets(float& HoldDistance, float& DownOffset) const
{
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	// Bigger boxes are held further out and higher (ADeliveryPackage size offsets), so a large one blocks the view.
	HoldDistance = FMath::Max(1.0f, PackageHoldDistance + (IsValid(Package) ? FMath::Clamp(Package->GetEffectiveCarryDistanceOffset(), -50.0f, 250.0f) : 0.0f));
	DownOffset = FMath::Max(0.0f, PackageCarryDownOffset + (IsValid(Package) ? FMath::Clamp(Package->GetEffectiveCarryDownOffset(), -100.0f, 100.0f) : 0.0f));
}

void AWeirdPackageCharacter::UpdateHeldPackageTarget(float DeltaSeconds)
{
	if (!HasHeldPackage())
	{
		HoldTargetUpdateAccumulator = 0.0f;
		return;
	}

	AController* PlayerController = GetController();
	if (!PlayerController)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	float HoldDistance, DownOffset;
	GetEffectiveCarryOffsets(HoldDistance, DownOffset);
	const FVector TargetLocation = ViewLocation
		+ (ViewRotation.Vector() * HoldDistance)
		- (FVector::UpVector * DownOffset);
	// Boxes remain level so looking down naturally reveals their top shipping label.
	const FRotator CarryRotation(0.0f, ViewRotation.Yaw, 0.0f);

	if (HasAuthority())
	{
		SetHeldPackageTarget(TargetLocation, CarryRotation);
		return;
	}

	HoldTargetUpdateAccumulator += DeltaSeconds;
	const float UpdateInterval = 1.0f / HoldTargetUpdateRate;
	if (HoldTargetUpdateAccumulator >= UpdateInterval)
	{
		HoldTargetUpdateAccumulator = 0.0f;
		ServerUpdateHeldPackageTarget(TargetLocation, CarryRotation);
	}
}

void AWeirdPackageCharacter::SetHeldPackageTarget(const FVector& TargetLocation, const FRotator& TargetRotation)
{
	if (PackageCarryAnchor)
	{
		PackageCarryAnchor->SetWorldLocationAndRotation(TargetLocation, TargetRotation);
	}

	// The carried box stays a physics body; DriveHeldPackage pulls it toward this point every tick.
	if (!HasAuthority() || !HasHeldPackage())
	{
		return;
	}

	UPrimitiveComponent* HeldComponent = NetworkHeldComponent;
	const FVector ClearTarget = KeepHoldPointClearOfBody(TargetLocation);
	if (!bHasHeldTarget)
	{
		// Picking up lifts the box straight into the hands, as long as nothing is in the way there.
		const FVector Extent = HeldComponent->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, HeldComponent->GetComponentScale())).BoxExtent;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(HeldPackagePickup), false, this);
		QueryParams.AddIgnoredActor(HeldComponent->GetOwner());
		const bool bBlocked = GetWorld()->OverlapBlockingTestByChannel(ClearTarget, TargetRotation.Quaternion(),
			HeldComponent->GetCollisionObjectType(), FCollisionShape::MakeBox(Extent * 0.98f), QueryParams,
			FCollisionResponseParams(HeldComponent->GetCollisionResponseToChannels()));
		if (!bBlocked)
		{
			HeldComponent->SetWorldLocationAndRotation(ClearTarget, TargetRotation, false, nullptr, ETeleportType::TeleportPhysics);
			HeldComponent->SetPhysicsLinearVelocity(GetVelocity());
			HeldComponent->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
		}
	}
	HeldTargetLocation = ClearTarget;
	HeldTargetRotation = TargetRotation;
	bHasHeldTarget = true;
}

bool AWeirdPackageCharacter::CanServerGrabPackage(const ADeliveryPackage* Package) const
{
	if (!IsValid(Package) || Package->bIsDelivered || Package->bIsDetonated || Package->bIsLost || !Package->PackageMesh)
	{
		return false;
	}

	// Packages seated in a truck cargo slot are kinematic but may still be taken back out.
	if (!Package->PackageMesh->IsSimulatingPhysics() && !Package->IsStoredInCargo())
	{
		return false;
	}

	// The server never trusts a client-supplied package outside normal interaction range.
	const float MaxGrabDistance = PackageFocusDistance + 75.0f;
	return FVector::DistSquared(GetActorLocation(), Package->GetActorLocation()) <= FMath::Square(MaxGrabDistance);
}

void AWeirdPackageCharacter::ReleaseHeldPackage()
{
	UPrimitiveComponent* ReleasedComponent = NetworkHeldComponent;
	if (ADeliveryPackage* HeldPackage = ReleasedComponent ? Cast<ADeliveryPackage>(ReleasedComponent->GetOwner()) : nullptr)
	{
		HeldPackage->ReleaseClaim(this);
	}

	RestoreHeldPhysicsState(ReleasedComponent);

	NetworkHeldComponent = nullptr;
	HoldTargetUpdateAccumulator = 0.0f;
	bHasHeldTarget = false;
	HeldPackageHoldTime = 0.0f;
}

void AWeirdPackageCharacter::ServerRequestGrabPackage_Implementation(ADeliveryPackage* Package)
{
	if (HasHeldPackage() || !CanServerGrabPackage(Package) || !Package->TryClaim(this))
	{
		return;
	}

	// Taking a package off a shelf restores its physics first, so the held state captures it as simulating.
	if (ADeliveryTruck* CargoTruck = Package->StoredInTruck)
	{
		CargoTruck->RemovePackageFromCargo(Package);
	}

	UPrimitiveComponent* PackageComponent = Package->PackageMesh;
	NetworkHeldComponent = PackageComponent;
	bHasHeldTarget = false;
	HeldPackageHoldTime = 0.0f;
	ApplyHeldPhysicsState(PackageComponent);
}

void AWeirdPackageCharacter::ServerReleasePackage_Implementation()
{
	ReleaseHeldPackage();
}

void AWeirdPackageCharacter::ServerUpdateHeldPackageTarget_Implementation(FVector_NetQuantize10 TargetLocation, FRotator TargetRotation)
{
	if (!HasHeldPackage())
	{
		return;
	}

	// Reject targets that are not plausibly in front of this player's camera.
	float HoldDistance, DownOffset;
	GetEffectiveCarryOffsets(HoldDistance, DownOffset);
	const float MaxTargetDistance = FMath::Max(PackageHoldDistance + 75.0f, HoldDistance + DownOffset + 30.0f);
	if (TargetLocation.ContainsNaN() || TargetRotation.ContainsNaN()
		|| FVector::DistSquared(TargetLocation, GetPawnViewLocation()) > FMath::Square(MaxTargetDistance))
	{
		return;
	}

	SetHeldPackageTarget(TargetLocation, TargetRotation);
}

void AWeirdPackageCharacter::ServerThrowHeldPackage_Implementation(FVector_NetQuantizeNormal ThrowDirection)
{
	ThrowHeldPackage(ThrowDirection);
}

void AWeirdPackageCharacter::ServerInteractWithActor_Implementation(AActor* InteractableActor)
{
	if (!IsValid(InteractableActor)
		|| !InteractableActor->GetClass()->ImplementsInterface(UInteractable::StaticClass())
		|| FVector::DistSquared(GetActorLocation(), InteractableActor->GetActorLocation()) > FMath::Square(WorldInteractionDistance + 75.0f)
		|| (HasHeldPackage() && !IInteractable::Execute_CanInteractWhileCarrying(InteractableActor, this)))
	{
		return;
	}

	if (IInteractable::Execute_CanInteract(InteractableActor, this))
	{
		IInteractable::Execute_Interact(InteractableActor, this);
	}
}

void AWeirdPackageCharacter::ServerStoreHeldPackageInCargo_Implementation(ADeliveryTruck* Truck, int32 SlotIndex)
{
	ADeliveryPackage* HeldPackage = NetworkHeldComponent ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	if (!IsValid(Truck) || !IsValid(HeldPackage) || !Truck->IsCargoSlotFree(SlotIndex))
	{
		return;
	}

	// The server never trusts a client-chosen slot outside normal interaction range.
	const FVector SlotLocation = Truck->GetCargoSlotTransform(SlotIndex).GetLocation();
	if (FVector::DistSquared(GetPawnViewLocation(), SlotLocation) > FMath::Square(WorldInteractionDistance + 75.0f))
	{
		return;
	}

	ReleaseHeldPackage();
	Truck->StorePackageInCargoSlot(HeldPackage, SlotIndex);
}

void AWeirdPackageCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	bIsSprinting = !(HealthComponent && HealthComponent->bIsDowned) && bNewSprinting;
	ApplyMovementSpeed();
}

void AWeirdPackageCharacter::ServerSetFlashlight_Implementation(bool bNewFlashlightOn)
{
	if (HealthComponent && HealthComponent->bIsDowned)
	{
		bNewFlashlightOn = false;
	}

	if (bFlashlightOn == bNewFlashlightOn)
	{
		return;
	}

	bFlashlightOn = bNewFlashlightOn;
	ApplyFlashlightState();
	ForceNetUpdate();
}

void AWeirdPackageCharacter::OnRep_IsSprinting()
{
	ApplyMovementSpeed();
}

void AWeirdPackageCharacter::OnRep_FlashlightOn()
{
	ApplyFlashlightState();
}

void AWeirdPackageCharacter::ApplyMovementSpeed()
{
	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		MovementComponent->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
	}
}

void AWeirdPackageCharacter::ApplyFlashlightState()
{
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn, true);
	}

	BP_OnFlashlightStateChanged(bFlashlightOn);
}

void AWeirdPackageCharacter::ThrowHeldPackage(const FVector& ThrowDirection)
{
	if (!HasAuthority() || !HasHeldPackage())
	{
		return;
	}

	UPrimitiveComponent* ThrownComponent = NetworkHeldComponent;
	ReleaseHeldPackage();
	if (IsValid(ThrownComponent))
	{
		/** Bigger boxes fly shorter. */
		const ADeliveryPackage* ThrownPackage = Cast<ADeliveryPackage>(ThrownComponent->GetOwner());
		const float ThrowScale = ThrownPackage ? ThrownPackage->GetThrowScale() : 1.0f;
		ThrownComponent->AddImpulse(ThrowDirection.GetSafeNormal() * PackageThrowImpulse * ThrowScale, NAME_None, true);
	}
}

void AWeirdPackageCharacter::ApplyHeldPhysicsState(UPrimitiveComponent* HeldComponent)
{
	if (!IsValid(HeldComponent))
	{
		return;
	}

	// A carried package stays a physics body (DriveHeldPackage pulls it to the hold point): walls stop it, it pushes
	// loose boxes, and it blocks pawns, its carrier included, so it is never inside a body. Gravity is off because the
	// hands carry its weight, and nobody can step up onto it.
	bHeldComponentWasSimulatingPhysics = HeldComponent->IsSimulatingPhysics();
	bHeldComponentHadGravity = HeldComponent->IsGravityEnabled();
	HeldComponentStepUpOn = HeldComponent->CanCharacterStepUpOn;
	HeldComponent->SetSimulatePhysics(true);
	HeldComponent->SetEnableGravity(false);
	HeldComponent->CanCharacterStepUpOn = ECB_No;
}

void AWeirdPackageCharacter::RestoreHeldPhysicsState(UPrimitiveComponent* HeldComponent)
{
	if (!IsValid(HeldComponent))
	{
		return;
	}

	// The box keeps the momentum it had in the hands.
	HeldComponent->SetSimulatePhysics(bHeldComponentWasSimulatingPhysics);
	HeldComponent->SetEnableGravity(bHeldComponentHadGravity);
	HeldComponent->CanCharacterStepUpOn = HeldComponentStepUpOn;
}
void AWeirdPackageCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWeirdPackageCharacter, NetworkHeldComponent);
	DOREPLIFETIME(AWeirdPackageCharacter, bIsSprinting);
	DOREPLIFETIME(AWeirdPackageCharacter, bFlashlightOn);
}

void AWeirdPackageCharacter::HandlePlayerDowned()
{
	// Server owns the held physics object, so a downed player can never keep a package suspended.
	if (HasAuthority())
	{
		ReleaseHeldPackage();
		bIsSprinting = false;
		bFlashlightOn = false;
		ApplyMovementSpeed();
		ApplyFlashlightState();
		ForceNetUpdate();
	}

	GetCharacterMovement()->DisableMovement();

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		DisableInput(PlayerController);
	}

	if (HasAuthority())
	{
		if (AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr)
		{
			DeliveryGameState->NotifyPlayerDowned(this);
		}
	}
}
