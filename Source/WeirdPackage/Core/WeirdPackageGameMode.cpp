// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameMode.h"

#include "Algo/RandomShuffle.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/DeliveryPackageSpawnPoint.h"
#include "WeirdPackage/Gameplay/DeliveryTruckArrivalAnchor.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackageGameInstance.h"
#include "WeirdPackageGameState.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AWeirdPackageGameMode::AWeirdPackageGameMode()
{
	GameStateClass = AWeirdPackageGameState::StaticClass();
	PlayerControllerClass = AWeirdPackagePlayerController::StaticClass();

	static ConstructorHelpers::FClassFinder<ADeliveryTruck> DeliveryTruckClassFinder(TEXT("/Game/testBP/BP_DeliveryTruck"));
	if (DeliveryTruckClassFinder.Succeeded())
	{
		DeliveryTruckClass = DeliveryTruckClassFinder.Class;
	}
}

void AWeirdPackageGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!PackageGameInstance || !PackageGameInstance->HasPendingDispatch())
	{
		PrepareRoundDisplayAddresses();
	}
}

void AWeirdPackageGameMode::BeginPlay()
{
	Super::BeginPlay();

	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>();
	if (PackageGameInstance && DeliveryGameState && PackageGameInstance->HasStoredTeamRating())
	{
		DeliveryGameState->InitializeTeamRating(PackageGameInstance->GetStoredTeamRating());
	}

	if (PackageGameInstance && PackageGameInstance->HasPendingDispatch())
	{
		if (SpawnPendingDispatchPackages())
		{
			if (DeliveryGameState)
			{
				DeliveryGameState->BeginDeliveryPhase();
			}
			return;
		}
	}

	SpawnConfiguredRoundPackages();
}

void AWeirdPackageGameMode::HandleDeliveryFailure(AWeirdPackageGameState* DeliveryGameState)
{
	InitializeReturnToWarehouseVote();
	OnDeliveryFailed(DeliveryGameState);

	if (bAutoRestartRoundOnEnd && WarehouseMap.IsNull())
	{
		ScheduleRoundRestart();
	}
	else if (bPauseOnDeliveryFailure && WarehouseMap.IsNull())
	{
		UGameplayStatics::SetGamePaused(this, true);
	}
}

void AWeirdPackageGameMode::HandleDeliverySuccess(AWeirdPackageGameState* DeliveryGameState)
{
	InitializeReturnToWarehouseVote();
	OnDeliverySucceeded(DeliveryGameState);

	if (bAutoRestartRoundOnEnd && WarehouseMap.IsNull())
	{
		ScheduleRoundRestart();
	}
}

void AWeirdPackageGameMode::RestartCurrentRound()
{
	if (UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		PackageGameInstance->ClearRoundDisplayAddresses();
	}

	// ServerTravel keeps connected clients; OpenLevel would drop them.
	GetWorld()->ServerTravel(UGameplayStatics::GetCurrentLevelName(this, true));
}

bool AWeirdPackageGameMode::BeginDispatchFromTruck(ADeliveryTruck* Truck)
{
	if (!Truck || !Truck->AreRequiredPackagesLoaded())
	{
		return false;
	}

	AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>();
	if (!DeliveryGameState)
	{
		return false;
	}

	// Keeping this fallback lets the existing TestMap continue to work until a destination map is assigned.
	if (DeliveryMap.IsNull())
	{
		return DeliveryGameState->BeginDeliveryPhase();
	}

	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!PackageGameInstance || !GetWorld())
	{
		return false;
	}

	TArray<FDispatchPackageSnapshot> PackageSnapshots;
	Truck->BuildLoadedPackageSnapshots(PackageSnapshots);
	if (PackageSnapshots.IsEmpty())
	{
		return false;
	}

	PackageGameInstance->StorePendingDispatch(PackageSnapshots);
	GetWorld()->ServerTravel(DeliveryMap.ToSoftObjectPath().GetLongPackageName());
	return true;
}

bool AWeirdPackageGameMode::ReturnToWarehouse()
{
	AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>();
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (bReturnToWarehouseRequested || !GetWorld() || !DeliveryGameState || !PackageGameInstance
		|| DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::Resolved
		|| WarehouseMap.IsNull())
	{
		return false;
	}

	bReturnToWarehouseRequested = true;
	PackageGameInstance->StoreTeamRating(DeliveryGameState->TeamRating);
	PackageGameInstance->AdvanceDeliveryRoundNumber();
	PackageGameInstance->ClearPendingDispatch();
	PackageGameInstance->ClearRoundDisplayAddresses();
	UGameplayStatics::SetGamePaused(this, false);
	GetWorldTimerManager().ClearTimer(RoundRestartTimerHandle);
	GetWorldTimerManager().ClearTimer(ReturnVoteCountdownTimerHandle);
	GetWorld()->ServerTravel(WarehouseMap.ToSoftObjectPath().GetLongPackageName());
	return true;
}

void AWeirdPackageGameMode::RegisterReturnToWarehouseVote(APlayerController* VotingPlayer)
{
	AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>();
	APlayerState* VotingPlayerState = VotingPlayer ? VotingPlayer->GetPlayerState<APlayerState>() : nullptr;
	if (bReturnToWarehouseRequested || !DeliveryGameState || DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::Resolved || !IsValid(VotingPlayerState))
	{
		return;
	}

	ReturnToWarehouseVoters.Add(TWeakObjectPtr<APlayerState>(VotingPlayerState));
	EvaluateReturnToWarehouseVote();
}

void AWeirdPackageGameMode::InitializeReturnToWarehouseVote()
{
	ReturnToWarehouseVoters.Reset();
	bReturnVoteCountdownActive = false;
	ReturnVoteSecondsRemaining = FMath::Max(1, FMath::CeilToInt(ReturnVoteCountdownDuration));
	GetWorldTimerManager().ClearTimer(ReturnVoteCountdownTimerHandle);
	EvaluateReturnToWarehouseVote();
}

void AWeirdPackageGameMode::EvaluateReturnToWarehouseVote()
{
	AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>();
	if (!DeliveryGameState || DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::Resolved || bReturnToWarehouseRequested)
	{
		return;
	}

	int32 VoteCount = 0;
	int32 TotalPlayerCount = 0;
	int32 RequiredVoteCount = 0;
	GetReturnVoteCounts(VoteCount, TotalPlayerCount, RequiredVoteCount);

	if (TotalPlayerCount > 0 && VoteCount >= TotalPlayerCount)
	{
		DeliveryGameState->SetWarehouseReturnVoteState(VoteCount, TotalPlayerCount, RequiredVoteCount, 0, false);
		ReturnToWarehouse();
		return;
	}

	if (!bReturnVoteCountdownActive && RequiredVoteCount > 0 && VoteCount >= RequiredVoteCount)
	{
		bReturnVoteCountdownActive = true;
		ReturnVoteSecondsRemaining = FMath::Max(1, FMath::CeilToInt(ReturnVoteCountdownDuration));
		GetWorldTimerManager().SetTimer(
			ReturnVoteCountdownTimerHandle,
			this,
			&AWeirdPackageGameMode::HandleReturnVoteCountdownTick,
			1.0f,
			true);
	}

	DeliveryGameState->SetWarehouseReturnVoteState(
		VoteCount,
		TotalPlayerCount,
		RequiredVoteCount,
		bReturnVoteCountdownActive ? ReturnVoteSecondsRemaining : 0,
		bReturnVoteCountdownActive);
}

void AWeirdPackageGameMode::HandleReturnVoteCountdownTick()
{
	if (!bReturnVoteCountdownActive || bReturnToWarehouseRequested)
	{
		return;
	}

	ReturnVoteSecondsRemaining = FMath::Max(ReturnVoteSecondsRemaining - 1, 0);
	EvaluateReturnToWarehouseVote();

	if (!bReturnToWarehouseRequested && ReturnVoteSecondsRemaining <= 0)
	{
		ReturnToWarehouse();
	}
}

void AWeirdPackageGameMode::GetReturnVoteCounts(int32& OutVoteCount, int32& OutTotalPlayerCount, int32& OutRequiredVoteCount) const
{
	OutVoteCount = 0;
	OutTotalPlayerCount = 0;
	OutRequiredVoteCount = 0;

	const AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>();
	if (!DeliveryGameState)
	{
		return;
	}

	for (APlayerState* PlayerState : DeliveryGameState->PlayerArray)
	{
		if (!IsValid(PlayerState))
		{
			continue;
		}

		++OutTotalPlayerCount;
		if (ReturnToWarehouseVoters.Contains(TWeakObjectPtr<APlayerState>(PlayerState)))
		{
			++OutVoteCount;
		}
	}

	OutRequiredVoteCount = OutTotalPlayerCount > 0 ? (OutTotalPlayerCount + 1) / 2 : 0;
}

void AWeirdPackageGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	EvaluateReturnToWarehouseVote();
}

void AWeirdPackageGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	EvaluateReturnToWarehouseVote();
}

void AWeirdPackageGameMode::ScheduleRoundRestart()
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(RoundRestartTimerHandle);
		GetWorldTimerManager().SetTimer(RoundRestartTimerHandle, this, &AWeirdPackageGameMode::RestartCurrentRound, RoundRestartDelay, false);
	}
}

void AWeirdPackageGameMode::SpawnConfiguredRoundPackages()
{
	if (!RoundDefinition || !GetWorld())
	{
		return;
	}

	PrepareRoundDisplayAddresses();

	TArray<AActor*> FoundSpawnPoints;
	UGameplayStatics::GetAllActorsOfClass(this, ADeliveryPackageSpawnPoint::StaticClass(), FoundSpawnPoints);

	TMap<FName, ADeliveryPackageSpawnPoint*> SpawnPoints;
	for (AActor* FoundActor : FoundSpawnPoints)
	{
		if (ADeliveryPackageSpawnPoint* SpawnPoint = Cast<ADeliveryPackageSpawnPoint>(FoundActor))
		{
			if (!SpawnPoint->SpawnPointId.IsNone())
			{
				SpawnPoints.Add(SpawnPoint->SpawnPointId, SpawnPoint);
			}
		}
	}

	TArray<FDeliveryOrderDefinition> OrdersToSpawn;
	BuildOrdersForCurrentRound(OrdersToSpawn);
	AssignRandomRecipientNames(OrdersToSpawn);
	AssignRandomPackageClasses(OrdersToSpawn);
	for (const FDeliveryOrderDefinition& Order : OrdersToSpawn)
	{
		SpawnOrder(Order, SpawnPoints);
	}
}

void AWeirdPackageGameMode::SpawnOrder(const FDeliveryOrderDefinition& Order, const TMap<FName, ADeliveryPackageSpawnPoint*>& SpawnPoints)
{
	if (!Order.PackageClass)
	{
		return;
	}

	ADeliveryPackageSpawnPoint* const* SpawnPoint = SpawnPoints.Find(Order.SpawnPointId);
	if (!SpawnPoint || !*SpawnPoint)
	{
		return;
	}

	const FTransform SpawnTransform = (*SpawnPoint)->GetActorTransform();
	ADeliveryPackage* Package = GetWorld()->SpawnActorDeferred<ADeliveryPackage>(
		Order.PackageClass,
		SpawnTransform,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Package)
	{
		return;
	}

	Package->DeliveryAddressId = Order.DeliveryAddressId;
	Package->DeliveryOrderId = Order.OrderId;
	Package->RecipientName = Order.RecipientName;
	Package->DisplayAddress = ResolveDisplayAddress(Order.DeliveryAddressId, Order.DisplayAddress);
	Package->bRequiredForRound = Order.bRequiredForRound;
	Package->DeliveryRatingReward = Order.DeliveryRatingReward;
	UGameplayStatics::FinishSpawningActor(Package, SpawnTransform);
}

void AWeirdPackageGameMode::PrepareRoundDisplayAddresses()
{
	if (!RoundDefinition)
	{
		return;
	}

	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!PackageGameInstance)
	{
		return;
	}
	if (!RoundDefinition->bRandomizeDisplayAddresses)
	{
		PackageGameInstance->ClearRoundDisplayAddresses();
		return;
	}
	if (PackageGameInstance->HasRoundDisplayAddresses())
	{
		return;
	}

	TArray<FName> AddressIds;
	const TArray<FDeliveryOrderDefinition>& AddressSource = RoundDefinition->OrderSlots.IsEmpty()
		? RoundDefinition->MandatoryOrderCandidates
		: RoundDefinition->OrderSlots;
	for (const FDeliveryOrderDefinition& Order : AddressSource)
	{
		AddressIds.Add(Order.DeliveryAddressId);
	}
	if (RoundDefinition->OrderSlots.IsEmpty())
	{
		for (const FDeliveryOrderDefinition& Order : RoundDefinition->OptionalOrderCandidates)
		{
			AddressIds.Add(Order.DeliveryAddressId);
		}
	}

	// Unit labels must exist in this round's villa, so their floors stay within its maximum height.
	int32 MaxDisplayFloor = RoundDefinition->MaxDisplayAddressFloor;
	const FDeliveryWorldBand* WorldBand = RoundDefinition->FindWorldBand(PackageGameInstance->GetDeliveryRoundNumber());
	if (WorldBand)
	{
		MaxDisplayFloor = FMath::Clamp(MaxDisplayFloor, RoundDefinition->MinDisplayAddressFloor, WorldBand->MaximumVillaFloors);
	}

	// Some addresses become neighbourhood houses; the villa keeps the rest (always at least one).
	TArray<FName> VillaAddressIds;
	TArray<FName> HouseAddressIds;
	for (FName AddressId : AddressIds)
	{
		if (!AddressId.IsNone())
		{
			VillaAddressIds.AddUnique(AddressId);
		}
	}
	int32 HouseCount = 0;
	FRandomStream HouseStream(static_cast<int32>(HashCombine(static_cast<uint32>(PackageGameInstance->GetOrCreateRoundWorldSeed()), 0x484F5553u)));
	if (WorldBand)
	{
		HouseCount = HouseStream.RandRange(FMath::Max(0, WorldBand->MinimumHouseCount), FMath::Max(WorldBand->MinimumHouseCount, WorldBand->MaximumHouseCount));
		const int32 HouseAddressCount = FMath::Clamp(
			FMath::RoundToInt(VillaAddressIds.Num() * WorldBand->HouseAddressShare),
			0,
			FMath::Max(0, FMath::Min(HouseCount, VillaAddressIds.Num() - 1)));
		for (int32 Index = 0; Index < HouseAddressCount; ++Index)
		{
			HouseAddressIds.Add(VillaAddressIds[HouseStream.RandRange(0, VillaAddressIds.Num() - 1)]);
			VillaAddressIds.Remove(HouseAddressIds.Last());
		}
	}

	PackageGameInstance->BuildRoundDisplayAddresses(
		VillaAddressIds,
		RoundDefinition->MinDisplayAddressFloor,
		MaxDisplayFloor,
		RoundDefinition->MinDisplayRoomNumber,
		RoundDefinition->MaxDisplayRoomNumber);
	if (WorldBand)
	{
		PackageGameInstance->BuildRoundHouseAddresses(HouseAddressIds, HouseCount, HouseStream);
	}
}

FText AWeirdPackageGameMode::ResolveDisplayAddress(FName AddressId, const FText& FallbackAddress) const
{
	FText GeneratedAddress;
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	return PackageGameInstance && PackageGameInstance->FindRoundDisplayAddress(AddressId, GeneratedAddress)
		? GeneratedAddress
		: FallbackAddress;
}

void AWeirdPackageGameMode::AssignRandomRecipientNames(TArray<FDeliveryOrderDefinition>& Orders) const
{
	if (!RoundDefinition || !RoundDefinition->bRandomizeRecipientNames || Orders.IsEmpty())
	{
		return;
	}

	TArray<FText> UniqueRecipientNames;
	TSet<FString> SeenNames;
	for (const FText& CandidateName : RoundDefinition->RecipientNamePool)
	{
		const FString NameKey = CandidateName.ToString().TrimStartAndEnd();
		if (!NameKey.IsEmpty() && !SeenNames.Contains(NameKey))
		{
			SeenNames.Add(NameKey);
			UniqueRecipientNames.Add(CandidateName);
		}
	}

	if (UniqueRecipientNames.Num() < Orders.Num())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Recipient randomization needs %d unique names, but DA '%s' contains only %d. Existing order recipients will be used."),
			Orders.Num(),
			*GetNameSafe(RoundDefinition),
			UniqueRecipientNames.Num());
		return;
	}

	Algo::RandomShuffle(UniqueRecipientNames);
	for (int32 OrderIndex = 0; OrderIndex < Orders.Num(); ++OrderIndex)
	{
		Orders[OrderIndex].RecipientName = UniqueRecipientNames[OrderIndex];
	}
}

void AWeirdPackageGameMode::AssignRandomPackageClasses(TArray<FDeliveryOrderDefinition>& Orders) const
{
	if (!RoundDefinition || RoundDefinition->PackageSelectionPool.IsEmpty() || Orders.IsEmpty())
	{
		return;
	}

	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const int32 RoundNumber = PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1;
	TMap<int32, int32> SelectionCounts;

	for (FDeliveryOrderDefinition& Order : Orders)
	{
		TArray<int32> EligibleCandidateIndices;
		float TotalWeight = 0.0f;
		for (int32 CandidateIndex = 0; CandidateIndex < RoundDefinition->PackageSelectionPool.Num(); ++CandidateIndex)
		{
			const FPackageSelectionCandidate& Candidate = RoundDefinition->PackageSelectionPool[CandidateIndex];
			const float Weight = Order.bRequiredForRound ? Candidate.MandatoryWeight : Candidate.OptionalWeight;
			const int32 CurrentSelectionCount = SelectionCounts.FindRef(CandidateIndex);
			const bool bWithinRoundRange = RoundNumber >= FMath::Max(1, Candidate.MinimumRoundNumber)
				&& (Candidate.MaximumRoundNumber <= 0 || RoundNumber <= Candidate.MaximumRoundNumber);
			const bool bWithinSelectionLimit = Candidate.MaximumSelectionsPerRound <= 0
				|| CurrentSelectionCount < Candidate.MaximumSelectionsPerRound;

			if (Candidate.PackageClass && Weight > 0.0f && bWithinRoundRange && bWithinSelectionLimit)
			{
				EligibleCandidateIndices.Add(CandidateIndex);
				TotalWeight += Weight;
			}
		}

		if (EligibleCandidateIndices.IsEmpty() || TotalWeight <= 0.0f)
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("Package pool could not fill order '%s' on round %d. Its fallback PackageClass will be used."),
				*Order.OrderId.ToString(),
				RoundNumber);
			continue;
		}

		float SelectionRoll = FMath::FRandRange(0.0f, TotalWeight);
		int32 SelectedCandidateIndex = EligibleCandidateIndices.Last();
		for (const int32 CandidateIndex : EligibleCandidateIndices)
		{
			const FPackageSelectionCandidate& Candidate = RoundDefinition->PackageSelectionPool[CandidateIndex];
			SelectionRoll -= Order.bRequiredForRound ? Candidate.MandatoryWeight : Candidate.OptionalWeight;
			if (SelectionRoll <= 0.0f)
			{
				SelectedCandidateIndex = CandidateIndex;
				break;
			}
		}

		const FPackageSelectionCandidate& SelectedCandidate = RoundDefinition->PackageSelectionPool[SelectedCandidateIndex];
		Order.PackageClass = SelectedCandidate.PackageClass;
		Order.DeliveryRatingReward *= FMath::Max(0.0f, SelectedCandidate.RatingRewardMultiplier);
		SelectionCounts.FindOrAdd(SelectedCandidateIndex) += 1;
	}
}

void AWeirdPackageGameMode::BuildOrdersForCurrentRound(TArray<FDeliveryOrderDefinition>& OutOrders) const
{
	OutOrders.Reset();
	if (!RoundDefinition)
	{
		return;
	}

	if (RoundDefinition->OrderSlots.IsEmpty())
	{
		TArray<FDeliveryOrderDefinition> MandatoryOrders = RoundDefinition->MandatoryOrderCandidates;
		Algo::RandomShuffle(MandatoryOrders);
		const int32 MandatoryCount = FMath::Min(RoundDefinition->MandatoryOrderCount, MandatoryOrders.Num());
		for (int32 Index = 0; Index < MandatoryCount; ++Index)
		{
			FDeliveryOrderDefinition Order = MandatoryOrders[Index];
			Order.bRequiredForRound = true;
			OutOrders.Add(MoveTemp(Order));
		}

		for (const FDeliveryOrderDefinition& OptionalOrder : RoundDefinition->OptionalOrderCandidates)
		{
			if (bSpawnAllOptionalOrderCandidates || PreselectedOptionalOrderIds.Contains(OptionalOrder.OrderId))
			{
				FDeliveryOrderDefinition Order = OptionalOrder;
				Order.bRequiredForRound = false;
				OutOrders.Add(MoveTemp(Order));
			}
		}
		return;
	}

	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const int32 RoundNumber = PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1;
	const FDeliveryContractBand* ActiveBand = nullptr;
	for (const FDeliveryContractBand& Band : RoundDefinition->ContractBands)
	{
		if (RoundNumber >= FMath::Max(1, Band.MinimumRoundNumber)
			&& (Band.MaximumRoundNumber <= 0 || RoundNumber <= Band.MaximumRoundNumber))
		{
			ActiveBand = &Band;
			break;
		}
	}

	FDeliveryContractBand FallbackBand;
	if (!ActiveBand)
	{
		ActiveBand = &FallbackBand;
	}

	TArray<FDeliveryOrderDefinition> AvailableSlots = RoundDefinition->OrderSlots;
	Algo::RandomShuffle(AvailableSlots);
	const int32 SlotCount = AvailableSlots.Num();
	const int32 MandatoryMinimum = FMath::Clamp(ActiveBand->MinimumMandatoryOrders, 0, SlotCount);
	const int32 MandatoryMaximum = FMath::Clamp(
		FMath::Max(ActiveBand->MaximumMandatoryOrders, MandatoryMinimum),
		MandatoryMinimum,
		SlotCount);
	const int32 MandatoryCount = FMath::RandRange(MandatoryMinimum, MandatoryMaximum);
	const int32 RemainingSlotCount = SlotCount - MandatoryCount;
	const int32 OptionalMinimum = FMath::Clamp(ActiveBand->MinimumOptionalOrders, 0, RemainingSlotCount);
	const int32 OptionalMaximum = FMath::Clamp(
		FMath::Max(ActiveBand->MaximumOptionalOrders, OptionalMinimum),
		OptionalMinimum,
		RemainingSlotCount);
	const int32 OptionalCount = FMath::RandRange(OptionalMinimum, OptionalMaximum);

	for (int32 SlotIndex = 0; SlotIndex < MandatoryCount + OptionalCount; ++SlotIndex)
	{
		FDeliveryOrderDefinition Order = AvailableSlots[SlotIndex];
		Order.bRequiredForRound = SlotIndex < MandatoryCount;
		OutOrders.Add(MoveTemp(Order));
	}
}

bool AWeirdPackageGameMode::SpawnPendingDispatchPackages()
{
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	ADeliveryTruckArrivalAnchor* ArrivalAnchor = FindDeliveryTruckArrivalAnchor();
	if (!PackageGameInstance || !PackageGameInstance->HasPendingDispatch() || !ArrivalAnchor || !GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("Delivery dispatch restore failed: GameInstance, package data, or DeliveryTruckArrivalAnchor is missing."));
		return false;
	}

	// The truck arrives with the packages: each one goes back into the cargo slot it left from.
	ADeliveryTruck* Truck = FindOrSpawnDeliveryTruck(ArrivalAnchor);
	if (!Truck)
	{
		UE_LOG(LogTemp, Warning, TEXT("Delivery dispatch restore: no delivery truck; packages are placed at the arrival anchor."));
	}

	const TArray<FDispatchPackageSnapshot> PackageSnapshots = PackageGameInstance->GetPendingDispatchPackages();
	for (const FDispatchPackageSnapshot& Snapshot : PackageSnapshots)
	{
		if (!Snapshot.PackageClass)
		{
			continue;
		}

		// Truck and anchor transforms define location and rotation only. The visible mesh scale is
		// restored explicitly after construction to avoid multiplying a Blueprint root's default scale.
		const AActor* Origin = Truck ? static_cast<const AActor*>(Truck) : ArrivalAnchor;
		const FTransform UnscaledOrigin(Origin->GetActorQuat(), Origin->GetActorLocation(), FVector::OneVector);
		FTransform SpawnTransform = Snapshot.RelativeToTruck * UnscaledOrigin;
		SpawnTransform.SetScale3D(FVector::OneVector);
		ADeliveryPackage* Package = GetWorld()->SpawnActorDeferred<ADeliveryPackage>(
			Snapshot.PackageClass,
			SpawnTransform,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Package)
		{
			continue;
		}

		Package->PackageDefinition = Snapshot.PackageDefinition;
		Package->DeliveryAddressId = Snapshot.DeliveryAddressId;
		Package->DeliveryOrderId = Snapshot.DeliveryOrderId;
		Package->RecipientName = Snapshot.RecipientName;
		Package->DisplayAddress = Snapshot.DisplayAddress;
		Package->bRequiredForRound = Snapshot.bRequiredForRound;
		Package->DeliveryRatingReward = Snapshot.DeliveryRatingReward;
		Package->bIsLoadedForDispatch = true;
		UGameplayStatics::FinishSpawningActor(Package, SpawnTransform);
		if (Package->PackageMesh)
		{
			Package->PackageMesh->SetWorldScale3D(Snapshot.PackageMeshWorldScale);
		}

		if (Truck && !Truck->StorePackageInCargoSlot(Package, Snapshot.CargoSlotIndex))
		{
			UE_LOG(LogTemp, Warning, TEXT("Delivery dispatch restore: cargo slot %d unavailable for %s; left loose in the truck."),
				Snapshot.CargoSlotIndex, *Package->GetName());
		}
	}

	PackageGameInstance->ClearPendingDispatch();
	return true;
}

ADeliveryTruck* AWeirdPackageGameMode::FindOrSpawnDeliveryTruck(const ADeliveryTruckArrivalAnchor* ArrivalAnchor)
{
	UWorld* World = GetWorld();
	if (!World || !ArrivalAnchor)
	{
		return nullptr;
	}

	// A truck placed in the delivery map by hand wins; it is moved onto the arrival anchor.
	TActorIterator<ADeliveryTruck> It(World);
	if (ADeliveryTruck* PlacedTruck = It ? *It : nullptr)
	{
		PlacedTruck->SetActorLocationAndRotation(ArrivalAnchor->GetActorLocation(), ArrivalAnchor->GetActorQuat(), false, nullptr, ETeleportType::ResetPhysics);
		return PlacedTruck;
	}

	if (!DeliveryTruckClass)
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	return World->SpawnActor<ADeliveryTruck>(
		DeliveryTruckClass,
		ArrivalAnchor->GetActorLocation(),
		ArrivalAnchor->GetActorRotation(),
		SpawnParameters);
}

ADeliveryTruckArrivalAnchor* AWeirdPackageGameMode::FindDeliveryTruckArrivalAnchor() const
{
	TArray<AActor*> FoundAnchors;
	UGameplayStatics::GetAllActorsOfClass(this, ADeliveryTruckArrivalAnchor::StaticClass(), FoundAnchors);
	return FoundAnchors.IsEmpty() ? nullptr : Cast<ADeliveryTruckArrivalAnchor>(FoundAnchors[0]);
}
