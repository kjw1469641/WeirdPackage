// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeliveryPackageSpawnPoint.generated.h"

class USceneComponent;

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
};
