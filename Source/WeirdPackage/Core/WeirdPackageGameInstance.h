// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "WeirdPackage/Core/Data/DispatchPackageSnapshot.h"
#include "WeirdPackageGameInstance.generated.h"

/** Persists delivery-session data while the server changes between warehouse and delivery maps. */
UCLASS()
class WEIRDPACKAGE_API UWeirdPackageGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	void StorePendingDispatch(const TArray<FDispatchPackageSnapshot>& PackageSnapshots);
	bool HasPendingDispatch() const { return PendingDispatchPackages.Num() > 0; }
	const TArray<FDispatchPackageSnapshot>& GetPendingDispatchPackages() const { return PendingDispatchPackages; }
	void ClearPendingDispatch();

	void StoreTeamRating(float NewTeamRating);
	bool HasStoredTeamRating() const { return bHasStoredTeamRating; }
	float GetStoredTeamRating() const { return StoredTeamRating; }

	int32 GetDeliveryRoundNumber() const { return DeliveryRoundNumber; }
	void AdvanceDeliveryRoundNumber();

	/** Creates one display label per stable address and keeps it valid across warehouse-to-villa travel. */
	void BuildRoundDisplayAddresses(const TArray<FName>& AddressIds, int32 MinFloor, int32 MaxFloor, int32 MinRoomNumber, int32 MaxRoomNumber);
	bool HasRoundDisplayAddresses() const { return !RoundDisplayAddresses.IsEmpty(); }
	bool FindRoundDisplayAddress(FName AddressId, FText& OutDisplayAddress) const;
	bool BuildUnusedRoundDisplayAddresses(int32 Count, const TSet<FString>& AdditionalExcludedAddresses, FRandomStream& RandomStream, TArray<FText>& OutDisplayAddresses) const;
	void ClearRoundDisplayAddresses();

private:
	UPROPERTY(Transient)
	TArray<FDispatchPackageSnapshot> PendingDispatchPackages;

	UPROPERTY(Transient)
	bool bHasStoredTeamRating = false;

	UPROPERTY(Transient)
	float StoredTeamRating = 3.0f;

	UPROPERTY(Transient)
	int32 DeliveryRoundNumber = 1;

	UPROPERTY(Transient)
	TMap<FName, FText> RoundDisplayAddresses;

	int32 RoundAddressMinFloor = 1;
	int32 RoundAddressMaxFloor = 5;
	int32 RoundAddressMinRoomNumber = 1;
	int32 RoundAddressMaxRoomNumber = 8;
};
