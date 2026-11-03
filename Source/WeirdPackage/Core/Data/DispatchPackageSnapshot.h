// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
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

	/** Transform relative to the warehouse truck's cargo volume. */
	UPROPERTY()
	FTransform RelativeToTruck = FTransform::Identity;

	/** Actual world scale of the physics mesh. Kept separately from actor scale because Blueprint root defaults may multiply spawn scale. */
	UPROPERTY()
	FVector PackageMeshWorldScale = FVector::OneVector;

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
};
