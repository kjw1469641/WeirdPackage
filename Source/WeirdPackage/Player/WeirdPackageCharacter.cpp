// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageCharacter.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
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
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "PlayerHealthComponent.h"
#include "CourierStatsComponent.h"
#include "CourierMovementComponent.h"
#include "CourierLookDefinition.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Engine/OverlapResult.h"
#include "TimerManager.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodyInstance.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "WeirdPackage/UI/InteractionPromptWidget.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"

AWeirdPackageCharacter::AWeirdPackageCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCourierMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	HealthComponent = CreateDefaultSubobject<UPlayerHealthComponent>(TEXT("HealthComponent"));
	HealthComponent->OnDowned.AddDynamic(this, &AWeirdPackageCharacter::HandlePlayerDowned);
	StatsComponent = CreateDefaultSubobject<UCourierStatsComponent>(TEXT("CourierStats"));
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
	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(GetMesh());
	FirstPersonArms->SetOnlyOwnerSee(true);
	FirstPersonArms->SetCastShadow(false);
	FirstPersonArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonArms->SetGenerateOverlapEvents(false);
	// Its bounds come from the T-pose (long and thin sideways) and sit behind the camera once the arms bend
	// forward, which culled the whole mesh. Make them big enough to hold any arm pose in front of the view.
	FirstPersonArms->SetBoundsScale(6.0f);
	{
		ConstructorHelpers::FObjectFinder<USkeletalMesh> ArmsFinder(TEXT("/Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms.SK_Courier_A1_FPArms"));
		FirstPersonArmsMesh = ArmsFinder.Succeeded() ? ArmsFinder.Object : nullptr;
	}
	InteractionPromptWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("InteractionPromptWidget"));
	InteractionPromptWidget->SetupAttachment(GetRootComponent());
	InteractionPromptWidget->SetWidgetSpace(EWidgetSpace::Screen);
	InteractionPromptWidget->SetDrawSize(FVector2D(150.0f, 42.0f));
	// The tape is as long as its text, also with a bigger text size in the settings.
	InteractionPromptWidget->SetDrawAtDesiredSize(true);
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
	UpdateFootstepSounds();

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

	// The throw wind-up runs on the server and, to keep its predicted box in step, on the carrier's own client.
	if (ThrowWindupTime >= 0.0f)
	{
		ThrowWindupTime += DeltaSeconds;
		if (!HasAuthority() && ThrowWindupTime > ThrowReleaseTime + 0.5f)
		{
			ThrowWindupTime = -1.0f;
		}
	}

	if (bRagdolling)
	{
		UpdateRagdoll(DeltaSeconds);
	}
	else if (RagdollProbeAfterEnd >= 0.0f)
	{
		// Getting up: every frame at first, then every 0.1 s, for 1.5 s.
		RagdollProbeAfterEnd += DeltaSeconds;
		if (++RagdollProbeFrames <= 10 || RagdollProbeAfterEnd - RagdollProbeLast >= 0.1f)
		{
			RagdollProbeLast = RagdollProbeAfterEnd;
			LogRagdollProbe(TEXT("rise"));
		}
		if (RagdollProbeAfterEnd > 1.5f)
		{
			RagdollProbeAfterEnd = -1.0f;
		}
	}

	// Only the owner's own copy of the arms runs (and only when the body is not limp).
	if (FirstPersonArms && bFirstPersonArmsReady)
	{
		const bool bShowArms = IsLocallyControlled() && !bRagdolling && !IsHidden();
		if (FirstPersonArms->IsComponentTickEnabled() != bShowArms)
		{
			FirstPersonArms->SetComponentTickEnabled(bShowArms);
			FirstPersonArms->SetVisibility(bShowArms);
		}
	}

	if (!HasHeldPackage())
	{
		bHeldPackagePressing = false;
	}
	if (HasAuthority() && HasHeldPackage())
	{
		DriveHeldPackage(DeltaSeconds);
	}
	UpdateCarryPrediction(DeltaSeconds);
	UpdateHeldPackageBodyIgnore();

	// Hands on this frame's box: while carrying, animate after physics has moved it (bAnimateCarryAfterPhysics).
	const bool bAfterPhysics = bAnimateCarryAfterPhysics && !bRagdolling && (HasHeldPackage() || IsValid(PushedCart));
	const ETickingGroup MeshGroup = bAfterPhysics ? TG_PostPhysics : MeshDefaultTickGroup;
	for (USkeletalMeshComponent* Skeletal : { GetMesh(), FirstPersonArms.Get() })
	{
		if (Skeletal && Skeletal->PrimaryComponentTick.TickGroup != MeshGroup)
		{
			Skeletal->SetTickGroup(MeshGroup);
		}
	}
}

void AWeirdPackageCharacter::UpdateHeldPackageBodyIgnore()
{
	UPrimitiveComponent* Held = HasHeldPackage() && IsValid(NetworkHeldComponent) ? NetworkHeldComponent.Get() : nullptr;
	if (HeldBodyIgnoredComponent.Get() == Held)
	{
		return;
	}
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (UPrimitiveComponent* Old = HeldBodyIgnoredComponent.Get())
	{
		Capsule->IgnoreComponentWhenMoving(Old, false);
		Old->IgnoreActorWhenMoving(this, false);
	}
	if (HeldBodyIgnoreConstraint)
	{
		HeldBodyIgnoreConstraint->BreakConstraint();
	}
	HeldBodyIgnoredComponent = Held;
	if (!Held || !Capsule)
	{
		return;
	}
	// Sweeps (the capsule walking into the box, the box's own moves) skip each other.
	Capsule->IgnoreComponentWhenMoving(Held, true);
	Held->IgnoreActorWhenMoving(this, true);
	// Physics contacts: a joint free in every direction between the two, used only for its "disable collision".
	if (!HeldBodyIgnoreConstraint)
	{
		HeldBodyIgnoreConstraint = NewObject<UPhysicsConstraintComponent>(this, TEXT("HeldBodyIgnoreConstraint"));
		HeldBodyIgnoreConstraint->SetupAttachment(Capsule);
		HeldBodyIgnoreConstraint->RegisterComponent();
		HeldBodyIgnoreConstraint->SetLinearXLimit(LCM_Free, 0.0f);
		HeldBodyIgnoreConstraint->SetLinearYLimit(LCM_Free, 0.0f);
		HeldBodyIgnoreConstraint->SetLinearZLimit(LCM_Free, 0.0f);
		HeldBodyIgnoreConstraint->SetAngularSwing1Limit(ACM_Free, 0.0f);
		HeldBodyIgnoreConstraint->SetAngularSwing2Limit(ACM_Free, 0.0f);
		HeldBodyIgnoreConstraint->SetAngularTwistLimit(ACM_Free, 0.0f);
		HeldBodyIgnoreConstraint->SetDisableCollision(true);
	}
	HeldBodyIgnoreConstraint->SetConstrainedComponents(Capsule, NAME_None, Held, NAME_None);
}

float AWeirdPackageCharacter::GetBodyFrontBetween(double LowZ, double HighZ) const
{
	auto At = [this](double Z) -> float
	{
		for (int32 Index = 1; Index < BodyFrontProfile.Num(); ++Index)
		{
			const FVector2D& A = BodyFrontProfile[Index - 1];
			const FVector2D& B = BodyFrontProfile[Index];
			if (Z >= A.X && Z <= B.X)
			{
				return FMath::Lerp(A.Y, B.Y, B.X > A.X ? (Z - A.X) / (B.X - A.X) : 0.0);
			}
		}
		return 0.0f;
	};
	float Front = FMath::Max(At(LowZ), At(HighZ));
	for (const FVector2D& Point : BodyFrontProfile)
	{
		if (Point.X >= LowZ && Point.X <= HighZ)
		{
			Front = FMath::Max(Front, static_cast<float>(Point.Y));
		}
	}
	return Front;
}

void AWeirdPackageCharacter::DriveHeldPackage(float DeltaSeconds)
{
	UPrimitiveComponent* HeldComponent = NetworkHeldComponent;
	bHeldPackagePressing = false;
	if (!IsValid(HeldComponent) || !bHasHeldTarget || !HeldComponent->IsSimulatingPhysics() || DeltaSeconds <= 0.0f)
	{
		return;
	}

	HeldPackageHoldTime += DeltaSeconds;

	// Snagged: the box stayed behind (door frame, shelf edge) while the carrier walked on, so it slips out of the hands.
	// Being pushed back toward the body by a wall never counts, because only distance beyond the hold point does.
	if (HasAuthority() && HeldPackageBreakDistance > 0.0f && HeldPackageHoldTime > 0.5f && ThrowWindupTime < 0.0f)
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
	const FVector DesiredVelocity = ((HeldTargetLocation + GetThrowWindupOffset() - HeldComponent->GetComponentLocation()) * FollowRate + GetVelocity())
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
	bHeldPackagePressing = bPressing;
	const float MaxAcceleration = bPressing ? FMath::Min(HeldPackageMaxAcceleration, HeldPackageMaxForce / Mass) : HeldPackageMaxAcceleration;
	HeldComponent->AddImpulse((DesiredVelocity - Velocity).GetClampedToMaxSize(MaxAcceleration * DeltaSeconds), NAME_None, true);

	// Angular drive back to the carry rotation (level, facing the view), also bounded so contacts can tilt it.
	FQuat Delta = HeldTargetRotation.Quaternion() * HeldComponent->GetComponentQuat().Inverse();
	Delta.EnforceShortestArcWith(FQuat::Identity);
	FVector Axis;
	float Angle;
	Delta.ToAxisAndAngle(Axis, Angle);
	const float RotationRate = FMath::Min(HeldPackageRotationRate, 1.0f / DeltaSeconds);
	// Up to 6 turns a second: the old cap of 2 (720 deg/s) is slower than a fast mouse flick, and the box then turned
	// on by itself after the view stopped (진우 PIE 11-25).
	const FVector DesiredAngularVelocity = (Axis * Angle * RotationRate).GetClampedToMaxSize(12.0f * UE_PI);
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
	if (!IsValid(NetworkHeldComponent) || !GetMesh())
	{
		return TargetLocation;
	}

	// Box size in its own frame: it is carried level and facing the view, so X is its depth toward the body.
	const FVector Extent = NetworkHeldComponent->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, NetworkHeldComponent->GetComponentScale())).BoxExtent;
	// The box does not collide with its carrier (UpdateHeldPackageBodyIgnore): it only has to stay in front of the body
	// over its own height, so it comes in close above the round belly.
	const double MeshZ = GetMesh()->GetComponentLocation().Z;
	const float Front = GetBodyFrontBetween(TargetLocation.Z - Extent.Z - MeshZ, TargetLocation.Z + Extent.Z - MeshZ);
	if (Front <= 0.0f)
	{
		return TargetLocation;
	}
	const FVector Base = GetActorLocation();
	const float MinDistance = Front + Extent.X + HeldPackageBodyClearance + GetVelocity().Size2D() * HeldPackageClearancePerSpeed;
	FVector Horizontal = TargetLocation - Base;
	Horizontal.Z = 0.0f;
	if (Horizontal.SizeSquared() >= FMath::Square(MinDistance))
	{
		return TargetLocation;
	}
	const FVector Direction = Horizontal.GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector().GetSafeNormal2D());
	return FVector(Base.X, Base.Y, TargetLocation.Z) + Direction * MinDistance;
}

bool AWeirdPackageCharacter::GetHeldPackageBodyDepth(float& OutDepth, FVector& OutDirection) const
{
	if (!HasHeldPackage() || !IsValid(NetworkHeldComponent) || !GetMesh())
	{
		return false;
	}
	// Same measure as KeepHoldPointClearOfBody, at the box's actual place and without the clearance gaps.
	const FVector Extent = NetworkHeldComponent->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, NetworkHeldComponent->GetComponentScale())).BoxExtent;
	const FVector Box = NetworkHeldComponent->GetComponentLocation();
	const double MeshZ = GetMesh()->GetComponentLocation().Z;
	const float Front = GetBodyFrontBetween(Box.Z - Extent.Z - MeshZ, Box.Z + Extent.Z - MeshZ);
	if (Front <= 0.0f)
	{
		return false;
	}
	FVector ToBox = Box - GetActorLocation();
	ToBox.Z = 0.0f;
	OutDepth = Front + Extent.X - ToBox.Size();
	OutDirection = ToBox.GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector().GetSafeNormal2D());
	return true;
}

bool AWeirdPackageCharacter::IsHeldPackageBlockingWalk(FVector& OutDirection) const
{
	// Only while the box is held against something: a box that merely trails its hold point never stops the walk.
	if (!bStopWalkingIntoHeldBox || !bHeldPackagePressing || bRagdolling || ThrowWindupTime >= 0.0f)
	{
		return false;
	}
	float Depth;
	return GetHeldPackageBodyDepth(Depth, OutDirection) && Depth > -HeldPackageBodyStopGap;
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
	// Too tired to start (the owner sees its own stamina; the server checks again).
	if (bNewSprinting && !bIsSprinting && StatsComponent && !StatsComponent->HasStaminaToSprint())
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

	// Pushing a hand cart: [E] lets go of it (nothing else is in reach of the hands).
	if (IsValid(PushedCart))
	{
		if (HasAuthority())
		{
			IInteractable::Execute_Interact(PushedCart, this);
		}
		else
		{
			ServerInteractWithActor(PushedCart);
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
	// WPGod cheat (and the engine's God): no damage at all.
	if (!CanBeDamaged())
	{
		return 0.0f;
	}
	// In the warehouse a hit only shows (진우 2026-12-24): boxes thrown at each other used to put people down until the
	// truck left, and with everybody down it never could.
	const AWeirdPackageGameMode* DeliveryGameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>() : nullptr;
	if (DeliveryGameMode && DeliveryGameMode->IsWarehouse())
	{
		if (DamageAmount > 0.0f && HealthComponent && !HealthComponent->bIsDowned)
		{
			PlayCourierAction(ECourierAction::Hit);
		}
		return 0.0f;
	}
	const float Applied = HealthComponent ? HealthComponent->ApplyDamage(DamageAmount) : 0.0f;
	if (Applied > 0.0f && HealthComponent && !HealthComponent->bIsDowned)
	{
		PlayCourierAction(ECourierAction::Hit);
	}
	return Applied;
}

void AWeirdPackageCharacter::PlayCourierAction(ECourierAction Action)
{
	if (!HasAuthority() || Action == ECourierAction::None)
	{
		return;
	}
	// A stumble is a ragdoll when the body has a physics asset; the clip is the fallback.
	if (Action == ECourierAction::Stumble && bRagdollOnStumble && GetMesh() && GetMesh()->GetPhysicsAsset())
	{
		PlayRagdoll(StumbleRagdollTime, GetVelocity() + RagdollKick);
		return;
	}
	MulticastPlayCourierAction(Action);
}

void AWeirdPackageCharacter::MulticastPlayCourierAction_Implementation(ECourierAction Action)
{
	UCourierAnimInstance* Anim = GetMesh() ? Cast<UCourierAnimInstance>(GetMesh()->GetAnimInstance()) : nullptr;
	if (Action == ECourierAction::Throw && !HasAuthority() && IsLocallyControlled() && HasHeldPackage())
	{
		ThrowWindupTime = 0.0f;
	}
	if (Anim)
	{
		Anim->PlayAction(Action);
	}
}

void AWeirdPackageCharacter::PlayRagdoll(float Duration, FVector LaunchVelocity, bool bRollAlongGround, bool bPlaceBody)
{
	if (HasAuthority())
	{
		if (HasHeldPackage())
		{
			ReleaseHeldPackage();
		}
		MulticastPlayRagdoll(GetActorLocation(), LaunchVelocity, Duration, bRollAlongGround, bPlaceBody);
	}
}

void AWeirdPackageCharacter::MulticastPlayRagdoll_Implementation(FVector_NetQuantize At, FVector_NetQuantize10 LaunchVelocity, float Duration, bool bRollAlongGround, bool bPlaceBody)
{
	// The RPC can arrive before the movement update that teleported the capsule (falling through a floor): the
	// body is dropped where the server had it, and the recovery blends it back to the capsule wherever that is then.
	USkeletalMeshComponent* MeshComponent = GetMesh();
	// Jumping out of the truck: the "no longer riding" presentation comes from the truck on another channel and may
	// still be on its way. A body without collision would fall through the ground.
	if (!HasAuthority() && !GetActorEnableCollision())
	{
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
	}
	// Already limp somewhere else (slipped, then fell through a floor and was moved): get up there first, so the new
	// ragdoll starts at the new place and the capsule does not follow the old body back.
	if (bRagdolling && MeshComponent && (bPlaceBody || FVector::Dist2D(FVector(At), MeshComponent->GetBoneLocation(TEXT("pelvis"))) > 200.0f))
	{
		EndCourierRagdoll();
	}
	const bool bMoveBody = !HasAuthority() && MeshComponent && !bRagdolling
		&& (bPlaceBody || FVector::DistSquared(At, GetActorLocation()) > FMath::Square(100.0f));
	if (bMoveBody)
	{
		// The owner moves its capsule along with the body from now on, so it starts where the server put it.
		if (IsLocallyControlled())
		{
			SetActorLocation(FVector(At), false, nullptr, ETeleportType::TeleportPhysics);
		}
		else
		{
			MeshComponent->SetWorldLocation(MeshComponent->GetComponentLocation() + (FVector(At) - GetActorLocation()));
		}
	}
	if (StartCourierRagdoll(Duration, LaunchVelocity, bRollAlongGround))
	{
		if (UCourierAnimInstance* Anim = Cast<UCourierAnimInstance>(MeshComponent->GetAnimInstance()))
		{
			Anim->LastAction = ECourierAction::Stumble;
		}
	}
	else if (bMoveBody)
	{
		MeshComponent->SetRelativeTransform(RagdollSavedMeshRelative);
	}
}

bool AWeirdPackageCharacter::StartCourierRagdoll(float Duration, const FVector& LaunchVelocity, bool bRollAlongGround)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent || !MeshComponent->GetPhysicsAsset() || IsNetMode(NM_DedicatedServer))
	{
		return false;
	}
	LogRagdollProbe(TEXT("before"));
	RagdollProbeFrames = 0;
	RagdollProbeLast = 0.0f;
	RagdollProbeAfterEnd = -1.0f;
	RagdollElapsed = 0.0f;
	RagdollRestTimer = 0.0f;
	bRagdollEndRequested = false;
	bRagdollPersistent = Duration <= 0.0f;
	RagdollMinTime = FMath::Max(Duration, 0.0f);
	if (!bRagdolling)
	{
		bRagdolling = true;
		RagdollSavedResponses = MeshComponent->GetCollisionResponseToChannels();
		RagdollSavedObjectType = MeshComponent->GetCollisionObjectType();
		RagdollSavedCollisionEnabled = MeshComponent->GetCollisionEnabled();
		// The limp body only touches level geometry: never players, boxes (PhysicsBody) or the truck (Vehicle),
		// so this cosmetic simulation cannot change gameplay on any machine.
		MeshComponent->SetCollisionObjectType(ECC_PhysicsBody);
		MeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
		MeshComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		MeshComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComponent->SetAllBodiesSimulatePhysics(true);
		MeshComponent->SetSimulatePhysics(true);
		for (FBodyInstance* Body : MeshComponent->Bodies)
		{
			if (Body)
			{
				Body->LinearDamping = RagdollLinearDamping;
				Body->AngularDamping = RagdollAngularDamping;
				Body->UpdateDampingProperties();
			}
		}
		MeshComponent->WakeAllRigidBodies();
		MeshComponent->SetAllPhysicsLinearVelocity(LaunchVelocity);
		// Flung along the ground (hit by a box, out of a moving truck): it tumbles head over heels that way.
		const FVector Along = FVector(LaunchVelocity.X, LaunchVelocity.Y, 0.0f);
		bRagdollRolling = false;
		if (Along.Size() > RagdollTumbleMinSpeed)
		{
			MeshComponent->SetAllPhysicsAngularVelocityInRadians(FVector::CrossProduct(FVector::UpVector, Along.GetSafeNormal())
				* Along.Size() * RagdollTumblePerSpeed);
			// ...and keeps rolling along the ground afterwards (UpdateRagdollRoll), as far as the speed carries it.
			// Only out of a moving truck (진우): a box hit keeps its approved fling (15차) and does not roll on.
			bRagdollRolling = bRagdollKeepsRolling && bRollAlongGround;
		}
		if (bRagdollRolling)
		{
			bRagdollRollGrounded = false;
			RagdollRollSpeed = Along.Size();
			RagdollRollDirection = Along.GetSafeNormal();
			for (FBodyInstance* Body : MeshComponent->Bodies)
			{
				if (Body)
				{
					Body->AngularDamping = RagdollRollAngularDamping;
					Body->UpdateDampingProperties();
				}
			}
		}
		if (FirstPersonArms)
		{
			FirstPersonArms->SetVisibility(false);
		}
	}

	// The capsule goes with the body: it stops walking (flying at zero speed, so input cannot move it) and the owner
	// moves it along with the pelvis. The server takes the remote owner's position a moment later, once moves sent
	// before the ragdoll (from before a teleport) have arrived.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement && (IsLocallyControlled() || HasAuthority()) && !bRagdollMovementHeld)
	{
		bRagdollMovementHeld = true;
		RagdollSavedMaxFlySpeed = Movement->MaxFlySpeed;
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Flying);
		Movement->MaxFlySpeed = 0.0f;
	}
	if (HasAuthority() && !IsLocallyControlled())
	{
		GetWorldTimerManager().SetTimer(RagdollAuthorityTimerHandle, this, &AWeirdPackageCharacter::AcceptOwnerRagdollPosition, 0.3f, false);
	}
	if (HasAuthority() && !bRagdollPersistent)
	{
		GetWorldTimerManager().SetTimer(RagdollTimerHandle, this, &AWeirdPackageCharacter::ForceEndRagdoll, RagdollMaxTime + 1.5f, false);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(RagdollTimerHandle);
	}
	LogRagdollProbe(TEXT("start"));
	return true;
}

void AWeirdPackageCharacter::LogRagdollProbe(const TCHAR* Phase)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!bRagdollProbe || !MeshComponent)
	{
		return;
	}
	const FVector Pelvis = MeshComponent->GetBoneLocation(TEXT("pelvis"));
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RagdollProbe), false, this);
	float FloorZ = -99999.0f;
	if (GetWorld()->LineTraceSingleByChannel(Floor, Pelvis + FVector(0.0f, 0.0f, 200.0f), Pelvis - FVector(0.0f, 0.0f, 400.0f), ECC_WorldStatic, Params))
	{
		FloorZ = Floor.ImpactPoint.Z;
	}
	// Heights above the floor under the pelvis.
	auto Bone = [&](const TCHAR* Name) { return MeshComponent->GetBoneLocation(Name).Z - FloorZ; };
	float LowestBody = TNumericLimits<float>::Max();
	FName LowestBone = NAME_None;
	float PelvisBody = -99999.0f;
	for (FBodyInstance* Body : MeshComponent->Bodies)
	{
		// The root anchor (AddRagdollRootAnchor) has no collision: not a body that rests on anything.
		if (!Body || !Body->IsValidBodyInstance() || Body->InstanceBoneIndex == 0)
		{
			continue;
		}
		const FName BoneName = MeshComponent->GetBoneName(Body->InstanceBoneIndex);
		const float Low = Body->GetBodyBounds().Min.Z - FloorZ;
		if (Low < LowestBody)
		{
			LowestBody = Low;
			LowestBone = BoneName;
		}
		if (BoneName == TEXT("pelvis"))
		{
			PelvisBody = Body->GetUnrealWorldTransform().GetLocation().Z - FloorZ;
		}
	}
	const TCHAR* ProbeRole = IsLocallyControlled() ? TEXT("owner") : (HasAuthority() ? TEXT("server") : TEXT("other"));
	UE_LOG(LogTemp, Log, TEXT("[RagdollProbe] %s %s %s t=%.2f/%.2f sim=%d floor=%.1f pelvis=%.1f pelvisBody=%.1f head=%.1f footL=%.1f footR=%.1f calfL=%.1f hand_L=%.1f lowestBody=%.1f(%s) comp=%.1f capsule=%.1f xy=(%.0f,%.0f)"),
		*GetName(), ProbeRole, Phase, RagdollElapsed, RagdollProbeAfterEnd, MeshComponent->IsSimulatingPhysics() ? 1 : 0, FloorZ,
		Pelvis.Z - FloorZ, PelvisBody, Bone(TEXT("head")), Bone(TEXT("foot_L")), Bone(TEXT("foot_R")), Bone(TEXT("calf_L")),
		Bone(TEXT("hand_L")), LowestBody, *LowestBone.ToString(), MeshComponent->GetComponentLocation().Z - FloorZ,
		GetActorLocation().Z - FloorZ, Pelvis.X, Pelvis.Y);
}

void AWeirdPackageCharacter::AcceptOwnerRagdollPosition()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bRagdolling && Movement && HasAuthority() && !IsLocallyControlled())
	{
		Movement->bIgnoreClientMovementErrorChecksAndCorrection = true;
		Movement->bServerAcceptClientAuthoritativePosition = true;
	}
}

void AWeirdPackageCharacter::UpdateRagdoll(float DeltaSeconds)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent || !MeshComponent->IsSimulatingPhysics())
	{
		return;
	}
	RagdollElapsed += DeltaSeconds;
	if (++RagdollProbeFrames <= 12 || RagdollElapsed - RagdollProbeLast >= 0.2f)
	{
		RagdollProbeLast = RagdollElapsed;
		LogRagdollProbe(TEXT("limp"));
	}

	// Heavier: extra gravity on every limp body part.
	const float ExtraGravity = GetWorld()->GetGravityZ() * (RagdollGravityScale - 1.0f);
	if (!FMath::IsNearlyZero(ExtraGravity))
	{
		for (FBodyInstance* Body : MeshComponent->Bodies)
		{
			if (Body)
			{
				Body->AddForce(FVector(0.0f, 0.0f, ExtraGravity), true, true);
			}
		}
	}

	UpdateRagdollRoll(MeshComponent, DeltaSeconds);

	static const FName PelvisBone(TEXT("pelvis"));
	const FVector Pelvis = MeshComponent->GetBoneLocation(PelvisBone);
	if (!IsLocallyControlled())
	{
		// Other machines simulate their own copy of the limp body, which drifts from the owner's. Pull it gently
		// toward the replicated capsule (where the owner's body lies), so it gets up where everybody saw it land.
		FVector Drift = GetActorLocation() - Pelvis;
		Drift.Z = 0.0f;
		const float Distance = Drift.Size();
		if (RagdollElapsed > 0.3f && Distance > RagdollSyncSlack)
		{
			// A spring with damping (critically damped): without the damping term the body swung past the capsule and
			// back, back and forth.
			FVector RelativeVelocity = MeshComponent->GetPhysicsLinearVelocity(PelvisBone) - GetVelocity();
			RelativeVelocity.Z = 0.0f;
			const FVector Pull = (Drift / Distance * (Distance - RagdollSyncSlack) * RagdollSyncStrength
				- RelativeVelocity * 2.0f * FMath::Sqrt(RagdollSyncStrength)).GetClampedToMaxSize(3000.0f);
			for (FBodyInstance* Body : MeshComponent->Bodies)
			{
				if (Body)
				{
					Body->AddForce(Pull, true, true);
				}
			}
		}
		return;
	}

	// The capsule (and the owner's camera) follow the body: standing height above the floor under the pelvis.
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Follow = Pelvis;
	FHitResult Floor;
	FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(RagdollFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Floor, Pelvis + FVector(0.0f, 0.0f, 30.0f), Pelvis - FVector(0.0f, 0.0f, 300.0f), ECC_WorldStatic, FloorParams))
	{
		Follow.Z = Floor.ImpactPoint.Z + HalfHeight + 2.0f;
	}
	// Only walls and floors stop it: the box that knocked the player over, other boxes or players lying around must
	// not hold the capsule back, or it would get up where the hit happened instead of where the body rolled to.
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(GetCapsuleComponent()->GetScaledCapsuleRadius() - 2.0f, 1.0f),
		FMath::Max(HalfHeight - 2.0f, 1.0f));
	FHitResult Block;
	if (GetWorld()->SweepSingleByObjectType(Block, GetActorLocation(), Follow, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), Shape, FloorParams) && Block.bBlockingHit)
	{
		Follow = Block.bStartPenetrating ? Follow : Block.Location;
	}
	SetActorLocation(Follow, false, nullptr, ETeleportType::None);

	if (bRagdollPersistent || bRagdollEndRequested)
	{
		return;
	}
	const float PelvisSpeed = MeshComponent->GetPhysicsLinearVelocity(PelvisBone).Size();
	RagdollRestTimer = PelvisSpeed < RagdollRestSpeed ? RagdollRestTimer + DeltaSeconds : 0.0f;
	if ((RagdollElapsed >= RagdollMinTime && RagdollRestTimer >= RagdollRestHold) || RagdollElapsed >= RagdollMaxTime)
	{
		bRagdollEndRequested = true;
		if (HasAuthority())
		{
			MulticastEndRagdoll();
		}
		else
		{
			ServerRequestEndRagdoll();
		}
	}
}

void AWeirdPackageCharacter::UpdateRagdollRoll(USkeletalMeshComponent* MeshComponent, float DeltaSeconds)
{
	if (!bRagdollRolling || DeltaSeconds <= 0.0f)
	{
		return;
	}
	static const FName PelvisBone(TEXT("pelvis"));
	const FVector Pelvis = MeshComponent->GetBoneLocation(PelvisBone);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RagdollRoll), false, this);
	// Level geometry only, the two types the limp body itself collides with (StartCourierRagdoll): a trace by channel
	// also hit the truck the body had just left, driving on right beside it, and ended the roll within 0.1 s; WorldStatic
	// alone missed the warehouse floor, so the roll never touched the ground.
	FCollisionObjectQueryParams Level;
	Level.AddObjectTypesToQuery(ECC_WorldStatic);
	Level.AddObjectTypesToQuery(ECC_WorldDynamic);

	// A wall ahead ends the roll: the body just stops against it.
	// From a little above the pelvis: rolling, it dips into the floor's collision now and then, and a trace from there
	// hit the floor slab's own side and stopped the roll on open ground.
	FHitResult Wall;
	const FVector WallFrom = Pelvis + FVector(0.0f, 0.0f, 25.0f);
	if (GetWorld()->LineTraceSingleByObjectType(Wall, WallFrom, WallFrom + RagdollRollDirection * (RagdollRollRadius + 25.0f), Level, Params)
		&& !Wall.bStartPenetrating && FMath::Abs(Wall.ImpactNormal.Z) < 0.5f)
	{
		UE_LOG(LogTemp, Log, TEXT("[Ragdoll] %s roll stopped by %s after %.2fs at %.0f cm/s"), *GetName(),
			*GetNameSafe(Wall.GetActor()), RagdollElapsed, RagdollRollSpeed);
		RagdollRollSpeed = 0.0f;
	}

	// In the air the body flies on by itself; the roll only works on the ground.
	FHitResult Floor;
	const bool bOnGround = GetWorld()->LineTraceSingleByObjectType(Floor, Pelvis, Pelvis - FVector(0.0f, 0.0f, RagdollRollGroundGap), Level, Params);
	if (bOnGround)
	{
		if (!bRagdollRollGrounded)
		{
			bRagdollRollGrounded = true;
			UE_LOG(LogTemp, Log, TEXT("[Ragdoll] %s roll touched %s after %.2fs at %.0f cm/s"), *GetName(), *GetNameSafe(Floor.GetActor()),
				RagdollElapsed, RagdollRollSpeed);
		}
		const float Along = MeshComponent->GetPhysicsLinearVelocity(PelvisBone) | RagdollRollDirection;
		// The body moves along at exactly the roll speed: friction may not stop it sooner, and the spin (which pushes it
		// on) may not carry it further. Left faster, it went 7.5-10 m instead of about 4. Every body is driven: driving
		// only the trunk (tried 11-24) was rejected by 진우 ("구르기는 몸 전체 구동으로").
		const float Missing = RagdollRollSpeed - Along;
		const FVector TargetSpin = FVector::CrossProduct(FVector::UpVector, RagdollRollDirection) * (RagdollRollSpeed / RagdollRollRadius);
		const float SpinBlend = FMath::Min(8.0f * DeltaSeconds, 1.0f);
		for (FBodyInstance* Body : MeshComponent->Bodies)
		{
			if (!Body)
			{
				continue;
			}
			Body->AddImpulse(RagdollRollDirection * Missing, true);
			const FVector Spin = Body->GetUnrealWorldAngularVelocityInRadians();
			Body->SetAngularVelocityInRadians(FMath::Lerp(Spin, TargetSpin, SpinBlend), false);
		}
	}

	// From the first touch-down on it slows all the time, also in the short hops of tumbling over (which used to keep
	// the full speed in the air).
	if (bRagdollRollGrounded)
	{
		RagdollRollSpeed = FMath::Max(RagdollRollSpeed - RagdollRollDeceleration * DeltaSeconds, 0.0f);
	}

	if (RagdollRollSpeed < RagdollRollStopSpeed)
	{
		// Rolled out: the normal limp damping again, then it comes to rest and gets up (UpdateRagdoll).
		UE_LOG(LogTemp, Log, TEXT("[Ragdoll] %s roll ended after %.2fs"), *GetName(), RagdollElapsed);
		bRagdollRolling = false;
		for (FBodyInstance* Body : MeshComponent->Bodies)
		{
			if (Body)
			{
				Body->AngularDamping = RagdollAngularDamping;
				Body->UpdateDampingProperties();
			}
		}
	}
}

void AWeirdPackageCharacter::ServerRequestEndRagdoll_Implementation()
{
	MulticastEndRagdoll();
}

void AWeirdPackageCharacter::ForceEndRagdoll()
{
	if (HasAuthority())
	{
		MulticastEndRagdoll();
	}
}

void AWeirdPackageCharacter::MulticastEndRagdoll_Implementation()
{
	if (HealthComponent && HealthComponent->bIsDowned)
	{
		return;
	}
	EndCourierRagdoll();
}

void AWeirdPackageCharacter::RestoreMovementAfterRagdoll()
{
	GetWorldTimerManager().ClearTimer(RagdollAuthorityTimerHandle);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}
	Movement->bIgnoreClientMovementErrorChecksAndCorrection = false;
	Movement->bServerAcceptClientAuthoritativePosition = false;
	if (bRagdollMovementHeld)
	{
		bRagdollMovementHeld = false;
		Movement->MaxFlySpeed = RagdollSavedMaxFlySpeed;
		Movement->SetMovementMode(MOVE_Falling);
	}
}

void AWeirdPackageCharacter::EndCourierRagdoll()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	GetWorldTimerManager().ClearTimer(RagdollTimerHandle);
	// A downed body stays down.
	if (HealthComponent && HealthComponent->bIsDowned)
	{
		return;
	}
	RestoreMovementAfterRagdoll();
	if (bRagdollRolling)
	{
		UE_LOG(LogTemp, Log, TEXT("[Ragdoll] %s got up while still rolling (touched ground=%d, roll speed %.0f)"), *GetName(),
			bRagdollRollGrounded ? 1 : 0, RagdollRollSpeed);
	}
	bRagdollRolling = false;
	if (!bRagdolling || !MeshComponent)
	{
		bRagdolling = false;
		return;
	}
	LogRagdollProbe(TEXT("end"));
	RagdollProbeFrames = 0;
	RagdollProbeLast = 0.0f;
	RagdollProbeAfterEnd = 0.0f;
	bRagdolling = false;
	UCourierAnimInstance* Anim = Cast<UCourierAnimInstance>(MeshComponent->GetAnimInstance());
	FPoseSnapshot Snapshot;
	if (Anim)
	{
		Anim->SnapshotPose(Snapshot);
	}
	const FTransform LimpComponentWorld = MeshComponent->GetComponentTransform();

	MeshComponent->SetSimulatePhysics(false);
	MeshComponent->SetAllBodiesSimulatePhysics(false);
	MeshComponent->SetCollisionEnabled(RagdollSavedCollisionEnabled);
	MeshComponent->SetCollisionObjectType(RagdollSavedObjectType);
	MeshComponent->SetCollisionResponseToChannels(RagdollSavedResponses);
	if (MeshComponent->GetAttachParent() != GetCapsuleComponent())
	{
		MeshComponent->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	MeshComponent->SetRelativeTransform(RagdollSavedMeshRelative);
	if (FirstPersonArms)
	{
		FirstPersonArms->SetVisibility(true);
	}

	// The snapshot is relative to where the mesh was while limp; re-express the root so the body starts exactly
	// where it lies, then blends back up into the capsule's pose.
	if (Anim && Snapshot.bIsValid && Snapshot.LocalTransforms.Num() > 0)
	{
		Snapshot.LocalTransforms[0] = Snapshot.LocalTransforms[0] * LimpComponentWorld * MeshComponent->GetComponentTransform().Inverse();
		Anim->StartRagdollRecovery(Snapshot, RagdollRecoverBlendTime);
	}
}

void AWeirdPackageCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyMovementSpeed();
	if (FParse::Param(FCommandLine::Get(), TEXT("WPNoCarryBodyStop")))
	{
		bStopWalkingIntoHeldBox = false;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("WPNoRagdollRoll")))
	{
		bRagdollKeepsRolling = false;
	}
	bRagdollProbe = FParse::Param(FCommandLine::Get(), TEXT("WPRagdollProbe"));
	if (GetMesh())
	{
		MeshDefaultTickGroup = GetMesh()->PrimaryComponentTick.TickGroup;
	}
	// Carry before/after (2026-12-09): "-WPCarryAnimEarly" = hands aim at last frame's box (as before);
	// "-WPCarrySpeedClear=0.03" = the extra body gap with speed as it was until 2026-12-09 (0 now).
	if (FParse::Param(FCommandLine::Get(), TEXT("WPCarryAnimEarly")))
	{
		bAnimateCarryAfterPhysics = false;
	}
	FParse::Value(FCommandLine::Get(), TEXT("WPCarrySpeedClear="), HeldPackageClearancePerSpeed);
	if (FParse::Param(FCommandLine::Get(), TEXT("WPOldCarryDrive")))
	{
		// Autotest before/after: the carry drive as it was until 2026-11-24.
		HeldPackageFollowRate = 15.0f;
		HeldPackageMaxSpeed = 1500.0f;
		HeldPackageMaxAcceleration = 6000.0f;
		HeldPackageRotationRate = 12.0f;
		HeldPackageMaxAngularAcceleration = 80.0f;
		HoldTargetUpdateRate = 30.0f;
	}
	// Autotest: the box's turn rate without a rebuild ("-WPCarryTurnRate=30" is the drive until 2026-11-25).
	FParse::Value(FCommandLine::Get(), TEXT("WPCarryTurnRate="), HeldPackageRotationRate);
	// Autotest: try first-person grips per box size without a rebuild ("-WPFpTop=12,12,8 -WPFpNear=10,10,4").
	for (const TPair<const TCHAR*, FVector*>& Override : { TPair<const TCHAR*, FVector*>(TEXT("WPFpTop="), &FirstPersonGripTopInsetBySize),
		TPair<const TCHAR*, FVector*>(TEXT("WPFpNear="), &FirstPersonGripNearInsetBySize),
		TPair<const TCHAR*, FVector*>(TEXT("WPFpBelow="), &FirstPersonGripBelowEyeBySize) })
	{
		FString Value;
		TArray<FString> Parts;
		// false: read past the commas (by default FParse::Value stops at the first one, "12,12,6" became "12").
		if (FParse::Value(FCommandLine::Get(), Override.Key, Value, false) && Value.ParseIntoArray(Parts, TEXT(","), true) == 3)
		{
			*Override.Value = FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
		}
	}
	// The body's physics asset exists for the stumble ragdoll only. Outside it the mesh has no collision, as before
	// it had one: traces and held-box checks only ever see the capsule.
	if (GetMesh() && GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	// Where the body sits in the capsule; the ragdoll recovery puts it back here.
	if (GetMesh())
	{
		RagdollSavedMeshRelative = GetMesh()->GetRelativeTransform();
	}


	TArray<UCameraComponent*> Cameras;
	GetComponents(Cameras);
	for (UCameraComponent* Camera : Cameras)
	{
		Camera->bUsePawnControlRotation = true;
	}
	if (Flashlight && Cameras.Num() > 0)
	{
		Flashlight->AttachToComponent(Cameras[0], FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Flashlight->SetRelativeLocation(FlashlightOffset);
#if !UE_BUILD_SHIPPING
		// Look tests in the dark: "-WPFlashlight=12000" (intensity).
		float TestIntensity = 0.0f;
		if (FParse::Value(FCommandLine::Get(), TEXT("WPFlashlight="), TestIntensity))
		{
			Flashlight->SetIntensity(TestIntensity);
		}
#endif
		UE_LOG(LogTemp, Verbose, TEXT("Flashlight intensity %.0f radius %.0f cone %.0f/%.0f"), Flashlight->Intensity,
			Flashlight->AttenuationRadius, Flashlight->InnerConeAngle, Flashlight->OuterConeAngle);
	}

	// First-person arms: the arms cut from the body mesh (same skeleton) on the camera, with their own AnimInstance.
	if (FirstPersonArms)
	{
		bFirstPersonArmsReady = FirstPersonArmsMesh && GetMesh() && Cameras.Num() > 0 && !IsNetMode(NM_DedicatedServer);
		if (bFirstPersonArmsReady)
		{
			FirstPersonArms->AttachToComponent(Cameras[0], FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			// Shoulder joints (CarryShoulderOffset.Z up the mesh) at FirstPersonShoulderOffset from the camera.
			FirstPersonArms->SetRelativeScale3D(FVector(FirstPersonArmsScale));
			FirstPersonArms->SetRelativeLocationAndRotation(FirstPersonShoulderOffset - FVector(0.0f, 0.0f, CarryShoulderOffset.Z * FirstPersonArmsScale),
				GetMesh()->GetRelativeRotation());
			FirstPersonArms->SetSkeletalMeshAsset(FirstPersonArmsMesh);
			FirstPersonArms->SetAnimInstanceClass(GetMesh()->GetAnimClass() ? GetMesh()->GetAnimClass() : UCourierAnimInstance::StaticClass());
			if (FirstPersonArmsDepthScale < 1.0f)
			{
				// Draw the arms over the world like a view model (same field of view, depth squeezed to the camera).
				FirstPersonArms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
				Cameras[0]->SetEnableFirstPersonScale(true);
				Cameras[0]->SetFirstPersonScale(FirstPersonArmsDepthScale);
			}
		}
		FirstPersonArms->SetVisibility(false);
		FirstPersonArms->SetComponentTickEnabled(false);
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
				// IMC_Player goes on as a copy with the player's keys (settings, 키 바꾸기); another context as it is.
				if (PlayerMappingContext && PlayerMappingContext->GetPathName() == TEXT("/Game/EnhancedInput/IMC_Player.IMC_Player"))
				{
					WPKeyBindings::ApplyToPlayer(PlayerController);
				}
				else if (PlayerMappingContext)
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
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	// Player settings: mouse sensitivity and invert Y.
	if (const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
	{
		LookAxisVector *= FMath::Clamp(Settings->MouseSensitivity, 0.2f, 3.0f);
		LookAxisVector.Y *= Settings->bInvertMouseY ? -1.0f : 1.0f;
	}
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
	if (!HasHeldPackage() && !IsValid(PushedCart) && PlayerController && World)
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
			// Someone else is carrying it: the server would refuse the grab anyway (TryClaim), so no "잡기" prompt (진우 PIE 11-24).
			if (IsValid(Package->HoldingCharacter) && Package->HoldingCharacter != this)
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
	// Pushing a hand cart: its "놓기" prompt stays up wherever the player looks.
	if (IsValid(PushedCart))
	{
		FocusedInteractable = PushedCart;
		return;
	}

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
	bool bPromptOnScreenBottom = false;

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
		bPromptOnScreenBottom = IsPushingCart() && FocusedInteractable == PushedCart;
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
		// Bottom centre of the screen: carried on the camera, so it does not lag a frame behind when turning.
		UCameraComponent* Camera = bPromptOnScreenBottom ? FindComponentByClass<UCameraComponent>() : nullptr;
		const APlayerController* PlayerController = Cast<APlayerController>(GetController());
		int32 ViewportX = 0;
		int32 ViewportY = 0;
		if (PlayerController)
		{
			PlayerController->GetViewportSize(ViewportX, ViewportY);
		}
		if (Camera && PlayerController && PlayerController->PlayerCameraManager && ViewportX > 0 && ViewportY > 0)
		{
			if (InteractionPromptWidget->GetAttachParent() != Camera)
			{
				InteractionPromptWidget->AttachToComponent(Camera, FAttachmentTransformRules::KeepWorldTransform);
			}
			// The horizontal field of view is kept, so the vertical one follows the viewport's aspect.
			const float Distance = 60.0f;
			const float TanHalfVertical = FMath::Tan(FMath::DegreesToRadians(PlayerController->PlayerCameraManager->GetFOVAngle() * 0.5f))
				* float(ViewportY) / float(ViewportX);
			const float Down = (CartPromptScreenHeight - 0.5f) * 2.0f * TanHalfVertical * Distance;
			InteractionPromptWidget->SetRelativeLocation(FVector(Distance, 0.0f, -Down));
		}
		else
		{
			if (InteractionPromptWidget->GetAttachParent() != GetRootComponent())
			{
				InteractionPromptWidget->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
			}
			InteractionPromptWidget->SetWorldLocation(PromptLocation);
		}
		SetInteractionPromptText(PromptText);
	}
}

void AWeirdPackageCharacter::SetInteractionPromptText(const FText& PromptText)
{
	InteractionPromptWidget->InitWidget();
	if (UInteractionPromptWidget* PromptWidget = Cast<UInteractionPromptWidget>(InteractionPromptWidget->GetUserWidgetObject()))
	{
		// "[E]" shows the player's own key when it was changed in the settings.
		PromptWidget->SetPromptText(WPKeyBindings::ReplaceKeyLabels(PromptText));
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
	return GetHeldPackageHandIKTargetsInSpace(GetMesh(), LeftHandTarget, RightHandTarget);
}

bool AWeirdPackageCharacter::GetHeldPackageHandIKTargetsInSpace(const USceneComponent* Space, FTransform& LeftHandTarget, FTransform& RightHandTarget,
	bool bFirstPersonGrips) const
{
	LeftHandTarget = FTransform::Identity;
	RightHandTarget = FTransform::Identity;
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	// Pushing a hand cart: both hands on the handle's top bar (first and third person alike).
	const bool bCartGrips = !IsValid(Package) && IsValid(PushedCart);
	if ((!IsValid(Package) && !bCartGrips) || !Space || (HealthComponent && HealthComponent->bIsDowned)
		|| !(bCartGrips ? PushedCart->GetHandleGripWorldTransforms(LeftHandTarget, RightHandTarget)
			: bFirstPersonGrips ? GetFirstPersonGripWorldTransforms(LeftHandTarget, RightHandTarget)
			: GetCarryGripWorldTransforms(LeftHandTarget, RightHandTarget)))
	{
		return false;
	}
	const FTransform& MeshWorld = Space->GetComponentTransform();
	LeftHandTarget = LeftHandTarget.GetRelativeTransform(MeshWorld);
	RightHandTarget = RightHandTarget.GetRelativeTransform(MeshWorld);
	LeftHandTarget.SetScale3D(FVector::OneVector);
	RightHandTarget.SetScale3D(FVector::OneVector);
	return true;
}

bool AWeirdPackageCharacter::GetFirstPersonGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip) const
{
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	const USceneComponent* Camera = FirstPersonArms ? FirstPersonArms->GetAttachParent() : nullptr;
	if (!IsValid(Package) || !Camera)
	{
		return false;
	}
	const int32 Size = FMath::Clamp(static_cast<int32>(Package->PackageSize), 0, 2);
	return Package->GetTopSideGripWorldTransforms(FirstPersonGripTopInsetBySize[Size], FirstPersonGripNearInsetBySize[Size],
		Camera->GetComponentLocation().Z - FirstPersonGripBelowEyeBySize[Size], LeftGrip, RightGrip);
}

bool AWeirdPackageCharacter::GetCarryGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip) const
{
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	return IsValid(Package) && Package->GetHandGripWorldTransforms(LeftGrip, RightGrip, IsCarryingLowSideGrip(), CarryGripPullBack);
}

bool AWeirdPackageCharacter::IsCarryingLowSideGrip() const
{
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	return IsValid(Package) && Package->UsesLowSideGrip();
}

FRotator AWeirdPackageCharacter::GetCarryAimRotation(const FRotator& ViewRotation) const
{
	FRotator Aim = ViewRotation;
	Aim.Pitch = FRotator::NormalizeAxis(Aim.Pitch);
	if (IsCarryingLowSideGrip())
	{
		Aim.Pitch = FMath::Max(Aim.Pitch, -LowGripMaxLookDown);
	}
	return Aim;
}

void AWeirdPackageCharacter::GetEffectiveCarryOffsets(float& HoldDistance, float& DownOffset) const
{
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	// Bigger boxes are held further out and higher (ADeliveryPackage size offsets), so a large one blocks the view.
	HoldDistance = FMath::Max(1.0f, PackageHoldDistance + (IsValid(Package) ? FMath::Clamp(Package->GetEffectiveCarryDistanceOffset(), -50.0f, 250.0f) : 0.0f));
	DownOffset = FMath::Max(0.0f, PackageCarryDownOffset + CarryHoldDrop
		+ (IsValid(Package) ? FMath::Clamp(Package->GetEffectiveCarryDownOffset(), -100.0f, 100.0f) : 0.0f));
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
	// Boxes remain level so looking down naturally reveals their top shipping label.
	const FRotator CarryRotation(0.0f, ViewRotation.Yaw, 0.0f);
	const FVector TargetLocation = KeepHoldPointInReach(ViewLocation
		+ (GetCarryAimRotation(ViewRotation).Vector() * HoldDistance)
		- (FVector::UpVector * DownOffset), CarryRotation);

	if (HasAuthority())
	{
		SetHeldPackageTarget(TargetLocation, CarryRotation);
		return;
	}

	// The carrier's client drives its own copy of the box toward the same point (UpdateCarryPrediction).
	HeldTargetLocation = KeepHoldPointClearOfBody(TargetLocation);
	HeldTargetRotation = CarryRotation;
	bHasHeldTarget = true;

	HoldTargetUpdateAccumulator += DeltaSeconds;
	const float UpdateInterval = 1.0f / HoldTargetUpdateRate;
	if (HoldTargetUpdateAccumulator >= UpdateInterval)
	{
		HoldTargetUpdateAccumulator = 0.0f;
		ServerUpdateHeldPackageTarget(TargetLocation, CarryRotation);
	}
}

void AWeirdPackageCharacter::UpdateCarryPrediction(float DeltaSeconds)
{
	// During the short throw the server's own movement is shown (the wind-up and the release come from there).
	ADeliveryPackage* Package = (!HasAuthority() && IsLocallyControlled() && HasHeldPackage() && bHasHeldTarget && NetworkHeldComponent
		&& ThrowWindupTime < 0.0f) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	if (PredictedPackage.IsValid() && PredictedPackage.Get() != Package)
	{
		PredictedPackage->EndLocalCarryPrediction();
		PredictedPackage = nullptr;
	}
	if (!Package)
	{
		if (!HasAuthority() && !HasHeldPackage())
		{
			bHasHeldTarget = false;
			ThrowWindupTime = -1.0f;
		}
		// Not predicting: the client copy must not keep running the carry drive.
		return;
	}
	if (!PredictedPackage.IsValid())
	{
		PredictedPackage = Package;
		Package->BeginLocalCarryPrediction();
	}
	DriveHeldPackage(DeltaSeconds);
}

FVector AWeirdPackageCharacter::KeepHoldPointInReach(const FVector& TargetLocation, const FRotator& TargetRotation) const
{
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	FTransform GripA, GripB;
	// The hands keep the same grips at every view pitch (진우): only the box and the arms move.
	if (CarryReach <= 0.0f || !IsValid(Package) || !Package->PackageMesh || !GetMesh()
		|| !GetCarryGripWorldTransforms(GripA, GripB))
	{
		return TargetLocation;
	}
	// Grip offsets from the box centre, turned to the carry rotation the box is heading for.
	const FVector BoxNow = Package->PackageMesh->GetComponentLocation();
	const FQuat Turn = TargetRotation.Quaternion() * Package->PackageMesh->GetComponentQuat().Inverse();
	const FVector OffsetA = Turn.RotateVector(GripA.GetLocation() - BoxNow);
	const FVector OffsetB = Turn.RotateVector(GripB.GetLocation() - BoxNow);
	// Fixed reference shoulders: the animated ones sway with every step, which made the hold point (and the box and
	// the hands on it) shake while walking.
	const FTransform& MeshWorld = GetMesh()->GetComponentTransform();
	const FVector ShoulderL = MeshWorld.TransformPosition(CarryShoulderOffset);
	const FVector ShoulderR = MeshWorld.TransformPosition(FVector(CarryShoulderOffset.X, -CarryShoulderOffset.Y, CarryShoulderOffset.Z));
	// Never pull closer than the box is kept from the body (KeepHoldPointClearOfBody), or it is pushed back out of reach.
	const FVector Extent = NetworkHeldComponent->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, NetworkHeldComponent->GetComponentScale())).BoxExtent;
	const double MeshZ = MeshWorld.GetLocation().Z;
	const float ClearDistance = GetBodyFrontBetween(TargetLocation.Z - Extent.Z - MeshZ, TargetLocation.Z + Extent.Z - MeshZ)
		+ Extent.X + HeldPackageBodyClearance + GetVelocity().Size2D() * HeldPackageClearancePerSpeed;
	// Below the shoulders the box is pulled toward a point in front of the belly; above them (looking up) toward the
	// shoulders themselves, so it stays high and the arms reach up to it instead of the box dropping.
	const FVector ShoulderMid = (ShoulderL + ShoulderR) * 0.5f;
	const FVector Forward = FRotator(0.0f, GetActorRotation().Yaw, 0.0f).Vector();
	const float Above = FMath::Clamp((TargetLocation.Z - ShoulderMid.Z) / 40.0f, 0.0f, 1.0f);
	// The body clearance only matters at body height: looking up, the box goes up close over the head.
	const FVector Pivot = ShoulderMid + Forward * FMath::Lerp(FMath::Max(CarryReachPivotForward, ClearDistance), CarryReachPivotForwardHigh, Above)
		+ FVector(0.0f, 0.0f, FMath::Lerp(CarryReachPivotUp, 0.0f, Above));

	// Pull toward the pivot and keep clear of the capsule in turns (the server applies the same clearance), so the
	// result satisfies both: a box that cannot be that high in reach settles lower in front of the face.
	FVector Out = KeepHoldPointClearOfBody(TargetLocation);
	for (int32 Iteration = 0; Iteration < 10; ++Iteration)
	{
		const FVector A = Out + OffsetA;
		const FVector B = Out + OffsetB;
		const bool bAOnLeft = FVector::Dist(A, ShoulderL) + FVector::Dist(B, ShoulderR) <= FVector::Dist(A, ShoulderR) + FVector::Dist(B, ShoulderL);
		const float Excess = FMath::Max(FVector::Dist(A, bAOnLeft ? ShoulderL : ShoulderR), FVector::Dist(B, bAOnLeft ? ShoulderR : ShoulderL)) - CarryReach;
		if (Excess <= 0.5f)
		{
			break;
		}
		Out = KeepHoldPointClearOfBody(Out + (Pivot - Out).GetSafeNormal() * FMath::Min(Excess, FVector::Dist(Pivot, Out)));
	}
	return Out;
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
	ThrowWindupTime = -1.0f;
	GetWorldTimerManager().ClearTimer(ThrowReleaseTimerHandle);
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
		// Getting into the truck hides the body anyway; every other device gets a reach-and-press.
		if (!GetAttachParentActor())
		{
			PlayCourierAction(ECourierAction::Interact);
		}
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
	PlayCourierAction(ECourierAction::Interact);
}

void AWeirdPackageCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	const bool bTooTired = bNewSprinting && !bIsSprinting && StatsComponent && !StatsComponent->HasStaminaToSprint();
	bIsSprinting = !(HealthComponent && HealthComponent->bIsDowned) && bNewSprinting && !bTooTired;
	ApplyMovementSpeed();
	if (bNewSprinting && !bIsSprinting)
	{
		// The replicated value did not change, so tell the owner to undo its local sprint.
		ClientCancelSprint();
	}
}

void AWeirdPackageCharacter::ClientCancelSprint_Implementation()
{
	bIsSprinting = false;
	ApplyMovementSpeed();
}

void AWeirdPackageCharacter::StopSprintingFromServer()
{
	if (!HasAuthority() || !bIsSprinting)
	{
		return;
	}
	bIsSprinting = false;
	ApplyMovementSpeed();
	ForceNetUpdate();
}

ADeliveryPackage* AWeirdPackageCharacter::GetHeldPackage() const
{
	return NetworkHeldComponent ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
}

void AWeirdPackageCharacter::ApplyShopLook(float FlashlightBonus, bool bHasUniformColor, const FLinearColor& UniformColor)
{
	if (Flashlight)
	{
		if (!bFlashlightBaseSaved)
		{
			bFlashlightBaseSaved = true;
			FlashlightBaseIntensity = Flashlight->Intensity;
			FlashlightBaseRadius = Flashlight->AttenuationRadius;
			FlashlightBaseInnerCone = Flashlight->InnerConeAngle;
			FlashlightBaseOuterCone = Flashlight->OuterConeAngle;
		}
		const float Bonus = FMath::Max(0.0f, FlashlightBonus);
		Flashlight->SetIntensity(FlashlightBaseIntensity * (1.0f + Bonus));
		Flashlight->SetAttenuationRadius(FlashlightBaseRadius * (1.0f + Bonus * FlashlightRangePerBonus));
		Flashlight->SetInnerConeAngle(FlashlightBaseInnerCone + Bonus * FlashlightConeDegreesPerBonus);
		Flashlight->SetOuterConeAngle(FlashlightBaseOuterCone + Bonus * FlashlightConeDegreesPerBonus);
	}

	USkeletalMeshComponent* Body = GetMesh();
	const int32 SlotIndex = Body ? Body->GetMaterialIndex(UniformColorSlot) : INDEX_NONE;
	if (bHasUniformColor && SlotIndex != INDEX_NONE)
	{
		if (UMaterialInstanceDynamic* Material = Body->CreateDynamicMaterialInstance(SlotIndex))
		{
			Material->SetVectorParameterValue(UniformColorParameter, UniformColor);
		}
	}
}

const UCourierLookDefinition* AWeirdPackageCharacter::GetCourierLook() const
{
	return CourierLooks.IsValidIndex(AppliedCourierLook) ? CourierLooks[AppliedCourierLook].Get() : nullptr;
}

void AWeirdPackageCharacter::ApplyCourierLook(int32 LookIndex)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !CourierLooks.IsValidIndex(LookIndex) || LookIndex == AppliedCourierLook)
	{
		return;
	}
	if (!bCourierLookDefaultsSaved)
	{
		bCourierLookDefaultsSaved = true;
		DefaultBodyMesh = Body->GetSkeletalMeshAsset();
		DefaultFirstPersonArmsMesh = FirstPersonArmsMesh;
		DefaultCarryShoulderOffset = CarryShoulderOffset;
		DefaultCarryReach = CarryReach;
		DefaultCarryReachPivotForward = CarryReachPivotForward;
		DefaultCarryGripPullBack = CarryGripPullBack;
		DefaultCarryHoldDrop = CarryHoldDrop;
		DefaultBodyFrontProfile = BodyFrontProfile;
		if (const UCameraComponent* Camera = FindComponentByClass<UCameraComponent>())
		{
			DefaultCameraRelativeLocation = Camera->GetRelativeLocation();
		}
		DefaultBaseEyeHeight = BaseEyeHeight;
	}
	if (bRagdolling)
	{
		// Not mid-ragdoll (the bodies belong to the old physics asset). The wardrobe is used standing; a choice that
		// arrives while limp shows on the next ApplyCourierLook (next upgrade change or map).
		return;
	}
	const UCourierLookDefinition* Look = CourierLooks[LookIndex];
	AppliedCourierLook = LookIndex;
	USkeletalMesh* NewBody = Look && Look->Mesh ? Look->Mesh.Get() : DefaultBodyMesh.Get();
	FirstPersonArmsMesh = Look && Look->FirstPersonArmsMesh ? Look->FirstPersonArmsMesh.Get() : DefaultFirstPersonArmsMesh.Get();
	CarryShoulderOffset = Look ? Look->ShoulderPosition : DefaultCarryShoulderOffset;
	CarryReach = Look && Look->CarryReach > 0.0f ? Look->CarryReach : DefaultCarryReach;
	CarryReachPivotForward = Look && Look->CarryReachPivotForward > 0.0f ? Look->CarryReachPivotForward : DefaultCarryReachPivotForward;
	CarryGripPullBack = Look && Look->CarryGripPullBack > 0.0f ? Look->CarryGripPullBack : DefaultCarryGripPullBack;
	CarryHoldDrop = Look && Look->CarryHoldDrop > 0.0f ? Look->CarryHoldDrop : DefaultCarryHoldDrop;
	BodyFrontProfile = Look && Look->BodyFrontProfile.Num() > 1 ? Look->BodyFrontProfile : DefaultBodyFrontProfile;
	// The camera at this body's eyes (2026-12-21). BaseEyeHeight too: reach checks use GetPawnViewLocation. The carried
	// box hangs off the view point, so a lower camera also holds it lower. "-WPCameraHeight=-12" tries another offset.
	float CameraHeightOffset = Look ? Look->CameraHeightOffset : 0.0f;
	if (Look && Look->Mesh)
	{
		FParse::Value(FCommandLine::Get(), TEXT("WPCameraHeight="), CameraHeightOffset);
	}
	if (UCameraComponent* Camera = FindComponentByClass<UCameraComponent>())
	{
		Camera->SetRelativeLocation(DefaultCameraRelativeLocation + FVector(0.0f, 0.0f, CameraHeightOffset));
	}
	BaseEyeHeight = DefaultBaseEyeHeight + CameraHeightOffset;
	// Autotest trials without re-saving the look: "-WPCarryGripBack=15 -WPCarryHoldDrop=20 -WPCarryReach=45 -WPCarryPivot=40"
	// (every machine of the run gets the same command line). "-WPCarryA1Front" keeps A1's body front.
	if (Look && Look->Mesh)
	{
		const TCHAR* Cmd = FCommandLine::Get();
		FParse::Value(Cmd, TEXT("WPCarryGripBack="), CarryGripPullBack);
		FParse::Value(Cmd, TEXT("WPCarryHoldDrop="), CarryHoldDrop);
		FParse::Value(Cmd, TEXT("WPCarryReach="), CarryReach);
		FParse::Value(Cmd, TEXT("WPCarryPivot="), CarryReachPivotForward);
		if (FParse::Param(Cmd, TEXT("WPCarryA1Front")))
		{
			BodyFrontProfile = DefaultBodyFrontProfile;
		}
	}

	// A new body: the material overrides (the uniform tint) are per slot index, which differs per mesh, so they go;
	// ApplyShopLook puts the tint back on the new mesh's uniform slot. The AnimInstance restarts on the new skeleton and
	// reads this look's clips (UCourierAnimInstance::ApplyLookClips). Every look has its own mesh and skeleton, so the
	// same mesh means the same clips: no restart then (re-initialising the native graph would add its layers twice).
	Body->EmptyOverrideMaterials();
	if (NewBody && Body->GetSkeletalMeshAsset() != NewBody)
	{
		Body->SetSkeletalMeshAsset(NewBody);
	}

	if (FirstPersonArms && bFirstPersonArmsReady)
	{
		FirstPersonArms->SetRelativeLocation(FirstPersonShoulderOffset - FVector(0.0f, 0.0f, CarryShoulderOffset.Z * FirstPersonArmsScale));
		if (FirstPersonArmsMesh && FirstPersonArms->GetSkeletalMeshAsset() != FirstPersonArmsMesh)
		{
			FirstPersonArms->SetSkeletalMeshAsset(FirstPersonArmsMesh);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[CourierLook] %s -> %d %s"), *GetName(), LookIndex, Look ? *Look->GetName() : TEXT("-"));
}

bool AWeirdPackageCharacter::CanJumpInternal_Implementation() const
{
	return Super::CanJumpInternal_Implementation() && (!StatsComponent || StatsComponent->HasStaminaToJump());
}

void AWeirdPackageCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	if (HasAuthority() && StatsComponent)
	{
		StatsComponent->ConsumeJumpStamina();
	}
}

void AWeirdPackageCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	// Shop upgrades and heal kits bought earlier in this run (kept across map travel by the GameInstance).
	if (StatsComponent)
	{
		StatsComponent->LoadRunState();
	}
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
		const float SpeedMultiplier = StatsComponent ? StatsComponent->GetSpeedMultiplier() : 1.0f;
		const float CartMultiplier = IsValid(PushedCart) ? PushedCart->PushSpeedScale : 1.0f;
		MovementComponent->MaxWalkSpeed = (bIsSprinting ? SprintSpeed : WalkSpeed) * SpeedMultiplier * CartMultiplier;
	}
}

bool AWeirdPackageCharacter::IsPushingCart() const
{
	return IsValid(PushedCart);
}

void AWeirdPackageCharacter::SetPushedCart(ADeliveryHandCart* Cart)
{
	if (!HasAuthority() || PushedCart == Cart)
	{
		return;
	}
	ADeliveryHandCart* OldCart = PushedCart;
	PushedCart = Cart;
	OnRep_PushedCart(OldCart);
}

void AWeirdPackageCharacter::OnRep_PushedCart(ADeliveryHandCart* OldCart)
{
	ApplyMovementSpeed();
	if (IsLocallyControlled())
	{
		FocusedPackage = nullptr;
	}
}


void AWeirdPackageCharacter::ApplyFlashlightState()
{
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn, true);
	}
	if (bFlashlightSoundOn != bFlashlightOn)
	{
		bFlashlightSoundOn = bFlashlightOn;
		UGameSoundSet::Play(this, &UGameSoundSet::Flashlight, GetPawnViewLocation(), 1.0f, bFlashlightOn ? 1.0f : 0.9f);
	}

	BP_OnFlashlightStateChanged(bFlashlightOn);
}

void AWeirdPackageCharacter::UpdateFootstepSounds()
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCourierAnimInstance* Anim = GetMesh() ? Cast<UCourierAnimInstance>(GetMesh()->GetAnimInstance()) : nullptr;
	const UGameSoundSet* Sounds = UGameSoundSet::Get(this);
	if (!Movement || !Anim || !Sounds)
	{
		return;
	}
	const int32 GaitStep = FMath::FloorToInt32(Anim->GaitCycles * 2.0f);
	const bool bStepped = GaitStep != LastGaitStep;
	LastGaitStep = GaitStep;
	// Limp, or riding the truck: no feet on the ground.
	if (bRagdolling || GetAttachParentActor())
	{
		FallSpeed = 0.0f;
		return;
	}
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float OwnScale = IsLocallyControlled() ? Sounds->OwnFootstepScale : 1.0f;
	if (Movement->IsFalling())
	{
		FallSpeed = FMath::Max(FallSpeed, -GetVelocity().Z);
		return;
	}
	// Looked up only when a foot comes down. Traced here because other people's characters do not keep CurrentFloor up to date.
	const auto StepSound = [this, Sounds, &Feet]() -> const FGameSound&
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FootstepFloor), false, this);
		Params.AddIgnoredActor(GetHeldPackage());
		FHitResult Hit;
		GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Feet - FVector(0.0f, 0.0f, 30.0f), ECC_Pawn, Params);
		return Sounds->FootstepOn(Hit.GetComponent());
	};
	if (FallSpeed > 150.0f)
	{
		UGameSoundSet::Play(this, StepSound(), Feet, OwnScale * FMath::GetMappedRangeValueClamped(FVector2f(150.0f, 700.0f), FVector2f(0.8f, 1.6f), FallSpeed), 0.85f);
		LastFootstepTime = GetWorld()->GetTimeSeconds();
	}
	else if (bStepped && Movement->IsMovingOnGround() && GetVelocity().Size2D() > 40.0f
		&& GetWorld()->GetTimeSeconds() - LastFootstepTime >= Sounds->MinFootstepGap)
	{
		LastFootstepTime = GetWorld()->GetTimeSeconds();
		const float Run = FMath::GetRangePct(WalkSpeed, FMath::Max(SprintSpeed, WalkSpeed + 1.0f), static_cast<float>(GetVelocity().Size2D()));
		UGameSoundSet::Play(this, StepSound(), Feet, OwnScale * FMath::Lerp(Sounds->WalkFootstepScale, 1.0f, FMath::Clamp(Run, 0.0f, 1.0f)));
	}
	FallSpeed = 0.0f;
}

void AWeirdPackageCharacter::ThrowHeldPackage(const FVector& ThrowDirection)
{
	if (!HasAuthority() || !HasHeldPackage() || ThrowWindupTime >= 0.0f)
	{
		return;
	}

	// The box goes up over the head with the arms, then forward, and leaves the hands at the release moment.
	PendingThrowDirection = ThrowDirection.GetSafeNormal();
	if (PendingThrowDirection.IsNearlyZero())
	{
		PendingThrowDirection = GetActorForwardVector();
	}
	ThrowWindupTime = 0.0f;
	PlayCourierAction(ECourierAction::Throw);
	GetWorldTimerManager().SetTimer(ThrowReleaseTimerHandle, this, &AWeirdPackageCharacter::ReleaseThrow, ThrowReleaseTime, false);
}

void AWeirdPackageCharacter::ReleaseThrow()
{
	ThrowWindupTime = -1.0f;
	if (!HasAuthority() || !HasHeldPackage() || (HealthComponent && HealthComponent->bIsDowned))
	{
		return;
	}

	UPrimitiveComponent* ThrownComponent = NetworkHeldComponent;
	ReleaseHeldPackage();
	if (ADeliveryPackage* Thrown = IsValid(ThrownComponent) ? Cast<ADeliveryPackage>(ThrownComponent->GetOwner()) : nullptr)
	{
		Thrown->MarkThrownBy(this, PendingThrowDirection);
	}
	if (IsValid(ThrownComponent) && ThrownComponent->IsSimulatingPhysics())
	{
		// The swing itself adds no speed: the box leaves with the carrier's motion plus the throw, as before.
		ThrownComponent->SetPhysicsLinearVelocity(GetVelocity());
		/** Bigger boxes fly shorter. */
		const ADeliveryPackage* ThrownPackage = Cast<ADeliveryPackage>(ThrownComponent->GetOwner());
		const float ThrowScale = ThrownPackage ? ThrownPackage->GetThrowScale() : 1.0f;
		ThrownComponent->AddImpulse(PendingThrowDirection * PackageThrowImpulse * ThrowScale, NAME_None, true);
	}
}

FVector AWeirdPackageCharacter::GetThrowWindupOffset() const
{
	if (ThrowWindupTime < 0.0f)
	{
		return FVector::ZeroVector;
	}
	const float Windup = FMath::Max(ThrowWindupDuration, 0.01f);
	const float Release = FMath::Max(ThrowReleaseTime, Windup + 0.01f);
	FVector Local;
	if (ThrowWindupTime <= Windup)
	{
		Local = FMath::InterpEaseInOut(FVector::ZeroVector, ThrowWindupOffset, ThrowWindupTime / Windup, 2.0f);
	}
	else
	{
		Local = FMath::InterpEaseIn(ThrowWindupOffset, ThrowReleaseOffset, FMath::Clamp((ThrowWindupTime - Windup) / (Release - Windup), 0.0f, 1.0f), 2.0f);
	}
	// Heavier boxes swing less far.
	const ADeliveryPackage* Package = IsValid(NetworkHeldComponent) ? Cast<ADeliveryPackage>(NetworkHeldComponent->GetOwner()) : nullptr;
	const float Reach = Package ? FMath::Lerp(0.5f, 1.0f, Package->GetThrowScale()) : 1.0f;
	return FRotator(0.0f, GetActorRotation().Yaw, 0.0f).RotateVector(Local * Reach);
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
	DOREPLIFETIME(AWeirdPackageCharacter, PushedCart);
}

void AWeirdPackageCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (bStopMovementOnLanding)
	{
		bStopMovementOnLanding = false;
		GetCharacterMovement()->DisableMovement();
	}
}

void AWeirdPackageCharacter::HandlePlayerDowned()
{
	// OnRep_Downed also fires when health is reset.
	if (!HealthComponent || !HealthComponent->bIsDowned)
	{
		return;
	}

	// Down for good: the body goes limp where it is, on every machine (OnDowned runs on the server and in OnRep).
	// The capsule then follows the body (StartCourierRagdoll), so movement is not switched off below.
	const bool bLimp = StartCourierRagdoll(0.0f, GetVelocity());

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

	// Downed in the air: keep falling to the ground first, so the capsule (and the camera) do not hang in the air.
	if (bLimp)
	{
	}
	else if (GetCharacterMovement()->IsFalling())
	{
		bStopMovementOnLanding = true;
	}
	else
	{
		GetCharacterMovement()->DisableMovement();
	}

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
