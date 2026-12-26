// Copyright Epic Games, Inc. All Rights Reserved.

#include "GuardDogAnimInstance.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "GuardDog.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Ground speed (cm/s) each clip is made for, at the model's own size. */
	constexpr float WalkClipSpeed = 98.0f;
	constexpr float SniffClipSpeed = 101.0f;
	constexpr float TrotClipSpeed = 343.0f;
	constexpr float GallopClipSpeed = 414.0f;
	/** Walk to trot, and trot to gallop (cm/s, the game's dog). */
	const FVector2D TrotSpeeds(110.0f, 170.0f);
	const FVector2D GallopSpeeds(235.0f, 275.0f);

	float Between(float Value, const FVector2D& Range)
	{
		return FMath::Clamp((Value - Range.X) / (Range.Y - Range.X), 0.0f, 1.0f);
	}
}

UGuardDogAnimInstance::UGuardDogAnimInstance()
{
	auto Find = [](const TCHAR* Name) -> UAnimSequenceBase*
	{
		ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Finder(*FString::Printf(TEXT("/Game/Neighborhood/GuardDog/AN_Dog_%s.AN_Dog_%s"), Name, Name));
		return Finder.Object;
	};
	Idle = Find(TEXT("Idle"));
	Walk = Find(TEXT("Walk"));
	Sniff = Find(TEXT("Sniff"));
	Trot = Find(TEXT("Trot"));
	Gallop = Find(TEXT("Gallop"));
	Shake = Find(TEXT("Shake"));
	Bark = Find(TEXT("Bark"));
	Bite = Find(TEXT("Bite"));
	BiteUp = Find(TEXT("Bite_Up"));
}

void UGuardDogAnimInstance::PlayAction(EGuardDogAction Action, float MaxSeconds)
{
	FClipPart Part;
	switch (Action)
	{
	case EGuardDogAction::Bark:
	{
		// The clip holds several barks: one of them, from just before the mouth opens.
		static const FVector2f Barks[] = { FVector2f(0.07f, 1.1f), FVector2f(1.6f, 2.25f), FVector2f(3.3f, 4.1f) };
		const FVector2f& One = Barks[FMath::RandHelper(UE_ARRAY_COUNT(Barks))];
		Part.Clip = Bark;
		Part.Start = One.X;
		Part.End = One.Y;
		break;
	}
	case EGuardDogAction::Bite:
	{
		// The wind-up is skipped: the bite has already landed, so the jaws have to close at once.
		const bool bUp = FMath::RandBool();
		Part.Clip = bUp ? BiteUp : Bite;
		Part.Start = bUp ? 0.36f : 0.2f;
		Part.End = Part.Clip ? Part.Clip->GetPlayLength() : 0.0f;
		break;
	}
	case EGuardDogAction::Shake:
		Part.Clip = Shake;
		Part.End = Part.Clip ? Part.Clip->GetPlayLength() : 0.0f;
		break;
	default:
		break;
	}
	if (Part.Clip)
	{
		Part.Rate = MaxSeconds > 0.0f ? FMath::Max(1.0f, (Part.End - Part.Start) / MaxSeconds) : 1.0f;
		Pending = Part;
		LastAction = Action;
	}
}

void FGuardDogAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FAnimInstanceProxy::Initialize(InAnimInstance);
	Slow.A.SetLinkNode(&WalkPlayer);
	Slow.B.SetLinkNode(&SniffPlayer);
	Fast.A.SetLinkNode(&TrotPlayer);
	Fast.B.SetLinkNode(&GallopPlayer);
	Move.A.SetLinkNode(&Slow);
	Move.B.SetLinkNode(&Fast);
	Ground.A.SetLinkNode(&IdlePlayer);
	Ground.B.SetLinkNode(&Move);
	ActionBlend.A.SetLinkNode(&Ground);
	ActionBlend.B.SetLinkNode(&ActionPlayer);
	for (FAnimNode_TwoWayBlend* Blend : { &Slow, &Fast, &Move, &Ground, &ActionBlend })
	{
		Blend->Alpha = 0.0f;
	}
	if (UGuardDogAnimInstance* Dog = Cast<UGuardDogAnimInstance>(InAnimInstance))
	{
		IdlePlayer.SetSequence(Dog->Idle);
		WalkPlayer.SetSequence(Dog->Walk);
		SniffPlayer.SetSequence(Dog->Sniff);
		TrotPlayer.SetSequence(Dog->Trot);
		GallopPlayer.SetSequence(Dog->Gallop);
		ActionPlayer.SetSequence(Dog->Bark);
	}
	for (FAnimNode_SequencePlayer_Standalone* Player : { &IdlePlayer, &WalkPlayer, &SniffPlayer, &TrotPlayer, &GallopPlayer })
	{
		Player->SetLoopAnimation(true);
	}
	// Placed by hand every frame, see PreUpdate.
	ActionPlayer.SetLoopAnimation(false);
	ActionPlayer.SetPlayRate(0.0f);
}

void FGuardDogAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	UGuardDogAnimInstance* Animation = Cast<UGuardDogAnimInstance>(InAnimInstance);
	const AGuardDog* Dog = Animation ? Cast<AGuardDog>(Animation->GetOwningActor()) : nullptr;
	if (!Dog)
	{
		return;
	}
	const float Scale = FMath::Max(Animation->GetSkelMeshComponent()->GetComponentScale().X, 0.01f);
	// Turning on the spot takes steps too.
	const float Speed = FMath::Max(Dog->ShownSpeed, FMath::Min(Dog->ShownTurnRate * 0.35f, 90.0f));
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Clamp(Speed / 40.0f, 0.0f, 1.0f), DeltaSeconds, 10.0f);
	SniffAlpha = FMath::FInterpTo(SniffAlpha, Dog->Mood == EGuardDogMood::Sniff ? 1.0f : 0.0f, DeltaSeconds, 5.0f);
	Ground.Alpha = MoveAlpha;
	Slow.Alpha = SniffAlpha;
	Move.Alpha = Between(Speed, TrotSpeeds);
	Fast.Alpha = Between(Speed, GallopSpeeds);
	Animation->Gait = Move.Alpha + Move.Alpha * Fast.Alpha;
	auto Pace = [Speed, Scale](FAnimNode_SequencePlayer_Standalone& Player, float ClipSpeed)
	{
		Player.SetPlayRate(FMath::Clamp(Speed / (ClipSpeed * Scale), 0.5f, 1.8f));
	};
	Pace(WalkPlayer, WalkClipSpeed);
	Pace(SniffPlayer, SniffClipSpeed);
	Pace(TrotPlayer, TrotClipSpeed);
	Pace(GallopPlayer, GallopClipSpeed);

	if (Animation->Pending.Clip)
	{
		ActionPlayer.SetSequence(Animation->Pending.Clip);
		ActionTime = Animation->Pending.Start;
		ActionEnd = Animation->Pending.End;
		ActionRate = Animation->Pending.Rate;
		Animation->Pending = UGuardDogAnimInstance::FClipPart();
	}
	// Running off ends a bark or a shake early.
	const bool bActing = ActionTime < ActionEnd - 0.18f && Dog->ShownSpeed < 150.0f;
	if (ActionTime < ActionEnd)
	{
		ActionTime = FMath::Min(ActionTime + DeltaSeconds * ActionRate, ActionEnd);
	}
	ActionAlpha = FMath::FInterpConstantTo(ActionAlpha, bActing ? 1.0f : 0.0f, DeltaSeconds, bActing ? 12.0f : 5.5f);
	ActionPlayer.SetAccumulatedTime(ActionTime);
	ActionBlend.Alpha = ActionAlpha;
}

void FGuardDogAnimInstanceProxy::GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes)
{
	OutNodes.Append({ &IdlePlayer, &WalkPlayer, &SniffPlayer, &TrotPlayer, &GallopPlayer, &ActionPlayer, &Slow, &Fast, &Move, &Ground, &ActionBlend });
}
