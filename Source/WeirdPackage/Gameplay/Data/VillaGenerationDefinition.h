// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WeirdPackage/Gameplay/Villa/VillaModule.h"
#include "VillaGenerationDefinition.generated.h"

USTRUCT(BlueprintType)
struct FGeneratedVillaAddress
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Address")
	FName AddressId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Address")
	FText DisplayAddress;
};

/** Tunable rules and module pools for one family of villa layouts. */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UVillaGenerationDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Standard floor-to-floor rise used by stair modules and generated floor labels. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "250.0", ClampMax = "800.0"))
	float FloorHeight = 420.0f;

	/** Number of non-cap modules in the rooted interior tree. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Rules", meta = (ClampMin = "2", ClampMax = "200"))
	int32 MinModuleCount = 12;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Rules", meta = (ClampMin = "2", ClampMax = "200"))
	int32 MaxModuleCount = 22;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Rules", meta = (ClampMin = "1", ClampMax = "50"))
	int32 MaxGraphDepth = 12;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Rules", meta = (ClampMin = "500.0"))
	float MaxGenerationRadius = 10000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Rules", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaxOpenConnectorCount = 18;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Rules", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaxLayoutRetries = 12;

	/** Guaranteed root route length before optional branches are expanded. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Path Rules", meta = (ClampMin = "3", ClampMax = "100"))
	int32 MinMainPathModules = 10;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Path Rules", meta = (ClampMin = "3", ClampMax = "100"))
	int32 MaxMainPathModules = 16;

	/** Optional branches stop after this many modules even when more sockets remain. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Path Rules", meta = (ClampMin = "1", ClampMax = "30"))
	int32 MaxBranchDepth = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Anomalies", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MinAnomalyModules = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Anomalies", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaxAnomalyModules = 3;

	/** The one root module. Its rear side represents the only route to the exterior door. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Modules")
	TArray<TSubclassOf<AVillaModule>> EntranceModules;

	/** Straight, corner, T, Y, cross, stair, room, and other ordinary expansion pieces. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Modules")
	TArray<TSubclassOf<AVillaModule>> ExpansionModules;

	/** Structural anomalies may appear at any eligible depth, including the middle of required routes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Tree Modules")
	TArray<TSubclassOf<AVillaModule>> AnomalyModules;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MinFloors = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaxFloors = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MinCorridorModulesPerFloor = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxCorridorModulesPerFloor = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaxPlacementAttemptsPerModule = 16;

	/** Shrinks placement bounds so connected pieces may meet without being treated as overlapping. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Rules", meta = (ClampMin = "0.0"))
	float PlacementBoundsInset = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Modules")
	TArray<TSubclassOf<AVillaModule>> LobbyModules;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Modules")
	TArray<TSubclassOf<AVillaModule>> CorridorModules;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Modules")
	TArray<TSubclassOf<AVillaModule>> StairModules;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Modules")
	TArray<TSubclassOf<AVillaModule>> EndCapModules;

	/** Address IDs used by package orders. Each gets one unit door, on the floor its round label names. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Delivery")
	TArray<FGeneratedVillaAddress> DeliveryAddresses;

	/** Extra numbered doors that receive no order, so the right door still has to be found. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Delivery", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaxDecoyDoors = 3;

	/** Minimum distance between numbered doors on one floor, leaving room for packages at each door. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa|Delivery", meta = (ClampMin = "0.0"))
	float MinDoorSpacing = 400.0f;
};
