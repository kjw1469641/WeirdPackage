// Copyright Epic Games, Inc. All Rights Reserved.

#include "YardHazard.h"

#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"

AYardHazard::AYardHazard()
{
	bReplicates = true;
}

void AYardHazard::ConfigureForYard(ANeighborhoodGenerator* InGenerator, EYardHazardType InHazardType, int32 InHouseIndex,
	const FTransform& InYardFrame, float InYardHalfSize, float InHouseFrontOffset, int32 InHouseNumber, FName InDeliveryAddressId)
{
	Generator = InGenerator;
	HazardType = InHazardType;
	HouseIndex = InHouseIndex;
	YardFrame = InYardFrame;
	YardHalfSize = InYardHalfSize;
	HouseFrontOffset = InHouseFrontOffset;
	HouseNumber = InHouseNumber;
	DeliveryAddressId = InDeliveryAddressId;
}

void AYardHazard::BeginPlay()
{
	Super::BeginPlay();
	if (HasYard())
	{
		BP_OnYardHazardPlaced();
	}
}

bool AYardHazard::IsInsideYard(const FVector& WorldLocation, float Margin) const
{
	if (!HasYard())
	{
		return false;
	}
	const FVector Local = YardFrame.InverseTransformPosition(WorldLocation);
	const float Limit = YardHalfSize + Margin;
	return FMath::Abs(Local.X) <= Limit && FMath::Abs(Local.Y) <= Limit;
}

FVector AYardHazard::YardToWorld(const FVector& YardLocation) const
{
	return YardFrame.TransformPosition(YardLocation);
}

void AYardHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYardHazard, Generator);
	DOREPLIFETIME(AYardHazard, HazardType);
	DOREPLIFETIME(AYardHazard, HouseIndex);
	DOREPLIFETIME(AYardHazard, YardFrame);
	DOREPLIFETIME(AYardHazard, YardHalfSize);
	DOREPLIFETIME(AYardHazard, HouseFrontOffset);
	DOREPLIFETIME(AYardHazard, HouseNumber);
	DOREPLIFETIME(AYardHazard, DeliveryAddressId);
}
