// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TravelLoadingScreen.generated.h"

class UTexture2D;
struct FTravelLoadingScene;
struct FWorldContext;

/**
 * The screen while the team changes maps (2026-12-30, 진우 picked C "밤길 트럭"): the truck drives past houses and street
 * lamps, by night to the neighbourhood, at daybreak back to the warehouse, with one tip on a paper strip.
 *
 * Every machine shows its own. It starts when the server announces the travel (AWeirdPackagePlayerController::
 * PreClientTravel) or, for travels without that (menu, joining), when the map starts to load, and goes away once the
 * player stands in the new map and all of it is there: the team, the grass, textures, shaders, even frames. While the map loads the game thread is busy, so the
 * engine's movie player draws a second copy of the same scene (not in PIE: there the picture stands still meanwhile).
 */
UCLASS()
class WEIRDPACKAGE_API UTravelLoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The server is about to change to this map (a travel URL). */
	void BeginTravel(const FString& URL);
	/** Console "wp.LoadingScreen neighborhood | return | warehouse | menu | off": look at it without travelling. */
	void Preview(const FString& Which);
	bool IsShown() const { return Scene.IsValid(); }
	/** Shown and not yet on its way out. */
	bool IsCovering() const;

private:
	enum class EDestination : uint8 { Neighborhood, Return, Warehouse, Menu, Other, Start };

	EDestination FindDestination(const FString& URL) const;
	void Show(EDestination Destination, bool bFadeIn);
	/** The first map of the process: the start screen stays until that map can be seen. */
	void ShowStart();
	/** Draws the start screen at once: the engine needs seconds for its first frames and leaves the window black meanwhile. */
	void PaintStart();
	void Finish();
	void Remove();
	bool Tick(float DeltaTime);
	bool HasArrived() const;
	/** What of the new map is still missing, or null when all of it is there. */
	const TCHAR* GetMissing(double SinceArrival) const;
	/** Nobody walks around behind the screen. */
	void HoldInput(bool bHold);
	void HandlePreLoadMap(const FWorldContext& Context, const FString& MapName);
	void HandlePostLoadMap(UWorld* World);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error);

	/** Kept loaded: the movie player draws them from another thread while the old map is thrown away. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Textures;

	TSharedPtr<FTravelLoadingScene, ESPMode::ThreadSafe> Scene;
	TSharedPtr<SWidget> Widget;
	EDestination ShownDestination = EDestination::Other;
	bool bPreview = false;
	/** When the new map was loaded (platform seconds), 0 before that. */
	double LoadedAt = 0.0;
	double ArrivedAt = 0.0;
	/** The start screen's bar code runs to its end from here. */
	double FilledAt = 0.0;
	/** Players in the old map: the new one is not shown before they are all there too. */
	int32 ExpectedPlayers = 0;
	const TCHAR* LastMissing = nullptr;
	TWeakObjectPtr<class APlayerController> HeldController;
	int32 SmoothFrames = 0;
	int32 LastTip = INDEX_NONE;
	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle InitCompleteHandle, BeginFrameHandle;
	int32 StartPaints = 0;
	FDelegateHandle PreLoadHandle, PostLoadHandle, TravelFailureHandle;
};
