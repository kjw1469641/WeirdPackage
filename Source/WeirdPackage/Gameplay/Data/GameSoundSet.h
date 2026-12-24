// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameSoundSet.generated.h"

class UAudioComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;
class USoundBase;

/** Log every sound the game asks for (tests run with -nosound): -LogCmds="LogWPSound Verbose". */
DECLARE_LOG_CATEGORY_EXTERN(LogWPSound, Log, All);

/** One kind of sound: a few takes of it, picked at random. How far it carries is set on the sound itself (attenuation). */
USTRUCT(BlueprintType)
struct WEIRDPACKAGE_API FGameSound
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TArray<TObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0"))
	float Volume = 1.0f;

	/** Pitch varies by up to this much either way, so repeats do not sound the same. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float PitchJitter = 0.06f;

	/** A random take, never the same one twice in a row. Null when none is set. */
	USoundBase* Pick() const;

private:
	mutable int32 LastPick = INDEX_NONE;
};

/** Footsteps on one kind of floor. A floor is told by its tag (floors made in code) or by its material (floors placed in a map). */
USTRUCT(BlueprintType)
struct WEIRDPACKAGE_API FFloorFootsteps
{
	GENERATED_BODY()

	/** Tag on the component stepped on, or on its actor: FloorRoad, FloorSteel, FloorWood ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor")
	FName Floor;

	/** Floors without a tag: any of these as the component's first material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor")
	FGameSound Sound;
};

/** The game's shared sounds, `/Game/Audio/DA_GameSounds` (configure_game_sounds.py). Volumes can be changed there without a build. */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UGameSoundSet : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Kept loaded by the game instance. Null in worlds without one. */
	static const UGameSoundSet* Get(const UObject* WorldContext);

	/** Plays on this machine only (nothing on a dedicated server). Replication is the caller's business. */
	static void Play(const UObject* WorldContext, FGameSound UGameSoundSet::* Which, const FVector& Location,
		float VolumeScale = 1.0f, float PitchScale = 1.0f);
	static void Play(const UObject* WorldContext, const FGameSound& Entry, const FVector& Location, float VolumeScale = 1.0f, float PitchScale = 1.0f);

	/** The step for what is underfoot: by tag, then by material, else the carpet one (Footstep). */
	const FGameSound& FootstepOn(const UPrimitiveComponent* Ground) const;

	/**
	 * A component for a sound that keeps going (engine, hum), at its entry's volume; the caller plays and stops it.
	 * Null on a dedicated server or when no sound is set. How far it carries is set on the sound itself.
	 */
	static UAudioComponent* MakeLoop(AActor* Owner, FGameSound UGameSoundSet::* Which, USceneComponent* Parent,
		const FVector& RelativeLocation = FVector::ZeroVector);

	/** Carpet, and any floor not listed in FloorFootsteps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Courier")
	FGameSound Footstep;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Courier", meta = (TitleProperty = "Floor"))
	TArray<FFloorFootsteps> FloorFootsteps;

	/** The player's own steps, at the ear all the time, are this much quieter than other people's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Courier", meta = (ClampMin = "0.0"))
	float OwnFootstepScale = 0.6f;

	/** Walking steps against running ones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Courier", meta = (ClampMin = "0.0"))
	float WalkFootstepScale = 0.65f;

	/** The couriers' short legs take about 7 steps a second, a drum roll. A step sooner than this (s) after the last one heard is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Courier", meta = (ClampMin = "0.0"))
	float MinFootstepGap = 0.24f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Courier")
	FGameSound Flashlight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Box")
	FGameSound BoxPick;

	/** Put down gently, or onto a truck shelf. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Box")
	FGameSound BoxSoft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Box")
	FGameSound BoxDrop;

	/** Close to, or past, the blow that damages it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Box")
	FGameSound BoxHit;

	/** Blackout corridor: a loop heard inside it, fading out over DarkAmbienceFade (cm) outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Corridor")
	FGameSound DarkAmbience;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Corridor", meta = (ClampMin = "0.0"))
	float DarkAmbienceFade = 400.0f;

	/** Now and then, somewhere along the dark. Each player's own machine decides when, so not everyone hears it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Corridor")
	FGameSound DarkDistant;

	/** Seconds between them, for a player inside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Corridor")
	FVector2D DarkDistantGap = FVector2D(12.0f, 28.0f);

	/** How far away (cm) along the corridor they seem to be. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dark Corridor")
	FVector2D DarkDistantRange = FVector2D(900.0f, 1800.0f);

	/** Barks and growls: one when the dog notices someone, then more while it chases. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard Dog")
	FGameSound DogVoice;

	/** Seconds between them during a chase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard Dog")
	FVector2D DogVoiceGap = FVector2D(2.5f, 4.5f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard Dog")
	FGameSound DogBite;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Robot Mower")
	FGameSound MowerLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Robot Mower")
	FGameSound MowerHit;

	/** Current in the fence, a loop. Quieter while it only warns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Electric Fence")
	FGameSound FenceLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Electric Fence", meta = (ClampMin = "0.0"))
	float FenceWarningScale = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Electric Fence")
	FGameSound FenceShock;

	/** Weak corridor floor: someone stands on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa Floor")
	FGameSound FloorCreak;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa Floor")
	FGameSound FloorCollapse;

	/** A loop while someone sits at the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Truck")
	FGameSound TruckEngine;

	/** Engine pitch standing still and at TruckEngineTopSpeed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Truck")
	FVector2D TruckEnginePitch = FVector2D(0.9f, 1.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Truck", meta = (ClampMin = "1.0"))
	float TruckEngineTopSpeed = 1500.0f;

	/** Getting in and out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Truck")
	FGameSound TruckDoor;

	/** Cargo door, then ramp: once for each as it moves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Truck")
	FGameSound CargoDoor;

	/** Heard all over the yard it rains on, fading out over RainFade (cm) outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rain")
	FGameSound RainLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rain", meta = (ClampMin = "0.0"))
	float RainFade = 900.0f;

	/** The cloud gathers: rain is about to start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rain")
	FGameSound Thunder;
};
