// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "DeliveryTruckWheel.generated.h"

/** Front wheel simulation tuned for the delivery-truck mesh. */
UCLASS()
class WEIRDPACKAGE_API UDeliveryTruckFrontWheel : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UDeliveryTruckFrontWheel(const FObjectInitializer& ObjectInitializer);
};

/** Rear driven wheel simulation tuned for the delivery-truck mesh. */
UCLASS()
class WEIRDPACKAGE_API UDeliveryTruckRearWheel : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UDeliveryTruckRearWheel(const FObjectInitializer& ObjectInitializer);
};
