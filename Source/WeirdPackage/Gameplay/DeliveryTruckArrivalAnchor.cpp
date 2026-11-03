// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryTruckArrivalAnchor.h"

#include "Components/SceneComponent.h"

ADeliveryTruckArrivalAnchor::ADeliveryTruckArrivalAnchor()
{
	ArrivalRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ArrivalRoot"));
	SetRootComponent(ArrivalRoot);
}
