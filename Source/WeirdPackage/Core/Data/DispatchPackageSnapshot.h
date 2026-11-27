// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "DispatchPackageSnapshot.generated.h"

class ADeliveryPackage;
class UPackageDefinition;

/** Server-side description of one package carried from the warehouse to a delivery map. */
USTRUCT()
struct FDispatchPackageSnapshot
{
	GENERATED_BODY()

	UPROPERTY()
	TSubclassOf<ADeliveryPackage> PackageClass;

	UPROPERTY()
	TObjectPtr<UPackageDefinition> PackageDefinition;

	/** Transform relative to the warehouse truck actor. Used only when the package cannot return to its slot. */
	UPROPERTY()
	FTransform RelativeToTruck = FTransform::Identity;

	/** Truck cargo slot the package was seated in (ADeliveryTruck::CargoSlotPackages index). */
	UPROPERTY()
	int32 CargoSlotIndex = INDEX_NONE;

	/**
	 * World scale of the physics mesh at small size (ADeliveryPackage::BaseMeshScale). Kept separately from actor scale
	 * because Blueprint root defaults may multiply spawn scale. A seated package is shown at this scale.
	 */
	UPROPERTY()
	FVector PackageMeshWorldScale = FVector::OneVector;

	UPROPERTY()
	EPackageSize PackageSize = EPackageSize::Small;

	UPROPERTY()
	FName DeliveryAddressId;

	UPROPERTY()
	FName DeliveryOrderId;

	UPROPERTY()
	FText RecipientName;

	UPROPERTY()
	FText DisplayAddress;

	UPROPERTY()
	bool bRequiredForRound = false;

	UPROPERTY()
	float DeliveryRatingReward = 0.0f;

	/** Shop cushioning wrapped on in the warehouse. */
	UPROPERTY()
	bool bCushioned = false;

	UPROPERTY()
	float CushionImpactScale = 0.5f;
};
