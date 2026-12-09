// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "WarehouseTv.generated.h"

class USoundBase;
class UStaticMeshComponent;
class UTexture2D;
class UWarehouseTvWidget;
class UWidgetComponent;
class UMaterialInterface;

/** One slide of the training tape: its picture and what 상자 반장 says (keys in brackets follow the player's keys). */
USTRUCT(BlueprintType)
struct FWarehouseTvSlide
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV")
	TSoftObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (MultiLine = true))
	FText Line;
};

/**
 * The name the morning briefing uses for one kind of weird package: a plain name with no hint of what it does
 * (2026-12-02, 진우: "힌트가 많어"). A kind this player has not seen act up is "???".
 */
USTRUCT(BlueprintType)
struct FWarehouseTvPackageNote
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV")
	EPackageHandlingRule Rule = EPackageHandlingRule::Standard;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV")
	FText Name;
};

/**
 * The warehouse TV (STORY.md). Day 1 of a run (and after a game over): 「꿈결물류 신입 배송원 교육」, a VHS training tape
 * of 12 slides that loops; 상자 반장 "talks" in a blip voice while his subtitle is typed out (the only sound since
 * 2026-12-02: no chime, no jingle). From day 2: the morning briefing (day, yesterday's result, today's weird
 * packages, a shop note, a joke). Purely visual: every machine runs its own copy (not replicated), from the
 * replicated GameState (DeliveryDay, manifest, rating, money). The readable side faces the actor's +X.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AWarehouseTv : public AActor
{
	GENERATED_BODY()

public:
	AWarehouseTv();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TV")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TV")
	TObjectPtr<UStaticMeshComponent> Frame;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TV")
	TObjectPtr<UWidgetComponent> Screen;

	/**
	 * Screen brightness (widget tint). The warehouse exposure (EV -4) made the picture dim and hard to read; above 1
	 * the screen glows like a real TV.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (ClampMin = "0.1"))
	float ScreenBrightness = 2.2f;

	/** Screen material that does not clamp the tint (M_TvScreen); without it the engine widget material is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV")
	TSoftObjectPtr<UMaterialInterface> ScreenMaterial;

	/**
	 * Screen size in cm (the frame adds a border). 2026-12-08: tried 1.4x (672x378), back to 480x270 the same day;
	 * the far-away problem was the unfiltered picture (M_TvScreen now averages it), not the size.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV")
	FVector2D ScreenSize = FVector2D(480.0f, 270.0f);

	/** Subtitle letter size (px on the 1920x1080 picture; 48 before 2026-12-08). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (ClampMin = "16"))
	int32 SubtitleFontSize = 64;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Tape")
	TArray<FWarehouseTvSlide> Slides;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Briefing")
	TSoftObjectPtr<UTexture2D> BriefingBackground;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Briefing")
	TSoftObjectPtr<UTexture2D> ChiefPicture;

	/** Main menu backdrop (L_MainMenu, 2026-12-02 진우: "대기 화면"): this still picture, no sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Briefing")
	TSoftObjectPtr<UTexture2D> IdlePicture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Briefing")
	TArray<FWarehouseTvPackageNote> PackageNotes;

	/** One is said each day, in turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Briefing")
	TArray<FText> ShopNews;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Briefing")
	TArray<FText> Jokes;

	/** 상자 반장's voice, the only TV sound (2026-12-02, 진우: "띵동 소리는 없애고 글자 뽁뽁 하는 소리만"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Sound")
	TSoftObjectPtr<USoundBase> BlipSound;

	/** Subtitle typing speed (letters per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (ClampMin = "1.0"))
	float LettersPerSecond = 13.0f;

	/** A blip every this many letters (spaces and punctuation are silent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (ClampMin = "1"))
	int32 LettersPerBlip = 2;

	/** Blip pitch range (the voice wobbles between these). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV")
	FVector2D BlipPitchRange = FVector2D(0.85f, 1.3f);

	/** Seconds a finished line stays up before the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (ClampMin = "0.5"))
	float HoldSeconds = 3.0f;

	/** Seconds of tape noise before the tape starts over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV", meta = (ClampMin = "0.0"))
	float LoopPauseSeconds = 4.0f;

	/** Blip volume (2026-12-02: 0.8 was too loud). The settings' master volume applies on top. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TV|Sound", meta = (ClampMin = "0.0"))
	float SoundVolume = 0.4f;

	/** Auto test: jumps to a line (slide on the tape, line in the briefing) with the whole line typed. */
	void DebugShowLine(int32 LineIndex);

	bool IsPlayingTape() const { return bTapeMode; }
	int32 GetLineCount() const { return Lines.Num(); }

protected:
	virtual void BeginPlay() override;

private:
	/** Waits for the replicated day, then starts the tape (day 1) or the briefing. */
	void TryStart();
	void StartTape();
	/** The main menu: the idle picture with "■ 대기" at the top, nothing plays. */
	void StartIdle();
	void StartBriefing();
	void StartLine(int32 Index);
	void PlaySound(const TSoftObjectPtr<USoundBase>& Sound, float Pitch = 1.0f);
	void UpdateOsd();
	void ApplyLayout();
	/** The briefing lines and the notes on screen, from the GameState as it is now. */
	void BuildBriefing(FText& OutNotes);

	UWarehouseTvWidget* GetTvWidget() const;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FrameMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> LoadedSlides;

	/** Sounds are heard near the TV only (made at runtime: inner 4 m, fading out over 18 m). */
	UPROPERTY(Transient)
	TObjectPtr<class USoundAttenuation> Attenuation;

	/** Tape clock for the on-screen time (04:MM AM). */
	float TapeClock = 0.0f;

	bool bStarted = false;
	bool bTapeMode = true;
	int32 Day = 1;
	/** Lines being said (tape: one per slide; briefing: built from the GameState). */
	TArray<FText> Lines;
	int32 LineIndex = -1;
	float LineTime = 0.0f;
	int32 TypedLetters = -1;
	float LoopPause = 0.0f;
	FTimerHandle StartTimerHandle;
};
