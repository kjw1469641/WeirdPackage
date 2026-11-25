// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeliveryPackageSpawnPoint.generated.h"

class USceneComponent;

/** Which packages a spawn point takes. Any keeps the old behaviour (the order slot's SpawnPointId picks it). */
UENUM(BlueprintType)
enum class EPackageSpawnArea : uint8
{
	Any,
	/** Required (mandatory) packages only. */
	Required,
	/** Optional packages only. */
	Optional
};

/** A named transform where the round manager may create a package. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryPackageSpawnPoint : public AActor
{
	GENERATED_BODY()

public:
	ADeliveryPackageSpawnPoint();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Spawn")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Spawn")
	FName SpawnPointId;

	/**
	 * When the map has Required/Optional points, required packages go to the required area and optional ones to
	 * the optional area (points taken in SpawnPointId order), whatever slot they came from.
	 */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Spawn")
	EPackageSpawnArea SpawnArea = EPackageSpawnArea::Any;
};
