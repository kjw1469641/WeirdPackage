// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CourierAnimInstance.h"
#include "WeirdPackageCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
class UPhysicsHandleComponent;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;
class USceneComponent;
class USpotLightComponent;
class UWidgetComponent;
class USkeletalMeshComponent;
class UMaterialInterface;
class USkeletalMesh;
class UPlayerHealthComponent;
class UCourierStatsComponent;
class UCourierLookDefinition;
class ADeliveryPackage;
class ADeliveryTruck;
class ADeliveryHandCart;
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
	/** Reads the sprint state and refreshes the movement speed after upgrades. */
	friend class UCourierStatsComponent;
	/** Refreshes the movement speed when it is taken or let go. */
	friend class ADeliveryHandCart;

public:
	/** The hand cart this courier pushes (replicated; set by ADeliveryHandCart on the server), or null. */
	UPROPERTY(ReplicatedUsing = OnRep_PushedCart, VisibleInstanceOnly, BlueprintReadOnly, Category = "Interaction|Hand Cart")
	TObjectPtr<ADeliveryHandCart> PushedCart;

	UFUNCTION(BlueprintPure, Category = "Interaction|Hand Cart")
	bool IsPushingCart() const;

	/** Server: called by the cart when this courier takes or lets go of its handle. */
	void SetPushedCart(ADeliveryHandCart* Cart);

	AWeirdPackageCharacter(const FObjectInitializer& ObjectInitializer);

	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UPlayerHealthComponent> HealthComponent;

	/** Stamina (sprint, jump) and the shop upgrades and heal kits of this courier. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UCourierStatsComponent> StatsComponent;

	/** Server: stamina ran out; sprinting ends until the key is pressed again. */
	void StopSprintingFromServer();

	/** The package this character carries (any machine), or null. */
	ADeliveryPackage* GetHeldPackage() const;

	/**
	 * Shop looks, on every machine: flashlight brighter by FlashlightBonus (range and cone grow with it) and the
	 * uniform (cap and vest, material slot UniformColorSlot) tinted.
	 */
	void ApplyShopLook(float FlashlightBonus, bool bHasUniformColor, const FLinearColor& UniformColor);

	/**
	 * Playable couriers in wardrobe order (index 0 = the blueprint's own body, A1). Set in the character blueprint
	 * (configure_courier_looks.py). Empty: everyone stays the blueprint's body.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier Look")
	TArray<TObjectPtr<UCourierLookDefinition>> CourierLooks;

	/**
	 * Every machine: becomes courier LookIndex (body mesh and its ragdoll, first-person arms, clips, shoulder position).
	 * Nothing happens for the look already shown. Called from UCourierStatsComponent with the replicated choice.
	 */
	void ApplyCourierLook(int32 LookIndex);

	/** The look shown now, or null (blueprint body, A1 clips). UCourierAnimInstance reads it when it starts. */
	const UCourierLookDefinition* GetCourierLook() const;
	int32 GetCourierLookCount() const { return CourierLooks.Num(); }
	int32 GetCourierLookIndex() const { return AppliedCourierLook; }

	/** Body mesh material slot and vector parameter tinted by the shop uniform colour. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FName UniformColorSlot = TEXT("CUSTOM_UniformColor");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FName UniformColorParameter = TEXT("Param");

	/** Flashlight range and cone growth per unit of brightness bonus (0.4 bonus = +25% range, +4 deg cone). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	float FlashlightRangePerBonus = 0.625f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	float FlashlightConeDegreesPerBonus = 10.0f;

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

	/** Server: plays a one-shot body animation (throw, interact, hit, stumble) on every machine. Cosmetic only. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Animation")
	void PlayCourierAction(ECourierAction Action);

	/** Game-thread query for an AnimInstance. Outputs are in this character's skeletal-mesh component space. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry Animation")
	bool GetHeldPackageHandIKTargets(FTransform& LeftHandTarget, FTransform& RightHandTarget) const;

	/**
	 * Same, in the space of Space (the first-person arms use their own component). bFirstPersonGrips asks for the
	 * first-person grips instead (GetFirstPersonGripWorldTransforms).
	 */
	bool GetHeldPackageHandIKTargetsInSpace(const USceneComponent* Space, FTransform& LeftHandTarget, FTransform& RightHandTarget,
		bool bFirstPersonGrips = false) const;

	/** Where the owner's first-person hands hold the carried box (world): the part of its sides the camera can see. */
	bool GetFirstPersonGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip) const;

	/** True while the held box is hugged low with the hands on its sides (medium / large boxes, or a small one overhead). */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry Animation")
	bool IsCarryingLowSideGrip() const;

	/** True from the throw press until the box leaves the hands (the wind-up carries it over the head first). */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsThrowWindingUp() const { return ThrowWindupTime >= 0.0f; }

	/**
	 * Server: the body goes limp on every machine for Duration seconds (0 or less = until health is reset), starting
	 * at the actor's current location with this velocity, then gets back up. Cosmetic only: the capsule is unaffected.
	 * bPlaceBody: the actor was just moved here and has to lie exactly here on every machine, however near it was before.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Animation|Ragdoll")
	void PlayRagdoll(float Duration, FVector LaunchVelocity, bool bRollAlongGround = false, bool bPlaceBody = false);

	/** Stumbles throw the body into a ragdoll for this long, then it blends back to the normal pose. Cosmetic only. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll")
	bool bRagdollOnStumble = true;

	/** Minimum ragdoll time of a stumble (it lasts until the body lies still, see RagdollRestSpeed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.1"))
	float StumbleRagdollTime = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.05"))
	float RagdollRecoverBlendTime = 0.5f;

	/** Extra launch (cm/s) on top of the body's own velocity when it goes limp: a small hop so it tips over. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll")
	FVector RagdollKick = FVector(0.0f, 0.0f, 100.0f);

	/**
	 * A ragdoll lasts at least its minimum time (StumbleRagdollTime, ImpactRagdollTime, ...), then ends once the body
	 * has lain still (pelvis slower than RagdollRestSpeed for RagdollRestHold seconds), and never longer than
	 * RagdollMaxTime. The player who owns the body decides; everybody gets up together.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.5"))
	float RagdollMaxTime = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "1.0"))
	float RagdollRestSpeed = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollRestHold = 0.3f;

	/** Weight: gravity on the limp body is this many times normal, and its swinging is damped, so it drops and settles heavily. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "1.0"))
	float RagdollGravityScale = 1.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollLinearDamping = 0.2f;

	/** 8 stopped the body from rolling at all (out of a moving truck it just slid); 2 spun it like a ball. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollAngularDamping = 3.0f;

	/** A ragdoll launched along the ground faster than RagdollTumbleMinSpeed starts tumbling forward: rad/s per cm/s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollTumblePerSpeed = 0.008f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollTumbleMinSpeed = 250.0f;

	/**
	 * A tumbling body (launched faster than RagdollTumbleMinSpeed) keeps rolling along the ground instead of stopping at
	 * the second touch-down (friction and damping used to stop it there). While on the ground its rolling speed drops by
	 * this much per second, so it rolls v^2 / (2 * this) far: 400 cm/s out of the truck rolls about 3 m, faster further.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "1.0"))
	float RagdollRollDeceleration = 270.0f;

	/** Off: the old behaviour (stops at the second touch-down). -WPNoRagdollRoll turns it off (autotest before/after). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll")
	bool bRagdollKeepsRolling = true;

	/** Rolling turns the body head over heels at speed / this radius (cm, about the round body's). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "1.0"))
	float RagdollRollRadius = 35.0f;

	/** Angular damping while rolling (RagdollAngularDamping again once it has slowed below RagdollRollStopSpeed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollRollAngularDamping = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollRollStopSpeed = 60.0f;
	/** The pelvis counts as on the ground (rolling) within this height (cm) of the floor under it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "1.0"))
	float RagdollRollGroundGap = 60.0f;

	/**
	 * Other players' copy of a limp body is pulled toward the owner's capsule once it drifts further than the slack
	 * (cm), with this acceleration per cm (1/s^2), so everybody sees it lie and get up in the same place.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollSyncSlack = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollSyncStrength = 60.0f;

	/**
	 * The owner's own arms (first person, like an FPS view model): the body mesh again, attached to the camera so it
	 * turns with the view, with its own AnimInstance (hand IK onto the carried box, or a ready pose low in the view)
	 * and materials that hide everything but the arms. Seen only by the owning player; the full body stays hidden
	 * from its owner.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Animation|First Person")
	TObjectPtr<USkeletalMeshComponent> FirstPersonArms;

	/**
	 * Where the arms' shoulders sit relative to the camera (cm, X forward, Z up). Like Big Walk: beside the camera and a
	 * little below it, at about the same depth, so the arms come in from the sides of the screen (the shoulders' side
	 * distance is the mesh's, 32 cm, times FirstPersonArmsScale).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person")
	FVector FirstPersonShoulderOffset = FVector(2.0f, 0.0f, -15.0f);

	/** The first-person arms are drawn at this size: thinner and shorter, like a view model (the IK still reaches). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float FirstPersonArmsScale = 0.7f;

	/**
	 * The first-person arms use the engine's first-person rendering: drawn squeezed towards the camera by this depth
	 * factor, so the world (the held box's top, walls) never covers or cuts them. The hands grip the box sides, which a
	 * camera above would otherwise see hidden behind the box's top face, as if they were inside it. 1 = off.
	 * Too small pushes the arms inside the camera's near clip plane and they vanish (0.2 left only the fingertips).
	 * Off by default: drawn over the box, hands on its sides looked like they floated in front of it, not holding it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float FirstPersonArmsDepthScale = 1.0f;

	/**
	 * First-person grips on the box sides. The camera is behind and above the box, between the hands, so the box hides
	 * hands low or far back on its sides (they looked like they were inside it). The fingers point up along the
	 * forearm, so with the wrists only 5 cm down they lay over the top face. The wrists sit TopInset cm below the
	 * top edge and NearInset cm back from the near face (at most halfway), and never higher than BelowEye cm under the
	 * camera (big boxes reach above the eyes). On boxes wider than the shoulders the hands wrap the near corners.
	 */
	/** Per box size (X small, Y medium, Z large; 진우 2026-11-24: "잡는 곳도 상자별로"). -WPFpTop=s,m,l overrides (autotest). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person")
	FVector FirstPersonGripTopInsetBySize = FVector(12.0, 12.0, 12.0);

	/** Per box size, like FirstPersonGripTopInsetBySize. -WPFpNear=s,m,l overrides (autotest). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person")
	FVector FirstPersonGripNearInsetBySize = FVector(10.0, 10.0, 10.0);
	/**
	 * Per box size (X small, Y medium, Z large): the wrists never higher than this many cm under the camera. -WPFpBelow=s,m,l
	 * overrides. Large 60 (진우 chose "v2b", 2026-11-24): the large box is wider than the view, and at 25 the hands sat half
	 * off the screen edge looking down; 35 cm lower they come fully into view beside the box.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person")
	FVector FirstPersonGripBelowEyeBySize = FVector(25.0, 25.0, 60.0);

	/**
	 * Arms-only mesh cut from the body (blender_courier_fp_arms.py + run_courier_fp_arms_import_editor.py, on the body's
	 * skeleton, cut ends capped). Without it the first-person arms stay hidden.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|First Person")
	TObjectPtr<USkeletalMesh> FirstPersonArmsMesh;

	/** Flashlight position relative to the camera: in front of the cap brim, so the bobbing head never shades it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment|Flashlight")
	FVector FlashlightOffset = FVector(42.0f, 0.0f, -10.0f);

	/** Minimum ragdoll time after jumping or falling out of a moving truck, and after falling through a villa floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation|Ragdoll", meta = (ClampMin = "0.1"))
	float ImpactRagdollTime = 1.0f;

	UFUNCTION(BlueprintPure, Category = "Animation|Ragdoll")
	bool IsRagdolling() const { return bRagdolling; }

	virtual void Landed(const FHitResult& Hit) override;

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
	/** View rotation used to place the held box: the real view, with the look-down limit for boxes held from below. */
	FRotator GetCarryAimRotation(const FRotator& ViewRotation) const;
	void SetHeldPackageTarget(const FVector& TargetLocation, const FRotator& TargetRotation);
	bool CanServerGrabPackage(const ADeliveryPackage* Package) const;
	void ReleaseHeldPackage();

	/** Every machine: footsteps on the body animation's own beat, and a heavier one on landing. */
	void UpdateFootstepSounds();
	int32 LastGaitStep = 0;
	float LastFootstepTime = -1.0f;
	float FallSpeed = 0.0f;
	bool bFlashlightSoundOn = false;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayCourierAction(ECourierAction Action);

	/** At: where the server had the actor, so a client that has not received a teleport yet still drops the body there. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayRagdoll(FVector_NetQuantize At, FVector_NetQuantize10 LaunchVelocity, float Duration, bool bRollAlongGround, bool bPlaceBody);

	/** Everybody's copy of the body gets up (sent by the server when the owner reports the body lies still). */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastEndRagdoll();

	UFUNCTION(Server, Reliable)
	void ServerRequestEndRagdoll();

	UFUNCTION(Server, Reliable)
	void ServerRequestGrabPackage(ADeliveryPackage* Package);

	UFUNCTION(Server, Reliable)
	void ServerReleasePackage();

	UFUNCTION(Server, Unreliable)
	void ServerUpdateHeldPackageTarget(FVector_NetQuantize10 TargetLocation, FRotator TargetRotation);

	UFUNCTION(Server, Reliable)
	void ServerThrowHeldPackage(FVector_NetQuantizeNormal ThrowDirection);

	UFUNCTION()
	void OnRep_PushedCart(ADeliveryHandCart* OldCart);

	UFUNCTION(Server, Reliable)
	void ServerInteractWithActor(AActor* InteractableActor);

	UFUNCTION(Server, Reliable)
	void ServerStoreHeldPackageInCargo(ADeliveryTruck* Truck, int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	/** The server refused to start sprinting (too little stamina): the owner undoes its local sprint. */
	UFUNCTION(Client, Reliable)
	void ClientCancelSprint();

	/** Jumps need stamina (UCourierStatsComponent::JumpStaminaCost); the server spends it. */
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;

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

	/**
	 * While pushing a hand cart its prompt ("손수레 놓기") sits at the bottom centre of the screen instead of on top of the
	 * cart, where it covered the middle of the view (진우 picked A, 2026-12-03). Screen height: 0 top, 1 bottom.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.5", ClampMax = "0.98"))
	float CartPromptScreenHeight = 0.86f;

	/** Replicated state of the component currently held by this character. */
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UPrimitiveComponent> NetworkHeldComponent;

	/** Forward camera distance of the carry anchor. This is intentionally separate from PackageFocusDistance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "1.0"))
	float PackageHoldDistance = 85.0f;

	/** World-space downward offset that keeps the held package below the center of view. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.0"))
	float PackageCarryDownOffset = 45.0f;

	/** A box hugged low (medium / large) follows the view down only this far (degrees below level). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float LowGripMaxLookDown = 10.0f;

	/**
	 * The hold point is pulled toward the shoulders until both grips are within this distance (cm) of them, so the
	 * hands hold the box in the same place whatever the view pitch (looking up used to lift a small box out of reach).
	 * The arm is about 62 cm; the hand reaches a few cm further. 0 = off.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float CarryReach = 62.0f;

	/** Left shoulder joint in the body mesh's space (the right one is mirrored in Y). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry")
	FVector CarryShoulderOffset = FVector(0.0f, 32.0f, 119.5f);

	/**
	 * An out-of-reach hold point moves toward a point this far (cm) in front of the shoulders, at shoulder height, so a
	 * box pulled in from below stays in front of the round belly instead of being pushed back out of reach by it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float CarryReachPivotForward = 55.0f;

	/** Height of that point relative to the shoulders (cm): a little lower keeps the box under the cap's brim. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry")
	float CarryReachPivotUp = -10.0f;

	/** The same point for a box held above the shoulders (looking up): closer in, at shoulder height. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float CarryReachPivotForwardHigh = 15.0f;

	/** Short arms: the side grips sit this far (cm) toward the carrier from the box's middle (set by the courier look). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float CarryGripPullBack = 0.0f;

	/** Short bodies: the box is held this much (cm) lower than PackageCarryDownOffset puts it (set by the courier look). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float CarryHoldDrop = 0.0f;

	/** The held box's grips for this carrier (its look's grip pull-back), world space. */
	bool GetCarryGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip) const;

	/**
	 * Throw: the box first goes up and back over the head with the arms (offset from the hold point, cm, X along the
	 * view, Z up), then forward, and leaves the hands at ThrowReleaseTime, matching AN_A1_Throw.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Throw")
	FVector ThrowWindupOffset = FVector(-8.0f, 0.0f, 55.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Throw")
	FVector ThrowReleaseOffset = FVector(22.0f, 0.0f, 22.0f);

	/** Seconds to reach the wind-up offset, and the release moment (seconds after the press). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Throw", meta = (ClampMin = "0.01"))
	float ThrowWindupDuration = 0.18f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Throw", meta = (ClampMin = "0.02"))
	float ThrowReleaseTime = 0.30f;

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
	float HeldPackageFollowRate = 40.0f;  // 15 until 11-24: a fast mouse flick left the box behind (진우 PIE)

	/** Top speed (cm/s) of a carried box moving toward the hold point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxSpeed = 4000.0f;  // 1500 until 11-24

	/** Acceleration limit (cm/s^2) of the carry drive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxAcceleration = 60000.0f;  // 6000 until 11-24 (free air only; pressing is still capped by HeldPackageMaxForce)

	/**
	 * Force limit (kg*cm/s^2, 100000 = 1000 N) while the carried box presses against something: how hard a player
	 * can push with it. Keeps a heavy box from shoving the truck. In free air the box follows at full acceleration.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxForce = 150000.0f;

	/** How fast (1/s) a carried box turns back to the carry rotation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.1"))
	float HeldPackageRotationRate = 60.0f;  // 12 until 11-24, 30 until 11-25: after a fast flick the box turned on by itself

	/** Angular acceleration limit (rad/s^2) of the carry drive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "1.0"))
	float HeldPackageMaxAngularAcceleration = 600.0f;  // 80 until 11-24

	/** The box slips out of the hands once it is this much farther from the eyes than the hold point (snagged). 0 = never. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float HeldPackageBreakDistance = 100.0f;

	/**
	 * Front of the courier's body (Y, cm from the capsule axis) by height in the mesh (X, cm from the feet), from its torso
	 * outline (blender_courier_body_profile.py). The carried box stays in front of it instead of the round capsule, so
	 * above the belly it comes in close to the chest and the arms can bend and lift it. The cap brim (34 cm at 151)
	 * is left out: it is thin and would keep the box out of reach in front of the face.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry")
	TArray<FVector2D> BodyFrontProfile = {
		FVector2D(0.0, 30.0), FVector2D(43.0, 30.0), FVector2D(49.0, 32.0), FVector2D(55.0, 35.0), FVector2D(61.0, 37.0),
		FVector2D(67.0, 40.0), FVector2D(79.0, 40.0), FVector2D(85.0, 39.0), FVector2D(91.0, 38.0), FVector2D(97.0, 36.0),
		FVector2D(103.0, 34.0), FVector2D(109.0, 32.0), FVector2D(115.0, 30.0), FVector2D(121.0, 26.0), FVector2D(127.0, 23.0),
		FVector2D(133.0, 22.0), FVector2D(145.0, 20.0), FVector2D(151.0, 22.0), FVector2D(157.0, 18.0), FVector2D(163.0, 15.0),
		FVector2D(170.0, 0.0) };

	/** Gap (cm) kept between the carrier's body (BodyFrontProfile) and the box, so looking down never aims the box into the body. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float HeldPackageBodyClearance = 5.0f;

	/**
	 * Extra gap per cm/s of walking speed. 0.03 (+9 cm walking, +15 cm running) from 11-22, when the carrier's capsule
	 * still bumped into its own box; since the box ignores its carrier that is not needed, and the box sat beyond the
	 * hands' reach (진우 2026-12-09: the box drifts off the hands, worse running). 0 since then.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float HeldPackageClearancePerSpeed = 0.0f;

	/**
	 * While carrying (a box or a hand cart) the body mesh and the first-person arms animate after physics, so the hands
	 * aim at where the box is this frame. Before (2026-12-09) they aimed at last frame's place, so a running box was
	 * drawn about speed x frame time ahead of the hands (진우: the box drifts off the hands, worse running).
	 * "-WPCarryAnimEarly" turns it off for before/after tests.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry")
	bool bAnimateCarryAfterPhysics = true;

	/** Tick group the meshes came with (restored when not carrying). */
	ETickingGroup MeshDefaultTickGroup = TG_PrePhysics;

	/**
	 * Walking into a wall with the box: the box does not collide with its carrier, so it would be pushed back into the body.
	 * Instead, once it presses against something and is within this gap (cm) of the body front, the carrier cannot walk
	 * toward it any more (UCourierMovementComponent). -WPNoCarryBodyStop turns it off (autotest before/after shots).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry")
	bool bStopWalkingIntoHeldBox = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float HeldPackageBodyStopGap = 2.0f;

public:
	/**
	 * How far (cm) the carried box has come into the carrier's body front (BodyFrontProfile, at the box's height), and
	 * the horizontal direction from the carrier to it. Negative = still in front of the body. Returns false when nothing
	 * is carried or the box is above the head.
	 */
	bool GetHeldPackageBodyDepth(float& OutDepth, FVector& OutDirection) const;
	/** The carried box is held against something and back at the body front: no walking toward OutDirection (both machines). */
	bool IsHeldPackageBlockingWalk(FVector& OutDirection) const;

protected:

	/** Short-legged courier: 300/500 matches AN_A1_Walk_Bouncy (84 cm/s at play rate 1) at a lively cadence (진우, 2026-11-19). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "1.0"))
	float WalkSpeed = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "1.0"))
	float SprintSpeed = 500.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_IsSprinting, Category = "Movement")
	bool bIsSprinting = false;

	/** Presentation hook for flashlight click audio, hand animation, and HUD feedback. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Equipment|Flashlight", meta = (DisplayName = "On Flashlight State Changed"))
	void BP_OnFlashlightStateChanged(bool bIsOn);

	/** Maximum client-to-server target updates per second while carrying. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "1.0"))
	float HoldTargetUpdateRate = 60.0f;  // 30 until 11-24: the server copy (what others see) follows a flick more closely

	float HoldTargetUpdateAccumulator = 0.0f;

	/** Server: starts the throw wind-up; the box leaves the hands at ThrowReleaseTime (ReleaseThrow). */
	void ThrowHeldPackage(const FVector& ThrowDirection);
	void ReleaseThrow();
	/** Server: wind-up offset (world) added to the hold point at this moment of the throw. */
	FVector GetThrowWindupOffset() const;
	void ApplyMovementSpeed();
	void ApplyFlashlightState();
	void ApplyHeldPhysicsState(UPrimitiveComponent* HeldComponent);
	void RestoreHeldPhysicsState(UPrimitiveComponent* HeldComponent);
	/** Server, every tick while carrying: drives the carried box toward the hold point with bounded force. */
	void DriveHeldPackage(float DeltaSeconds);
	/** Pushes a hold point out in front of the carrier's body (BodyFrontProfile) so the box is never aimed into it. */
	FVector KeepHoldPointClearOfBody(const FVector& TargetLocation) const;
	/** Carrier's own client: moves its copy of the carried box itself (see ADeliveryPackage::BeginLocalCarryPrediction). */
	void UpdateCarryPrediction(float DeltaSeconds);
	TWeakObjectPtr<ADeliveryPackage> PredictedPackage;

	/** Pulls a hold point toward the shoulders until the box's grips are within CarryReach of them. */
	FVector KeepHoldPointInReach(const FVector& TargetLocation, const FRotator& TargetRotation) const;

	/** The carried box and its carrier's capsule do not collide (all machines): the box is kept out of the visible body instead (BodyFrontProfile). */
	void UpdateHeldPackageBodyIgnore();
	UPROPERTY(Transient)
	TObjectPtr<UPhysicsConstraintComponent> HeldBodyIgnoreConstraint;
	TWeakObjectPtr<UPrimitiveComponent> HeldBodyIgnoredComponent;
	/** Last DriveHeldPackage on this machine found the carried box touching something (wall, truck, another box). */
	bool bHeldPackagePressing = false;
	/** How far (cm, from the capsule axis) the body sticks out in front between these mesh-space heights (BodyFrontProfile). */
	float GetBodyFrontBetween(double LowZ, double HighZ) const;
	/** Every tick while limp: heavier fall; the owner also moves the capsule along with the body and decides when it rests. */
	void UpdateRagdoll(float DeltaSeconds);
	/** Server: the owner never reported a rest (lost packets, left): get up anyway. */
	void ForceEndRagdoll();
	/** Server, a moment after a remote owner's body went limp: take the capsule position from that owner. */
	void AcceptOwnerRagdollPosition();
	void RestoreMovementAfterRagdoll();

	/**
	 * Cosmetic ragdoll on this machine (the capsule and gameplay are unaffected). Returns false without a physics asset.
	 * Duration <= 0 keeps it limp until EndCourierRagdoll (downed).
	 */
	/** bRollAlongGround: keep rolling on along the ground afterwards (out of a moving truck, see RagdollRollDeceleration). */
	bool StartCourierRagdoll(float Duration, const FVector& LaunchVelocity, bool bRollAlongGround = false);
	void EndCourierRagdoll();

	/** Every machine, while a tumbling ragdoll still rolls on: keeps its speed and spin (see RagdollRollDeceleration). */
	void UpdateRagdollRoll(USkeletalMeshComponent* MeshComponent, float DeltaSeconds);
	bool bRagdollRolling = false;
	bool bRagdollRollGrounded = false;
	float RagdollRollSpeed = 0.0f;
	FVector RagdollRollDirection = FVector::ForwardVector;

	float RagdollElapsed = 0.0f;
	float RagdollMinTime = 0.0f;
	float RagdollRestTimer = 0.0f;
	bool bRagdollPersistent = false;
	bool bRagdollEndRequested = false;
	/** Movement was switched to the limp state (flying, no speed) on this machine. */
	bool bRagdollMovementHeld = false;
	float RagdollSavedMaxFlySpeed = 600.0f;
	FTimerHandle RagdollAuthorityTimerHandle;

	/**
	 * "-WPRagdollProbe": logs where the limp body's bones and physics bodies are against the floor, frame by frame from
	 * the fall until a moment after getting up (couriers B/C/D sinking into the floor, 2026-12-20). Test only.
	 */
	void LogRagdollProbe(const TCHAR* Phase);
	bool bRagdollProbe = false;
	int32 RagdollProbeFrames = 0;
	float RagdollProbeLast = 0.0f;
	/** Seconds since getting up while the probe still follows the recovery; -1 when not. */
	float RagdollProbeAfterEnd = -1.0f;
	/** The first-person arms were set up (all materials found) and may be shown to the owner. */
	bool bFirstPersonArmsReady = false;
	/** Index into CourierLooks shown now (INDEX_NONE = the blueprint's body). */
	int32 AppliedCourierLook = INDEX_NONE;
	/** The blueprint's own body, arms and shoulder, put back for a look that leaves one empty. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> DefaultBodyMesh;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> DefaultFirstPersonArmsMesh;
	FVector DefaultCarryShoulderOffset = FVector::ZeroVector;
	float DefaultCarryReach = 0.0f;
	float DefaultCarryReachPivotForward = 0.0f;
	float DefaultCarryGripPullBack = 0.0f;
	float DefaultCarryHoldDrop = 0.0f;
	TArray<FVector2D> DefaultBodyFrontProfile;
	/** The blueprint camera's place in the capsule and BaseEyeHeight (A1's), moved by each look's CameraHeightOffset. */
	FVector DefaultCameraRelativeLocation = FVector::ZeroVector;
	float DefaultBaseEyeHeight = 0.0f;
	bool bCourierLookDefaultsSaved = false;


	/** Server: seconds since the throw was pressed, -1 when not throwing. */
	float ThrowWindupTime = -1.0f;
	FVector PendingThrowDirection = FVector::ForwardVector;
	FTimerHandle ThrowReleaseTimerHandle;
	/** Downed while in the air: movement stops on landing instead (the body must not hang in the air). */
	bool bStopMovementOnLanding = false;

	bool bRagdolling = false;
	FTimerHandle RagdollTimerHandle;
	FTransform RagdollSavedMeshRelative = FTransform::Identity;
	FCollisionResponseContainer RagdollSavedResponses;
	TEnumAsByte<ECollisionChannel> RagdollSavedObjectType = ECC_Pawn;
	TEnumAsByte<ECollisionEnabled::Type> RagdollSavedCollisionEnabled = ECollisionEnabled::QueryOnly;

	bool bHeldComponentHadGravity = true;
	bool bHeldComponentWasSimulatingPhysics = true;
	TEnumAsByte<ECanBeCharacterBase> HeldComponentStepUpOn = ECB_Yes;

	/** Server: latest hold point of the carried box. */
	FVector HeldTargetLocation = FVector::ZeroVector;
	FRotator HeldTargetRotation = FRotator::ZeroRotator;
	bool bHasHeldTarget = false;
	/** Flashlight values before shop upgrades (taken on the first ApplyShopLook). */
	bool bFlashlightBaseSaved = false;
	float FlashlightBaseIntensity = 0.0f;
	float FlashlightBaseRadius = 0.0f;
	float FlashlightBaseInnerCone = 0.0f;
	float FlashlightBaseOuterCone = 0.0f;

	/** Server: seconds since the current box was picked up (no slipping during the pick-up itself). */
	float HeldPackageHoldTime = 0.0f;};
