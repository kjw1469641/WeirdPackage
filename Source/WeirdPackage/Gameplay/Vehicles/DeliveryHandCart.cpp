// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryHandCart.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsReplicationInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

#define LOCTEXT_NAMESPACE "DeliveryHandCart"

namespace HandCart
{
	// Sizes of SourceArt/hand_cart/build_hand_cart.py (cm, cart space: +X away from the handle, origin on the ground
	// under the deck centre).
	constexpr float DeckTop = 21.0f;
	constexpr float DeckHalfLength = 60.0f;
	constexpr float DeckHalfWidth = 40.0f;
	constexpr float WheelX = 48.0f;
	constexpr float WheelY = 30.0f;
	constexpr float CasterTop = 17.0f;   // swivel plate under the deck
	constexpr float CasterTrail = 3.0f;  // the wheel axle trails the swivel axis
	constexpr float CasterDrop = 10.0f;  // swivel plate to axle
	constexpr float WheelRadius = 7.0f;
	// Floor looked at just past the deck's front edge, and how much higher than the cart a floor may be and still count
	// (a stair step or a ramp's lower edge, not a table or a windowsill).
	constexpr float LookAhead = DeckHalfLength + 12.0f;
	constexpr float MaxStepUp = 45.0f;
	// Hand grips on the handle's top bar.
	const FVector GripLocal(-66.0f, 22.0f, 99.0f);
}

ADeliveryHandCart::ADeliveryHandCart()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = true;
	SetReplicatingMovement(true);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/Vehicles/HandCart/SM_HandCart_Body.SM_HandCart_Body"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CasterMesh(TEXT("/Game/Vehicles/HandCart/SM_HandCart_Caster.SM_HandCart_Caster"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WheelMesh(TEXT("/Game/Vehicles/HandCart/SM_HandCart_Wheel.SM_HandCart_Wheel"));
	if (BodyMesh.Succeeded())
	{
		Body->SetStaticMesh(BodyMesh.Object);
	}
	// PhysicsActor: blocks the interaction ray (Visibility), characters and boxes.
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetSimulatePhysics(true);
	Body->SetCanEverAffectNavigation(false);

	const FVector2D Corners[] = { { -1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f } };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UStaticMeshComponent* Caster = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Caster%d"), Index));
		Caster->SetupAttachment(Body);
		Caster->SetRelativeLocation(FVector(Corners[Index].X * HandCart::WheelX + HandCart::CasterTrail, Corners[Index].Y * HandCart::WheelY, HandCart::CasterTop));
		Caster->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Caster->SetCanEverAffectNavigation(false);
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), Index));
		Wheel->SetupAttachment(Caster);
		Wheel->SetRelativeLocation(FVector(-HandCart::CasterTrail, 0.0f, -HandCart::CasterDrop));
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheel->SetCanEverAffectNavigation(false);
		if (CasterMesh.Succeeded())
		{
			Caster->SetStaticMesh(CasterMesh.Object);
		}
		if (WheelMesh.Succeeded())
		{
			Wheel->SetStaticMesh(WheelMesh.Object);
		}
		Casters.Add(Caster);
		Wheels.Add(Wheel);
	}
}

void ADeliveryHandCart::BeginPlay()
{
	Super::BeginPlay();
	// Not in the constructor: GEngine (default physical material) is not ready during CDO construction.
	Body->SetMassOverrideInKg(NAME_None, CartMass, true);
	// Weight low in the deck, so a cart on a stair or a ramp does not tip over its handle.
	Body->SetCenterOfMass(FVector(0.0f, 0.0f, -10.0f));
	// The body itself is slippery (casters roll); the boxes on top are held by GripCargo instead of friction.
	SlipperyMaterial = NewObject<UPhysicalMaterial>(this, TEXT("HandCartSlippery"));
	SlipperyMaterial->Friction = 0.12f;
	SlipperyMaterial->StaticFriction = 0.12f;
	SlipperyMaterial->FrictionCombineMode = EFrictionCombineMode::Min;
	SlipperyMaterial->bOverrideFrictionCombineMode = true;
	SlipperyMaterial->Restitution = 0.05f;
	RollingMaterial = DuplicateObject<UPhysicalMaterial>(SlipperyMaterial, this, TEXT("HandCartRolling"));
	RollingMaterial->Friction = 0.01f;
	RollingMaterial->StaticFriction = 0.01f;
	Body->SetPhysMaterialOverride(SlipperyMaterial);
	Body->SetAngularDamping(1.5f);
	ApplyPushedCollision(false);
	CasterYaw.Init(0.0f, Casters.Num());
}

void ADeliveryHandCart::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADeliveryHandCart, Pusher);
	DOREPLIFETIME(ADeliveryHandCart, DockedTruck);
}

void ADeliveryHandCart::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	DriveChange = FVector::ZeroVector;
	DriveSpinChange = FVector::ZeroVector;
	if (HasAuthority() && DeltaSeconds > 0.0f)
	{
		// Let go when the pusher falls over, goes down, picks up a box or sits down in the truck.
		if (Pusher && (!IsValid(Pusher) || Pusher->IsRagdolling() || Pusher->HasHeldPackage() || Pusher->PushedCart != this
			|| Pusher->GetAttachParentActor() || (Pusher->HealthComponent && Pusher->HealthComponent->bIsDowned)))
		{
			StopPushing();
		}
		if (Pusher)
		{
			DrivePushed(DeltaSeconds);
		}
		if (!IsDocked())
		{
			UpdateCoasting(DeltaSeconds);
			GripCargo(DeltaSeconds);
			UpdateDocking(DeltaSeconds);
		}
	}
	else if (!HasAuthority() && DeltaSeconds > 0.0f)
	{
		UpdateLocalPush(DeltaSeconds);
	}
	AnimateWheels(DeltaSeconds);
}

void ADeliveryHandCart::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetLocalPush(false);
	Super::EndPlay(EndPlayReason);
}

void ADeliveryHandCart::UpdateLocalPush(float DeltaSeconds)
{
	SetLocalPush(IsValid(Pusher) && Pusher->IsLocallyControlled() && !Pusher->IsRagdolling() && !IsDocked() && Body->IsSimulatingPhysics());
	if (bLocalPush)
	{
		DrivePushed(DeltaSeconds);
		GripCargo(DeltaSeconds);
	}
}

void ADeliveryHandCart::SetLocalPush(bool bPushing)
{
	if (bLocalPush == bPushing || HasAuthority())
	{
		return;
	}
	bLocalPush = bPushing;
	Body->SetPhysMaterialOverride(bPushing ? RollingMaterial : SlipperyMaterial);
	if (!bPushing)
	{
		for (const TWeakObjectPtr<ADeliveryPackage>& Rider : LocalRiders)
		{
			if (Rider.IsValid())
			{
				Rider->SetLocalCartRide(false);
			}
		}
		LocalRiders.Reset();
		if (!IsActorBeingDestroyed() && !IsDocked())
		{
			// Take the server's state again.
			OnRep_ReplicatedMovement();
		}
		return;
	}
	SnagTimer = 0.0f;
	SwingYaw = (GetActorLocation() - Pusher->GetActorLocation()).Rotation().Yaw;
	// Physics replication keeps pulling toward the last server state it was given: drop that target.
	FPhysScene* Scene = GetWorld() ? GetWorld()->GetPhysicsScene() : nullptr;
	if (IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr)
	{
		Replication->RemoveReplicatedTarget(Body);
	}
}

void ADeliveryHandCart::OnRep_ReplicatedMovement()
{
	if (!bLocalPush || !Body)
	{
		Super::OnRep_ReplicatedMovement();
		return;
	}
	const FRepMovement& Server = GetReplicatedMovement();
	const FVector ServerLocation = FRepMovement::RebaseOntoLocalOrigin(Server.Location, this);
	if (FVector::DistSquared(ServerLocation, Body->GetComponentLocation()) > FMath::Square(LocalPushMaxError))
	{
		// Something held it on the server only: start again from there.
		Body->SetWorldLocationAndRotation(ServerLocation, Server.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(Server.LinearVelocity);
		Body->SetPhysicsAngularVelocityInDegrees(Server.AngularVelocity);
	}
}

void ADeliveryHandCart::OnRep_AttachmentReplication()
{
	// A simulated body does not stay attached: physics off first, whichever of the two arrives first.
	if (GetAttachmentReplication().AttachParent && Body->IsSimulatingPhysics())
	{
		Body->SetSimulatePhysics(false);
	}
	Super::OnRep_AttachmentReplication();
}

bool ADeliveryHandCart::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (!IsValid(InteractingCharacter))
	{
		return false;
	}
	if (Pusher)
	{
		return Pusher == InteractingCharacter;
	}
	if (InteractingCharacter->HasHeldPackage() || IsValid(InteractingCharacter->PushedCart))
	{
		return false;
	}
	// Taken from the handle side, facing roughly the way the cart points, so it does not swing around on grabbing.
	const FTransform& CartTransform = Body->GetComponentTransform();
	const FVector Local = CartTransform.InverseTransformPosition(InteractingCharacter->GetActorLocation());
	const FVector CartForward = FVector(CartTransform.GetUnitAxis(EAxis::X).GetSafeNormal2D());
	const FVector ViewForward = FRotator(0.0f, InteractingCharacter->GetControlRotation().Yaw, 0.0f).Vector();
	return Local.X < -HandCart::DeckHalfLength + 10.0f && FVector::DotProduct(CartForward, ViewForward) > 0.25f;
}

FText ADeliveryHandCart::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (Pusher && Pusher == InteractingCharacter)
	{
		return LOCTEXT("PushingPrompt", "손수레 놓기 [E]");
	}
	return LOCTEXT("TakePrompt", "손수레 밀기 [E]");
}

void ADeliveryHandCart::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !IsValid(InteractingCharacter))
	{
		return;
	}
	if (Pusher == InteractingCharacter)
	{
		StopPushing();
		return;
	}
	if (IInteractable::Execute_CanInteract(this, InteractingCharacter))
	{
		StartPushing(InteractingCharacter);
	}
}

bool ADeliveryHandCart::StartPushing(AWeirdPackageCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character) || (Pusher && Pusher != Character) || Character->HasHeldPackage()
		|| (IsValid(Character->PushedCart) && Character->PushedCart != this))
	{
		return false;
	}
	Undock();
	AWeirdPackageCharacter* OldPusher = Pusher;
	Pusher = Character;
	SnagTimer = 0.0f;
	// The cart's place starts where the cart is and swings round to the front.
	SwingYaw = (GetActorLocation() - Character->GetActorLocation()).Rotation().Yaw;
	Character->SetPushedCart(this);
	ApplyPushedCollision(true);
	OnRep_Pusher(OldPusher);
	ForceNetUpdate();
	UE_LOG(LogTemp, Display, TEXT("[HandCart] %s pushed by %s"), *GetName(), *GetNameSafe(Character));
	return true;
}

void ADeliveryHandCart::StopPushing()
{
	if (!HasAuthority() || !Pusher)
	{
		return;
	}
	AWeirdPackageCharacter* OldPusher = Pusher;
	Pusher = nullptr;
	if (IsValid(OldPusher) && OldPusher->PushedCart == this)
	{
		OldPusher->SetPushedCart(nullptr);
	}
	ApplyPushedCollision(false);
	OnRep_Pusher(OldPusher);
	ForceNetUpdate();
	UE_LOG(LogTemp, Display, TEXT("[HandCart] %s let go by %s"), *GetName(), *GetNameSafe(OldPusher));
}

void ADeliveryHandCart::UpdateCoasting(float DeltaSeconds)
{
	if (!bCoasting || Pusher || IsDocked() || !Body->IsSimulatingPhysics())
	{
		bCoasting = false;
		return;
	}
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const FVector Flat(Velocity.X, Velocity.Y, 0.0f);
	const float Actual = Flat.Size();
	float Speed = CoastSpeed - CoastDeceleration * DeltaSeconds;
	// Hit something (a wall, a box, a leg): it keeps only what the hit left it.
	if (Actual < Speed * 0.7f)
	{
		Speed = Actual;
	}
	if (Speed <= 5.0f)
	{
		bCoasting = false;
		Body->SetPhysicsLinearVelocity(FVector(0.0f, 0.0f, Velocity.Z));
		return;
	}
	if (Actual > 1.0f)
	{
		CoastDirection = Flat / Actual;
	}
	CoastSpeed = Speed;
	// The wheels roll: only CoastDeceleration slows it, whatever the floor's friction would do to a sliding body.
	Body->SetPhysicsLinearVelocity(CoastDirection * Speed + FVector(0.0f, 0.0f, Velocity.Z));
}

void ADeliveryHandCart::ApplyPushedCollision(bool bPushed)
{
	// The body slides on its wheels: with 80 kg on the deck the floor's friction took half of MaxPushAcceleration and the
	// loaded cart did not come round in a turn (2026-12-27).
	Body->SetPhysMaterialOverride(bPushed ? RollingMaterial : SlipperyMaterial);
	// Pushed, the drive sets the speed; let go, it rolls on at that speed and slows down (UpdateCoasting).
	Body->SetLinearDamping(0.0f);
	if (!bPushed && Body->IsSimulatingPhysics())
	{
		const FVector Velocity = Body->GetPhysicsLinearVelocity();
		CoastSpeed = FVector(Velocity.X, Velocity.Y, 0.0f).Size();
		CoastDirection = FVector(Velocity.X, Velocity.Y, 0.0f).GetSafeNormal();
		bCoasting = CoastSpeed > 5.0f;
	}
	else
	{
		bCoasting = false;
	}
}

void ADeliveryHandCart::OnRep_Pusher(AWeirdPackageCharacter* OldPusher)
{
	if (IsValid(OldPusher))
	{
		OldPusher->ApplyMovementSpeed();
	}
	if (IsValid(Pusher))
	{
		Pusher->ApplyMovementSpeed();
	}
}

void ADeliveryHandCart::DockInTruck(ADeliveryTruck* Truck)
{
	if (!HasAuthority() || !IsValid(Truck) || !Truck->GetMesh())
	{
		return;
	}
	StopPushing();
	Body->SetSimulatePhysics(false);
	// Riding along: the truck body does not push against a cart standing in it.
	Body->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	AttachToComponent(Truck->GetMesh(), FAttachmentTransformRules(EAttachmentRule::KeepWorld, false));
	DockedTruck = Truck;
	DockTimer = 0.0f;
	ForceNetUpdate();
	UE_LOG(LogTemp, Display, TEXT("[HandCart] %s docked in %s at %s"), *GetName(), *Truck->GetName(),
		*GetActorTransform().GetRelativeTransform(Truck->GetActorTransform()).GetLocation().ToCompactString());
}

void ADeliveryHandCart::Undock()
{
	if (!HasAuthority() || !IsDocked())
	{
		return;
	}
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	DockedTruck = nullptr;
	OnRep_DockedTruck();
	ForceNetUpdate();
}

void ADeliveryHandCart::OnRep_DockedTruck()
{
	const bool bDocked = IsValid(DockedTruck);
	Body->SetCollisionResponseToChannel(ECC_Vehicle, bDocked ? ECR_Ignore : ECR_Block);
	if (Body->IsSimulatingPhysics() == bDocked)
	{
		Body->SetSimulatePhysics(!bDocked);
	}
	if (!bDocked)
	{
		Body->WakeAllRigidBodies();
	}
	else if (!HasAuthority() && GetAttachmentReplication().AttachParent)
	{
		// The attachment may have come while the body still simulated and been dropped: on this machine the cart then
		// stayed where it was while the truck drove off (2026-12-27).
		OnRep_AttachmentReplication();
	}
}

bool ADeliveryHandCart::IsDocked() const
{
	return IsValid(DockedTruck);
}

bool ADeliveryHandCart::GetHandleGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip) const
{
	if (!Body)
	{
		return false;
	}
	const FTransform& CartTransform = Body->GetComponentTransform();
	// The pusher stands behind the handle facing +X, so the grip on its left is at -Y.
	LeftGrip = FTransform(CartTransform.GetRotation(), CartTransform.TransformPosition(FVector(HandCart::GripLocal.X, -HandCart::GripLocal.Y, HandCart::GripLocal.Z)));
	RightGrip = FTransform(CartTransform.GetRotation(), CartTransform.TransformPosition(HandCart::GripLocal));
	return true;
}

bool ADeliveryHandCart::FindFloorZ(const FVector& Point, double StartZ, double& OutZ) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HandCartFloor), false, this);
	if (Pusher)
	{
		Params.AddIgnoredActor(Pusher);
	}
	const FVector Start(Point.X, Point.Y, StartZ);
	const FVector End(Point.X, Point.Y, StartZ - 400.0);
	// Boxes, carts and characters are not floor: skip them and look again below.
	for (int32 Attempt = 0; Attempt < 6; ++Attempt)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			return false;
		}
		// Started inside a wall (the cart's place runs into one when it is pushed up against it): that is no floor. Read
		// as one, it lifted the cart to the trace's start, 1.3 m up, and it flipped over (2026-12-03 -WPCartStairShot).
		if (Hit.bStartPenetrating)
		{
			return false;
		}
		const AActor* HitActor = Hit.GetActor();
		const UPrimitiveComponent* HitComponent = Hit.GetComponent();
		// The truck is a (vehicle) pawn, but its deployed ramp, the deck and the cargo floor are floor. Without this the
		// cart only got up the ramp when its wheels happened to roll over the ramp's lower edge (2026-12-03 -WPCartShot).
		const ADeliveryTruck* Truck = Cast<ADeliveryTruck>(HitActor);
		const bool bTruckFloor = Truck && HitComponent && (HitComponent == Truck->CargoRampCollision || HitComponent == Truck->CargoDeckCollision
			|| Truck->IsInCargoArea(Hit.ImpactPoint));
		if (HitActor && !bTruckFloor && (HitActor->IsA<ADeliveryPackage>() || HitActor->IsA<ADeliveryHandCart>() || HitActor->IsA<APawn>()
			|| (HitComponent && HitComponent->IsSimulatingPhysics())))
		{
			Params.AddIgnoredActor(HitActor);
			continue;
		}
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void ADeliveryHandCart::DrivePushed(float DeltaSeconds)
{
	if (!Body->IsSimulatingPhysics() || !Pusher->GetCapsuleComponent())
	{
		return;
	}
	const UCapsuleComponent* Capsule = Pusher->GetCapsuleComponent();
	// The cart's place in front of the pusher comes round on an arc after a turn (SwingRate).
	SwingYaw = FMath::FixedTurn(SwingYaw, Pusher->GetActorRotation().Yaw, SwingRate * DeltaSeconds);
	const float Yaw = SwingYaw;
	const FVector Forward = FRotator(0.0f, Yaw, 0.0f).Vector();
	const FVector Feet = Pusher->GetActorLocation() - FVector(0.0f, 0.0f, Capsule->GetScaledCapsuleHalfHeight());
	FVector Target = Feet + Forward * (Capsule->GetScaledCapsuleRadius() + HandleReach - HandCart::GripLocal.X);

	// Height: the highest floor under the back wheels, the middle and the front wheels, so the cart settles down a stair
	// as its wheels leave each step. Climbing also looks just past the deck's front edge: the edge reached a step's riser
	// (or the truck ramp's lower end) and stopped there before the front wheels were over it, so the cart never rose
	// (2026-12-03 -WPCartShot / -WPCartStairShot). Floor more than a step above the cart is a table, a sill or the far
	// side of a wall, not a way up. The cart also looks just past itself the way it is moving: swung round after a turn
	// it went sideways up a stair, into risers its front never faced (2026-12-03 half-turn stair).
	const FVector CartAt = Body->GetComponentLocation();
	const double CartZ = CartAt.Z;
	double FloorZ = -UE_BIG_NUMBER;
	bool bFoundFloor = false;
	const auto Sample = [&](const FVector& Point)
	{
		double Z;
		if (FindFloorZ(Point, Feet.Z + 130.0, Z))
		{
			bFoundFloor = true;
			if (Z <= CartZ + HandCart::MaxStepUp)
			{
				FloorZ = FMath::Max(FloorZ, Z);
			}
		}
	};
	for (const float Along : { -HandCart::WheelX, 0.0f, HandCart::WheelX, HandCart::LookAhead })
	{
		Sample(Target + Forward * Along);
	}
	const FVector ToPlace = FVector(Target.X - CartAt.X, Target.Y - CartAt.Y, 0.0);
	if (ToPlace.SizeSquared() > 25.0)
	{
		Sample(CartAt + ToPlace.GetSafeNormal() * HandCart::LookAhead);
	}
	// No floor at all (a hole): the pusher's feet. Floor only out of reach: stay at this height until a step comes.
	Target.Z = FloorZ > -UE_BIG_NUMBER ? FMath::Clamp(FloorZ, Feet.Z - 160.0, Feet.Z + 160.0) : (bFoundFloor ? CartZ : Feet.Z);

	const FVector Location = CartAt;
	const float Rate = FMath::Min(FollowRate, 1.0f / DeltaSeconds);
	FVector PusherVelocity = FVector(Pusher->GetVelocity().X, Pusher->GetVelocity().Y, 0.0f);
	const UCharacterMovementComponent* Movement = Pusher->GetCharacterMovement();
	if (Movement && FVector::DotProduct(Target - Location, Forward) > 5.0)
	{
		// Closer than its place: the pusher may be walking into it and be slowed by it, so go by the speed they want.
		// By their real speed the two crawled on together, and a guest was thrown forward again and again (2026-12-27).
		const FVector Wanted = FVector(Movement->GetCurrentAcceleration()).GetSafeNormal2D() * Movement->GetMaxSpeed();
		if (Wanted.SizeSquared() > PusherVelocity.SizeSquared())
		{
			PusherVelocity = Wanted;
		}
	}
	const FVector Desired = ((Target - Location) * Rate + PusherVelocity).GetClampedToMaxSize(MaxPushSpeed);
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const FVector Delta = Desired - Velocity;
	FVector Change = FVector(Delta.X, Delta.Y, 0.0f).GetClampedToMaxSize(MaxPushAcceleration * DeltaSeconds);
	// Up only while the floor ahead is higher (a step, a ramp); going down, gravity does it.
	if (Target.Z > Location.Z + 1.0)
	{
		Change.Z = FMath::Clamp<double>(Delta.Z, -MaxLiftAcceleration * DeltaSeconds, MaxLiftAcceleration * DeltaSeconds);
	}
	Body->AddImpulse(Change, NAME_None, true);
	DriveChange = Change;

	// Facing the pusher's way; leaning with the ground up to MaxLean, straightened beyond that.
	const FRotator Current = Body->GetComponentRotation();
	const FRotator TargetRotation(FMath::Clamp(Current.Pitch, -MaxLean, MaxLean), Yaw, FMath::Clamp(Current.Roll, -MaxLean, MaxLean));
	FQuat Turn = TargetRotation.Quaternion() * Body->GetComponentQuat().Inverse();
	Turn.EnforceShortestArcWith(FQuat::Identity);
	FVector Axis;
	float Angle;
	Turn.ToAxisAndAngle(Axis, Angle);
	const FVector DesiredSpin = (Axis * Angle * FMath::Min(TurnRate, 1.0f / DeltaSeconds)).GetClampedToMaxSize(4.0f * UE_PI);
	DriveSpinChange = (DesiredSpin - Body->GetPhysicsAngularVelocityInRadians()).GetClampedToMaxSize(40.0f * DeltaSeconds);
	Body->AddAngularImpulseInRadians(DriveSpinChange, NAME_None, true);

	// Stuck (a doorframe, a kerb) while the pusher walks on: it slips out of the hands.
	// Not while it is still swinging round after a turn: its place then runs ahead of it on the arc as the pusher walks on,
	// and it was let go half way round (2026-12-03 half-turn stair).
	const bool bSwinging = FMath::Abs(FMath::FindDeltaAngleDegrees(SwingYaw, Pusher->GetActorRotation().Yaw)) > 10.0f;
	SnagTimer = !bSwinging && FVector::Dist2D(Target, Location) > SnagDistance ? SnagTimer + DeltaSeconds : 0.0f;
	if (SnagTimer > SnagTime && HasAuthority())
	{
		UE_LOG(LogTemp, Display, TEXT("[HandCart] %s snagged %.0f cm behind"), *GetName(), FVector::Dist2D(Target, Location));
		// What it is caught on, for the log: the cart's shape moved a little toward its place.
		if (UWorld* World = GetWorld())
		{
			TArray<FHitResult> Hits;
			FComponentQueryParams Params(SCENE_QUERY_STAT(HandCartSnag), this);
			Params.AddIgnoredActor(Pusher);
			const FVector Toward = (Target - Location).GetSafeNormal() * 25.0f;
			World->ComponentSweepMulti(Hits, Body, Location, Location + Toward, Body->GetComponentQuat(), Params);
			for (const FHitResult& Hit : Hits)
			{
				if (Hit.ImpactNormal.Z > 0.7)
				{
					continue; // the floor it stands on
				}
				UE_LOG(LogTemp, Display, TEXT("[HandCart]   caught on %s / %s at cart-local %s normal %s"),
					Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("-"), Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("-"),
					*Body->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint).ToCompactString(), *Hit.ImpactNormal.ToCompactString());
			}
		}
		StopPushing();
	}
}

void ADeliveryHandCart::GripCargo(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || !Body->IsSimulatingPhysics())
	{
		return;
	}
	// Everything resting in the space above the deck (a stack up to about 1.2 m).
	const FTransform& CartTransform = Body->GetComponentTransform();
	const FVector Center = CartTransform.TransformPosition(FVector(0.0f, 0.0f, HandCart::DeckTop + 62.0f));
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HandCartCargo), false, this);
	World->OverlapMultiByObjectType(Overlaps, Center, CartTransform.GetRotation(), Objects,
		FCollisionShape::MakeBox(FVector(HandCart::DeckHalfLength - 2.0f, HandCart::DeckHalfWidth - 2.0f, 60.0f)), Params);
	const float Blend = FMath::Min(CargoGripRate * DeltaSeconds, 1.0f);
	const FVector CartCenter = Body->GetCenterOfMass();
	const FVector CartVelocity = Body->GetPhysicsLinearVelocity() + DriveChange;
	const FVector CartSpin = Body->GetPhysicsAngularVelocityInRadians() + DriveSpinChange;
	TSet<UPrimitiveComponent*> Done;
	TSet<TWeakObjectPtr<ADeliveryPackage>> Riders;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		AActor* HitOwner = Overlap.GetActor();
		if (!Component || !HitOwner || Done.Contains(Component) || !Component->IsSimulatingPhysics() || HitOwner->IsA<APawn>()
			|| HitOwner->IsA<ADeliveryHandCart>())
		{
			continue;
		}
		Done.Add(Component);
		// A box in someone's hands is theirs.
		ADeliveryPackage* Package = Cast<ADeliveryPackage>(HitOwner);
		if (Package && IsValid(Package->HoldingCharacter))
		{
			continue;
		}
		if (bLocalPush)
		{
			// Other loose things keep following the server.
			if (!Package)
			{
				continue;
			}
			Riders.Add(Package);
			Package->SetLocalCartRide(true);
		}
		const FVector Relative = CartVelocity + FVector::CrossProduct(CartSpin, Component->GetCenterOfMass() - CartCenter) - Component->GetPhysicsLinearVelocity();
		const FVector Change = (FVector(Relative.X, Relative.Y, 0.0f) * Blend).GetClampedToMaxSize(CargoGripAcceleration * DeltaSeconds);
		if (!Change.IsNearlyZero(0.01))
		{
			Component->AddImpulse(Change, NAME_None, true);
		}
		const double Turn = FMath::Clamp((CartSpin.Z - Component->GetPhysicsAngularVelocityInRadians().Z) * Blend,
			-CargoGripTurnAcceleration * DeltaSeconds, CargoGripTurnAcceleration * DeltaSeconds);
		if (FMath::Abs(Turn) > 0.001)
		{
			Component->AddAngularImpulseInRadians(FVector(0.0, 0.0, Turn), NAME_None, true);
		}
	}
	if (bLocalPush)
	{
		for (const TWeakObjectPtr<ADeliveryPackage>& Rider : LocalRiders)
		{
			if (Rider.IsValid() && !Riders.Contains(Rider))
			{
				Rider->SetLocalCartRide(false);
			}
		}
		LocalRiders = MoveTemp(Riders);
	}
}

void ADeliveryHandCart::UpdateDocking(float DeltaSeconds)
{
	if (Pusher || !Body->IsSimulatingPhysics() || Body->GetPhysicsLinearVelocity().Size() > DockSpeed)
	{
		DockTimer = 0.0f;
		return;
	}
	for (TActorIterator<ADeliveryTruck> It(GetWorld()); It; ++It)
	{
		if (It->IsInCargoArea(GetActorLocation()))
		{
			DockTimer += DeltaSeconds;
			if (DockTimer >= DockDelay)
			{
				DockInTruck(*It);
			}
			return;
		}
	}
	DockTimer = 0.0f;
}

void ADeliveryHandCart::AnimateWheels(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}
	// From the actor's own motion: works the same on the server, clients and while docked in a moving truck.
	const FVector Location = GetActorLocation();
	const FVector Velocity = bHasLastLocation ? (Location - LastLocation) / DeltaSeconds : FVector::ZeroVector;
	LastLocation = Location;
	bHasLastLocation = true;
	if (IsDocked())
	{
		return;
	}
	const FTransform& CartTransform = Body->GetComponentTransform();
	const FVector LocalVelocity = CartTransform.InverseTransformVectorNoScale(Velocity);
	const float Speed = FVector(LocalVelocity.X, LocalVelocity.Y, 0.0f).Size();
	if (Speed < 5.0f)
	{
		return;
	}
	// Casters trail behind the motion: the swivel turns toward the direction of travel.
	const float TravelYaw = FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X));
	WheelSpin = FMath::Fmod(WheelSpin + FMath::RadiansToDegrees(Speed * DeltaSeconds / HandCart::WheelRadius), 360.0f);
	for (int32 Index = 0; Index < Casters.Num(); ++Index)
	{
		if (!CasterYaw.IsValidIndex(Index))
		{
			break;
		}
		const float Difference = FMath::FindDeltaAngleDegrees(CasterYaw[Index], TravelYaw);
		CasterYaw[Index] += Difference * FMath::Min(8.0f * DeltaSeconds, 1.0f);
		Casters[Index]->SetRelativeRotation(FRotator(0.0f, CasterYaw[Index], 0.0f));
		if (Wheels.IsValidIndex(Index))
		{
			Wheels[Index]->SetRelativeRotation(FRotator(-WheelSpin, 0.0f, 0.0f));
		}
	}
}

#undef LOCTEXT_NAMESPACE
