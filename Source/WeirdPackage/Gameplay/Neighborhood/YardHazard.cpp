// Copyright Epic Games, Inc. All Rights Reserved.

#include "YardHazard.h"

#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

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
	const FTransform& InYardFrame, float InYardHalfSize, float InHouseFrontOffset, int32 InHouseNumber, FName InDeliveryAddressId,
	int32 InHazardLevel)
{
	Generator = InGenerator;
	HazardType = InHazardType;
	HouseIndex = InHouseIndex;
	YardFrame = InYardFrame;
	YardHalfSize = InYardHalfSize;
	HouseFrontOffset = InHouseFrontOffset;
	HouseNumber = InHouseNumber;
	DeliveryAddressId = InDeliveryAddressId;
	HazardLevel = FMath::Clamp(InHazardLevel, 1, 3);
}

void AYardHazard::BeginPlay()
{
	if (HasYard())
	{
		ApplyHazardLevel(HazardLevel);
	}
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

ADeliveryPackage* AYardHazard::FindHeldPackage(const AWeirdPackageCharacter* Character)
{
	if (!IsValid(Character) || !Character->GetWorld())
	{
		return nullptr;
	}
	for (TActorIterator<ADeliveryPackage> It(Character->GetWorld()); It; ++It)
	{
		if (It->HoldingCharacter == Character)
		{
			return *It;
		}
	}
	return nullptr;
}

void AYardHazard::HitPlayer(AWeirdPackageCharacter* Character, float Damage, const FVector& LaunchVelocity)
{
	if (!HasAuthority() || !IsValid(Character) || (Character->HealthComponent && Character->HealthComponent->bIsDowned))
	{
		return;
	}
	// Drop first: a package still held while the player flies off would be dragged along.
	if (ADeliveryPackage* Package = FindHeldPackage(Character))
	{
		Character->ForceReleasePackage(Package);
	}
	if (Damage > 0.0f)
	{
		UGameplayStatics::ApplyDamage(Character, Damage, nullptr, this, UDamageType::StaticClass());
	}
	if (!LaunchVelocity.IsNearlyZero())
	{
		Character->LaunchCharacter(LaunchVelocity, true, true);
	}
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
	DOREPLIFETIME(AYardHazard, HazardLevel);
}
