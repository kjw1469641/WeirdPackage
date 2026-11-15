// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShiftingHouseNumberHazard.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"

AShiftingHouseNumberHazard::AShiftingHouseNumberHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	// The wrong number is meant to be read from the road, so clients far away must still get it.
	bAlwaysRelevant = true;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);
}

void AShiftingHouseNumberHazard::ApplyHazardLevel(int32 Level)
{
	ShiftInterval = FMath::Max(0.1f, ShiftIntervalByLevel.Get(Level));
	FakeChance = FMath::Clamp(FakeChanceByLevel.Get(Level), 0.0f, 1.0f);
}

void AShiftingHouseNumberHazard::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && HasYard())
	{
		SetDisplayedNumber(FMath::FRand() < FakeChance ? PickFakeNumber() : HouseNumber);
	}
	else
	{
		ApplyDisplayedNumber();
	}
}

void AShiftingHouseNumberHazard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Generator) && HasYard())
	{
		Generator->SetHousePlateNumber(HouseIndex, 0);
	}
	Super::EndPlay(EndPlayReason);
}

void AShiftingHouseNumberHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasYard())
	{
		return;
	}

	// Clients may get the number before the generator or its houses; keep trying until it lands.
	if (AppliedNumber != DisplayedNumber)
	{
		ApplyDisplayedNumber();
	}
	if (!HasAuthority() || !IsValid(Generator))
	{
		return;
	}

	if (IsAnyPlayerLooking(RevealDistance))
	{
		SetDisplayedNumber(HouseNumber);
		ShiftTimer = 0.0f;
		return;
	}

	ShiftTimer += DeltaSeconds;
	if (ShiftTimer < ShiftInterval)
	{
		return;
	}
	ShiftTimer = 0.0f;
	if (!IsAnyPlayerLooking(WatchDistance))
	{
		SetDisplayedNumber(FMath::FRand() < FakeChance ? PickFakeNumber() : HouseNumber);
	}
}

void AShiftingHouseNumberHazard::SetDisplayedNumber(int32 NewNumber)
{
	if (NewNumber <= 0 || NewNumber == DisplayedNumber)
	{
		return;
	}
	DisplayedNumber = NewNumber;
	ApplyDisplayedNumber();
	ForceNetUpdate();
}

void AShiftingHouseNumberHazard::OnRep_DisplayedNumber()
{
	ApplyDisplayedNumber();
}

bool AShiftingHouseNumberHazard::ApplyDisplayedNumber()
{
	if (DisplayedNumber <= 0 || !IsValid(Generator) || !Generator->Houses.IsValidIndex(HouseIndex))
	{
		return false;
	}
	Generator->SetHousePlateNumber(HouseIndex, DisplayedNumber == HouseNumber ? 0 : DisplayedNumber);
	if (AppliedNumber != DisplayedNumber)
	{
		AppliedNumber = DisplayedNumber;
		BP_OnDisplayedNumberChanged(DisplayedNumber, IsShowingFakeNumber());
	}
	return true;
}

int32 AShiftingHouseNumberHazard::PickFakeNumber() const
{
	TSet<int32> TakenNumbers = {HouseNumber, DisplayedNumber};
	TArray<int32> OtherHouseNumbers;
	if (IsValid(Generator))
	{
		TakenNumbers.Add(Generator->VillaNumber);
		for (const FNeighborhoodHouse& House : Generator->Houses)
		{
			if (House.HouseNumber > 0 && !TakenNumbers.Contains(House.HouseNumber))
			{
				OtherHouseNumbers.AddUnique(House.HouseNumber);
			}
		}
	}
	// Borrowing a neighbour's number is the nasty case: it can match another real delivery address.
	if (!OtherHouseNumbers.IsEmpty() && FMath::FRand() < OtherHouseNumberChance)
	{
		return OtherHouseNumbers[FMath::RandRange(0, OtherHouseNumbers.Num() - 1)];
	}
	TArray<int32> FreeNumbers;
	for (int32 Number = 1; Number <= UWeirdPackageGameInstance::MaxHouseNumber; ++Number)
	{
		if (!TakenNumbers.Contains(Number))
		{
			FreeNumbers.Add(Number);
		}
	}
	return FreeNumbers.IsEmpty() ? HouseNumber : FreeNumbers[FMath::RandRange(0, FreeNumbers.Num() - 1)];
}

bool AShiftingHouseNumberHazard::IsAnyPlayerLooking(float MaxDistance) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Generator))
	{
		return false;
	}
	const FVector PlateLocation = Generator->GetHousePlateLocation(HouseIndex);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(LookHalfAngle));
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		float UnusedFOV = 0.0f;
		if (!GetPlayerView(It->Get(), 90.0f, ViewLocation, ViewRotation, UnusedFOV))
		{
			continue;
		}
		const FVector ToPlate = PlateLocation - ViewLocation;
		const float Distance = ToPlate.Size();
		if (Distance <= MaxDistance
			&& FVector::DotProduct(ViewRotation.Vector(), ToPlate / FMath::Max(Distance, 1.0f)) >= MinDot)
		{
			return true;
		}
	}
	return false;
}

void AShiftingHouseNumberHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShiftingHouseNumberHazard, DisplayedNumber);
}
