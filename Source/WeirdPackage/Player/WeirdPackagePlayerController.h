// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WeirdPackagePlayerController.generated.h"

class UDeliveryHUDViewModel;
class UDeliveryJournalWidget;
class UDeliveryRoundEndConfirmationWidget;
class UUserWidget;
class ADeliveryRoundEndZone;
class AWeirdPackageGameState;
class AShopCatalogTerminal;
class UShopCatalogWidget;
class UShopItemDefinition;

/** Owns local HUD presentation data. Gameplay state remains in GameState and Character. */
UCLASS()
class WEIRDPACKAGE_API AWeirdPackagePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AWeirdPackagePlayerController();

	UFUNCTION(BlueprintPure, Category = "UI")
	UDeliveryHUDViewModel* GetDeliveryHUDViewModel() const { return DeliveryHUDViewModel; }

	/** A WP console cheat typed on a client (UWeirdPackageCheatManager), run on the server. Ignored in shipping builds. */
	UFUNCTION(Server, Reliable)
	void ServerRunCheat(const FString& Command, const FString& Args);

	/** A cheat's answer: on this player's screen for Seconds, and in the console. */
	UFUNCTION(Client, Reliable)
	void ClientCheatMessage(const FString& Message, float Seconds);

	/** Opens or closes the local order journal. Bind this to an input action from BP_WeirdPackagePlayerController. */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleDeliveryJournal();

	/** Opens the local confirmation panel after this controller's pawn enters a round-end zone. */
	UFUNCTION(Client, Reliable)
	void ClientShowRoundEndConfirmation(ADeliveryRoundEndZone* EndZone);

	/** Closes this zone's local modal if the pawn leaves before confirming. */
	UFUNCTION(Client, Reliable)
	void ClientHideRoundEndConfirmation(ADeliveryRoundEndZone* EndZone);

	/** Called by the confirmation widget's buttons. */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void ConfirmRoundEnd();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CancelRoundEndConfirmation();

	/** Called by the round-result button to submit this player's one-way warehouse-return vote. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Round")
	void RequestReturnToWarehouse();

	/** Esc (P in the editor, where Esc stops PIE): opens the pause menu, or closes the settings panel / pause menu. */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void TogglePauseMenu();

	/** The shop terminal was used: opens its catalog on this player's screen. */
	UFUNCTION(Client, Reliable)
	void ClientOpenShopCatalog(AShopCatalogTerminal* Terminal);

	/** Server's answer to an order, shown at the bottom of the open catalog. */
	UFUNCTION(Client, Reliable)
	void ClientShopOrderResult(bool bOrdered, const FText& Message);

	void CloseShopCatalog();

	/** Pause menu, settings, shop catalog or journal (they cover the whole screen, so the HUD hides). */
	bool IsFullScreenMenuOpen() const;

protected:
	UFUNCTION(Server, Reliable)
	void ServerOrderShopItem(AShopCatalogTerminal* Terminal, UShopItemDefinition* Item, int32 ColorIndex);

	/** [H]: use a heal kit. */
	void HandleHealKitKey();

	/** [1] / [2]: pick the tool slot; [G]: use it on the held box. */
	void HandleToolSlot1Key();
	void HandleToolSlot2Key();
	void HandleUseToolKey();

	UPROPERTY(Transient)
	TObjectPtr<UShopCatalogWidget> ShopCatalogWidget;

	/** -WPShopShot only: the test client opens a box without walking to it. */
	UFUNCTION(Server, Reliable)
	void ServerShopShotOpenBox(class AShopItemBox* Box);

	/** -WPShopShot only: cushions a package, then damages and tapes another, through the tool code. */
	UFUNCTION(Server, Reliable)
	void ServerShopShotUseTools();

	/**
	 * -WPCartShot (auto test, hand cart 2026-12-01): push a loaded cart, let go of it while walking (it rolls on), push it up the ramp into the truck,
	 * let it dock, dispatch, and check it arrived in the neighbourhood truck. The server half is ServerCartShot.
	 */
	void RunCartShotStep();
	/** 0 cart with boxes in front of this courier, pushed; 1 courier and cart behind the truck; 2 load and dispatch; 3 quit soon. */
	UFUNCTION(Server, Reliable)
	void ServerCartShot(int32 Action);
	void SetCartShotCamera(const FVector& From, const FVector& LookAt);
	void ClearCartShotCamera();
	void LogCartShotState(const TCHAR* When) const;
	FTimerHandle CartShotTimerHandle;
	FTimerHandle CartWalkTimerHandle;
	int32 CartShotStep = 0;

	/**
	 * -WPWitnessShot (auto test, 2026-12-02): a glass package breaks behind this courier (not seen), then the courier
	 * turns round while it still lies there (seen), and the journal's 특산 택배 도감 is photographed.
	 */
	void RunWitnessShotStep();
	/** -WPWitnessShot only: spawns a glass package behind the courier and breaks it. */
	UFUNCTION(Server, Reliable)
	void ServerWitnessShotBreakGlass();
	void LogWitnessShot(const TCHAR* When) const;
	FTimerHandle WitnessShotTimerHandle;
	int32 WitnessShotStep = 0;

	/**
	 * -WPUniformShot (auto test, 2026-12-02 "유니폼 색 옅음"): this courier from the front in each catalog uniform colour,
	 * as stored (uniform_now_N) and read as sRGB (uniform_srgb_N), then quit.
	 */
	void RunUniformShotStep();
	FTimerHandle UniformShotTimerHandle;
	int32 UniformShotStep = 0;

	/**
	 * -WPLookShot (auto test, standalone, 2026-12-15 couriers B/C/D in the game): becomes every courier look in turn
	 * (as the wardrobe does), dyed blue, photographs it from the front (look_N_front) and the owner's first-person arms
	 * (look_N_fp) into scratch/fpshots, logs mesh / arms / physics asset, then quits.
	 */
	void RunLookShotStep();
	FTimerHandle LookShotTimerHandle;
	int32 LookShotStep = 0;

	/**
	 * -WPVillaLightShot (auto test, standalone, 2026-12-22 빌라 조명 개편): in a map with a villa (with -WPVillaSeed= and
	 * -WPVillaBlackout for the same villa every run and a dead corridor), stands in a corridor, a hall, on a stair, and
	 * before / inside the dead corridor (flashlight off and on), photographs each to scratch/villa_light/<-WPShotTag=>_<spot>
	 * and logs "RESULT villa_light" frame and GPU times there, then quits.
	 */
	void RunVillaLightShotStep();

	/** "-WPSoundRec=<seconds>": walks into the dark corridor and records what the player hears to Saved/SoundRec. */
	void RunSoundRecStep();
	FTimerHandle SoundRecTimerHandle;
	TWeakObjectPtr<class AVillaCorridorHazards> SoundRecCorridor;
	float SoundRecStart = -1.0f;
	float SoundRecStop = 0.0f;
	FTimerHandle VillaLightShotTimerHandle;
	int32 VillaLightShotStep = 0;
	struct FVillaLightSpot
	{
		FString Name;
		FVector Feet = FVector::ZeroVector;
		FRotator View = FRotator::ZeroRotator;
		bool bFlashlight = false;
	};
	TArray<FVillaLightSpot> VillaLightSpots;
	TArray<float> VillaLightFrameMs;
	TArray<float> VillaLightGpuMs;

	/**
	 * -WPCushionShot (auto test, standalone, 2026-12-03 "완충재 표시"): a plain box beside a cushioned small and large one,
	 * photographed from two sides, then the cushioned small one held in first person.
	 */
	void RunCushionShotStep();

	/**
	 * -WPCartStairShot (auto test, standalone in the neighbourhood map, 2026-12-03 "손수레 계단"): a cart pushed up a
	 * straight villa stair and back down, with heights logged and photographed on the way.
	 */
	void RunCartStairShotStep();
	FTimerHandle CartStairTimerHandle;
	FTimerHandle CartStairWalkHandle;
	int32 CartStairStep = 0;
	int32 CartStairPhaseStart = 0;
	/** 0 setup, 1 going up, 2 going down, 3 lost the cart (photographed from above), 4 quit. */
	int32 CartStairPhase = 0;
	FVector CartStairEntry = FVector::ZeroVector;
	FVector CartStairDir = FVector::ForwardVector;
	/** Where the courier walks: before the stair, its entry, (a half-turn stair's landing, both sides), its exit, past it. */
	TArray<FVector> CartStairPath;
	/** The path point walked to now; up the path, then back down it. */
	int32 CartStairWaypoint = 0;
	FTransform CartStairModule;
	UPROPERTY(Transient)
	TObjectPtr<class ADeliveryHandCart> CartStairCart;
	FTimerHandle CushionShotTimerHandle;
	int32 CushionShotStep = 0;
	UPROPERTY(Transient)
	TObjectPtr<class ADeliveryPackage> CushionShotHeld;

	/**
	 * -WPCheatShot (auto test, standalone, 2026-12-08 "치트"): types the WP cheats into the console one by one in the
	 * warehouse, logging what changed, dispatches, ends the round and returns, then quits.
	 */
	void RunCheatShotStep();
	FTimerHandle CheatShotTimerHandle;
	int32 CheatShotStep = 0;

	/** Cheat answers on this screen, drawn in the top-right corner so they do not cover the waybill (oldest first). */
	struct FCheatLine
	{
		FString Text;
		double HideTime = 0.0;
	};
	TArray<FCheatLine> CheatLines;
	FDelegateHandle CheatDrawHandle;
	void DrawCheatLines(class UCanvas* Canvas, APlayerController* DrawingController);

	/** -WPShopShot (auto test): catalog picture, an order, then the box opened by this player. */
	void RunShopShotStep();
	FTimerHandle ShopShotTimerHandle;

	/** -WPTvShot (auto test): the warehouse TV (training tape or, with -WPTvDay=2, the briefing) from a camera in front. */
	void RunTvShotStep();
	FTimerHandle TvShotTimerHandle;
	int32 TvShotStep = 0;

	/** -WPBoardShot (auto test): every page of the warehouse TV from a camera in front of it. */
	void RunBoardShotStep();
	FTimerHandle BoardShotTimerHandle;
	int32 BoardShotStep = 0;
	UPROPERTY(Transient)
	TObjectPtr<class ACameraActor> ShopShotCamera;
	int32 ShopShotStep = 0;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	/** The server changes maps: the loading screen comes up on this machine (hosts and guests alike). */
	virtual void PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel) override;

	/** Enter on the round-result screen votes to return to the warehouse (no result button is wired yet). */
	void HandleReturnVoteKey();

	/** Every key press: runs the controller actions whose (rebindable) key it is. */
	void HandleAnyKeyPressed(FKey Key);

	/** Frees a truck seat first so a disconnecting driver does not destroy the truck. */
	virtual void PawnLeavingGame() override;

	void OpenPauseMenu();
	void ClosePauseMenu();
	void OpenSettingsPanel();
	/** Back to the input the game needs when no menu is open (result screen / journal keep the cursor). */
	void RestoreGameplayInput();
	/** -WPPauseShot (auto test): pictures of the pause menu and the settings panel. */
	void RunPauseShotStep();

	UPROPERTY(Transient)
	TObjectPtr<class UPauseMenuWidget> PauseMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<class USettingsPanelWidget> SettingsPanelWidget;

	FTimerHandle PauseShotTimerHandle;
	int32 PauseShotStep = 0;

	/** -WPJournalShot (auto test): pictures of the open journal and the round-end confirmation. */
	void RunJournalShotStep();
	FTimerHandle JournalShotTimerHandle;
	int32 JournalShotStep = 0;

	void TryInitializeHUDViewModel();
	void CreateDeliveryHUDWidget();
	void CreateDeliveryJournalWidget();
	void CreateRoundEndConfirmationWidget();

	friend class UWeirdPackageAutoTestSubsystem;

	UFUNCTION(Server, Reliable)
	void ServerConfirmRoundEnd(ADeliveryRoundEndZone* EndZone);

	UFUNCTION(Server, Reliable)
	void ServerRequestReturnToWarehouse();

	UFUNCTION()
	void HandleDeliveryRoundResolved();

	void StopLocalPawnMovement();

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI")
	TObjectPtr<UDeliveryHUDViewModel> DeliveryHUDViewModel;

	/** Widget Blueprint class configured by the project's PlayerController Blueprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> DeliveryHUDWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI")
	TObjectPtr<UUserWidget> DeliveryHUDWidget;

	/** Widget Blueprint class configured by the project's PlayerController Blueprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UDeliveryJournalWidget> DeliveryJournalWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI")
	TObjectPtr<UDeliveryJournalWidget> DeliveryJournalWidget;

	/** Widget Blueprint class configured by the project's PlayerController Blueprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UDeliveryRoundEndConfirmationWidget> RoundEndConfirmationWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UI")
	TObjectPtr<UDeliveryRoundEndConfirmationWidget> RoundEndConfirmationWidget;

	/** The zone whose request is awaiting this local player's confirmation. */
	UPROPERTY(Transient)
	TObjectPtr<ADeliveryRoundEndZone> PendingRoundEndZone;

	/** Prevents repeated confirmation requests from stacking the controller's move-input lock. */
	bool bRoundEndConfirmationInputLocked = false;

	/** Keeps the player stopped while the shared result panel is active. */
	bool bRoundResultInputLocked = false;

	UPROPERTY(Transient)
	TObjectPtr<AWeirdPackageGameState> ObservedDeliveryGameState;

	FTimerHandle HUDInitializationTimerHandle;
};
