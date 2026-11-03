// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WorldFeedbackCue.generated.h"

class UMaterialInterface;
class UMeshComponent;
class UNiagaraSystem;
class USoundBase;
class UAnimationAsset;

/** Asset-driven presentation that can be executed consistently from replicated C++ events. */
USTRUCT(BlueprintType)
struct WEIRDPACKAGE_API FWorldFeedbackCue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<UNiagaraSystem> NiagaraSystem;

	/** Optional material applied only when the caller supplies a mesh target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<UMaterialInterface> ReplacementMaterial;

	/** Optional single-node animation for a skeletal mesh owned by the actor playing this cue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	TObjectPtr<UAnimationAsset> Animation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	bool bLoopAnimation = false;

	/** When set, automatic material/animation lookup uses only components carrying this tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	FName TargetComponentTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0"))
	float VolumeMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.01"))
	float PitchMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback")
	FVector EffectScale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0"))
	int32 MaterialSlot = 0;
};

UCLASS()
class WEIRDPACKAGE_API UWorldFeedbackLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Plays configured local presentation. Replication remains the caller's responsibility. */
	UFUNCTION(BlueprintCallable, Category = "Feedback", meta = (WorldContext = "WorldContextObject"))
	static void PlayFeedbackCue(
		UObject* WorldContextObject,
		const FWorldFeedbackCue& Cue,
		const FTransform& CueTransform,
		UMeshComponent* MaterialTarget = nullptr);
};
