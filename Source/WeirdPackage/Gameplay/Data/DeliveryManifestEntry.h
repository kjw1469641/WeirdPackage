// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "DeliveryManifestEntry.generated.h"

/** One replicated order-book line. Small round manifests change infrequently, so a simple replicated array is sufficient. */
USTRUCT(BlueprintType)
struct FDeliveryManifestEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	FName OrderId;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	FText RecipientName;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	FText DisplayAddress;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	FText ExteriorLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bRequired = false;

	/** The package's handling rule (the warehouse TV's morning briefing names today's weird packages). */
	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	EPackageHandlingRule HandlingRule = EPackageHandlingRule::Standard;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	float RatingReward = 0.0f;

	/** The team physically placed this package in the truck during warehouse loading. */
	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bLoadedForDispatch = false;

	/** This loaded package is part of the active delivery schedule. */
	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bInTransit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bDelivered = false;

	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bDamaged = false;

	/** The package was physically destroyed and can no longer be delivered. */
	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bDestroyed = false;

	/** The package entered an unrecoverable area and can no longer be delivered. */
	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bLost = false;

	/** Left in a parcel box (real or mimic): counted only when the round ends, if the box was real. */
	UPROPERTY(BlueprintReadOnly, Category = "Manifest")
	bool bInParcelBox = false;
};
