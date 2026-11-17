// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DeliveryWorldBand.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "DeliveryRoundDefinition.generated.h"

class ADeliveryPackage;

/** One package type that may be rolled into a generated order slot. */
USTRUCT(BlueprintType)
struct FPackageSelectionCandidate
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool")
	TSubclassOf<ADeliveryPackage> PackageClass;

	/** Relative chance when filling a mandatory order. Zero excludes this type from mandatory orders. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool", meta = (ClampMin = "0.0"))
	float MandatoryWeight = 1.0f;

	/** Relative chance when filling an optional order. Zero excludes this type from optional orders. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool", meta = (ClampMin = "0.0"))
	float OptionalWeight = 1.0f;

	/** Descriptive tier reserved for contract UI and later difficulty summaries. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool", meta = (ClampMin = "1", ClampMax = "10"))
	int32 DifficultyTier = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool|Round Range", meta = (ClampMin = "1"))
	int32 MinimumRoundNumber = 1;

	/** Zero means there is no final round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool|Round Range", meta = (ClampMin = "0"))
	int32 MaximumRoundNumber = 0;

	/** Maximum times this candidate may be selected in one round. Zero means unlimited. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool", meta = (ClampMin = "0"))
	int32 MaximumSelectionsPerRound = 0;

	/** Multiplies the order slot's base rating reward when this package type is selected. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package Pool", meta = (ClampMin = "0.0"))
	float RatingRewardMultiplier = 1.0f;
};

/** Order-count rules used for one range of delivery rounds. */
USTRUCT(BlueprintType)
struct FDeliveryContractBand
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "1"))
	int32 MinimumRoundNumber = 1;

	/** Zero means there is no final round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "0"))
	int32 MaximumRoundNumber = 0;

	/** Orders (packages) in the round, mandatory and optional together. Capped by MaximumOrdersPerRound. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "0"))
	int32 MinimumOrders = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "0"))
	int32 MaximumOrders = 3;

	/** Share of the orders that are mandatory (rounded; at least one while above zero). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MandatoryShare = 0.5f;

	/**
	 * Most packages that may go to one address. Above 1, orders share addresses only as far as needed to keep
	 * decoy houses and doors outnumbering delivery ones (plus a little at random).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaximumPackagesPerAddress = 1;

	/** Chance per order of a medium / large box (R.E.P.O.: later rounds bring fewer small and more big valuables). The rest are small. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MediumPackageShare = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LargePackageShare = 0.0f;
};

/** One package order that may be selected for a delivery round. */
USTRUCT(BlueprintType)
struct FDeliveryOrderDefinition
{
	GENERATED_BODY()

	/** Stable ID used by the future contract-selection UI. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	FName OrderId;

	/** Fallback package class used only when PackageSelectionPool cannot fill this order. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	TSubclassOf<ADeliveryPackage> PackageClass;

	/** ID of the map spawn point where this package begins the round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	FName SpawnPointId;

	/** ID of the delivery zone that accepts this package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	FName DeliveryAddressId;

	/** Recipient shown only when the player inspects the held package's shipping label. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order|Inspection")
	FText RecipientName;

	/** Human-readable destination shown on the inspected shipping label. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order|Inspection", meta = (MultiLine = "true"))
	FText DisplayAddress;

	/** Required orders must be delivered to complete the round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	bool bRequiredForRound = true;

	/** Rating awarded when this specific package reaches its destination. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	float DeliveryRatingReward = 0.5f;

	/** Box size; rolled per round from the contract band's shares. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Order")
	EPackageSize PackageSize = EPackageSize::Small;
};

/** Configurable pool of mandatory and optional orders for one delivery round. */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UDeliveryRoundDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round")
	FText RoundName;

	/** Generates a new human-readable unit number for every stable delivery address at the start of a warehouse round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Address")
	bool bRandomizeDisplayAddresses = true;

	/** Lowest unit-number floor. This is presentation only and does not need to match the module's physical floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Address", meta = (ClampMin = "1", EditCondition = "bRandomizeDisplayAddresses"))
	int32 MinDisplayAddressFloor = 1;

	/** Highest unit-number floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Address", meta = (ClampMin = "1", EditCondition = "bRandomizeDisplayAddresses"))
	int32 MaxDisplayAddressFloor = 5;

	/** Lowest two-digit room suffix used on each floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Address", meta = (ClampMin = "1", ClampMax = "99", EditCondition = "bRandomizeDisplayAddresses"))
	int32 MinDisplayRoomNumber = 1;

	/** Highest two-digit room suffix used on each floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Address", meta = (ClampMin = "1", ClampMax = "99", EditCondition = "bRandomizeDisplayAddresses"))
	int32 MaxDisplayRoomNumber = 8;

	/** Replaces the fixed order recipients with unique names randomly selected for the orders spawned this round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Recipient")
	bool bRandomizeRecipientNames = true;

	/** Candidate names shown on shipping labels. At least one unique non-empty entry is required per spawned order. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Recipient", meta = (EditCondition = "bRandomizeRecipientNames"))
	TArray<FText> RecipientNamePool;

	/** Weighted package types rolled independently into the selected order slots each round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Package Selection")
	TArray<FPackageSelectionCandidate> PackageSelectionPool;

	/** Reusable unique spawn/address slots. A random subset is activated for the current contract. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Contract Generation")
	TArray<FDeliveryOrderDefinition> OrderSlots;

	/** First matching round range controls how many orders there are and how many of them are mandatory. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Contract Generation")
	TArray<FDeliveryContractBand> ContractBands;

	/** Hard cap on orders in one round: the truck's cargo shelf slots. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Contract Generation", meta = (ClampMin = "1"))
	int32 MaximumOrdersPerRound = 18;

	/** Delivery world size and hazards per round range (neighbourhood, villa). See ResolveWorldBand. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|World Generation")
	TArray<FDeliveryWorldBand> WorldBands;

	/** How contract and world bands keep growing after the last band (the game ends only in failure). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Endless Growth")
	FDeliveryEndlessGrowth EndlessGrowth;

	/**
	 * The world band for a round: the first band whose range contains it, or for rounds past every band the
	 * last band (highest MinimumRoundNumber) grown by EndlessGrowth. False when no bands are configured.
	 */
	bool ResolveWorldBand(int32 RoundNumber, FDeliveryWorldBand& OutBand) const;

	/** Same for the contract band (order count and mandatory share). */
	bool ResolveContractBand(int32 RoundNumber, FDeliveryContractBand& OutBand) const;

	/** Number of entries randomly selected from MandatoryOrderCandidates. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round", meta = (ClampMin = "0"))
	int32 MandatoryOrderCount = 1;

	/** Legacy fixed candidates used only when OrderSlots is empty. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round")
	TArray<FDeliveryOrderDefinition> MandatoryOrderCandidates;

	/** Legacy fixed optional candidates used only when OrderSlots is empty. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round")
	TArray<FDeliveryOrderDefinition> OptionalOrderCandidates;
};
