// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameMode.h"

#include "Algo/RandomShuffle.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/DeliveryPackageSpawnPoint.h"
#include "WeirdPackage/Gameplay/DeliveryTruckArrivalAnchor.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Shop/ShopCatalogTerminal.h"
#include "WeirdPackage/Gameplay/Shop/ShopItemBox.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackageGameInstance.h"
#include "WeirdPackageGameState.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

static TAutoConsoleVariable<bool> CVarTravelWaitsForGuests(TEXT("wp.TravelWaitsForGuests"), true,
	TEXT("The host changes maps only after every guest has left. Off: the engine's fixed wait (to compare in tests)."));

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

	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	// "-WPStartRound=5" does the same from the command line (autotest of later-round rules without editing the BP).
	int32 StartRound = DebugStartRound;
	FParse::Value(FCommandLine::Get(), TEXT("WPStartRound="), StartRound);
	if (PackageGameInstance && PackageGameInstance->ApplyDebugStartRound(StartRound))
	{
		UE_LOG(LogTemp, Warning, TEXT("Debug start round: this run begins at round %d."), StartRound);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 8.0f, FColor::Orange, FString::Printf(TEXT("DEBUG: round %d start"), StartRound));
		}
	}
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
			bOnDeliveryMap = true;
			if (DeliveryGameState)
			{
				DeliveryGameState->BeginDeliveryPhase();
			}
			return;
		}
	}

	SpawnConfiguredRoundPackages();
	TActorIterator<ADeliveryTruck> WarehouseTruck(GetWorld());
	SpawnStoredHandCarts(WarehouseTruck ? *WarehouseTruck : nullptr, true);
	RestoreShopOrders();
}

void AWeirdPackageGameMode::SaveShopOrders() const
{
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!PackageGameInstance || !GetWorld())
	{
		return;
	}
	TArray<TObjectPtr<UShopItemDefinition>> Items;
	TArray<int32> ColorIndices;
	for (TActorIterator<AShopItemBox> It(GetWorld()); It; ++It)
	{
		if (!It->IsOpened() && It->GetItem())
		{
			Items.Add(It->GetItem());
			ColorIndices.Add(It->GetColorIndex());
		}
	}
	for (TActorIterator<AShopCatalogTerminal> It(GetWorld()); It; ++It)
	{
		It->AppendPendingOrders(Items, ColorIndices);
	}
	PackageGameInstance->StoreShopOrders(Items, ColorIndices);
	if (!Items.IsEmpty())
	{
		UE_LOG(LogTemp, Display, TEXT("[Shop] %d unopened orders kept for the next visit"), Items.Num());
	}
}

void AWeirdPackageGameMode::RestoreShopOrders() const
{
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	TActorIterator<AShopCatalogTerminal> Shop(GetWorld());
	if (!PackageGameInstance || !Shop)
	{
		return;
	}
	TArray<TObjectPtr<UShopItemDefinition>> Items;
	TArray<int32> ColorIndices;
	PackageGameInstance->TakeShopOrders(Items, ColorIndices);
	Shop->QueuePaidOrders(Items, ColorIndices);
}

void AWeirdPackageGameMode::SaveHandCarts(bool bLeavingWarehouse) const
{
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!PackageGameInstance || !GetWorld())
	{
		return;
	}
	TArray<FTransform> InTruck;
	int32 Standing = 0;
	for (TActorIterator<ADeliveryHandCart> It(GetWorld()); It; ++It)
	{
		const ADeliveryTruck* Truck = It->GetDockedTruck();
		// Standing in the cargo area counts too: someone still has the handle, or let go just now and it has not docked yet.
		for (TActorIterator<ADeliveryTruck> TruckIt(GetWorld()); !Truck && TruckIt; ++TruckIt)
		{
			Truck = TruckIt->IsInCargoArea(It->GetActorLocation()) ? *TruckIt : nullptr;
		}
		if (Truck)
		{
			const FTransform UnscaledTruck(Truck->GetActorQuat(), Truck->GetActorLocation());
			InTruck.Add(It->GetActorTransform().GetRelativeTransform(UnscaledTruck));
		}
		else
		{
			++Standing;
		}
	}
	if (bLeavingWarehouse)
	{
		PackageGameInstance->StoreHandCarts(InTruck, Standing);
	}
	else
	{
		// Carts left in the neighbourhood are lost; the warehouse ones stay where they were.
		PackageGameInstance->StoreTruckHandCarts(InTruck);
	}
	UE_LOG(LogTemp, Display, TEXT("[HandCart] saved %d in the truck, %d %s"), InTruck.Num(), Standing,
		bLeavingWarehouse ? TEXT("left in the warehouse") : TEXT("lost in the neighbourhood"));
}

void AWeirdPackageGameMode::SpawnStoredHandCarts(ADeliveryTruck* Truck, bool bInWarehouse)
{
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	UWorld* World = GetWorld();
	if (!PackageGameInstance || !World)
	{
		return;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	int32 Spawned = 0;
	if (Truck)
	{
		const FTransform UnscaledTruck(Truck->GetActorQuat(), Truck->GetActorLocation());
		for (const FTransform& Relative : PackageGameInstance->GetTruckHandCarts())
		{
			if (ADeliveryHandCart* Cart = World->SpawnActor<ADeliveryHandCart>(ADeliveryHandCart::StaticClass(), Relative * UnscaledTruck, Parameters))
			{
				Cart->DockInTruck(Truck);
				++Spawned;
			}
		}
	}
	if (bInWarehouse && PackageGameInstance->GetWarehouseHandCarts() > 0)
	{
		// Standing in a row in front of the shop counter, handles toward it.
		TActorIterator<AShopCatalogTerminal> Shop(World);
		const FTransform Anchor = Shop ? FTransform(FRotator(0.0f, Shop->GetActorRotation().Yaw, 0.0f), Shop->GetActorLocation())
			: FTransform(FRotator::ZeroRotator, FVector::ZeroVector);
		for (int32 Index = 0; Index < PackageGameInstance->GetWarehouseHandCarts(); ++Index)
		{
			FVector Location = Anchor.TransformPosition(FVector(260.0f, -120.0f + Index * 120.0f, 0.0f));
			FHitResult Floor;
			FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(HandCartSpawnFloor), false);
			if (World->LineTraceSingleByChannel(Floor, Location + FVector(0.0f, 0.0f, 150.0f), Location - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, FloorParams))
			{
				Location.Z = Floor.ImpactPoint.Z + 1.0f;
			}
			if (World->SpawnActor<ADeliveryHandCart>(ADeliveryHandCart::StaticClass(), Location, Anchor.Rotator(), Parameters))
			{
				++Spawned;
			}
		}
	}
	if (Spawned > 0)
	{
		UE_LOG(LogTemp, Display, TEXT("[HandCart] restored %d carts (%d in the truck)"), Spawned, Truck ? PackageGameInstance->GetTruckHandCarts().Num() : 0);
	}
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

	SaveHandCarts(!bOnDeliveryMap);
	if (!bOnDeliveryMap)
	{
		SaveShopOrders();
	}
	// ServerTravel keeps connected clients; OpenLevel would drop them.
	GetWorld()->ServerTravel(UGameplayStatics::GetCurrentLevelName(this, true));
}

int32 AWeirdPackageGameMode::CountGuestsStillHere() const
{
	int32 Guests = 0;
	if (const UNetDriver* NetDriver = GetNetDriver())
	{
		for (const UNetConnection* Connection : NetDriver->ClientConnections)
		{
			// No controller: still logging in, so nobody told that machine to travel.
			Guests += Connection && Connection->PlayerController && Connection->GetConnectionState() != USOCK_Closed ? 1 : 0;
		}
	}
	return Guests;
}

void AWeirdPackageGameMode::ProcessServerTravel(const FString& URL, bool bAbsolute)
{
	Super::ProcessServerTravel(URL, bAbsolute);

	UWorld* World = GetWorld();
	const UNetDriver* NetDriver = GetNetDriver();
	if (!World || World->NextURL.IsEmpty() || !NetDriver || !NetDriver->IsServer() || !CVarTravelWaitsForGuests.GetValueOnGameThread())
	{
		return;
	}
	// Hold the engine's countdown, which a single long frame can use up, and end it from here.
	const float MinimumWait = NetDriver->ServerTravelPause;
	World->NextSwitchCountdown = 1.0e6f;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, MinimumWait, Waited = 0.0f, Started = FPlatformTime::Seconds()](float DeltaTime) mutable
	{
		UWorld* TravelWorld = GetWorld();
		if (!TravelWorld || TravelWorld->NextURL.IsEmpty())
		{
			return false;
		}
		Waited += FMath::Min(DeltaTime, 0.1f);
		const int32 Guests = CountGuestsStillHere();
		// Guests who have left are already knocking at the next map and give up after 20 real seconds, so with nobody left
		// to wait for the clock counts, not the frames: at two frames a second the capped 4 s took 23.
		const float Real = static_cast<float>(FPlatformTime::Seconds() - Started);
		if (Real < MinimumWait || (Guests > 0 && Waited < GuestTravelWaitLimit))
		{
			return true;
		}
		UE_LOG(LogTemp, Display, TEXT("[Travel] leaving after %.1f s, guests left behind: %d"), Real, Guests);
		TravelWorld->NextSwitchCountdown = 0.0f;
		return false;
	}));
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
	SaveHandCarts(true);
	SaveShopOrders();
	GetWorld()->ServerTravel(DeliveryMap.ToSoftObjectPath().GetLongPackageName());
	return true;
}

bool AWeirdPackageGameMode::IsWarehouse() const
{
	return GetWorld() && !WarehouseMap.IsNull()
		&& UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) == WarehouseMap.ToSoftObjectPath().GetLongPackageName();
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
	// Before ResetRun, so a failed run clears them again.
	SaveHandCarts(false);
	// The game only ends in failure: a failed round sends the team back to round 1 with a fresh rating.
	if (DeliveryGameState->bDeliveryFailed)
	{
		PackageGameInstance->ResetRun();
	}
	else
	{
		PackageGameInstance->StoreTeamRating(DeliveryGameState->TeamRating);
		PackageGameInstance->AdvanceDeliveryRoundNumber();
	}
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
	// Next tick: right now the leaving player is still in PlayerArray and would be counted as a voter.
	if (GetWorld() && !GetWorld()->bIsTearingDown)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AWeirdPackageGameMode::HandlePlayerLeft);
	}
}

void AWeirdPackageGameMode::HandlePlayerLeft()
{
	if (AWeirdPackageGameState* DeliveryGameState = GetGameState<AWeirdPackageGameState>())
	{
		DeliveryGameState->CheckAllPlayersDowned();
	}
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
	// Area points (warehouse required/optional areas), each list in SpawnPointId order.
	TArray<ADeliveryPackageSpawnPoint*> RequiredAreaPoints;
	TArray<ADeliveryPackageSpawnPoint*> OptionalAreaPoints;
	for (AActor* FoundActor : FoundSpawnPoints)
	{
		if (ADeliveryPackageSpawnPoint* SpawnPoint = Cast<ADeliveryPackageSpawnPoint>(FoundActor))
		{
			if (!SpawnPoint->SpawnPointId.IsNone())
			{
				SpawnPoints.Add(SpawnPoint->SpawnPointId, SpawnPoint);
			}
			if (SpawnPoint->SpawnArea == EPackageSpawnArea::Required)
			{
				RequiredAreaPoints.Add(SpawnPoint);
			}
			else if (SpawnPoint->SpawnArea == EPackageSpawnArea::Optional)
			{
				OptionalAreaPoints.Add(SpawnPoint);
			}
		}
	}
	// Compared as strings: FName keeps "Warehouse_10" as Warehouse + number 11, which LexicalLess puts before "Warehouse_01".
	const auto ById = [](const ADeliveryPackageSpawnPoint& A, const ADeliveryPackageSpawnPoint& B)
	{
		return A.SpawnPointId.ToString() < B.SpawnPointId.ToString();
	};
	RequiredAreaPoints.Sort(ById);
	OptionalAreaPoints.Sort(ById);
	const bool bUseAreas = !RequiredAreaPoints.IsEmpty() || !OptionalAreaPoints.IsEmpty();

	TArray<FDeliveryOrderDefinition> OrdersToSpawn;
	BuildOrdersForCurrentRound(OrdersToSpawn);
	AssignRandomRecipientNames(OrdersToSpawn);
	AssignRandomPackageClasses(OrdersToSpawn);
	AssignPackageSizes(OrdersToSpawn);
	TSet<const ADeliveryPackageSpawnPoint*> UsedPoints;
	const auto TakeFree = [&UsedPoints](const TArray<ADeliveryPackageSpawnPoint*>& Points) -> ADeliveryPackageSpawnPoint*
	{
		for (ADeliveryPackageSpawnPoint* Point : Points)
		{
			if (!UsedPoints.Contains(Point))
			{
				UsedPoints.Add(Point);
				return Point;
			}
		}
		return nullptr;
	};
	for (const FDeliveryOrderDefinition& Order : OrdersToSpawn)
	{
		ADeliveryPackageSpawnPoint* SpawnPoint = nullptr;
		if (bUseAreas)
		{
			// Its own area first; when that is full, the other area, so no package is lost.
			const TArray<ADeliveryPackageSpawnPoint*>& Own = Order.bRequiredForRound ? RequiredAreaPoints : OptionalAreaPoints;
			const TArray<ADeliveryPackageSpawnPoint*>& Other = Order.bRequiredForRound ? OptionalAreaPoints : RequiredAreaPoints;
			SpawnPoint = TakeFree(Own);
			if (!SpawnPoint)
			{
				SpawnPoint = TakeFree(Other);
				UE_LOG(LogTemp, Warning, TEXT("Spawn area for %s packages is full; order %s uses the other area."),
					Order.bRequiredForRound ? TEXT("required") : TEXT("optional"), *Order.OrderId.ToString());
			}
		}
		else if (ADeliveryPackageSpawnPoint* const* SlotPoint = SpawnPoints.Find(Order.SpawnPointId))
		{
			SpawnPoint = *SlotPoint;
		}
		SpawnOrder(Order, SpawnPoint);
	}
}

void AWeirdPackageGameMode::SpawnOrder(const FDeliveryOrderDefinition& Order, const ADeliveryPackageSpawnPoint* SpawnPoint)
{
	if (!Order.PackageClass || !SpawnPoint)
	{
		return;
	}

	const FTransform SpawnTransform = SpawnPoint->GetActorTransform();
	ADeliveryPackage* Package = GetWorld()->SpawnActorDeferred<ADeliveryPackage>(
		Order.PackageClass,
		SpawnTransform,
		nullptr,
		nullptr,
		// MoveSpawnedPackageClear finds a free spot afterwards; the engine's adjustment only logged warnings.
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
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
	Package->PackageSize = Order.PackageSize;
	UGameplayStatics::FinishSpawningActor(Package, SpawnTransform);
	MoveSpawnedPackageClear(Package);
}

void AWeirdPackageGameMode::MoveSpawnedPackageClear(ADeliveryPackage* Package) const
{
	UWorld* World = GetWorld();
	UPrimitiveComponent* Mesh = Package ? Package->PackageMesh.Get() : nullptr;
	if (!World || !Mesh)
	{
		return;
	}
	Mesh->UpdateBounds();
	const FVector Origin = Mesh->Bounds.Origin;
	const FVector Extent = Mesh->Bounds.BoxExtent;
	const FCollisionShape Shape = FCollisionShape::MakeBox(Extent * 0.95f);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PackageSpawnClear), false, Package);
	// Only things the box would actually collide with count: an object-type test also hit trigger and environment
	// volumes, so every spawn point looked occupied.
	const FCollisionResponseParams ResponseParams(Mesh->GetCollisionResponseToChannels());
	const ECollisionChannel Channel = Mesh->GetCollisionObjectType();
	auto IsFree = [&](const FVector& Centre)
	{
		return !World->OverlapBlockingTestByChannel(Centre, FQuat::Identity, Channel, Shape, QueryParams, ResponseParams);
	};
	if (IsFree(Origin))
	{
		return;
	}

	// Floor height under a point (anything the box would rest on), or false when there is none close below.
	// The warehouse floor is not a WorldStatic object, so an object-type trace never found it.
	auto FindFloor = [&](const FVector& Centre, float& OutFloorZ)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Centre + FVector(0.0f, 0.0f, Extent.Z + 20.0f),
			Centre - FVector(0.0f, 0.0f, Extent.Z + 200.0f), Channel, QueryParams, ResponseParams))
		{
			return false;
		}
		OutFloorZ = Hit.ImpactPoint.Z;
		return true;
	};
	float SpawnFloorZ = Origin.Z - Extent.Z;
	FindFloor(Origin, SpawnFloorZ);

	// Spawn spot first (resting on the floor), then rings around it. A spot must be on the same floor, not on a shelf.
	const float Step = FMath::Max(Extent.X, Extent.Y) * 2.0f + 15.0f;
	for (int32 Ring = 0; Ring <= 3; ++Ring)
	{
		const int32 Directions = Ring == 0 ? 1 : 8;
		for (int32 Direction = 0; Direction < Directions; ++Direction)
		{
			const FVector Offset = Ring == 0 ? FVector::ZeroVector
				: FRotator(0.0f, Direction * 45.0f, 0.0f).Vector() * (Step * Ring);
			FVector Centre = Origin + Offset;
			float FloorZ = SpawnFloorZ;
			if (Ring > 0 && (!FindFloor(Centre, FloorZ) || FMath::Abs(FloorZ - SpawnFloorZ) > 30.0f))
			{
				continue;
			}
			Centre.Z = FloorZ + Extent.Z + 2.0f;
			if (IsFree(Centre))
			{
				Package->SetActorLocation(Package->GetActorLocation() + (Centre - Origin), false, nullptr, ETeleportType::TeleportPhysics);
				return;
			}
		}
	}
	TArray<FOverlapResult> Blocking;
	World->OverlapMultiByChannel(Blocking, Origin, FQuat::Identity, Channel, Shape, QueryParams, ResponseParams);
	FString BlockerNames;
	for (const FOverlapResult& Overlap : Blocking)
	{
		if (Overlap.bBlockingHit)
		{
			BlockerNames += FString::Printf(TEXT(" %s.%s"), *GetNameSafe(Overlap.GetActor()), *GetNameSafe(Overlap.GetComponent()));
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("Package %s: no free spot near its spawn point (at %s, extent %s, blocked by:%s)."),
		*GetNameSafe(Package), *Origin.ToCompactString(), *Extent.ToCompactString(), *BlockerNames);
}

void AWeirdPackageGameMode::AssignPackageSizes(TArray<FDeliveryOrderDefinition>& Orders) const
{
	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	FDeliveryContractBand Band;
	if (!RoundDefinition || !PackageGameInstance
		|| !RoundDefinition->ResolveContractBand(PackageGameInstance->GetDeliveryRoundNumber(), Band))
	{
		return;
	}
	FRandomStream SizeStream(static_cast<int32>(HashCombine(static_cast<uint32>(PackageGameInstance->GetOrCreateRoundWorldSeed()), 0x53495A45u)));
	const float LargeShare = FMath::Clamp(Band.LargePackageShare, 0.0f, 1.0f);
	const float MediumShare = FMath::Clamp(Band.MediumPackageShare, 0.0f, 1.0f - LargeShare);
	for (FDeliveryOrderDefinition& Order : Orders)
	{
		const float Roll = SizeStream.FRand();
		Order.PackageSize = Roll < LargeShare ? EPackageSize::Large
			: Roll < LargeShare + MediumShare ? EPackageSize::Medium
			: EPackageSize::Small;
	}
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
	// Only this round's orders get an address: unused slots would otherwise become villa doors and houses.
	TArray<FDeliveryOrderDefinition> RoundOrders;
	if (!RoundDefinition->OrderSlots.IsEmpty())
	{
		BuildOrdersForCurrentRound(RoundOrders);
	}
	const TArray<FDeliveryOrderDefinition>& AddressSource = RoundDefinition->OrderSlots.IsEmpty()
		? RoundDefinition->MandatoryOrderCandidates
		: RoundOrders;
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
	FDeliveryWorldBand ResolvedWorldBand;
	const FDeliveryWorldBand* WorldBand = RoundDefinition->ResolveWorldBand(PackageGameInstance->GetDeliveryRoundNumber(), ResolvedWorldBand)
		? &ResolvedWorldBand
		: nullptr;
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
		// Decoy houses outnumber delivery houses; whatever the villa cannot take goes to houses first.
		const int32 AddressCount = VillaAddressIds.Num();
		const int32 WantedHouseAddresses = FMath::Max(
			FMath::RoundToInt(AddressCount * WorldBand->HouseAddressShare),
			AddressCount - FMath::Max(1, WorldBand->MaximumVillaAddresses));
		const int32 HouseAddressCount = FMath::Clamp(
			WantedHouseAddresses,
			0,
			FMath::Max(0, FMath::Min((HouseCount - 1) / 2, AddressCount - 1)));
		if (AddressCount - HouseAddressCount > WorldBand->MaximumVillaAddresses)
		{
			UE_LOG(LogTemp, Warning, TEXT("Round addresses: %d addresses, %d houses: the villa gets %d (cap %d)."),
				AddressCount, HouseCount, AddressCount - HouseAddressCount, WorldBand->MaximumVillaAddresses);
		}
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

	// Packages for the same address go to the same recipient.
	TArray<FName> Addresses;
	for (const FDeliveryOrderDefinition& Order : Orders)
	{
		Addresses.AddUnique(Order.DeliveryAddressId);
	}
	if (UniqueRecipientNames.Num() < Addresses.Num())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Recipient randomization needs %d unique names, but DA '%s' contains only %d. Existing order recipients will be used."),
			Addresses.Num(),
			*GetNameSafe(RoundDefinition),
			UniqueRecipientNames.Num());
		return;
	}

	Algo::RandomShuffle(UniqueRecipientNames);
	for (FDeliveryOrderDefinition& Order : Orders)
	{
		Order.RecipientName = UniqueRecipientNames[Addresses.IndexOfByKey(Order.DeliveryAddressId)];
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

	UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const int32 RoundNumber = PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1;
	FDeliveryContractBand ActiveBand;
	RoundDefinition->ResolveContractBand(RoundNumber, ActiveBand);

	// Seeded by the round so every call in the round (address prep, then spawning) picks the same slots.
	FRandomStream OrderStream(PackageGameInstance
		? static_cast<int32>(HashCombine(static_cast<uint32>(PackageGameInstance->GetOrCreateRoundWorldSeed()), 0x4F524452u))
		: FMath::Rand());
	TArray<FDeliveryOrderDefinition> AvailableSlots = RoundDefinition->OrderSlots;
	for (int32 Index = AvailableSlots.Num() - 1; Index > 0; --Index)
	{
		AvailableSlots.Swap(Index, OrderStream.RandRange(0, Index));
	}
	// Every order needs its own slot (spawn point + address) and a place on the truck's cargo shelf.
	const int32 OrderCap = FMath::Min(AvailableSlots.Num(), FMath::Max(1, RoundDefinition->MaximumOrdersPerRound));
	const int32 OrderMinimum = FMath::Clamp(ActiveBand.MinimumOrders, 0, OrderCap);
	const int32 OrderMaximum = FMath::Clamp(ActiveBand.MaximumOrders, OrderMinimum, OrderCap);
	const int32 OrderCount = OrderStream.RandRange(OrderMinimum, OrderMaximum);
	const float MandatoryShare = FMath::Clamp(ActiveBand.MandatoryShare, 0.0f, 1.0f);
	const int32 MandatoryCount = OrderCount <= 0 || MandatoryShare <= 0.0f
		? 0
		: FMath::Clamp(FMath::RoundToInt(OrderCount * MandatoryShare), 1, OrderCount);
	if (ActiveBand.MaximumOrders > OrderCap)
	{
		UE_LOG(LogTemp, Warning, TEXT("Round %d wants up to %d orders but only %d fit (order slots %d, cap %d)."),
			RoundNumber, ActiveBand.MaximumOrders, OrderCap, AvailableSlots.Num(), RoundDefinition->MaximumOrdersPerRound);
	}
	UE_LOG(LogTemp, Log, TEXT("Round %d contract: %d orders, %d mandatory (share %.2f)."), RoundNumber, OrderCount, MandatoryCount, MandatoryShare);

	for (int32 SlotIndex = 0; SlotIndex < OrderCount; ++SlotIndex)
	{
		FDeliveryOrderDefinition Order = AvailableSlots[SlotIndex];
		Order.bRequiredForRound = SlotIndex < MandatoryCount;
		OutOrders.Add(MoveTemp(Order));
	}

	// Decoy doors and houses must outnumber delivery ones, so the world only fits so many addresses
	// (villa cap + (fewest houses - 1) / 2). Later bands let a few orders share an address to stay inside it.
	const int32 PackagesPerAddress = FMath::Max(1, ActiveBand.MaximumPackagesPerAddress);
	FDeliveryWorldBand WorldBand;
	if (PackagesPerAddress > 1 && OrderCount > 1 && RoundDefinition->ResolveWorldBand(RoundNumber, WorldBand))
	{
		const int32 AddressCapacity = FMath::Max(1, WorldBand.MaximumVillaAddresses)
			+ FMath::Max(0, (WorldBand.MinimumHouseCount - 1) / 2);
		const int32 MaximumShared = OrderCount - FMath::DivideAndRoundUp(OrderCount, PackagesPerAddress);
		const int32 NeededShared = FMath::Max(0, OrderCount - AddressCapacity);
		if (NeededShared > MaximumShared)
		{
			UE_LOG(LogTemp, Warning, TEXT("Round %d: %d orders need %d addresses even with %d per address, but decoys only outnumber %d."),
				RoundNumber, OrderCount, OrderCount - MaximumShared, PackagesPerAddress, AddressCapacity);
		}
		const int32 SharedCount = FMath::Min(MaximumShared, OrderStream.RandRange(NeededShared, NeededShared + 2));

		// Random orders (mandatory or not) give up their own address and join another order's.
		TArray<int32> OrderIndices;
		for (int32 Index = 0; Index < OrderCount; ++Index)
		{
			OrderIndices.Add(Index);
		}
		for (int32 Index = OrderIndices.Num() - 1; Index > 0; --Index)
		{
			OrderIndices.Swap(Index, OrderStream.RandRange(0, Index));
		}
		TArray<int32> HostSeats;
		for (int32 HostPosition = SharedCount; HostPosition < OrderCount; ++HostPosition)
		{
			for (int32 Seat = 1; Seat < PackagesPerAddress; ++Seat)
			{
				HostSeats.Add(OrderIndices[HostPosition]);
			}
		}
		for (int32 GuestPosition = 0; GuestPosition < SharedCount && !HostSeats.IsEmpty(); ++GuestPosition)
		{
			const int32 Host = HostSeats[OrderStream.RandRange(0, HostSeats.Num() - 1)];
			HostSeats.RemoveSingleSwap(Host);
			FDeliveryOrderDefinition& Guest = OutOrders[OrderIndices[GuestPosition]];
			Guest.DeliveryAddressId = OutOrders[Host].DeliveryAddressId;
			Guest.DisplayAddress = OutOrders[Host].DisplayAddress;
		}
		UE_LOG(LogTemp, Log, TEXT("Round %d addresses: %d orders share into %d addresses (capacity %d, up to %d per address)."),
			RoundNumber, OrderCount, OrderCount - SharedCount, AddressCapacity, PackagesPerAddress);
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
		Package->bCushioned = Snapshot.bCushioned;
		Package->CushionImpactScale = Snapshot.CushionImpactScale;
		Package->bIsLoadedForDispatch = true;
		Package->PackageSize = Snapshot.PackageSize;
		Package->BaseMeshScale = Snapshot.PackageMeshWorldScale;
		UGameplayStatics::FinishSpawningActor(Package, SpawnTransform);

		// Seated straight away, without the slide-in animation; a package left loose gets its full size.
		if (Truck && Truck->StorePackageInCargoSlot(Package, Snapshot.CargoSlotIndex, false))
		{
			continue;
		}
		if (Package->PackageMesh)
		{
			Package->PackageMesh->SetWorldScale3D(Package->GetFullSizeMeshScale());
		}
		if (Truck)
		{
			UE_LOG(LogTemp, Warning, TEXT("Delivery dispatch restore: cargo slot %d unavailable for %s; left loose in the truck."),
				Snapshot.CargoSlotIndex, *Package->GetName());
		}
	}

	// The hand carts loaded in the truck arrive with it.
	SpawnStoredHandCarts(Truck, false);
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
