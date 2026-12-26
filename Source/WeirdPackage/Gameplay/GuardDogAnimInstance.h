// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNode_SequencePlayer.h"
#include "AnimNodes/AnimNode_TwoWayBlend.h"
#include "GuardDogAnimInstance.generated.h"

UENUM(BlueprintType)
enum class EGuardDogAction : uint8
{
	None,
	Bark,
	Bite,
	Shake
};

/**
 * Native graph (no Animation Blueprint): idle -> walk or sniff -> trot -> gallop by the speed the dog is seen to move at,
 * then one action (bark, bite, shake) over the whole body.
 */
USTRUCT()
struct WEIRDPACKAGE_API FGuardDogAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FGuardDogAnimInstanceProxy() = default;
	explicit FGuardDogAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual FAnimNode_Base* GetCustomRootNode() override { return &ActionBlend; }
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes) override;

private:
	FAnimNode_SequencePlayer_Standalone IdlePlayer;
	FAnimNode_SequencePlayer_Standalone WalkPlayer;
	FAnimNode_SequencePlayer_Standalone SniffPlayer;
	FAnimNode_SequencePlayer_Standalone TrotPlayer;
	FAnimNode_SequencePlayer_Standalone GallopPlayer;
	FAnimNode_SequencePlayer_Standalone ActionPlayer;
	FAnimNode_TwoWayBlend Slow;
	FAnimNode_TwoWayBlend Fast;
	FAnimNode_TwoWayBlend Move;
	FAnimNode_TwoWayBlend Ground;
	FAnimNode_TwoWayBlend ActionBlend;

	float MoveAlpha = 0.0f;
	float SniffAlpha = 0.0f;
	float ActionAlpha = 0.0f;
	float ActionTime = 0.0f;
	float ActionEnd = -1.0f;
	float ActionRate = 1.0f;
};

UCLASS(Transient)
class WEIRDPACKAGE_API UGuardDogAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

	friend struct FGuardDogAnimInstanceProxy;

public:
	UGuardDogAnimInstance();

	/** This machine only. MaxSeconds above 0 speeds the clip up so it ends in time. */
	void PlayAction(EGuardDogAction Action, float MaxSeconds = 0.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Idle;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Walk;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Sniff;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Trot;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Gallop;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Shake;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Bark;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> Bite;
	UPROPERTY(EditDefaultsOnly, Category = "Dog|Clips") TObjectPtr<UAnimSequenceBase> BiteUp;

	/** Last action started, kept after it ends (tests read this). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Dog")
	EGuardDogAction LastAction = EGuardDogAction::None;

	/** How far the running clips are blended in: 0 walk, 1 trot, 2 gallop (tests read this). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Dog")
	float Gait = 0.0f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return &DogProxy; }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override {}

private:
	FGuardDogAnimInstanceProxy DogProxy;

	/** One part of a clip, in its seconds. */
	struct FClipPart
	{
		UAnimSequenceBase* Clip = nullptr;
		float Start = 0.0f;
		float End = 0.0f;
		float Rate = 1.0f;
	};
	FClipPart Pending;
};
