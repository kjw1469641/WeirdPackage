// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameInstance.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"

#include "Algo/RandomShuffle.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"

UWeirdPackageGameInstance::UWeirdPackageGameInstance()
{
	static ConstructorHelpers::FObjectFinderOptional<UGameSoundSet> Sounds(TEXT("/Game/Audio/DA_GameSounds.DA_GameSounds"));
	GameSounds = Sounds.Get();
}

void UWeirdPackageGameInstance::Init()
{
	Super::Init();
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UWeirdPackageGameInstance::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UWeirdPackageGameInstance::HandleTravelFailure);
	}
	MapLoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UWeirdPackageGameInstance::HandleMapLoaded);
}

void UWeirdPackageGameInstance::Shutdown()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoadedHandle);
	Super::Shutdown();
}

FText UWeirdPackageGameInstance::ConsumeConnectionError()
{
	FText Error = LastConnectionError;
	LastConnectionError = FText::GetEmpty();
	return Error;
}

void UWeirdPackageGameInstance::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	// The delegate is shared by every world in the process (PIE), and a host also hears about guests who dropped out.
	if ((World && World->GetGameInstance() != this) || (NetDriver && NetDriver->IsServer()))
	{
		return;
	}
	// Never got in: no answer from that address (it times out like a lost host does, but on the pending driver).
	const bool bWasJoining = NetDriver && NetDriver->NetDriverName == NAME_PendingNetDriver;
	const bool bNoAnswer = bWasJoining && (FailureType == ENetworkFailure::ConnectionLost || FailureType == ENetworkFailure::ConnectionTimeout);
	switch (bNoAnswer ? ENetworkFailure::PendingConnectionFailure : FailureType)
	{
	case ENetworkFailure::ConnectionLost:
	case ENetworkFailure::ConnectionTimeout:
	case ENetworkFailure::FailureReceived:
		LastConnectionError = NSLOCTEXT("WeirdPackageConnection", "HostGone", "방장과 접속이 끊겼습니다. 방장이 나갔거나 인터넷이 끊겼습니다.");
		break;
	case ENetworkFailure::PendingConnectionFailure:
		LastConnectionError = NSLOCTEXT("WeirdPackageConnection", "NoAnswer", "방에 들어가지 못했습니다. 주소가 맞는지, 방이 열려 있는지 확인해 주세요.");
		break;
	default:
		LastConnectionError = FText::Format(NSLOCTEXT("WeirdPackageConnection", "NetworkFailure", "접속이 끊겼습니다 ({0}). {1}"),
			FText::FromString(ENetworkFailure::ToString(FailureType)), FText::FromString(ErrorString));
		break;
	}
	UE_LOG(LogTemp, Display, TEXT("[Connection] network failure %s: %s"), ENetworkFailure::ToString(FailureType), *ErrorString);
}

void UWeirdPackageGameInstance::HandleMapLoaded(UWorld* LoadedWorld)
{
	if (LastConnectionError.IsEmpty() || !LoadedWorld || LoadedWorld->GetGameInstance() != this)
	{
		return;
	}
	if (LoadedWorld->GetNetMode() != NM_Standalone)
	{
		// In a game again (joined or hosting): the old message is out of date.
		ClearConnectionError();
		return;
	}
	if (!UWorld::RemovePIEPrefix(LoadedWorld->GetOutermost()->GetName()).Equals(MainMenuMap, ESearchCase::IgnoreCase))
	{
		UE_LOG(LogTemp, Display, TEXT("[Connection] back to the main menu from %s"), *LoadedWorld->GetMapName());
		UGameplayStatics::OpenLevel(LoadedWorld, FName(*MainMenuMap));
	}
}

void UWeirdPackageGameInstance::StartNewRun()
{
	ResetRun();
	ClearPendingDispatch();
	ClearRoundDisplayAddresses();
	ClearConnectionError();
}

void UWeirdPackageGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (World && World->GetGameInstance() != this)
	{
		return;
	}
	LastConnectionError = FText::Format(NSLOCTEXT("WeirdPackageConnection", "TravelFailure", "방에 들어가지 못했습니다 ({0}). {1}"),
		FText::FromString(ETravelFailure::ToString(FailureType)), FText::FromString(ErrorString));
}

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

void UWeirdPackageGameInstance::StoreShopOrders(const TArray<TObjectPtr<UShopItemDefinition>>& Items, const TArray<int32>& ColorIndices)
{
	ShopOrderItems = Items;
	ShopOrderColors = ColorIndices;
}

void UWeirdPackageGameInstance::TakeShopOrders(TArray<TObjectPtr<UShopItemDefinition>>& OutItems, TArray<int32>& OutColorIndices)
{
	OutItems = MoveTemp(ShopOrderItems);
	OutColorIndices = MoveTemp(ShopOrderColors);
	ShopOrderItems.Reset();
	ShopOrderColors.Reset();
}

void UWeirdPackageGameInstance::ResetRun()
{
	bHasStoredTeamRating = false;
	// Shop: money and every courier's upgrades and tools start over with the run.
	TeamMoney = 0;
	LastRoundEarnings = 0;
	// Cosmetics stay: only the uniform colour and the chosen courier are kept from each courier's state.
	for (TPair<FString, FCourierUpgradeState>& Pair : CourierUpgrades)
	{
		FCourierUpgradeState Kept;
		Kept.bHasUniformColor = Pair.Value.bHasUniformColor;
		Kept.UniformColor = Pair.Value.UniformColor;
		Kept.CourierLook = Pair.Value.CourierLook;
		Pair.Value = Kept;
	}
	// Hand carts are shop purchases too: gone with the run.
	TruckHandCarts.Reset();
	WarehouseHandCarts = 0;
	ShopOrderItems.Reset();
	ShopOrderColors.Reset();
	DeliveryRoundNumber = 1;
	RoundWorldSeed = 0;
	bDebugStartRoundApplied = false;
	HazardKindsByRound.Reset();
	// A new run id: every player's record of seen weird packages starts over.
	RunId = 0;
}

int32 UWeirdPackageGameInstance::GetOrCreateRunId()
{
	if (RunId == 0)
	{
		RunId = FMath::RandRange(1, MAX_int32 - 1);
	}
	return RunId;
}

void UWeirdPackageGameInstance::NoteWitnessedPackage(int32 InRunId, EPackageHandlingRule Rule, uint8 EventBits)
{
	if (InRunId != WitnessRunId)
	{
		WitnessedPackages.Reset();
		WitnessRunId = InRunId;
	}
	WitnessedPackages.FindOrAdd(Rule) |= EventBits;
}

uint8 UWeirdPackageGameInstance::GetWitnessedPackage(int32 InRunId, EPackageHandlingRule Rule) const
{
	const uint8* Bits = InRunId == WitnessRunId ? WitnessedPackages.Find(Rule) : nullptr;
	return Bits ? *Bits : 0;
}

void UWeirdPackageGameInstance::RecordRoundHazards(FName Group, const TArray<FName>& Kinds)
{
	HazardKindsByRound.FindOrAdd(DeliveryRoundNumber).Add(Group, Kinds);
	// Only the last two rounds count.
	for (auto It = HazardKindsByRound.CreateIterator(); It; ++It)
	{
		if (It.Key() < DeliveryRoundNumber - 2)
		{
			It.RemoveCurrent();
		}
	}
}

float UWeirdPackageGameInstance::GetHazardRepeatScale(FName Group, FName Kind, int32 PickedThisRound) const
{
	// R.E.P.O.: max(1, rarity - 30 x recent - 10 x picked this level), recent +2 per appearance, -1 per level.
	// Here as a multiplier on the band weight: last round counts 2, the round before 1.
	int32 Recent = 0;
	for (int32 Back = 1; Back <= 2; ++Back)
	{
		const TMap<FName, TArray<FName>>* Round = HazardKindsByRound.Find(DeliveryRoundNumber - Back);
		const TArray<FName>* Kinds = Round ? Round->Find(Group) : nullptr;
		if (Kinds && Kinds->Contains(Kind))
		{
			Recent += 3 - Back;
		}
	}
	return FMath::Max(0.1f, 1.0f - 0.3f * Recent - 0.1f * PickedThisRound);
}

bool UWeirdPackageGameInstance::ApplyDebugStartRound(int32 StartRound)
{
	if (bDebugStartRoundApplied || StartRound <= 1)
	{
		return false;
	}
	bDebugStartRoundApplied = true;
	DeliveryRoundNumber = StartRound;
	RoundWorldSeed = 0;
	return true;
}

void UWeirdPackageGameInstance::AdvanceDeliveryRoundNumber()
{
	DeliveryRoundNumber = FMath::Max(1, DeliveryRoundNumber + 1);
	RoundWorldSeed = 0;
}

int32 UWeirdPackageGameInstance::GetOrCreateRoundWorldSeed()
{
	while (RoundWorldSeed == 0)
	{
		// FMath::Rand is 15-bit on Windows; mix in the clock so rounds get a wide seed range.
		RoundWorldSeed = static_cast<int32>((static_cast<uint32>(FMath::Rand()) << 16) ^ static_cast<uint32>(FMath::Rand()) ^ FPlatformTime::Cycles());
	}
	return RoundWorldSeed;
}

void UWeirdPackageGameInstance::BuildRoundDisplayAddresses(
	const TArray<FName>& AddressIds,
	int32 MinFloor,
	int32 MaxFloor,
	int32 MinRoomNumber,
	int32 MaxRoomNumber)
{
	RoundDisplayAddresses.Reset();
	RoundDisplayUnitNumbers.Reset();
	RoundHouseNumbers.Reset();
	RoundHouseCount = INDEX_NONE;
	RoundVillaNumber = INDEX_NONE;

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
		const int32 UnitNumber = CandidateUnitNumbers[CandidateIndex++];
		RoundDisplayUnitNumbers.Add(AddressId, UnitNumber);
		RoundDisplayAddresses.Add(AddressId, MakeVillaUnitAddress(RoundVillaNumber, UnitNumber));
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

bool UWeirdPackageGameInstance::FindRoundDisplayUnitNumber(FName AddressId, int32& OutUnitNumber) const
{
	if (const int32* FoundUnitNumber = RoundDisplayUnitNumbers.Find(AddressId))
	{
		OutUnitNumber = *FoundUnitNumber;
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
			const FString UnitLabel = MakeVillaUnitAddress(RoundVillaNumber, UnitNumber).ToString();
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
		OutDisplayAddresses.Add(MakeVillaUnitAddress(RoundVillaNumber, CandidateUnitNumbers[Index]));
	}
	return true;
}

FText UWeirdPackageGameInstance::MakeUnitPlateText(int32 UnitNumber)
{
	return FText::AsNumber(UnitNumber, &FNumberFormattingOptions::DefaultNoGrouping());
}

FText UWeirdPackageGameInstance::MakeVillaUnitAddress(int32 VillaNumber, int32 UnitNumber)
{
	if (VillaNumber > 0)
	{
		return FText::Format(
			NSLOCTEXT("DeliveryAddress", "GeneratedVillaUnitAddress", "{0}번지 {1}호"),
			MakeUnitPlateText(VillaNumber),
			MakeUnitPlateText(UnitNumber));
	}
	return FText::Format(NSLOCTEXT("DeliveryAddress", "GeneratedUnitNumber", "{0}호"), MakeUnitPlateText(UnitNumber));
}

void UWeirdPackageGameInstance::ClearRoundDisplayAddresses()
{
	RoundDisplayAddresses.Reset();
	RoundDisplayUnitNumbers.Reset();
	RoundHouseNumbers.Reset();
	RoundHouseCount = INDEX_NONE;
	RoundVillaNumber = INDEX_NONE;
}

void UWeirdPackageGameInstance::BuildRoundHouseAddresses(const TArray<FName>& HouseAddressIds, int32 HouseCount, FRandomStream& RandomStream)
{
	for (const TPair<FName, int32>& House : RoundHouseNumbers)
	{
		RoundDisplayAddresses.Remove(House.Key);
	}
	RoundHouseNumbers.Reset();
	RoundHouseCount = FMath::Max(0, HouseCount);

	TArray<int32> HouseNumbers;
	for (int32 Number = 1; Number <= MaxHouseNumber; ++Number)
	{
		HouseNumbers.Add(Number);
	}

	// The villa takes a lot number first, and its unit labels gain it ("12번지 207호").
	RoundVillaNumber = HouseNumbers[RandomStream.RandRange(0, HouseNumbers.Num() - 1)];
	HouseNumbers.Remove(RoundVillaNumber);
	for (const TPair<FName, int32>& Unit : RoundDisplayUnitNumbers)
	{
		RoundDisplayAddresses.Add(Unit.Key, MakeVillaUnitAddress(RoundVillaNumber, Unit.Value));
	}
	for (FName AddressId : HouseAddressIds)
	{
		if (AddressId.IsNone() || RoundHouseNumbers.Contains(AddressId) || HouseNumbers.IsEmpty())
		{
			continue;
		}
		const int32 Number = HouseNumbers[RandomStream.RandRange(0, HouseNumbers.Num() - 1)];
		HouseNumbers.Remove(Number);
		RoundHouseNumbers.Add(AddressId, Number);
		RoundDisplayAddresses.Add(AddressId, FText::Format(NSLOCTEXT("DeliveryAddress", "GeneratedHouseNumber", "{0}번지"), FText::AsNumber(Number)));
	}
	RoundHouseCount = FMath::Max(RoundHouseCount, RoundHouseNumbers.Num());
}
