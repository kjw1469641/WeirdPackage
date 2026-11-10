// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DeliveryWorldBand.h"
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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band|Mandatory", meta = (ClampMin = "0"))
	int32 MinimumMandatoryOrders = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band|Mandatory", meta = (ClampMin = "0"))
	int32 MaximumMandatoryOrders = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band|Optional", meta = (ClampMin = "0"))
	int32 MinimumOptionalOrders = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contract Band|Optional", meta = (ClampMin = "0"))
	int32 MaximumOptionalOrders = 2;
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

	/** First matching round range controls how many mandatory and optional slots are activated. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|Contract Generation")
	TArray<FDeliveryContractBand> ContractBands;

	/** Delivery world size and hazards per round range (neighbourhood, villa). See FindWorldBand. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Round|World Generation")
	TArray<FDeliveryWorldBand> WorldBands;

	/**
	 * First band whose range contains the round. Rounds past every band use the band with the highest
	 * MinimumRoundNumber, so the last band is the size cap. Null when no bands are configured.
	 */
	const FDeliveryWorldBand* FindWorldBand(int32 RoundNumber) const
	{
		const FDeliveryWorldBand* CapBand = nullptr;
		for (const FDeliveryWorldBand& Band : WorldBands)
		{
			if (RoundNumber >= FMath::Max(1, Band.MinimumRoundNumber)
				&& (Band.MaximumRoundNumber <= 0 || RoundNumber <= Band.MaximumRoundNumber))
			{
				return &Band;
			}
			if (!CapBand || Band.MinimumRoundNumber > CapBand->MinimumRoundNumber)
			{
				CapBand = &Band;
			}
		}
		return CapBand;
	}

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
