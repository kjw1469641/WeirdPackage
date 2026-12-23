// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "AnimNodes/AnimNode_LayeredBoneBlend.h"
#include "AnimNodes/AnimNode_PoseSnapshot.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "BoneControllers/AnimNode_ModifyBone.h"
#include "BoneControllers/AnimNode_TwoBoneIK.h"
#include "CourierAnimInstance.generated.h"

/** One-shot actions played over the locomotion (sent to every machine by AWeirdPackageCharacter::PlayCourierAction). */
UENUM(BlueprintType)
enum class ECourierAction : uint8
{
	None,
	Throw,
	Interact,
	Hit,
	Stumble
};

/**
 * Native graph (no Animation Blueprint):
 *   idle / walk / run (by speed; each an 8-direction set, the two clips around the movement direction blended, all
 *   driven from one shared cycle phase so they stay in step) -> air (jump, then flailing on a long fall) -> landing squash
 *   -> carry arms (side grip or from below, layered on the clavicles) -> upper-body action (layered from the spine)
 *   -> full-body action -> downed -> ragdoll recovery (frozen limp pose blending out)
 *   -> hand IK onto the carried box's grip points.
 */
USTRUCT()
struct WEIRDPACKAGE_API FCourierAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FCourierAnimInstanceProxy() = default;
	explicit FCourierAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual FAnimNode_Base* GetCustomRootNode() override { return &ToLocal; }
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes) override;

private:
	FAnimNode_SequencePlayer_Standalone IdlePlayer;
	/** The two direction clips on either side of the movement direction, for walk and for run. */
	FAnimNode_SequencePlayer_Standalone WalkDirA;
	FAnimNode_SequencePlayer_Standalone WalkDirB;
	FAnimNode_SequencePlayer_Standalone RunDirA;
	FAnimNode_SequencePlayer_Standalone RunDirB;
	FAnimNode_TwoWayBlend WalkDir;
	FAnimNode_TwoWayBlend RunDir;
	FAnimNode_SequencePlayer_Standalone FallPlayer;
	FAnimNode_SequencePlayer_Standalone JumpPlayer;
	FAnimNode_SequencePlayer_Standalone LandPlayer;
	FAnimNode_SequencePlayer_Standalone CarryPlayer;
	FAnimNode_SequencePlayer_Standalone CarryUnderPlayer;
	FAnimNode_SequencePlayer_Standalone UpperActionPlayer;
	FAnimNode_SequencePlayer_Standalone FullActionPlayer;
	FAnimNode_SequencePlayer_Standalone DownedPlayer;

	FAnimNode_TwoWayBlend WalkRun;
	FAnimNode_TwoWayBlend Ground;
	FAnimNode_TwoWayBlend AirPose;
	FAnimNode_TwoWayBlend Air;
	FAnimNode_TwoWayBlend LandBlend;
	FAnimNode_TwoWayBlend CarryStyle;
	FAnimNode_LayeredBoneBlend CarryLayer;
	FAnimNode_LayeredBoneBlend UpperActionLayer;
	FAnimNode_TwoWayBlend FullActionBlend;
	FAnimNode_TwoWayBlend DownedBlend;
	FAnimNode_PoseSnapshot RecoverSnapshot;
	FAnimNode_TwoWayBlend RecoverBlend;
	FAnimNode_ConvertLocalToComponentSpace ToComponent;
	/** Looking up and down: spine, chest and head share the view pitch. */
	FAnimNode_ModifyBone SpineAim;
	FAnimNode_ModifyBone ChestAim;
	FAnimNode_ModifyBone HeadAim;
	/** Standing empty-handed: the upper arms turn down toward the body a little (IdleArmLower). */
	FAnimNode_ModifyBone LeftIdleArm;
	FAnimNode_ModifyBone RightIdleArm;
	/** First-person arms only: the shoulders move apart for a wide box, so the arms run outside it instead of through it. */
	FAnimNode_ModifyBone LeftShoulderSpread;
	FAnimNode_ModifyBone RightShoulderSpread;
	FAnimNode_TwoBoneIK LeftHandIK;
	FAnimNode_TwoBoneIK RightHandIK;
	FAnimNode_ConvertComponentToLocalSpace ToLocal;

	// Smoothed weights, game thread.
	float MoveAlpha = 0.0f;
	/** Shared locomotion clock (seconds into the cycle at play rate 1) and the smoothed movement direction (deg). */
	float LocoCycles = 0.0f;
	float DirectionAngle = 0.0f;
	float FallAlpha = 0.0f;
	float FallingTime = 0.0f;
	float FlailAlpha = 0.0f;
	bool bWasFalling = false;
	bool bJumped = false;
	bool bAirPoseStarted = false;
	float LastAirVelocityZ = 0.0f;
	float LandTime = -1.0f;
	float LandLength = 0.0f;
	float LandStrength = 0.0f;
	float CarryAlpha = 0.0f;
	float UnderAlpha = 0.0f;
	float RecoverTime = -1.0f;
	float RecoverLength = 0.0f;
	float DownedAlpha = 0.0f;
	float IKAlpha = 0.0f;
	float ReadyAlpha = 0.0f;
	float ShoulderSpread = 0.0f;
	float FirstPersonBobPhase = 0.0f;
	float AimPitch = 0.0f;
	ECourierAction ActiveAction = ECourierAction::None;
	float ActionTime = 0.0f;
	float ActionLength = 0.0f;
};

/**
 * Courier character animation. Every clip and threshold is exposed so a Blueprint child can swap or tune them.
 * Play rates follow the ground speed so the feet do not slide.
 */
UCLASS(Transient, Blueprintable)
class WEIRDPACKAGE_API UCourierAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

	friend struct FCourierAnimInstanceProxy;

public:
	UCourierAnimInstance();

	/** Starts a one-shot action on this machine. Use AWeirdPackageCharacter::PlayCourierAction to show it to everyone. */
	UFUNCTION(BlueprintCallable, Category = "Courier")
	void PlayAction(ECourierAction Action);

	/** Starts from a frozen pose (the ragdoll as it lies) and blends back into the live animation over BlendTime. */
	void StartRagdollRecovery(const FPoseSnapshot& LimpPose, float BlendTime);

	/**
	 * Takes the owning character's courier look (AWeirdPackageCharacter::GetCourierLook): its clips, clip speeds and
	 * shoulder, when they are made for this mesh's skeleton. Run as the graph starts (proxy Initialize); a new body mesh
	 * restarts the AnimInstance, so each look gets its clips.
	 */
	void ApplyLookClips();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> IdleAnimation;
	/**
	 * 8-direction walk and run, in this order: forward, forward-left, left, back-left, back, back-right, right,
	 * forward-right (left = the character's own left). Each clip starts on a left-foot touch-down and holds a whole
	 * number of gait cycles (WalkCycles / RunCycles); all are driven from one shared cycle phase so any two blend in step.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TArray<TObjectPtr<UAnimSequenceBase>> WalkAnimations;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TArray<TObjectPtr<UAnimSequenceBase>> RunAnimations;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TArray<int32> WalkCycles;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TArray<int32> RunCycles;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> FallAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> CarryAnimation;
	/** Arms for a box hugged low (medium / large): elbows out, forearms forward along the box sides. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> CarryLowAnimation;
	/** Take-off into the air pose; the last frames are held while airborne. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> JumpAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> LandAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> DownedAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> ThrowAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> InteractAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> HitAnimation;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Clips") TObjectPtr<UAnimSequenceBase> StumbleAnimation;

	/**
	 * Ground speed (cm/s) the walk and run clips play at rate 1 for. The waddle's feet cover 97 cm/s and the scurry's
	 * 208, so at 300 / 500 the steps play 1.8x / 1.6x and the feet slide a little (진우: some sliding is fine).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "1.0"))
	float WalkClipSpeed = 170.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "1.0"))
	float RunClipSpeed = 310.0f;
	/** Slower than this fraction of the clip speed the steps stop slowing down (a few cm of foot slide instead). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinPlayRate = 0.45f;
	/** How fast (1/s) the blend follows a change of movement direction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.1"))
	float DirectionBlendRate = 10.0f;

	/** Speed (cm/s) at which idle has fully become walk. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "1.0"))
	float FullWalkSpeed = 60.0f;

	/** Walk turns into run between these speeds (cm/s); walk speed is 300, sprint 500. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion")
	float RunBlendStartSpeed = 330.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion")
	float RunBlendEndSpeed = 470.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.1"))
	float MaxPlayRate = 2.0f;

	/** In the air this long before the fall pose takes over, so small steps and bumps do not flail. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0"))
	float FallPoseDelay = 0.15f;

	/** Leaving the ground faster than this upward (cm/s) counts as a jump (take-off plays at once). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0"))
	float JumpDetectSpeed = 150.0f;

	/** Walking off a ledge skips the take-off: the jump clip starts here (seconds), in its air pose. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0"))
	float AirPoseStartTime = 0.3f;

	/** After this long in the air the body starts flailing (the fall loop). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0"))
	float FlailAfterTime = 0.8f;

	/** Landings after at least this much air time squash the knees; harder landings squash more. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0"))
	float LandMinAirTime = 0.2f;

	/** Falling speed (cm/s) for a full-strength landing squash. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "1.0"))
	float LandFullSpeed = 700.0f;

	/** Landing while moving squashes less, so running on is not interrupted (0..1 of the full squash). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Locomotion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LandMovingScale = 0.45f;

	/**
	 * The arms may stretch up to this factor, only when a grip is out of reach (a small box held high sits a few cm
	 * beyond the arm, because it is kept clear of its carrier's capsule). 1.1 per 진우 (2026-11-19). 1 = never.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry", meta = (ClampMin = "1.0", ClampMax = "3.0"))
	float MaxArmStretch = 1.1f;

	/** Pole targets (mesh space) that keep the elbows out and down while the hands hold a box. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry")
	FVector LeftElbowTarget = FVector(10.0, 80.0, 70.0);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry")
	FVector RightElbowTarget = FVector(10.0, -80.0, 70.0);

	/**
	 * The hand IK places the wrist; the palm is further along the arm. The wrist target is pulled back toward the
	 * shoulder by this much (cm) so the palm, not the wrist, lands on the grip, whatever the arm's direction.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry", meta = (ClampMin = "0.0"))
	float HandPalmOffset = 6.0f;

	/** Left shoulder joint in mesh space (right mirrored), for the palm offset direction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry")
	FVector ShoulderPosition = FVector(0.0, 32.0, 119.5);

	/** Share of the view pitch (looking up / down) turned by the spine, chest and head. Body only, not the first-person arms. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Aim")
	FVector AimPitchShare = FVector(0.2, 0.3, 0.35);

	/** While carrying, the spine and chest follow the view pitch only this much (the head still follows fully). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Aim", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarryAimBodyScale = 0.3f;

	/** View pitch (deg) beyond which the body stops following. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Aim", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float MaxAimPitch = 70.0f;

	/** First-person arms: the arm may stretch this much (the shoulders are off screen, so it does not show). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|First Person", meta = (ClampMin = "1.0", ClampMax = "3.0"))
	float FirstPersonArmStretch = 1.8f;

	/**
	 * First-person arms: each shoulder sits this much (mesh cm; the arms mesh is scaled 0.7 on the camera) further out
	 * than on the body, always, so the arms come in from the screen edges and run outside the boxes. Fixed to the camera
	 * like Big Walk's arm origins: the shoulders never move with the view pitch or the box (진우). 25 -> 30 (진우, 2026-11-24).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|First Person", meta = (ClampMin = "0.0"))
	float FirstPersonShoulderSpread = 30.0f;

	/**
	 * Empty-handed (third person; standing, walking and running, not while carrying): the upper arms turn by this many
	 * degrees in component space. NEGATIVE brings them down toward the body: the 6 set on 11-22 ("어깨 각도 살짝만
	 * 내리자") actually turned them out, which a 6/10/14 photo row showed on 11-24. 진우 chose -4 (2026-11-24) after
	 * 0/-6 videos of idle, walk and run, and wanted it on walking and running too.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Idle")
	float IdleArmLower = -4.0f;

	/** First-person arms with empty hands: left wrist position relative to the camera (cm, X forward, Y right, Z up); the right one is mirrored. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|First Person")
	FVector FirstPersonReadyHand = FVector(34.0, -24.0, -20.0);

	/** Empty first-person hands are kept this far (cm) from walls in front of the view (they pull back). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|First Person", meta = (ClampMin = "0.0"))
	float FirstPersonHandRadius = 7.0f;

	/** Up-down bob (cm) of the empty hands while moving. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|First Person", meta = (ClampMin = "0.0"))
	float FirstPersonBob = 1.2f;

	/** Bobs per second while walking (X) and running (Y): slow and even, not tied to the quick little steps. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|First Person")
	FVector2D FirstPersonBobRate = FVector2D(1.8, 2.4);

	/** Hands on a box stay this far (cm) outside its sides: about half the hand's thickness, so they do not sink in. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry", meta = (ClampMin = "0.0"))
	float HandSurfaceOffset = 4.5f;

	/** Elbow pole targets while hugging a box low: elbows out to the sides and a little back. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry")
	FVector LeftLowElbowTarget = FVector(-15.0, 85.0, 75.0);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Courier|Carry")
	FVector RightLowElbowTarget = FVector(-15.0, -85.0, 75.0);

	/** Current state, for debugging, tests and Blueprint children. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float GroundSpeed = 0.0f;

	/** Shared locomotion clock in gait cycles, wrapping at 6: a foot comes down at every half cycle (footstep sounds). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float GaitCycles = 0.0f;
	/** 1 while the spine / chest / head follow the view pitch (0 on the first-person arms and when downed). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float AimPitchWeight = 0.0f;
	/** Movement direction relative to the body (deg, 0 forward, 90 the character's left, 180 back). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float MoveDirection = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float CarryWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float HandIKWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float FallWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float DownedWeight = 0.0f;

	/** 1 while the carry arms are the low side-grip pose. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float CarryUnderWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float AirWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float LandWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	float RecoverWeight = 0.0f;

	/** Counters for tests: take-offs seen as jumps, and landings that played the squash. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	int32 JumpCount = 0;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	int32 LandCount = 0;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	ECourierAction CurrentAction = ECourierAction::None;

	/** Last action started, kept after it ends (tests read this). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Courier|State")
	ECourierAction LastAction = ECourierAction::None;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	FCourierAnimInstanceProxy CourierProxy;
	ECourierAction PendingAction = ECourierAction::None;
	FPoseSnapshot PendingRecoverPose;
	float PendingRecoverBlendTime = -1.0f;

	UAnimSequenceBase* GetActionAnimation(ECourierAction Action) const;
};
