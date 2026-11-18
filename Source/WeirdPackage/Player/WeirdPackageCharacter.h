// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WeirdPackageCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
class UPhysicsHandleComponent;
class UPrimitiveComponent;
class USceneComponent;
class USpotLightComponent;
class UWidgetComponent;
class UPlayerHealthComponent;
class ADeliveryPackage;
class ADeliveryTruck;
class AController;
class UInteractionPromptWidget;
struct FDamageEvent;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHeldPackageInspectionChanged, ADeliveryPackage*, Package, bool, bIsInspecting);

/** Minimal first-person character base. */
UCLASS()
class WEIRDPACKAGE_API AWeirdPackageCharacter : public ACharacter
{
	GENERATED_BODY()

	/** -WPAutoTest only: drives this character through its server RPCs and reads the carry state. */
	friend class UWeirdPackageAutoTestSubsystem;

public:
	AWeirdPackageCharacter();

	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UPlayerHealthComponent> HealthComponent;

	/** Package currently close enough and visible enough to interact with. Local UI may read this directly. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<ADeliveryPackage> FocusedPackage;

	/** Non-package world device currently targeted by the local interaction ray. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<AActor> FocusedInteractable;

	/** Maximum distance from the camera to a package surface for interaction. Separate from the hold distance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "1.0"))
	float PackageFocusDistance = 150.0f;

	/** How far off the center of view a nearby package may be before it is ignored. 0 = forward only. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float PackageFocusMinimumDot = 0.35f;

	/** Truck whose free cargo slot the local player is aiming at while carrying a package. Local only. */
	UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "Interaction|Cargo")
	TObjectPtr<ADeliveryTruck> FocusedCargoTruck;

	UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "Interaction|Cargo")
	int32 FocusedCargoSlot = INDEX_NONE;

	/** Maximum camera distance for non-package world controls such as the dispatch terminal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "1.0"))
	float WorldInteractionDistance = 250.0f;

	/** True when FocusedPackage is currently usable as a pickup candidate. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool HasFocusedPackage() const;

	/** Starts or ends a package pickup. Call this once from IA_Interact's Started pin. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void TryInteract();

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool HasHeldPackage() const;

	/** Game-thread query for an AnimInstance. Outputs are in this character's skeletal-mesh component space. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry Animation")
	bool GetHeldPackageHandIKTargets(FTransform& LeftHandTarget, FTransform& RightHandTarget) const;

	/** The held package currently under the local player's center-of-view inspection ray. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction|Inspection")
	TObjectPtr<ADeliveryPackage> InspectedPackage;

	UFUNCTION(BlueprintPure, Category = "Interaction|Inspection")
	bool IsInspectingHeldPackage() const;

	/** Fires only when the local player starts or stops looking at their held package. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction|Inspection")
	FHeldPackageInspectionChanged OnHeldPackageInspectionChanged;

	/** Server-side forced release when a held package is delivered or otherwise becomes unavailable. */
	void ForceReleasePackage(ADeliveryPackage* Package);

	/** Authority-only seamless same-world travel used by paired villa entrance portals. */
	void TeleportWithHeldPackage(const FTransform& DestinationTransform);

	/** Throws the currently held package in the camera's forward direction. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void TryThrow();

	/** Starts or stops sprinting. Call with true on Sprint Started and false on Sprint Completed. */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetSprinting(bool bNewSprinting);

	/** Local input entry point. The server replicates the resulting flashlight state to every player. */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Flashlight")
	void ToggleFlashlight();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_FlashlightOn, Category = "Equipment|Flashlight")
	bool bFlashlightOn = false;

	/** Gameplay light. Final mesh, cone, intensity, color, and audio remain editable in the character Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment|Flashlight")
	TObjectPtr<USpotLightComponent> Flashlight;

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void Look(const FInputActionValue& Value);
	void HandleFlashlightInput(const FInputActionValue& Value);
	void UpdatePackageFocus();
	void UpdateWorldInteractionFocus();
	void UpdateCargoSlotFocus();
	void ClearCargoSlotFocus();
	void UpdateInteractionPromptWidget();
	void SetInteractionPromptText(const FText& PromptText);
	void UpdateHeldPackageInspection();
	void UpdateHeldPackageTarget(float DeltaSeconds);
	void GetEffectiveCarryOffsets(float& HoldDistance, float& DownOffset) const;
	void SetHeldPackageTarget(const FVector& TargetLocation, const FRotator& TargetRotation);
	bool CanServerGrabPackage(const ADeliveryPackage* Package) const;
	void ReleaseHeldPackage();

	UFUNCTION(Server, Reliable)
	void ServerRequestGrabPackage(ADeliveryPackage* Package);

	UFUNCTION(Server, Reliable)
	void ServerReleasePackage();

	UFUNCTION(Server, Unreliable)
	void ServerUpdateHeldPackageTarget(FVector_NetQuantize10 TargetLocation, FRotator TargetRotation);

	UFUNCTION(Server, Reliable)
	void ServerThrowHeldPackage(FVector_NetQuantizeNormal ThrowDirection);

	UFUNCTION(Server, Reliable)
	void ServerInteractWithActor(AActor* InteractableActor);

	UFUNCTION(Server, Reliable)
	void ServerStoreHeldPackageInCargo(ADeliveryTruck* Truck, int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Reliable)
	void ServerSetFlashlight(bool bNewFlashlightOn);

	UFUNCTION()
	void OnRep_IsSprinting();

	UFUNCTION()
	void OnRep_FlashlightOn();

	UFUNCTION()
	void HandlePlayerDowned();

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> PlayerMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FlashlightAction;

	/** Legacy component retained for Blueprint compatibility. Carrying no longer uses a physics-handle spring. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UPhysicsHandleComponent> PackagePhysicsHandle;

	/** Invisible carry transform. Future first-person hand IK follows this instead of the physics object directly. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<USceneComponent> PackageCarryAnchor;

	/** One local screen-space widget repositioned above the package currently in focus. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UWidgetComponent> InteractionPromptWidget;

	/** Offset from a package's actor origin to place its interaction prompt. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction")
	FVector InteractionPromptWorldOffset = FVector(0.0f, 0.0f, 65.0f);

	/** Replicated state of the component currently held by this character. */
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UPrimitiveComponent> NetworkHeldComponent;

	/** Forward camera distance of the carry anchor. This is intentionally separate from PackageFocusDistance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "1.0"))
	float PackageHoldDistance = 85.0f;

	/** World-space downward offset that keeps the held package below the center of view. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.0"))
	float PackageCarryDownOffset = 45.0f;

	/** Length of the center-of-view ray used to inspect a held package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Inspection", meta = (ClampMin = "1.0"))
	float PackageInspectionTraceDistance = 250.0f;

	/** How far downward the camera must face before the held-package inspection card can appear. 0 = level, 1 = straight down. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Inspection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PackageInspectionMinimumDownwardDot = 0.55f;

	/** Velocity change applied to a thrown package. Tune after package damage tiers are finalized. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.0"))
	float PackageThrowImpulse = 650.0f;

	/**
	 * A carried box stays a physics body and is driven toward the hold point, so walls stop it and it pushes loose
	 * boxes. How fast (1/s) the remaining distance to the hold point is closed.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.1"))
	float HeldPackageFollowRate = 15.0f;

	/** Top speed (cm/s) of a carried box moving toward the hold point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxSpeed = 1500.0f;

	/** Acceleration limit (cm/s^2) of the carry drive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxAcceleration = 6000.0f;

	/**
	 * Force limit (kg*cm/s^2, 100000 = 1000 N) while the carried box presses against something: how hard a player
	 * can push with it. Keeps a heavy box from shoving the truck. In free air the box follows at full acceleration.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxForce = 150000.0f;

	/** How fast (1/s) a carried box turns back to the carry rotation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.1"))
	float HeldPackageRotationRate = 12.0f;

	/** Angular acceleration limit (rad/s^2) of the carry drive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxAngularAcceleration = 80.0f;

	/** The box slips out of the hands once it is this much farther from the eyes than the hold point (snagged). 0 = never. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float HeldPackageBreakDistance = 100.0f;

	/** Gap (cm) kept between the carrier's capsule and the hold point, so looking down never aims the box into the body. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float HeldPackageBodyClearance = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "1.0"))
	float WalkSpeed = 500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "1.0"))
	float SprintSpeed = 800.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_IsSprinting, Category = "Movement")
	bool bIsSprinting = false;

	/** Presentation hook for flashlight click audio, hand animation, and HUD feedback. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Equipment|Flashlight", meta = (DisplayName = "On Flashlight State Changed"))
	void BP_OnFlashlightStateChanged(bool bIsOn);

	/** Maximum client-to-server target updates per second while carrying. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "1.0"))
	float HoldTargetUpdateRate = 30.0f;

	float HoldTargetUpdateAccumulator = 0.0f;

	void ThrowHeldPackage(const FVector& ThrowDirection);
	void ApplyMovementSpeed();
	void ApplyFlashlightState();
	void ApplyHeldPhysicsState(UPrimitiveComponent* HeldComponent);
	void RestoreHeldPhysicsState(UPrimitiveComponent* HeldComponent);
	/** Server, every tick while carrying: drives the carried box toward the hold point with bounded force. */
	void DriveHeldPackage(float DeltaSeconds);
	/** Pushes a hold point out of the carrier's capsule so the box is never aimed into the body. */
	FVector KeepHoldPointClearOfBody(const FVector& TargetLocation) const;

	bool bHeldComponentHadGravity = true;
	bool bHeldComponentWasSimulatingPhysics = true;
	TEnumAsByte<ECanBeCharacterBase> HeldComponentStepUpOn = ECB_Yes;

	/** Server: latest hold point of the carried box. */
	FVector HeldTargetLocation = FVector::ZeroVector;
	FRotator HeldTargetRotation = FRotator::ZeroRotator;
	bool bHasHeldTarget = false;
	/** Server: seconds since the current box was picked up (no slipping during the pick-up itself). */
	float HeldPackageHoldTime = 0.0f;
};
