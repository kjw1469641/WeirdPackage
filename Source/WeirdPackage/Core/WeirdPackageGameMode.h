// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WeirdPackage/Core/Data/DeliveryRoundDefinition.h"
#include "WeirdPackageGameMode.generated.h"

class AWeirdPackageGameState;
class ADeliveryPackageSpawnPoint;
class ADeliveryTruckArrivalAnchor;
class ADeliveryTruck;
class APlayerController;
class APlayerState;
class UDeliveryRoundDefinition;
class UWorld;

/** Owns server-side delivery round flow. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AWeirdPackageGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWeirdPackageGameMode();

	/**
	 * Test aid: 2 or more starts the session (and a run started over after failure) at this round, with its orders,
	 * map size, hazards and gated villa modules. 0 or 1 = normal start at round 1. Keep 0 when not testing.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Debug", meta = (ClampMin = "0"))
	int32 DebugStartRound = 0;

	/** Optional round data. Existing manually placed packages continue to work when this is empty. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Round")
	TObjectPtr<UDeliveryRoundDefinition> RoundDefinition;

	/** Spawn every optional candidate into the warehouse. Players choose an optional order by physically loading it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Round")
	bool bSpawnAllOptionalOrderCandidates = true;

	/** Legacy test filter. Used only while bSpawnAllOptionalOrderCandidates is disabled. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Round", meta = (EditCondition = "!bSpawnAllOptionalOrderCandidates", EditConditionHides))
	TArray<FName> PreselectedOptionalOrderIds;

	/** Destination world loaded when the truck departs. Leave empty to retain the current one-map test flow. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Dispatch", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> DeliveryMap;

	/** Truck spawned at the DeliveryTruckArrivalAnchor when the delivery map has none placed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Dispatch")
	TSubclassOf<ADeliveryTruck> DeliveryTruckClass;

	/** Warehouse world loaded after the result screen. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Dispatch", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> WarehouseMap;

	/** Legacy failure test option. Leave disabled while the result UI handles the round transition. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Failure")
	bool bPauseOnDeliveryFailure = false;

	/** Legacy test option that restarts the current map instead of waiting for the result UI. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Round")
	bool bAutoRestartRoundOnEnd = false;

	/** Delay before the temporary automatic restart. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Round", meta = (ClampMin = "0.1"))
	float RoundRestartDelay = 3.0f;

	/** Called by the game state exactly once when the team rating reaches its minimum. */
	void HandleDeliveryFailure(AWeirdPackageGameState* DeliveryGameState);

	/** Called by the game state once every required package has been delivered. */
	void HandleDeliverySuccess(AWeirdPackageGameState* DeliveryGameState);

	/** Restarts the current level and therefore begins a fresh delivery round. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Round")
	void RestartCurrentRound();

	/** Starts delivery with the packages in the truck's cargo slots, travelling when DeliveryMap is configured. Server-only. */
	bool BeginDispatchFromTruck(ADeliveryTruck* Truck);

	/** Saves the settled rating and sends every player back to the warehouse. Server-only. */
	bool ReturnToWarehouse();

	/** This level is the warehouse (WarehouseMap): getting hit there costs no health. */
	bool IsWarehouse() const;

	/** Records one player's one-way approval to return after the round. Server-only. */
	void RegisterReturnToWarehouseVote(APlayerController* VotingPlayer);

	/** Time allowed for remaining players to vote after at least half of the players approve. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Return Vote", meta = (ClampMin = "1.0"))
	float ReturnVoteCountdownDuration = 10.0f;

	/** Blueprint hook for later failure UI, sound, or a result screen. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Delivery|Failure")
	void OnDeliveryFailed(AWeirdPackageGameState* DeliveryGameState);

	/** Blueprint hook for later success UI, sound, or a result screen. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Delivery|Success")
	void OnDeliverySucceeded(AWeirdPackageGameState* DeliveryGameState);

protected:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	/**
	 * Leaves only after every guest has left for the next map. The engine counts a fixed 4 s of real time instead, so
	 * a freeze longer than that on either machine closed the connection before the guest had read "we are travelling".
	 */
	virtual void ProcessServerTravel(const FString& URL, bool bAbsolute = false) override;

	/** A guest who does not answer is left behind after this long (seconds; one frozen frame counts as 0.1 s at most). */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery|Travel", meta = (ClampMin = "4.0", Units = "s"))
	float GuestTravelWaitLimit = 20.0f;

	void SpawnConfiguredRoundPackages();
	void PrepareRoundDisplayAddresses();
	FText ResolveDisplayAddress(FName AddressId, const FText& FallbackAddress) const;
	void AssignRandomRecipientNames(TArray<FDeliveryOrderDefinition>& Orders) const;
	void AssignRandomPackageClasses(TArray<FDeliveryOrderDefinition>& Orders) const;

	/** Rolls each order's box size from the round's contract band (seeded by the round world seed). */
	void AssignPackageSizes(TArray<FDeliveryOrderDefinition>& Orders) const;
	void BuildOrdersForCurrentRound(TArray<FDeliveryOrderDefinition>& OutOrders) const;
	void SpawnOrder(const FDeliveryOrderDefinition& Order, const ADeliveryPackageSpawnPoint* SpawnPoint);
	/** A spawned box that overlaps something (a bigger box grows around its pivot) is set on the floor nearby where it fits. */
	void MoveSpawnedPackageClear(ADeliveryPackage* Package) const;
	bool SpawnPendingDispatchPackages();
	ADeliveryTruckArrivalAnchor* FindDeliveryTruckArrivalAnchor() const;
	ADeliveryTruck* FindOrSpawnDeliveryTruck(const ADeliveryTruckArrivalAnchor* ArrivalAnchor);

	/**
	 * Hand carts across maps (2026-12-01, 진우: lost if left in the neighbourhood). Before every travel the carts docked
	 * in the truck are written to the GameInstance; leaving the warehouse also counts the carts left standing there.
	 */
	void SaveHandCarts(bool bLeavingWarehouse) const;
	/** Leaving the warehouse: orders still on the way and boxes nobody opened are kept for the next visit (2026-12-27). */
	void SaveShopOrders() const;
	void RestoreShopOrders() const;
	/** After the map loads: the truck's carts back in it, and in the warehouse the ones left there by the shop. */
	void SpawnStoredHandCarts(ADeliveryTruck* Truck, bool bInWarehouse);

	/** This map was entered with a dispatched truck (the neighbourhood), not the warehouse. */
	bool bOnDeliveryMap = false;

	/** Guests who are still in this map (their machine has not started the travel yet). */
	int32 CountGuestsStillHere() const;

	void ScheduleRoundRestart();
	void InitializeReturnToWarehouseVote();
	void EvaluateReturnToWarehouseVote();
	/** After a player left: the ones still here may all be down, or may all have voted already. */
	void HandlePlayerLeft();
	void HandleReturnVoteCountdownTick();
	void GetReturnVoteCounts(int32& OutVoteCount, int32& OutTotalPlayerCount, int32& OutRequiredVoteCount) const;

	FTimerHandle RoundRestartTimerHandle;
	FTimerHandle ReturnVoteCountdownTimerHandle;
	TSet<TWeakObjectPtr<APlayerState>> ReturnToWarehouseVoters;
	int32 ReturnVoteSecondsRemaining = 0;
	bool bReturnVoteCountdownActive = false;
	bool bReturnToWarehouseRequested = false;
};
