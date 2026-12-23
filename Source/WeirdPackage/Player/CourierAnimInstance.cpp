// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierAnimInstance.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "WeirdPackage/Player/CourierLookDefinition.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	void SetupLayer(FAnimNode_LayeredBoneBlend& Layer, FAnimNode_Base& Base, FAnimNode_Base& Over, std::initializer_list<FName> Branches)
	{
		Layer.BasePose.SetLinkNode(&Base);
		Layer.AddPose();
		Layer.BlendPoses[0].SetLinkNode(&Over);
		Layer.BlendWeights[0] = 0.0f;
		for (const FName& Bone : Branches)
		{
			FBranchFilter Filter;
			Filter.BoneName = Bone;
			Filter.BlendDepth = 0;
			Layer.LayerSetup[0].BranchFilters.Add(Filter);
		}
		Layer.bMeshSpaceRotationBlend = true;
	}

	void SetupHandIK(FAnimNode_TwoBoneIK& IK, FName Hand)
	{
		IK.IKBone.BoneName = Hand;
		IK.EffectorLocationSpace = BCS_ComponentSpace;
		IK.JointTargetLocationSpace = BCS_ComponentSpace;
		IK.bAllowStretching = false;
		IK.bTakeRotationFromEffectorSpace = false;
		IK.bMaintainEffectorRelRot = true;
		IK.Alpha = 0.0f;
	}
}

void FCourierAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FAnimInstanceProxy::Initialize(InAnimInstance);

	WalkDir.A.SetLinkNode(&WalkDirA);
	WalkDir.B.SetLinkNode(&WalkDirB);
	RunDir.A.SetLinkNode(&RunDirA);
	RunDir.B.SetLinkNode(&RunDirB);
	WalkRun.A.SetLinkNode(&WalkDir);
	WalkRun.B.SetLinkNode(&RunDir);
	Ground.A.SetLinkNode(&IdlePlayer);
	Ground.B.SetLinkNode(&WalkRun);
	AirPose.A.SetLinkNode(&JumpPlayer);
	AirPose.B.SetLinkNode(&FallPlayer);
	Air.A.SetLinkNode(&Ground);
	Air.B.SetLinkNode(&AirPose);
	LandBlend.A.SetLinkNode(&Air);
	LandBlend.B.SetLinkNode(&LandPlayer);
	CarryStyle.A.SetLinkNode(&CarryPlayer);
	CarryStyle.B.SetLinkNode(&CarryUnderPlayer);
	SetupLayer(CarryLayer, LandBlend, CarryStyle, { TEXT("clavicle_L"), TEXT("clavicle_R") });
	SetupLayer(UpperActionLayer, CarryLayer, UpperActionPlayer, { TEXT("spine") });
	FullActionBlend.A.SetLinkNode(&UpperActionLayer);
	FullActionBlend.B.SetLinkNode(&FullActionPlayer);
	DownedBlend.A.SetLinkNode(&FullActionBlend);
	DownedBlend.B.SetLinkNode(&DownedPlayer);
	RecoverSnapshot.Mode = ESnapshotSourceMode::SnapshotPin;
	RecoverBlend.A.SetLinkNode(&DownedBlend);
	RecoverBlend.B.SetLinkNode(&RecoverSnapshot);
	ToComponent.LocalPose.SetLinkNode(&RecoverBlend);
	for (TPair<FAnimNode_ModifyBone*, const TCHAR*> Aim : { TPair<FAnimNode_ModifyBone*, const TCHAR*>(&SpineAim, TEXT("spine")),
		TPair<FAnimNode_ModifyBone*, const TCHAR*>(&ChestAim, TEXT("chest")), TPair<FAnimNode_ModifyBone*, const TCHAR*>(&HeadAim, TEXT("head")) })
	{
		Aim.Key->BoneToModify.BoneName = Aim.Value;
		Aim.Key->TranslationMode = BMM_Ignore;
		Aim.Key->ScaleMode = BMM_Ignore;
		Aim.Key->RotationMode = BMM_Additive;
		Aim.Key->RotationSpace = BCS_ComponentSpace;
		Aim.Key->Alpha = 0.0f;
	}
	SpineAim.ComponentPose.SetLinkNode(&ToComponent);
	ChestAim.ComponentPose.SetLinkNode(&SpineAim);
	HeadAim.ComponentPose.SetLinkNode(&ChestAim);
	for (TPair<FAnimNode_ModifyBone*, const TCHAR*> Spread : { TPair<FAnimNode_ModifyBone*, const TCHAR*>(&LeftShoulderSpread, TEXT("clavicle_L")),
		TPair<FAnimNode_ModifyBone*, const TCHAR*>(&RightShoulderSpread, TEXT("clavicle_R")) })
	{
		Spread.Key->BoneToModify.BoneName = Spread.Value;
		Spread.Key->TranslationMode = BMM_Additive;
		Spread.Key->TranslationSpace = BCS_ComponentSpace;
		Spread.Key->RotationMode = BMM_Ignore;
		Spread.Key->ScaleMode = BMM_Ignore;
		Spread.Key->Alpha = 0.0f;
	}
	for (TPair<FAnimNode_ModifyBone*, const TCHAR*> Arm : { TPair<FAnimNode_ModifyBone*, const TCHAR*>(&LeftIdleArm, TEXT("upperarm_L")),
		TPair<FAnimNode_ModifyBone*, const TCHAR*>(&RightIdleArm, TEXT("upperarm_R")) })
	{
		Arm.Key->BoneToModify.BoneName = Arm.Value;
		Arm.Key->TranslationMode = BMM_Ignore;
		Arm.Key->ScaleMode = BMM_Ignore;
		Arm.Key->RotationMode = BMM_Additive;
		Arm.Key->RotationSpace = BCS_ComponentSpace;
		Arm.Key->Alpha = 0.0f;
	}
	LeftIdleArm.ComponentPose.SetLinkNode(&HeadAim);
	RightIdleArm.ComponentPose.SetLinkNode(&LeftIdleArm);
	LeftShoulderSpread.ComponentPose.SetLinkNode(&RightIdleArm);
	RightShoulderSpread.ComponentPose.SetLinkNode(&LeftShoulderSpread);
	SetupHandIK(LeftHandIK, TEXT("hand_L"));
	SetupHandIK(RightHandIK, TEXT("hand_R"));
	LeftHandIK.ComponentPose.SetLinkNode(&RightShoulderSpread);
	RightHandIK.ComponentPose.SetLinkNode(&LeftHandIK);
	ToLocal.ComponentPose.SetLinkNode(&RightHandIK);

	for (FAnimNode_TwoWayBlend* Blend : { &WalkDir, &RunDir, &WalkRun, &Ground, &AirPose, &Air, &LandBlend, &CarryStyle, &FullActionBlend, &DownedBlend, &RecoverBlend })
	{
		Blend->Alpha = 0.0f;
	}
	for (FAnimNode_SequencePlayer_Standalone* Loop : { &IdlePlayer, &WalkDirA, &WalkDirB, &RunDirA, &RunDirB, &FallPlayer, &CarryPlayer, &CarryUnderPlayer, &DownedPlayer })
	{
		Loop->SetLoopAnimation(true);
	}
	JumpPlayer.SetLoopAnimation(false);
	LandPlayer.SetLoopAnimation(false);
	UpperActionPlayer.SetLoopAnimation(false);
	FullActionPlayer.SetLoopAnimation(false);

	if (UCourierAnimInstance* Courier = Cast<UCourierAnimInstance>(InAnimInstance))
	{
		Courier->ApplyLookClips();
		IdlePlayer.SetSequence(Courier->IdleAnimation);
		// The locomotion players are clocked by hand (shared phase), see PreUpdate.
		for (FAnimNode_SequencePlayer_Standalone* Player : { &WalkDirA, &WalkDirB, &RunDirA, &RunDirB })
		{
			Player->SetPlayRate(0.0f);
		}
		WalkDirA.SetSequence(Courier->WalkAnimations.IsValidIndex(0) ? Courier->WalkAnimations[0].Get() : nullptr);
		WalkDirB.SetSequence(Courier->WalkAnimations.IsValidIndex(1) ? Courier->WalkAnimations[1].Get() : nullptr);
		RunDirA.SetSequence(Courier->RunAnimations.IsValidIndex(0) ? Courier->RunAnimations[0].Get() : nullptr);
		RunDirB.SetSequence(Courier->RunAnimations.IsValidIndex(1) ? Courier->RunAnimations[1].Get() : nullptr);
		FallPlayer.SetSequence(Courier->FallAnimation);
		CarryPlayer.SetSequence(Courier->CarryAnimation);
		CarryUnderPlayer.SetSequence(Courier->CarryLowAnimation ? Courier->CarryLowAnimation.Get() : Courier->CarryAnimation.Get());
		JumpPlayer.SetSequence(Courier->JumpAnimation ? Courier->JumpAnimation.Get() : Courier->FallAnimation.Get());
		LandPlayer.SetSequence(Courier->LandAnimation);
		DownedPlayer.SetSequence(Courier->DownedAnimation);
		UpperActionPlayer.SetSequence(Courier->InteractAnimation);
		FullActionPlayer.SetSequence(Courier->StumbleAnimation);
	}
}

void FCourierAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	UCourierAnimInstance* Courier = Cast<UCourierAnimInstance>(InAnimInstance);
	if (!Courier)
	{
		return;
	}
	const AWeirdPackageCharacter* Character = Cast<AWeirdPackageCharacter>(Courier->TryGetPawnOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const float Dt = FMath::Max(DeltaSeconds, 0.0f);

	// Locomotion. Riding the truck the character is attached and hidden: stand still.
	const bool bAttached = Character && Character->GetAttachParentActor() != nullptr;
	const float Speed = (Character && !bAttached) ? Character->GetVelocity().Size2D() : 0.0f;
	Courier->GroundSpeed = Speed;
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Clamp(Speed / FMath::Max(Courier->FullWalkSpeed, 1.0f), 0.0f, 1.0f), Dt, 12.0f);
	// The first-person arms keep the standing pose: the walk's body sway and arm swing, sped up to the ground speed,
	// made the hands on screen shake. They get a slow bob of their own instead (below).
	const bool bFirstPerson = Character && Character->FirstPersonArms && Courier->GetSkelMeshComponent() == Character->FirstPersonArms;
	Ground.Alpha = bFirstPerson ? 0.0f : MoveAlpha;
	WalkRun.Alpha = FMath::Clamp((Speed - Courier->RunBlendStartSpeed) / FMath::Max(Courier->RunBlendEndSpeed - Courier->RunBlendStartSpeed, 1.0f), 0.0f, 1.0f);

	// Direction relative to the body, in the mesh's own space (+X forward, +Y the character's left).
	if (Character && Speed > 20.0f && Character->GetMesh())
	{
		const FVector LocalVelocity = Character->GetMesh()->GetComponentTransform().InverseTransformVector(Character->GetVelocity());
		const float Target = FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X));
		const float Delta = FMath::FindDeltaAngleDegrees(DirectionAngle, Target);
		DirectionAngle = FRotator::NormalizeAxis(DirectionAngle + Delta * FMath::Min(1.0f, Dt * Courier->DirectionBlendRate));
	}
	Courier->MoveDirection = DirectionAngle;
	const float Sector = FMath::Fmod(DirectionAngle + 360.0f, 360.0f) / 45.0f;
	const int32 SectorIndex = FMath::Clamp(FMath::FloorToInt32(Sector), 0, 7);
	const float SectorAlpha = FMath::Clamp(Sector - SectorIndex, 0.0f, 1.0f);
	auto Pick = [](const TArray<TObjectPtr<UAnimSequenceBase>>& Clips, int32 Index) -> UAnimSequenceBase*
	{
		return Clips.Num() == 8 ? Clips[Index % 8].Get() : (Clips.Num() > 0 ? Clips[0].Get() : nullptr);
	};
	WalkDirA.SetSequence(Pick(Courier->WalkAnimations, SectorIndex));
	WalkDirB.SetSequence(Pick(Courier->WalkAnimations, SectorIndex + 1));
	RunDirA.SetSequence(Pick(Courier->RunAnimations, SectorIndex));
	RunDirB.SetSequence(Pick(Courier->RunAnimations, SectorIndex + 1));
	WalkDir.Alpha = SectorAlpha;
	RunDir.Alpha = SectorAlpha;

	// One clock for all locomotion clips, counted in gait cycles: the step rate follows the ground speed so the feet
	// do not slide, and every clip is placed at the same point of its own cycle.
	auto CyclesOf = [](const TArray<int32>& Cycles, int32 Index) { return Cycles.Num() == 8 ? FMath::Max(Cycles[Index % 8], 1) : 1; };
	auto CycleLength = [](const UAnimSequenceBase* Clip, int32 Cycles) { return Clip ? Clip->GetPlayLength() / Cycles : 0.5f; };
	const float WalkCycle = FMath::Lerp(CycleLength(WalkDirA.GetSequence(), CyclesOf(Courier->WalkCycles, SectorIndex)),
		CycleLength(WalkDirB.GetSequence(), CyclesOf(Courier->WalkCycles, SectorIndex + 1)), SectorAlpha);
	const float RunCycle = FMath::Lerp(CycleLength(RunDirA.GetSequence(), CyclesOf(Courier->RunCycles, SectorIndex)),
		CycleLength(RunDirB.GetSequence(), CyclesOf(Courier->RunCycles, SectorIndex + 1)), SectorAlpha);
	const float Cycle = FMath::Max(FMath::Lerp(WalkCycle, RunCycle, WalkRun.Alpha), 0.05f);
	const float ClipSpeed = FMath::Lerp(Courier->WalkClipSpeed, Courier->RunClipSpeed, WalkRun.Alpha);
	const float LocoRate = Speed > 5.0f ? FMath::Clamp(Speed / FMath::Max(ClipSpeed, 1.0f), Courier->MinPlayRate, Courier->MaxPlayRate) : 0.0f;
	LocoCycles = FMath::Fmod(LocoCycles + Dt * LocoRate / Cycle, 6.0f);
	Courier->GaitCycles = LocoCycles;
	auto Place = [this](FAnimNode_SequencePlayer_Standalone& Player, int32 Cycles)
	{
		const UAnimSequenceBase* Clip = Player.GetSequence();
		const float Length = Clip ? Clip->GetPlayLength() : 0.0f;
		Player.SetPlayRate(0.0f);
		Player.SetAccumulatedTime(Length > 0.0f ? FMath::Fmod(LocoCycles, float(Cycles)) * Length / Cycles : 0.0f);
	};
	Place(WalkDirA, CyclesOf(Courier->WalkCycles, SectorIndex));
	Place(WalkDirB, CyclesOf(Courier->WalkCycles, SectorIndex + 1));
	Place(RunDirA, CyclesOf(Courier->RunCycles, SectorIndex));
	Place(RunDirB, CyclesOf(Courier->RunCycles, SectorIndex + 1));

	// In the air: a jump plays its take-off at once; walking off a ledge waits a moment, then joins the jump clip
	// in its air pose. A long fall turns into flailing. Landing squashes the knees.
	const bool bFalling = Movement && Movement->IsFalling() && !bAttached;
	const float VelocityZ = Character ? Character->GetVelocity().Z : 0.0f;
	if (bFalling && !bWasFalling)
	{
		FallingTime = 0.0f;
		bJumped = VelocityZ > Courier->JumpDetectSpeed;
		bAirPoseStarted = bJumped;
		if (bJumped)
		{
			JumpPlayer.SetAccumulatedTime(0.0f);
			++Courier->JumpCount;
		}
	}
	if (bFalling)
	{
		FallingTime += Dt;
		LastAirVelocityZ = VelocityZ;
		if (!bAirPoseStarted && FallingTime > Courier->FallPoseDelay)
		{
			JumpPlayer.SetAccumulatedTime(Courier->AirPoseStartTime);
			bAirPoseStarted = true;
		}
	}
	else if (bWasFalling)
	{
		if (FallingTime >= Courier->LandMinAirTime && Courier->LandAnimation)
		{
			LandPlayer.SetAccumulatedTime(0.0f);
			LandTime = 0.0f;
			LandLength = Courier->LandAnimation->GetPlayLength();
			const float Impact = FMath::Clamp(-LastAirVelocityZ / Courier->LandFullSpeed, 0.35f, 1.0f);
			LandStrength = Impact * (Speed > Courier->FullWalkSpeed * 2.0f ? Courier->LandMovingScale : 1.0f);
			++Courier->LandCount;
		}
		FallingTime = 0.0f;
		bJumped = false;
		bAirPoseStarted = false;
	}
	bWasFalling = bFalling;
	FallAlpha = FMath::FInterpTo(FallAlpha, bFalling && bAirPoseStarted ? 1.0f : 0.0f, Dt, bFalling ? 18.0f : 14.0f);
	FlailAlpha = FMath::FInterpTo(FlailAlpha, bFalling && FallingTime > Courier->FlailAfterTime ? 1.0f : 0.0f, Dt, 4.0f);
	Air.Alpha = FallAlpha;
	AirPose.Alpha = FlailAlpha;

	float LandAlpha = 0.0f;
	if (LandTime >= 0.0f)
	{
		LandTime += Dt;
		const float FadeIn = FMath::Clamp(LandTime / 0.04f, 0.0f, 1.0f);
		const float FadeOut = FMath::Clamp((LandLength - LandTime) / FMath::Max(LandLength * 0.5f, 0.01f), 0.0f, 1.0f);
		LandAlpha = LandStrength * FMath::Min(FadeIn, FadeOut);
		if (LandTime >= LandLength || bFalling)
		{
			LandTime = -1.0f;
			LandAlpha = 0.0f;
		}
	}
	LandBlend.Alpha = LandAlpha;

	// Carrying: arms forward, then the hands onto the box grips.
	// A hand cart's handle is held the same way (arms forward, hands on the grips).
	const bool bCarrying = Character && (Character->HasHeldPackage() || Character->IsPushingCart());
	CarryAlpha = FMath::FInterpTo(CarryAlpha, bCarrying ? 1.0f : 0.0f, Dt, 10.0f);
	CarryLayer.BlendWeights[0] = CarryAlpha;
	if (bCarrying)
	{
		// First person grips every box near its top edge, so no low hug there.
		UnderAlpha = FMath::FInterpTo(UnderAlpha, !bFirstPerson && Character->IsCarryingLowSideGrip() ? 1.0f : 0.0f, Dt, 10.0f);
	}
	CarryStyle.Alpha = UnderAlpha;
	FTransform GripA, GripB;
	// The first-person arms (the owner's copy on the camera) aim their hands in their own space.
	const bool bHasGrips = bCarrying && Character->GetHeldPackageHandIKTargetsInSpace(Courier->GetSkelMeshComponent(), GripA, GripB,
		bFirstPerson);
	IKAlpha = FMath::FInterpTo(IKAlpha, bHasGrips ? 1.0f : 0.0f, Dt, 10.0f);
	if (bHasGrips)
	{
		// Whichever grip is on the character's left (+Y in mesh space) goes to the left hand.
		const bool bASLeft = GripA.GetLocation().Y >= GripB.GetLocation().Y;
		const FVector LeftGrip = bASLeft ? GripA.GetLocation() : GripB.GetLocation();
		const FVector RightGrip = bASLeft ? GripB.GetLocation() : GripA.GetLocation();
		const FVector LeftShoulder = Courier->ShoulderPosition;
		const FVector RightShoulder(Courier->ShoulderPosition.X, -Courier->ShoulderPosition.Y, Courier->ShoulderPosition.Z);
		LeftHandIK.EffectorLocation = LeftGrip - (LeftGrip - LeftShoulder).GetSafeNormal() * Courier->HandPalmOffset;
		RightHandIK.EffectorLocation = RightGrip - (RightGrip - RightShoulder).GetSafeNormal() * Courier->HandPalmOffset;
		// The hand has thickness: keep it on the box side instead of half inside it (away from the box's middle).
		const FVector Middle = (LeftGrip + RightGrip) * 0.5f;
		const float SurfaceOffset = Courier->HandSurfaceOffset / FMath::Max(Courier->GetSkelMeshComponent()->GetComponentScale().X, 0.01f);
		LeftHandIK.EffectorLocation += FVector(LeftGrip - Middle).GetSafeNormal2D() * SurfaceOffset;
		RightHandIK.EffectorLocation += FVector(RightGrip - Middle).GetSafeNormal2D() * SurfaceOffset;
	}
	// Standing empty-handed: upper arms a little closer to the body (about the forward axis; +Y is the left side).
	// Standing, walking and running alike (진우 11-24); not while carrying (the hands are on the box) or downed.
	const float IdleArmAlpha = bFirstPerson ? 0.0f : (1.0f - CarryAlpha) * (1.0f - DownedAlpha);
	// Autotest: "-WPIdleArm=12" tries another angle without a rebuild (tp_idle shots).
	static const float IdleArmOverride = []() { float Value = -1000.0f; FParse::Value(FCommandLine::Get(), TEXT("WPIdleArm="), Value); return Value; }();
	const float IdleArmLowerDeg = IdleArmOverride > -999.0f ? IdleArmOverride : Courier->IdleArmLower;
	LeftIdleArm.Rotation = FRotator(0.0f, 0.0f, -IdleArmLowerDeg);
	RightIdleArm.Rotation = FRotator(0.0f, 0.0f, IdleArmLowerDeg);
	LeftIdleArm.Alpha = IdleArmAlpha;
	RightIdleArm.Alpha = IdleArmAlpha;
	// First person: wide shoulders, fixed to the camera (the arms come in from the screen edges, outside the box).
	// Autotest: "-WPFpSpread=40" tries another width without a rebuild.
	static const float SpreadOverride = []() { float Value = -1.0f; FParse::Value(FCommandLine::Get(), TEXT("WPFpSpread="), Value); return Value; }();
	ShoulderSpread = bFirstPerson ? (SpreadOverride >= 0.0f ? SpreadOverride : Courier->FirstPersonShoulderSpread) : 0.0f;
	LeftShoulderSpread.Translation = FVector(0.0, ShoulderSpread, 0.0);
	RightShoulderSpread.Translation = FVector(0.0, -ShoulderSpread, 0.0);
	LeftShoulderSpread.Alpha = ShoulderSpread > 0.01f ? 1.0f : 0.0f;
	RightShoulderSpread.Alpha = LeftShoulderSpread.Alpha;
	const float ArmStretch = bFirstPerson ? Courier->FirstPersonArmStretch : Courier->MaxArmStretch;
	for (FAnimNode_TwoBoneIK* IK : { &LeftHandIK, &RightHandIK })
	{
		IK->bAllowStretching = ArmStretch > 1.0f;
		IK->StartStretchRatio = 1.0;
		IK->MaxStretchScale = ArmStretch;
	}
	LeftHandIK.JointTargetLocation = FMath::Lerp(Courier->LeftElbowTarget, Courier->LeftLowElbowTarget, UnderAlpha);
	RightHandIK.JointTargetLocation = FMath::Lerp(Courier->RightElbowTarget, Courier->RightLowElbowTarget, UnderAlpha);
	LeftHandIK.Alpha = IKAlpha;
	RightHandIK.Alpha = IKAlpha;

	// One-shot actions.
	if (Courier->PendingAction != ECourierAction::None)
	{
		ActiveAction = Courier->PendingAction;
		Courier->PendingAction = ECourierAction::None;
		UAnimSequenceBase* Clip = Courier->GetActionAnimation(ActiveAction);
		FAnimNode_SequencePlayer_Standalone& Player = ActiveAction == ECourierAction::Stumble ? FullActionPlayer : UpperActionPlayer;
		Player.SetSequence(Clip);
		Player.SetAccumulatedTime(0.0f);
		ActionTime = 0.0f;
		ActionLength = Clip ? Clip->GetPlayLength() : 0.0f;
		if (!Clip)
		{
			ActiveAction = ECourierAction::None;
		}
	}
	float ActionWeight = 0.0f;
	if (ActiveAction != ECourierAction::None)
	{
		ActionTime += Dt;
		const float FadeIn = FMath::Clamp(ActionTime / 0.08f, 0.0f, 1.0f);
		const float FadeOut = FMath::Clamp((ActionLength - ActionTime) / 0.15f, 0.0f, 1.0f);
		ActionWeight = FMath::Min(FadeIn, FadeOut);
		if (ActionTime >= ActionLength)
		{
			ActiveAction = ECourierAction::None;
			ActionWeight = 0.0f;
		}
	}
	const bool bFullBody = ActiveAction == ECourierAction::Stumble;
	UpperActionLayer.BlendWeights[0] = bFullBody ? 0.0f : ActionWeight;
	FullActionBlend.Alpha = bFullBody ? ActionWeight : 0.0f;

	// Downed overrides everything.
	const bool bDowned = Character && Character->HealthComponent && Character->HealthComponent->bIsDowned;
	DownedAlpha = FMath::FInterpTo(DownedAlpha, bDowned ? 1.0f : 0.0f, Dt, 6.0f);
	DownedBlend.Alpha = DownedAlpha;
	if (bDowned)
	{
		LeftHandIK.Alpha = 0.0f;
		RightHandIK.Alpha = 0.0f;
	}

	// First-person arms with empty hands: a ready pose low in the view (FPS style), bobbing with the steps, fading out
	// for one-shot actions so the throw / press shows.
	if (bFirstPerson)
	{
		const USceneComponent* View = Courier->GetSkelMeshComponent()->GetAttachParent();
		const bool bReady = View && !bHasGrips && !bDowned;
		ReadyAlpha = FMath::FInterpTo(ReadyAlpha, bReady ? 1.0f - ActionWeight : 0.0f, Dt, 12.0f);
		if (View && !bHasGrips)
		{
			FirstPersonBobPhase = FMath::Fmod(FirstPersonBobPhase + Dt * FMath::Lerp(Courier->FirstPersonBobRate.X, Courier->FirstPersonBobRate.Y, WalkRun.Alpha) * MoveAlpha, 1.0f);
			const float Bob = FMath::Sin(FirstPersonBobPhase * UE_TWO_PI) * Courier->FirstPersonBob * MoveAlpha;
			const FTransform& ViewWorld = View->GetComponentTransform();
			const FTransform& MeshWorld = Courier->GetSkelMeshComponent()->GetComponentTransform();
			// Empty hands pull back instead of pushing into a wall in front of the face (as in Big Walk).
			auto Retract = [Courier, Character, &ViewWorld](const FVector& Local) -> FVector
			{
				const FVector From = ViewWorld.GetLocation();
				const FVector To = ViewWorld.TransformPosition(Local);
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(FirstPersonHandRetract), false, Character);
				if (Character && Character->GetWorld() && Character->GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity,
					FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(Courier->FirstPersonHandRadius), Params))
				{
					return FVector(Hit.Location);
				}
				return To;
			};
			const FVector HandA = MeshWorld.InverseTransformPosition(Retract(Courier->FirstPersonReadyHand + FVector(0.0, 0.0, Bob)));
			const FVector HandB = MeshWorld.InverseTransformPosition(Retract(
				FVector(Courier->FirstPersonReadyHand.X, -Courier->FirstPersonReadyHand.Y, Courier->FirstPersonReadyHand.Z + Bob)));
			LeftHandIK.EffectorLocation = HandA.Y >= HandB.Y ? HandA : HandB;
			RightHandIK.EffectorLocation = HandA.Y >= HandB.Y ? HandB : HandA;
		}
		const float Alpha = bHasGrips ? IKAlpha : ReadyAlpha;
		LeftHandIK.Alpha = bDowned ? 0.0f : Alpha;
		RightHandIK.Alpha = bDowned ? 0.0f : Alpha;
	}

	// Looking up and down (others see it): spine, chest and head share the view pitch. Positive Y in mesh space
	// leans an upright bone forward, so looking down (negative pitch) is a positive lean.
	const float ViewPitch = Character ? FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch) : 0.0f;
	AimPitch = FMath::FInterpTo(AimPitch, FMath::Clamp(ViewPitch, -Courier->MaxAimPitch, Courier->MaxAimPitch), Dt, 15.0f);
	const float AimAlpha = bFirstPerson ? 0.0f : 1.0f - DownedAlpha;
	// Carrying, the body barely leans with the view (the box is right in front of the face), the head still nods.
	const float BodyScale = FMath::Lerp(1.0f, Courier->CarryAimBodyScale, CarryAlpha);
	const float HeadScale = AimPitch < 0.0f ? FMath::Lerp(1.0f, 0.6f, CarryAlpha) : 1.0f;
	SpineAim.Rotation = FRotator(AimPitch * Courier->AimPitchShare.X * BodyScale, 0.0f, 0.0f);
	ChestAim.Rotation = FRotator(AimPitch * Courier->AimPitchShare.Y * BodyScale, 0.0f, 0.0f);
	HeadAim.Rotation = FRotator(AimPitch * Courier->AimPitchShare.Z * HeadScale, 0.0f, 0.0f);
	SpineAim.Alpha = AimAlpha;
	ChestAim.Alpha = AimAlpha;
	HeadAim.Alpha = AimAlpha;
	Courier->AimPitchWeight = AimAlpha;

	// Ragdoll recovery: the limp pose fades out into whatever the graph is playing now.
	if (Courier->PendingRecoverBlendTime >= 0.0f)
	{
		RecoverSnapshot.Snapshot = Courier->PendingRecoverPose;
		RecoverLength = FMath::Max(Courier->PendingRecoverBlendTime, 0.05f);
		RecoverTime = 0.0f;
		Courier->PendingRecoverBlendTime = -1.0f;
	}
	RecoverSnapshot.PreUpdate(InAnimInstance);
	float RecoverAlpha = 0.0f;
	if (RecoverTime >= 0.0f)
	{
		RecoverAlpha = 1.0f - FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(RecoverTime / RecoverLength, 0.0f, 1.0f), 2.0f);
		RecoverTime += Dt;
		if (RecoverTime > RecoverLength)
		{
			RecoverTime = -1.0f;
		}
	}
	RecoverBlend.Alpha = RecoverAlpha;

	Courier->CarryWeight = CarryAlpha;
	Courier->CarryUnderWeight = UnderAlpha * CarryAlpha;
	Courier->AirWeight = FallAlpha;
	Courier->LandWeight = LandAlpha;
	Courier->RecoverWeight = RecoverAlpha;
	Courier->HandIKWeight = LeftHandIK.Alpha;
	Courier->FallWeight = FallAlpha;
	Courier->DownedWeight = DownedAlpha;
	Courier->CurrentAction = ActiveAction;
	if (ActiveAction != ECourierAction::None)
	{
		Courier->LastAction = ActiveAction;
	}
}

void FCourierAnimInstanceProxy::GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes)
{
	OutNodes.Append({ &IdlePlayer, &WalkDirA, &WalkDirB, &RunDirA, &RunDirB, &WalkDir, &RunDir, &FallPlayer, &JumpPlayer, &LandPlayer, &CarryPlayer, &CarryUnderPlayer,
		&UpperActionPlayer, &FullActionPlayer, &DownedPlayer,
		&WalkRun, &Ground, &AirPose, &Air, &LandBlend, &CarryStyle, &CarryLayer, &UpperActionLayer, &FullActionBlend, &DownedBlend,
		&RecoverSnapshot, &RecoverBlend, &ToComponent, &SpineAim, &ChestAim, &HeadAim, &LeftIdleArm, &RightIdleArm, &LeftShoulderSpread, &RightShoulderSpread, &LeftHandIK, &RightHandIK, &ToLocal });
}

UCourierAnimInstance::UCourierAnimInstance()
{
	auto Find = [](const TCHAR* Name) -> UAnimSequenceBase*
	{
		const FString Path = FString::Printf(TEXT("/Game/Character/CourierA1/V03/%s.%s"), Name, *FPaths::GetCleanFilename(Name));
		ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Finder(*Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	};
	IdleAnimation = Find(TEXT("AN_A1_Idle_Bent"));
	for (const TCHAR* Direction : { TEXT("F"), TEXT("FL"), TEXT("L"), TEXT("BL"), TEXT("B"), TEXT("BR"), TEXT("R"), TEXT("FR") })
	{
		WalkAnimations.Add(Find(*FString::Printf(TEXT("Preview/AN_A1_Waddle_%s"), Direction)));
		RunAnimations.Add(Find(*FString::Printf(TEXT("Preview/AN_A1_Scurry_%s"), Direction)));
	}
	// The waddle / scurry clips (configure_courier_anim_waddle.py) hold one gait cycle each.
	WalkCycles = { 1, 1, 1, 1, 1, 1, 1, 1 };
	RunCycles = { 1, 1, 1, 1, 1, 1, 1, 1 };
	FallAnimation = Find(TEXT("AN_A1_Fall"));
	CarryAnimation = Find(TEXT("AN_A1_CarryPose"));
	CarryLowAnimation = Find(TEXT("AN_A1_CarryLow"));
	JumpAnimation = Find(TEXT("AN_A1_Jump"));
	LandAnimation = Find(TEXT("AN_A1_Land"));
	DownedAnimation = Find(TEXT("AN_A1_Downed"));
	ThrowAnimation = Find(TEXT("AN_A1_Throw"));
	InteractAnimation = Find(TEXT("AN_A1_Interact"));
	HitAnimation = Find(TEXT("AN_A1_Hit"));
	StumbleAnimation = Find(TEXT("AN_A1_Stumble"));
}

void UCourierAnimInstance::ApplyLookClips()
{
	const AWeirdPackageCharacter* Character = Cast<AWeirdPackageCharacter>(GetOwningActor());
	const UCourierLookDefinition* Look = Character ? Character->GetCourierLook() : nullptr;
	const USkeletalMeshComponent* Component = GetSkelMeshComponent();
	const USkeletalMesh* OwnMesh = Component ? Component->GetSkeletalMeshAsset() : nullptr;
	// Only clips made for this component's skeleton: a body whose look has no first-person arms yet keeps the
	// default arms (A1's skeleton), and those must keep A1's clips.
	if (!Look || !Look->Mesh || !OwnMesh || Look->Mesh->GetSkeleton() != OwnMesh->GetSkeleton())
	{
		return;
	}
	auto Take = [](TObjectPtr<UAnimSequenceBase>& Into, const TObjectPtr<UAnimSequenceBase>& From)
	{
		if (From)
		{
			Into = From;
		}
	};
	Take(IdleAnimation, Look->IdleAnimation);
	Take(FallAnimation, Look->FallAnimation);
	Take(CarryAnimation, Look->CarryAnimation);
	Take(CarryLowAnimation, Look->CarryLowAnimation);
	Take(JumpAnimation, Look->JumpAnimation);
	Take(LandAnimation, Look->LandAnimation);
	Take(DownedAnimation, Look->DownedAnimation);
	Take(ThrowAnimation, Look->ThrowAnimation);
	Take(InteractAnimation, Look->InteractAnimation);
	Take(HitAnimation, Look->HitAnimation);
	Take(StumbleAnimation, Look->StumbleAnimation);
	if (Look->WalkAnimations.Num() == 8)
	{
		WalkAnimations = Look->WalkAnimations;
		WalkCycles = Look->WalkCycles.Num() == 8 ? Look->WalkCycles : TArray<int32>({ 1, 1, 1, 1, 1, 1, 1, 1 });
	}
	if (Look->RunAnimations.Num() == 8)
	{
		RunAnimations = Look->RunAnimations;
		RunCycles = Look->RunCycles.Num() == 8 ? Look->RunCycles : TArray<int32>({ 1, 1, 1, 1, 1, 1, 1, 1 });
	}
	if (Look->WalkClipSpeed > 0.0f)
	{
		WalkClipSpeed = Look->WalkClipSpeed;
	}
	if (Look->RunClipSpeed > 0.0f)
	{
		RunClipSpeed = Look->RunClipSpeed;
	}
	ShoulderPosition = Look->ShoulderPosition;
	if (Look->MaxArmStretch > 0.0f)
	{
		MaxArmStretch = Look->MaxArmStretch;
	}
	if (Look->FirstPersonArmStretch > 0.0f)
	{
		FirstPersonArmStretch = Look->FirstPersonArmStretch;
	}
	// Autotest (2026-12-21, 진우: how far do the arms stretch?): "-WPArmStretch=1.3" tries another third-person limit.
	FParse::Value(FCommandLine::Get(), TEXT("WPArmStretch="), MaxArmStretch);
}

void UCourierAnimInstance::PlayAction(ECourierAction Action)
{
	PendingAction = Action;
}

void UCourierAnimInstance::StartRagdollRecovery(const FPoseSnapshot& LimpPose, float BlendTime)
{
	PendingRecoverPose = LimpPose;
	PendingRecoverBlendTime = BlendTime;
}

UAnimSequenceBase* UCourierAnimInstance::GetActionAnimation(ECourierAction Action) const
{
	switch (Action)
	{
	case ECourierAction::Throw: return ThrowAnimation;
	case ECourierAction::Interact: return InteractAnimation;
	case ECourierAction::Hit: return HitAnimation;
	case ECourierAction::Stumble: return StumbleAnimation;
	default: return nullptr;
	}
}

FAnimInstanceProxy* UCourierAnimInstance::CreateAnimInstanceProxy()
{
	return &CourierProxy;
}

void UCourierAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
}
