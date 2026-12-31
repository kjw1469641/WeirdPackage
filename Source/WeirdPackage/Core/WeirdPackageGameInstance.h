// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "WeirdPackage/Core/Data/DispatchPackageSnapshot.h"
#include "WeirdPackage/Core/Data/CourierUpgradeState.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "WeirdPackageGameInstance.generated.h"

/** What a player saw a weird package do (bits): its first sign, and the outcome (burst, broke, overgrew, a decoy, woke up). */
namespace EPackageWitness
{
	enum Type : uint8
	{
		Warning = 1 << 0,
		Outcome = 1 << 1,
	};
}

/** Persists delivery-session data while the server changes between warehouse and delivery maps. */
UCLASS()
class WEIRDPACKAGE_API UWeirdPackageGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/** Listens for network and travel failures so the main menu can say why a join did not work. */
	UWeirdPackageGameInstance();
	virtual void Init() override;
	virtual void Shutdown() override;

	/** Shared sounds (DA_GameSounds), kept loaded here for UGameSoundSet::Play. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<class UGameSoundSet> GameSounds;

	/** The last connection or travel failure as a message for the player, then cleared. Empty when there was none. */
	FText ConsumeConnectionError();
	bool HasConnectionError() const { return !LastConnectionError.IsEmpty(); }
	void ClearConnectionError() { LastConnectionError = FText::GetEmpty(); }

	/** Where a player ends up after losing the host or failing to join (the engine alone would open GameDefaultMap, a warehouse of their own). */
	UPROPERTY(EditDefaultsOnly, Category = "Connection")
	FString MainMenuMap = TEXT("/Game/Maps/L_MainMenu");

	void StorePendingDispatch(const TArray<FDispatchPackageSnapshot>& PackageSnapshots);
	bool HasPendingDispatch() const { return PendingDispatchPackages.Num() > 0; }
	const TArray<FDispatchPackageSnapshot>& GetPendingDispatchPackages() const { return PendingDispatchPackages; }
	void ClearPendingDispatch();

	void StoreTeamRating(float NewTeamRating);
	bool HasStoredTeamRating() const { return bHasStoredTeamRating; }
	float GetStoredTeamRating() const { return StoredTeamRating; }

	/** Team shop money (delivery pay). The GameState mirrors it; every server change is written here. */
	void StoreTeamMoney(int32 NewTeamMoney) { TeamMoney = FMath::Max(0, NewTeamMoney); }
	int32 GetTeamMoney() const { return TeamMoney; }

	/** Last round's pay, kept so the warehouse can still show it after travel. */
	void StoreLastRoundEarnings(int32 Earnings) { LastRoundEarnings = Earnings; }
	int32 GetLastRoundEarnings() const { return LastRoundEarnings; }

	/** One courier's shop purchases, by player key (unique net id, or the player name). */
	void StoreCourierUpgrades(const FString& PlayerKey, const FCourierUpgradeState& State) { CourierUpgrades.Add(PlayerKey, State); }
	const FCourierUpgradeState* FindCourierUpgrades(const FString& PlayerKey) const { return CourierUpgrades.Find(PlayerKey); }

	/**
	 * Hand carts the team owns (2026-12-01): the ones docked in the truck (transforms relative to the truck, they
	 * travel with it both ways) and the ones left standing in the warehouse. A cart left anywhere else is lost.
	 */
	void StoreHandCarts(const TArray<FTransform>& InTruck, int32 InWarehouse) { TruckHandCarts = InTruck; WarehouseHandCarts = FMath::Max(0, InWarehouse); }
	void StoreTruckHandCarts(const TArray<FTransform>& InTruck) { TruckHandCarts = InTruck; }
	const TArray<FTransform>& GetTruckHandCarts() const { return TruckHandCarts; }
	int32 GetWarehouseHandCarts() const { return WarehouseHandCarts; }

	/**
	 * Shop orders paid for but not opened when the team left the warehouse (2026-12-27): still on the way, or a box
	 * nobody opened. They come out of the shop again on the next visit. ColorIndices is parallel to Items.
	 */
	void StoreShopOrders(const TArray<TObjectPtr<class UShopItemDefinition>>& Items, const TArray<int32>& ColorIndices);
	void TakeShopOrders(TArray<TObjectPtr<class UShopItemDefinition>>& OutItems, TArray<int32>& OutColorIndices);

	int32 GetDeliveryRoundNumber() const { return DeliveryRoundNumber; }
	void AdvanceDeliveryRoundNumber();

	/** A failed run starts over: round 1, starting team rating (the GameState default), new world seed. */
	void ResetRun();

	/** "Host a game" in the main menu: always a new run, whatever was left behind by the last one in this session. */
	void StartNewRun();

	/**
	 * A random number for the current run (server). ResetRun forgets it, so a run started over gets a new one. The
	 * GameState copies it, and clients use it to tell a new run from the next day.
	 */
	int32 GetOrCreateRunId();

	/**
	 * Weird package kinds the player on this machine has seen act up (2026-12-02, 진우: "직접 확인 못 한 상자는 ???").
	 * Every machine keeps its own, for one run: a record from another RunId is forgotten. Bits are EPackageWitness.
	 */
	void NoteWitnessedPackage(int32 InRunId, EPackageHandlingRule Rule, uint8 EventBits);
	uint8 GetWitnessedPackage(int32 InRunId, EPackageHandlingRule Rule) const;

	/** Test aid: the first map of a session (and a run started over) begins at this round. Once per run. */
	bool ApplyDebugStartRound(int32 StartRound);

	/**
	 * Hazard variety (R.E.P.O.'s enemy repeat penalty): each generator records the hazard kinds it placed this round
	 * under its own group ("Yard", "Villa"). Rerunning a round overwrites its record.
	 */
	void RecordRoundHazards(FName Group, const TArray<FName>& Kinds);

	/** Weight multiplier for a hazard kind: lower when it appeared in the last two rounds (and per copy already picked). */
	float GetHazardRepeatScale(FName Group, FName Kind, int32 PickedThisRound) const;

	/**
	 * One seed per delivery round, created on first use and kept across warehouse-to-delivery travel.
	 * The neighbourhood and villa generators derive their streams from it. A new round gets a new seed.
	 */
	int32 GetOrCreateRoundWorldSeed();

	/** Creates one display label per stable address and keeps it valid across warehouse-to-villa travel. */
	void BuildRoundDisplayAddresses(const TArray<FName>& AddressIds, int32 MinFloor, int32 MaxFloor, int32 MinRoomNumber, int32 MaxRoomNumber);
	bool HasRoundDisplayAddresses() const { return !RoundDisplayAddresses.IsEmpty(); }
	bool FindRoundDisplayAddress(FName AddressId, FText& OutDisplayAddress) const;
	/** Unit number behind a round label (304 for "304호"); the floor is UnitNumber / 100. */
	bool FindRoundDisplayUnitNumber(FName AddressId, int32& OutUnitNumber) const;
	int32 GetRoundAddressMinRoomNumber() const { return RoundAddressMinRoomNumber; }
	int32 GetRoundAddressMaxRoomNumber() const { return RoundAddressMaxRoomNumber; }
	bool BuildUnusedRoundDisplayAddresses(int32 Count, const TSet<FString>& AdditionalExcludedAddresses, FRandomStream& RandomStream, TArray<FText>& OutDisplayAddresses) const;
	void ClearRoundDisplayAddresses();

	/**
	 * Gives the villa and each house address a unique lot number ("12번지") and records how many houses this round's
	 * neighbourhood builds. Villa unit labels become "{villa}번지 {unit}호". Call after BuildRoundDisplayAddresses.
	 */
	void BuildRoundHouseAddresses(const TArray<FName>& HouseAddressIds, int32 HouseCount, FRandomStream& RandomStream);
	/** The villa's lot number in this round's neighbourhood, or INDEX_NONE when the round has no neighbourhood. */
	int32 GetRoundVillaNumber() const { return RoundVillaNumber; }
	/** Unit number shown on a villa door plate ("207"), without grouping separators. */
	static FText MakeUnitPlateText(int32 UnitNumber);
	/** Label printed on a package for a villa unit: "12번지 207호", or "207호" when there is no villa lot number. */
	static FText MakeVillaUnitAddress(int32 VillaNumber, int32 UnitNumber);
	/** Houses decided in the warehouse for this round, or INDEX_NONE when none were decided. */
	int32 GetRoundHouseCount() const { return RoundHouseCount; }
	bool IsRoundHouseAddress(FName AddressId) const { return RoundHouseNumbers.Contains(AddressId); }
	const TMap<FName, int32>& GetRoundHouseNumbers() const { return RoundHouseNumbers; }

	static constexpr int32 MaxHouseNumber = 99;

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	FText LastConnectionError;
	FDelegateHandle NetworkFailureHandle;
	/** Back to the main menu, with the reason, once the engine has loaded its default map after a lost connection. */
	void HandleMapLoaded(UWorld* LoadedWorld);
	FDelegateHandle MapLoadedHandle;
	FDelegateHandle TravelFailureHandle;

	UPROPERTY(Transient)
	TArray<FDispatchPackageSnapshot> PendingDispatchPackages;

	UPROPERTY(Transient)
	bool bHasStoredTeamRating = false;

	UPROPERTY(Transient)
	float StoredTeamRating = 3.0f;

	UPROPERTY(Transient)
	int32 TeamMoney = 0;

	UPROPERTY(Transient)
	int32 LastRoundEarnings = 0;

	UPROPERTY(Transient)
	TMap<FString, FCourierUpgradeState> CourierUpgrades;

	UPROPERTY(Transient)
	TArray<FTransform> TruckHandCarts;

	UPROPERTY(Transient)
	int32 WarehouseHandCarts = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UShopItemDefinition>> ShopOrderItems;

	UPROPERTY(Transient)
	TArray<int32> ShopOrderColors;

	UPROPERTY(Transient)
	int32 DeliveryRoundNumber = 1;

	UPROPERTY(Transient)
	bool bDebugStartRoundApplied = false;

	/** Round number -> group -> hazard kinds placed in that round. Server only; cleared with the run. */
	TMap<int32, TMap<FName, TArray<FName>>> HazardKindsByRound;

	/** Zero until the GameState asks for it. */
	int32 RunId = 0;

	/** This machine's player: what they saw each weird package kind do, during run WitnessRunId. */
	int32 WitnessRunId = 0;
	TMap<EPackageHandlingRule, uint8> WitnessedPackages;

	/** Zero until the round's generators ask for it. */
	UPROPERTY(Transient)
	int32 RoundWorldSeed = 0;

	UPROPERTY(Transient)
	TMap<FName, FText> RoundDisplayAddresses;

	TMap<FName, int32> RoundDisplayUnitNumbers;

	/** House address -> house number. These addresses are houses in the neighbourhood, not villa units. */
	TMap<FName, int32> RoundHouseNumbers;
	int32 RoundHouseCount = INDEX_NONE;
	int32 RoundVillaNumber = INDEX_NONE;

	int32 RoundAddressMinFloor = 1;
	int32 RoundAddressMaxFloor = 5;
	int32 RoundAddressMinRoomNumber = 1;
	int32 RoundAddressMaxRoomNumber = 8;
};
