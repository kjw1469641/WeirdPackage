// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldFeedbackCue.h"

#include "Animation/AnimationAsset.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

void UWorldFeedbackLibrary::PlayFeedbackCue(
	UObject* WorldContextObject,
	const FWorldFeedbackCue& Cue,
	const FTransform& CueTransform,
	UMeshComponent* MaterialTarget)
{
	if (!WorldContextObject || !GEngine)
	{
		return;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (Cue.Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(
			WorldContextObject,
			Cue.Sound,
			CueTransform.GetLocation(),
			CueTransform.Rotator(),
			Cue.VolumeMultiplier,
			Cue.PitchMultiplier);
	}

	if (Cue.NiagaraSystem)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			WorldContextObject,
			Cue.NiagaraSystem,
			CueTransform.GetLocation(),
			CueTransform.Rotator(),
			Cue.EffectScale);
	}

	AActor* ContextActor = Cast<AActor>(WorldContextObject);
	UMeshComponent* ResolvedMaterialTarget = MaterialTarget;
	if (!ResolvedMaterialTarget && ContextActor && Cue.ReplacementMaterial)
	{
		TArray<UMeshComponent*> MeshComponents;
		ContextActor->GetComponents<UMeshComponent>(MeshComponents);
		for (UMeshComponent* MeshComponent : MeshComponents)
		{
			if (MeshComponent && (Cue.TargetComponentTag.IsNone() || MeshComponent->ComponentHasTag(Cue.TargetComponentTag)))
			{
				ResolvedMaterialTarget = MeshComponent;
				break;
			}
		}
	}

	if (ResolvedMaterialTarget && Cue.ReplacementMaterial)
	{
		ResolvedMaterialTarget->SetMaterial(Cue.MaterialSlot, Cue.ReplacementMaterial);
	}

	if (Cue.Animation)
	{
		USkeletalMeshComponent* AnimationTarget = Cast<USkeletalMeshComponent>(MaterialTarget);
		if (!AnimationTarget && ContextActor)
		{
			TArray<USkeletalMeshComponent*> SkeletalMeshComponents;
			ContextActor->GetComponents<USkeletalMeshComponent>(SkeletalMeshComponents);
			for (USkeletalMeshComponent* SkeletalMeshComponent : SkeletalMeshComponents)
			{
				if (SkeletalMeshComponent && (Cue.TargetComponentTag.IsNone() || SkeletalMeshComponent->ComponentHasTag(Cue.TargetComponentTag)))
				{
					AnimationTarget = SkeletalMeshComponent;
					break;
				}
			}
		}

		if (AnimationTarget)
		{
			AnimationTarget->PlayAnimation(Cue.Animation, Cue.bLoopAnimation);
		}
	}
}
