// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CourierLookDefinition.generated.h"

class UAnimSequenceBase;
class USkeletalMesh;

/**
 * One playable courier (A1, B, C, D): body mesh (with its physics asset), first-person arms, animation clips and the
 * few numbers that depend on the body's proportions. The character's CourierLooks list holds them in order; the player
 * picks one at the warehouse wardrobe (ACourierWardrobe) and the index travels with the shop state
 * (FCourierUpgradeState::CourierLook). Empty clips keep UCourierAnimInstance's defaults (CourierA1's).
 * Assets: Content/Character/CourierLooks/DA_CourierLook_<X> (configure_courier_looks.py).
 */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UCourierLookDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Shown at the wardrobe. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	FText DisplayName;

	/** Third-person body. Its physics asset is the ragdoll. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	TObjectPtr<USkeletalMesh> Mesh;

	/** Arms-only mesh cut from the body, on the body's skeleton. Null keeps the character's default. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	TObjectPtr<USkeletalMesh> FirstPersonArmsMesh;

	/** Left shoulder joint in the body mesh's space (cm; right mirrored in Y): carry grips, hand IK and first-person arms. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	FVector ShoulderPosition = FVector(0.0, 32.0, 119.5);

	/**
	 * First-person camera height against A1's (cm, + up; 0 = A1's). 2026-12-21: this body's eye height minus A1's eye
	 * height (141 cm from the feet), so every courier looks from the same place over its own eyes as A1 does.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	float CameraHeightOffset = 0.0f;

	/**
	 * Carry, for this body's arms (0 keeps the character / AnimInstance default, A1's). CarryReach: the held box is
	 * pulled in until its grips are this close to the shoulders (A1's arm is 62 cm). CarryReachPivotForward: where an
	 * out-of-reach box is pulled towards, this far in front of the shoulders (in front of the belly).
	 * MaxArmStretch / FirstPersonArmStretch: how far the arms may stretch to reach the grips (short arms need more).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float CarryReach = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float CarryReachPivotForward = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float MaxArmStretch = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float FirstPersonArmStretch = 0.0f;

	/**
	 * Short arms (2026-12-21, C's 28 cm arm met the grips 31 cm short): the side grips move this far (cm) from the box's
	 * middle toward the carrier, and the box is held this much lower than A1 holds it. 0 = A1's.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float CarryGripPullBack = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "0.0"))
	float CarryHoldDrop = 0.0f;

	/** This body's front by height (X = cm from the feet, Y = cm in front of the capsule axis); empty = A1's (AWeirdPackageCharacter::BodyFrontProfile). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Carry")
	TArray<FVector2D> BodyFrontProfile;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> IdleAnimation;
	/** 8 directions in UCourierAnimInstance's order: F, FL, L, BL, B, BR, R, FR. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TArray<TObjectPtr<UAnimSequenceBase>> WalkAnimations;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TArray<TObjectPtr<UAnimSequenceBase>> RunAnimations;
	/** Gait cycles per walk / run clip (8 each); empty = 1 each. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TArray<int32> WalkCycles;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TArray<int32> RunCycles;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> FallAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> CarryAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> CarryLowAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> JumpAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> LandAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> DownedAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> ThrowAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> InteractAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> HitAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips") TObjectPtr<UAnimSequenceBase> StumbleAnimation;

	/**
	 * Ground speed (cm/s) the walk / run clips play at rate 1 for (0 keeps the default). Like A1 (waddle feet 97 cm/s,
	 * clip speed 170): about 1.75x the walk's and 1.5x the run's planted-foot speed, so the little steps play quick.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips", meta = (ClampMin = "0.0"))
	float WalkClipSpeed = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clips", meta = (ClampMin = "0.0"))
	float RunClipSpeed = 0.0f;
};
