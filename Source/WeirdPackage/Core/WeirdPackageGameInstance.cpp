// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameInstance.h"

#include "Algo/RandomShuffle.h"

void UWeirdPackageGameInstance::StorePendingDispatch(const TArray<FDispatchPackageSnapshot>& PackageSnapshots)
{
	PendingDispatchPackages = PackageSnapshots;
}

void UWeirdPackageGameInstance::ClearPendingDispatch()
{
	PendingDispatchPackages.Reset();
}

void UWeirdPackageGameInstance::StoreTeamRating(float NewTeamRating)
{
	StoredTeamRating = NewTeamRating;
	bHasStoredTeamRating = true;
}

void UWeirdPackageGameInstance::AdvanceDeliveryRoundNumber()
{
	DeliveryRoundNumber = FMath::Max(1, DeliveryRoundNumber + 1);
}

void UWeirdPackageGameInstance::BuildRoundDisplayAddresses(
	const TArray<FName>& AddressIds,
	int32 MinFloor,
	int32 MaxFloor,
	int32 MinRoomNumber,
	int32 MaxRoomNumber)
{
	RoundDisplayAddresses.Reset();

	MinFloor = FMath::Max(1, MinFloor);
	MaxFloor = FMath::Max(MinFloor, MaxFloor);
	MinRoomNumber = FMath::Clamp(MinRoomNumber, 1, 99);
	MaxRoomNumber = FMath::Clamp(MaxRoomNumber, MinRoomNumber, 99);
	RoundAddressMinFloor = MinFloor;
	RoundAddressMaxFloor = MaxFloor;
	RoundAddressMinRoomNumber = MinRoomNumber;
	RoundAddressMaxRoomNumber = MaxRoomNumber;

	TArray<int32> CandidateUnitNumbers;
	for (int32 Floor = MinFloor; Floor <= MaxFloor; ++Floor)
	{
		for (int32 RoomNumber = MinRoomNumber; RoomNumber <= MaxRoomNumber; ++RoomNumber)
		{
			CandidateUnitNumbers.Add((Floor * 100) + RoomNumber);
		}
	}
	Algo::RandomShuffle(CandidateUnitNumbers);

	TSet<FName> UniqueAddressIds;
	for (FName AddressId : AddressIds)
	{
		if (!AddressId.IsNone())
		{
			UniqueAddressIds.Add(AddressId);
		}
	}

	if (CandidateUnitNumbers.Num() < UniqueAddressIds.Num())
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot generate %d unique delivery labels from an address pool containing %d units."),
			UniqueAddressIds.Num(), CandidateUnitNumbers.Num());
		return;
	}

	int32 CandidateIndex = 0;
	for (FName AddressId : UniqueAddressIds)
	{
		RoundDisplayAddresses.Add(
			AddressId,
			FText::Format(NSLOCTEXT("DeliveryAddress", "GeneratedUnitNumber", "{0}호"), FText::AsNumber(CandidateUnitNumbers[CandidateIndex++])));
	}
}

bool UWeirdPackageGameInstance::FindRoundDisplayAddress(FName AddressId, FText& OutDisplayAddress) const
{
	if (const FText* FoundAddress = RoundDisplayAddresses.Find(AddressId))
	{
		OutDisplayAddress = *FoundAddress;
		return true;
	}

	return false;
}

bool UWeirdPackageGameInstance::BuildUnusedRoundDisplayAddresses(
	int32 Count,
	const TSet<FString>& AdditionalExcludedAddresses,
	FRandomStream& RandomStream,
	TArray<FText>& OutDisplayAddresses) const
{
	OutDisplayAddresses.Reset();
	if (Count <= 0)
	{
		return true;
	}

	TSet<FString> ExcludedAddresses = AdditionalExcludedAddresses;
	for (const TPair<FName, FText>& AddressPair : RoundDisplayAddresses)
	{
		ExcludedAddresses.Add(AddressPair.Value.ToString());
	}

	TArray<int32> CandidateUnitNumbers;
	for (int32 Floor = RoundAddressMinFloor; Floor <= RoundAddressMaxFloor; ++Floor)
	{
		for (int32 RoomNumber = RoundAddressMinRoomNumber; RoomNumber <= RoundAddressMaxRoomNumber; ++RoomNumber)
		{
			const int32 UnitNumber = (Floor * 100) + RoomNumber;
			const FString UnitLabel = FString::Printf(TEXT("%d호"), UnitNumber);
			if (!ExcludedAddresses.Contains(UnitLabel))
			{
				CandidateUnitNumbers.Add(UnitNumber);
			}
		}
	}

	for (int32 Index = CandidateUnitNumbers.Num() - 1; Index > 0; --Index)
	{
		CandidateUnitNumbers.Swap(Index, RandomStream.RandRange(0, Index));
	}
	if (CandidateUnitNumbers.Num() < Count)
	{
		return false;
	}

	OutDisplayAddresses.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		OutDisplayAddresses.Add(FText::Format(
			NSLOCTEXT("DeliveryAddress", "GeneratedUnusedUnitNumber", "{0}호"),
			FText::AsNumber(CandidateUnitNumbers[Index])));
	}
	return true;
}

void UWeirdPackageGameInstance::ClearRoundDisplayAddresses()
{
	RoundDisplayAddresses.Reset();
}
