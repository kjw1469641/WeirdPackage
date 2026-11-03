// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeliveryTruckArrivalAnchor.generated.h"

class USceneComponent;

/** Place one in a delivery map at the truck cargo position. Loaded packages restore relative to this transform. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryTruckArrivalAnchor : public AActor
{
	GENERATED_BODY()

public:
	ADeliveryTruckArrivalAnchor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispatch")
	TObjectPtr<USceneComponent> ArrivalRoot;
};
