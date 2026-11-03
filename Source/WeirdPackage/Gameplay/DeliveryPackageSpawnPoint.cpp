// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryPackageSpawnPoint.h"

#include "Components/SceneComponent.h"

ADeliveryPackageSpawnPoint::ADeliveryPackageSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
}
