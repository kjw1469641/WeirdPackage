// Copyright Epic Games, Inc. All Rights Reserved.

#include "GameSoundSet.h"

#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"

DEFINE_LOG_CATEGORY(LogWPSound);

USoundBase* FGameSound::Pick() const
{
	if (Sounds.IsEmpty())
	{
		return nullptr;
	}
	int32 Index = FMath::RandHelper(Sounds.Num());
	if (Index == LastPick)
	{
		Index = (Index + 1) % Sounds.Num();
	}
	LastPick = Index;
	return Sounds[Index];
}

const UGameSoundSet* UGameSoundSet::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UWeirdPackageGameInstance* GameInstance = World ? World->GetGameInstance<UWeirdPackageGameInstance>() : nullptr;
	return GameInstance ? GameInstance->GameSounds.Get() : nullptr;
}

void UGameSoundSet::Play(const UObject* WorldContext, FGameSound UGameSoundSet::* Which, const FVector& Location, float VolumeScale, float PitchScale)
{
	if (const UGameSoundSet* Set = Get(WorldContext))
	{
		Play(WorldContext, Set->*Which, Location, VolumeScale, PitchScale);
	}
}

const FGameSound& UGameSoundSet::FootstepOn(const UPrimitiveComponent* Ground) const
{
	if (Ground)
	{
		const AActor* Owner = Ground->GetOwner();
		const UMaterialInterface* Material = Ground->GetMaterial(0);
		const FSoftObjectPath MaterialPath(Material);
		for (const FFloorFootsteps& Entry : FloorFootsteps)
		{
			if (!Entry.Floor.IsNone() && (Ground->ComponentHasTag(Entry.Floor) || (Owner && Owner->ActorHasTag(Entry.Floor))))
			{
				return Entry.Sound;
			}
		}
		for (const FFloorFootsteps& Entry : FloorFootsteps)
		{
			if (Material && Entry.Materials.ContainsByPredicate([&MaterialPath](const TSoftObjectPtr<UMaterialInterface>& Listed) { return Listed.ToSoftObjectPath() == MaterialPath; }))
			{
				return Entry.Sound;
			}
		}
	}
	return Footstep;
}

void UGameSoundSet::Play(const UObject* WorldContext, const FGameSound& Entry, const FVector& Location, float VolumeScale, float PitchScale)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USoundBase* Sound = Entry.Pick();
	const float Volume = Entry.Volume * VolumeScale;
	UE_LOG(LogWPSound, Verbose, TEXT("%s volume %.2f at %s"), *GetNameSafe(Sound), Volume, *Location.ToCompactString());
	if (Sound && Volume > 0.0f)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume,
			PitchScale * FMath::FRandRange(1.0f - Entry.PitchJitter, 1.0f + Entry.PitchJitter));
	}
}

UAudioComponent* UGameSoundSet::MakeLoop(AActor* Owner, FGameSound UGameSoundSet::* Which, USceneComponent* Parent, const FVector& RelativeLocation)
{
	const UGameSoundSet* Set = IsValid(Owner) && !Owner->IsNetMode(NM_DedicatedServer) ? Get(Owner) : nullptr;
	USoundBase* Sound = Set ? (Set->*Which).Pick() : nullptr;
	if (!Sound)
	{
		return nullptr;
	}
	UAudioComponent* Loop = NewObject<UAudioComponent>(Owner);
	Loop->bAutoActivate = false;
	Loop->SetupAttachment(Parent);
	Loop->SetRelativeLocation(RelativeLocation);
	Loop->SetSound(Sound);
	Loop->SetVolumeMultiplier((Set->*Which).Volume);
	Loop->RegisterComponent();
	UE_LOG(LogWPSound, Verbose, TEXT("%s loop ready on %s"), *Sound->GetName(), *Owner->GetName());
	return Loop;
}
