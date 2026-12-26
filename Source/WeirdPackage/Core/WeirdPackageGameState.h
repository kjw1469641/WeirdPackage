// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "WeirdPackage/Gameplay/Data/DeliveryManifestEntry.h"
#include "WeirdPackageGameState.generated.h"

UENUM(BlueprintType)
enum class EDeliveryRoundPhase : uint8
{
	/** The team is in the warehouse selecting and loading packages. Package damage and delivery acceptance are disabled. */
	PreDispatch,
	/** The truck has departed. Package rules, delivery zones, and return-zone resolution are active. */
	Delivering,
	/** The delivery result has been resolved. */
	Resolved
};

USTRUCT(BlueprintType)
struct FWarehouseReturnVoteState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Delivery|Return Vote")
	int32 VoteCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery|Return Vote")
	int32 TotalPlayerCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery|Return Vote")
	int32 RequiredVoteCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery|Return Vote")
	int32 CountdownSecondsRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Delivery|Return Vote")
	bool bCountdownActive = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTeamRatingChanged, float, NewRating, float, ChangeAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRoundRatingDeltaChanged, float, NewDelta, float, ChangeAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDeliveryFailed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryProgressChanged, int32, DeliveredCount, int32, RequiredCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDeliverySucceeded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryRoundPhaseChanged, EDeliveryRoundPhase, PreviousPhase, EDeliveryRoundPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDeliveryManifestChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWarehouseReturnVoteStateChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTeamMoneyChanged, int32, NewTeamMoney);

class ADeliveryPackage;
class AWeirdPackageCharacter;

/** Shared state for one delivery round. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AWeirdPackageGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AWeirdPackageGameState();

	/** The team's current delivery rating. The round fails at MinTeamRating or below. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_TeamRating, Category = "Delivery|Rating")
	float TeamRating = 3.0f;

	/** Rating change being accumulated for this delivery. It is committed only when the round ends. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_RoundRatingDelta, Category = "Delivery|Rating")
	float RoundRatingDelta = 0.0f;

	/** Rating change committed when this round ended (0 if it failed before that). The result receipt shows TeamRating - this -> TeamRating. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Delivery|Rating")
	float LastRoundRatingChange = 0.0f;

	/** The lowest allowed rating before the delivery fails. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Rating")
	float MinTeamRating = 1.0f;

	/** Applied once for each required package that is not delivered when the team ends the schedule. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Rating")
	float MissingRequiredPackagePenalty = -2.0f;

	/** True once this delivery has failed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveryFailed, Category = "Delivery|State")
	bool bDeliveryFailed = false;

	/** Number of required packages that exist in this round. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Delivery|Progress")
	int32 RequiredPackageCount = 0;

	/** Number of required packages accepted at their correct destination. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveredPackageCount, Category = "Delivery|Progress")
	int32 DeliveredPackageCount = 0;

	/** True when every required package has been delivered. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliverySucceeded, Category = "Delivery|State")
	bool bDeliverySucceeded = false;

	/** Shared phase of the current schedule. It begins in warehouse loading mode. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveryPhase, Category = "Delivery|State")
	EDeliveryRoundPhase DeliveryPhase = EDeliveryRoundPhase::PreDispatch;

	/** Shared order book used by the warehouse manifest and the in-run delivery journal. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveryManifest, Category = "Delivery|Manifest")
	TArray<FDeliveryManifestEntry> DeliveryManifest;

	/** Shared status for the post-round vote to return to the warehouse. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_WarehouseReturnVoteState, Category = "Delivery|Return Vote")
	FWarehouseReturnVoteState WarehouseReturnVoteState;

	/** Team shop money (delivery pay). Kept across maps by the GameInstance; a failed run sets it to 0. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_TeamMoney, Category = "Delivery|Money")
	int32 TeamMoney = 0;

	/** Pay of the round that just succeeded (shown on the result receipt). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Delivery|Money")
	int32 LastRoundEarnings = 0;

	/** Delivery day of the run (the GameInstance round number; 1 = the first day, the TV plays the training tape). 0 until known. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Delivery|Round")
	int32 DeliveryDay = 0;

	/** The run (UWeirdPackageGameInstance::GetOrCreateRunId). A different one means a new run: seen weird packages are forgotten. 0 until known. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Delivery|Round")
	int32 RunId = 0;

	/** Base pay per delivered required package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Money", meta = (ClampMin = "0"))
	int32 RequiredDeliveryPay = 100;

	/** Base pay per delivered optional package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Money", meta = (ClampMin = "0"))
	int32 OptionalDeliveryPay = 70;

	/** Pay multiplier for a package delivered damaged. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Money", meta = (ClampMin = "0.0"))
	float DamagedDeliveryPayMultiplier = 0.5f;

	/** Rating multiplier = rating / this, clamped to [RatingPayMultiplierMin, RatingPayMultiplierMax]. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Money", meta = (ClampMin = "0.1"))
	float RatingPayDivisor = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Money", meta = (ClampMin = "0.0"))
	float RatingPayMultiplierMin = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Money", meta = (ClampMin = "0.0"))
	float RatingPayMultiplierMax = 1.6f;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FTeamMoneyChanged OnTeamMoneyChanged;

	/** Server: spends team money if there is enough. */
	bool TrySpendTeamMoney(int32 Amount);

	/** Server: adds (or with a negative amount, removes) team money. */
	void AddTeamMoney(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Delivery|Money")
	float GetRatingPayMultiplier() const;

	// DEBUG: Temporary on-screen monitor for verifying rating changes during development.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Rating")
	bool bShowRatingDebug = false;

	// DEBUG: How often the current rating is drawn on screen.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Rating", meta = (ClampMin = "0.1"))
	float RatingDebugInterval = 1.0f;

	/** Fired whenever the team rating changes, including on clients after replication. */
	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FTeamRatingChanged OnTeamRatingChanged;

	/** Fires when the in-progress delivery's pending rating change is updated. */
	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FRoundRatingDeltaChanged OnRoundRatingDeltaChanged;

	/** Fired once when the rating reaches the failure threshold. */
	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FDeliveryFailed OnDeliveryFailed;

	/** Fired whenever a required package is accepted at the correct address. */
	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FDeliveryProgressChanged OnDeliveryProgressChanged;

	/** Fired once when all required packages have been delivered. */
	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FDeliverySucceeded OnDeliverySucceeded;

	/** Fires on server and clients when loading changes into active delivery or a result is resolved. */
	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FDeliveryRoundPhaseChanged OnDeliveryRoundPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FDeliveryManifestChanged OnDeliveryManifestChanged;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FWarehouseReturnVoteStateChanged OnWarehouseReturnVoteStateChanged;

	/** Adds Amount to this round's pending rating change. Negative values are penalties. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Rating")
	void ChangeTeamRating(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Delivery|Rating")
	void AddRoundRatingDelta(float Amount);

	/** Restores the session rating after server travel. Server-only. */
	void InitializeTeamRating(float NewTeamRating);

	/** Publishes the server-authoritative return-vote status to every HUD. */
	void SetWarehouseReturnVoteState(int32 VoteCount, int32 TotalPlayerCount, int32 RequiredVoteCount, int32 CountdownSecondsRemaining, bool bCountdownActive);

	/** Registers a package as required for the current delivery round. */
	void RegisterRequiredPackage(ADeliveryPackage* Package);

	/** Adds one physical package to the shared order book. Server-only. */
	void RegisterPackageForManifest(ADeliveryPackage* Package);

	/** Updates warehouse loading and outcome state for the matching manifest line. */
	void SetPackageLoadedForManifest(ADeliveryPackage* Package, bool bLoaded);
	void SetPackageDeliveredForManifest(ADeliveryPackage* Package, bool bDelivered);
	void SetPackageInParcelBoxForManifest(ADeliveryPackage* Package, bool bInParcelBox);
	void SetPackageDamagedForManifest(ADeliveryPackage* Package, bool bDamaged);
	void SetPackageDestroyedForManifest(ADeliveryPackage* Package, bool bDestroyed);

	/** Records an unrecoverable in-transit package and applies its pending loss penalty once. */
	void RegisterLostPackage(ADeliveryPackage* Package);

	/**
	 * Server-authoritative spoken-name stimulus shared by intercoms, dialogue,
	 * and a future microphone transcription adapter.
	 */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Package Rules")
	void ReportSpokenRecipientName(const FText& SpokenName, FVector SourceLocation, float BroadcastRadius);

	/** Records one required package as successfully delivered. */
	void RegisterDeliveredPackage(ADeliveryPackage* Package);

	/** Called by a player when they enter the downed state. Fails the round if every player is down. */
	void NotifyPlayerDowned(AWeirdPackageCharacter* DownedCharacter);

	/** Fails the round if nobody is left standing. Also called when a player leaves: the last one standing may be the one who left. */
	void CheckAllPlayersDowned();

	/** Removes a required package from progress when it leaves every correct delivery zone. */
	void UnregisterDeliveredPackage(ADeliveryPackage* Package);

	/** Called by a return zone. Resolves the round at any time, applying penalties for missing required packages. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Round")
	bool TryEndDeliveryRound();

	/** Server-only transition triggered by the truck departure flow after required packages are loaded. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Round")
	bool BeginDeliveryPhase();

	UFUNCTION(BlueprintPure, Category = "Delivery|Round")
	bool IsDeliveryPhaseActive() const { return DeliveryPhase == EDeliveryRoundPhase::Delivering; }

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_TeamRating(float PreviousRating);

	UFUNCTION()
	void OnRep_RoundRatingDelta(float PreviousDelta);

	UFUNCTION()
	void OnRep_DeliveryFailed();

	UFUNCTION()
	void OnRep_DeliveredPackageCount(int32 PreviousDeliveredPackageCount);

	UFUNCTION()
	void OnRep_DeliverySucceeded();

	UFUNCTION()
	void OnRep_DeliveryPhase(EDeliveryRoundPhase PreviousPhase);

	UFUNCTION()
	void OnRep_DeliveryManifest();

	UFUNCTION()
	void OnRep_WarehouseReturnVoteState();

	UFUNCTION()
	void OnRep_TeamMoney();

	/** Server, on success: pays every delivered package (damaged ones less) times the rating multiplier. */
	void PayRoundEarnings();

	void FailDelivery();
	void SucceedDelivery();
	void CommitRoundRating();
	void SetDeliveryPhase(EDeliveryRoundPhase NewPhase);
	FDeliveryManifestEntry* FindManifestEntry(const ADeliveryPackage* Package);
	void NotifyDeliveryManifestChanged();

	// DEBUG: Writes the rating to the viewport; remove or disable bShowRatingDebug for release builds.
	void DisplayRatingDebug();

	FTimerHandle RatingDebugTimerHandle;

	TSet<TWeakObjectPtr<ADeliveryPackage>> RequiredPackages;
	TSet<TWeakObjectPtr<ADeliveryPackage>> DeliveredPackages;
};
