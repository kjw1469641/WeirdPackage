// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "DeliveryHandCart.generated.h"

class ADeliveryTruck;
class AWeirdPackageCharacter;
class UPhysicalMaterial;
class UStaticMeshComponent;

/**
 * Hand cart (손수레, 2026-12-01; 진우 picked: physics cart, bought in the 사내 매점, loaded into the truck to take
 * along, climbs stairs by itself, lost if left in the neighbourhood). A plastic platform trolley that one courier
 * pushes by the handle ([E] to take and let go, [좌클릭] to shove it away). Boxes simply sit on the deck as physics
 * bodies; a deck grip keeps them riding along unless the cart jolts.
 *
 * The cart is a single simulated body (deck, handle and wheel spheres). The server drives it toward a point in front
 * of its pusher, at the floor height found under that point, so it follows up ramps and stairs. Left at rest in a
 * truck's cargo area it docks: physics off, attached to the truck, and it travels with the truck between maps.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryHandCart : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ADeliveryHandCart();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnRep_ReplicatedMovement() override;
	virtual void OnRep_AttachmentReplication() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

	/** Server: take the handle. Fails if someone else is pushing or the character holds a box. */
	bool StartPushing(AWeirdPackageCharacter* Character);

	/** Server: let go. The cart rolls on at the speed it had and slows down (진우 2026-12-02: "속도 이어서 슉"). */
	void StopPushing();

	/** Server: docks into the truck at the current place (physics off, attached). */
	void DockInTruck(ADeliveryTruck* Truck);

	/** Server: undocks (physics on, detached). */
	void Undock();

	UFUNCTION(BlueprintPure, Category = "Hand Cart")
	AWeirdPackageCharacter* GetPusher() const { return Pusher; }

	UFUNCTION(BlueprintPure, Category = "Hand Cart")
	bool IsDocked() const;

	ADeliveryTruck* GetDockedTruck() const { return DockedTruck; }

	/** World transforms of the two hand grips on the handle's top bar (left first, as seen by the pusher). */
	bool GetHandleGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hand Cart")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Swivel casters (decoration; they turn toward the direction of travel) with their wheels (spin). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hand Cart")
	TArray<TObjectPtr<UStaticMeshComponent>> Casters;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hand Cart")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	/** Walking speed of the pusher while pushing (sprint is still allowed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.1"))
	float PushSpeedScale = 0.9f;

	/** Gap between the pusher's capsule and the handle grips (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hand Cart|Push")
	float HandleReach = 28.0f;

protected:
	virtual void BeginPlay() override;

	/**
	 * Client whose own player is pushing (2026-12-27): it drives its copy itself, exactly like the server does, and leaves
	 * the server's positions out unless they differ by more than LocalPushMaxError. Without it the cart trailed by the
	 * whole round trip, the player walked into it and was thrown back.
	 */
	void UpdateLocalPush(float DeltaSeconds);
	void SetLocalPush(bool bPushing);

	/** Server, and the pushing client: pulls the cart toward the point in front of its pusher. */
	void DrivePushed(float DeltaSeconds);

	/** Server, and the pushing client: boxes on the deck ride along (friction substitute; the cart body itself is slippery so it rolls). */
	void GripCargo(float DeltaSeconds);

	/** Server: a cart let go while moving rolls on in a straight line, slowing by CoastDeceleration. */
	void UpdateCoasting(float DeltaSeconds);

	/** Server: a cart left at rest inside a truck's cargo area docks there. */
	void UpdateDocking(float DeltaSeconds);

	/** All machines: casters turn toward the motion, wheels spin. */
	void AnimateWheels(float DeltaSeconds);

	/** Floor height under a point (ignoring carts, boxes and characters), or false. */
	bool FindFloorZ(const FVector& Point, double StartZ, double& OutZ) const;

	void ApplyPushedCollision(bool bPushed);

	UFUNCTION()
	void OnRep_Pusher(AWeirdPackageCharacter* OldPusher);

	UFUNCTION()
	void OnRep_DockedTruck();

	UPROPERTY(ReplicatedUsing = OnRep_Pusher, BlueprintReadOnly, Category = "Hand Cart")
	TObjectPtr<AWeirdPackageCharacter> Pusher;

	UPROPERTY(ReplicatedUsing = OnRep_DockedTruck, BlueprintReadOnly, Category = "Hand Cart")
	TObjectPtr<ADeliveryTruck> DockedTruck;

	/** Mass of the empty cart (kg). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Physics", meta = (ClampMin = "1.0"))
	float CartMass = 25.0f;

	/** How fast the cart closes the gap to its place in front of the pusher (1/s). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.1"))
	float FollowRate = 8.0f;

	/** Sideways and forward acceleration limit while pushed (cm/s^2). Above CargoGripAcceleration the boxes on top slide. */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.0"))
	float MaxPushAcceleration = 1100.0f;

	/** Up and down acceleration limit while pushed: above gravity, so the cart is lifted up a stair (cm/s^2). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.0"))
	float MaxLiftAcceleration = 3200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.0"))
	float MaxPushSpeed = 1100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.1"))
	float TurnRate = 9.0f;

	/**
	 * How fast the cart's place swings round the pusher after a turn (degrees/s), so it comes round on an arc instead of
	 * straight through the body (2026-12-03, a 180-degree turn left the cart behind). Above ~150 the arc needs more
	 * than MaxPushAcceleration and the cart cuts inside it, into the pusher.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "1.0"))
	float SwingRate = 150.0f;

	/** The cart may lean this far (ramps, stairs) before the drive straightens it (degrees). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.0"))
	float MaxLean = 14.0f;

	/** The cart stuck this far behind its place for SnagTime seconds slips out of the hands (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.0"))
	float SnagDistance = 120.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "0.0"))
	float SnagTime = 0.75f;

	/** Pushing client: a server position this far from its own copy is taken over at once (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Push", meta = (ClampMin = "1.0"))
	float LocalPushMaxError = 160.0f;

	/**
	 * Deck grip: how fast boxes on the deck match its motion (1/s) and the acceleration it may give them (cm/s^2). High,
	 * so only a hard push slides them: at 10 heavy boxes slid back against the handle and held the cart up (2026-12-27).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Cargo", meta = (ClampMin = "0.0"))
	float CargoGripRate = 60.0f;

	/** The deck also turns the boxes with it (rad/s^2); without it they kept their heading and jammed in the handle. */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Cargo", meta = (ClampMin = "0.0"))
	float CargoGripTurnAcceleration = 40.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Cargo", meta = (ClampMin = "0.0"))
	float CargoGripAcceleration = 1600.0f;

	/** A cart let go while moving rolls on and loses this much speed per second (cm/s^2): 270 cm/s rolls about 2.3 m. */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Physics", meta = (ClampMin = "1.0"))
	float CoastDeceleration = 160.0f;

	/** A free cart slower than this in a truck's cargo area for DockDelay seconds docks (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Truck", meta = (ClampMin = "0.0"))
	float DockSpeed = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hand Cart|Truck", meta = (ClampMin = "0.0"))
	float DockDelay = 0.6f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> SlipperyMaterial;

	/** While pushed: nearly no friction, whatever the load (the wheels roll; the drive alone sets the speed). */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> RollingMaterial;

	/** What DrivePushed adds to the body's velocity and spin this frame; the boxes on the deck get the same. */
	FVector DriveChange = FVector::ZeroVector;
	FVector DriveSpinChange = FVector::ZeroVector;
	bool bLocalPush = false;
	/** Boxes on the deck this client moves along with its own copy of the cart. */
	TSet<TWeakObjectPtr<class ADeliveryPackage>> LocalRiders;
	bool bCoasting = false;
	float CoastSpeed = 0.0f;
	FVector CoastDirection = FVector::ZeroVector;
	float SnagTimer = 0.0f;
	/** Direction from the pusher to the cart's place (server); chases the pusher's yaw at SwingRate. */
	float SwingYaw = 0.0f;
	float DockTimer = 0.0f;
	float WheelSpin = 0.0f;
	TArray<float> CasterYaw;
	FVector LastLocation = FVector::ZeroVector;
	bool bHasLastLocation = false;
};
