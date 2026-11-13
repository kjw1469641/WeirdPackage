// Copyright Epic Games, Inc. All Rights Reserved.

#include "YardHazard.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"

AYardHazard::AYardHazard()
{
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(HazardNetCullDistance));
}

bool AYardHazard::GetPlayerView(const APlayerController* PlayerController, float FallbackFOV,
	FVector& OutLocation, FRotator& OutRotation, float& OutHorizontalFOV)
{
	const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}
	OutHorizontalFOV = FallbackFOV;
	if (PlayerController->IsLocalController())
	{
		PlayerController->GetPlayerViewPoint(OutLocation, OutRotation);
		if (PlayerController->PlayerCameraManager && PlayerController->PlayerCameraManager->GetFOVAngle() > 1.0f)
		{
			OutHorizontalFOV = PlayerController->PlayerCameraManager->GetFOVAngle();
		}
	}
	else
	{
		Pawn->GetActorEyesViewPoint(OutLocation, OutRotation);
	}
	return true;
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
