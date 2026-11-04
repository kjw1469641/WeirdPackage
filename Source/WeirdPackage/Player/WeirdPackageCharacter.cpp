// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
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
	// Actual carrying uses the kinematic PackageCarryAnchor target below, not a spring constraint.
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
	const FVector TargetLocation = ViewLocation
		+ (ViewRotation.Vector() * PackageHoldDistance)
		- (FVector::UpVector * PackageCarryDownOffset);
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

	// A carried package is kinematic: it follows the carry anchor exactly instead of being
	// pulled toward it by a Physics Handle spring. This removes idle sag and jitter.
	if (HasAuthority() && HasHeldPackage())
	{
		NetworkHeldComponent->SetWorldLocationAndRotation(TargetLocation, TargetRotation, false, nullptr, ETeleportType::TeleportPhysics);
		if (AActor* HeldActor = NetworkHeldComponent->GetOwner())
		{
			HeldActor->ForceNetUpdate();
		}
	}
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
	if (FVector::DistSquared(TargetLocation, GetPawnViewLocation()) > FMath::Square(PackageHoldDistance + 75.0f))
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
		ThrownComponent->AddImpulse(ThrowDirection.GetSafeNormal() * PackageThrowImpulse, NAME_None, true);
	}
}

void AWeirdPackageCharacter::ApplyHeldPhysicsState(UPrimitiveComponent* HeldComponent)
{
	if (!IsValid(HeldComponent))
	{
		return;
	}

	// While carried, the package is a kinematic object positioned directly at CarryAnchor.
	// It must not simulate physics or collide with its carrier during that state.
	bHeldComponentWasSimulatingPhysics = HeldComponent->IsSimulatingPhysics();
	bHeldComponentHadGravity = HeldComponent->IsGravityEnabled();
	HeldComponentPawnCollisionResponse = HeldComponent->GetCollisionResponseToChannel(ECC_Pawn);
	HeldComponent->SetSimulatePhysics(false);
	HeldComponent->SetEnableGravity(false);
	HeldComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void AWeirdPackageCharacter::RestoreHeldPhysicsState(UPrimitiveComponent* HeldComponent)
{
	if (!IsValid(HeldComponent))
	{
		return;
	}

	HeldComponent->SetPhysicsLinearVelocity(FVector::ZeroVector, false);
	HeldComponent->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector, false);
	HeldComponent->SetSimulatePhysics(bHeldComponentWasSimulatingPhysics);
	HeldComponent->SetEnableGravity(bHeldComponentHadGravity);
	HeldComponent->SetCollisionResponseToChannel(ECC_Pawn, HeldComponentPawnCollisionResponse);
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
