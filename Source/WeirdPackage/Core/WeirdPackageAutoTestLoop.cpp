// Copyright Epic Games, Inc. All Rights Reserved.

// "-WPAutoTest -WPFullLoop": several rounds in a row in two processes (see WeirdPackageAutoTest.h).
// Round 1: the client takes every box off the truck shelf, carries it to its door and lets go; both vote to return.
// The first warehouse also buys things for the client (2026-12-27): an upgrade it opens, a cart it still pushes in the
// truck when the team leaves, and a roll of tape nobody opens. All must be there in the next warehouse, and gone after
// the game over.
// Round 2: nothing is delivered -> game over; only the client votes (countdown). The next warehouse must be a new run.
// Round 3: the client goes down (the round goes on), then the host too (the round fails); both downed players vote.
// Round 4: the host is down and the client, the last one standing, leaves -> the round must fail; the host returns alone.
// Then: the client joins again from the menu, the host leaves to the menu (the client must land in the menu with the
// reason), and the host opens a room again (a new run).
#include "WeirdPackageAutoTest.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "WeirdPackage/UI/TravelLoadingScreen.h"
#include "WeirdPackage/UI/MainMenuWidget.h"
#include "WeirdPackageGameInstance.h"
#include "WeirdPackageGameMode.h"
#include "WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/DeliveryRoundEndZone.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Shop/ShopCatalogTerminal.h"
#include "WeirdPackage/Gameplay/Shop/ShopItemBox.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"

namespace
{
	/** Per process, so they survive the travel between maps. */
	int32 GLoopWarehouseVisits = 0;
	int32 GLoopDeliveries = 0;
	int32 GLoopMoneyBefore = 0;
	int32 GLoopMenuVisits = 0;
	bool GLoopWasServer = false;

	/** Server time at which the frozen guest stops answering; the host departs one second later. */
	constexpr float StallGuestAt = 45.0f;

	float GetStallSeconds(const TCHAR* Key)
	{
		float Seconds = 0.0f;
		FParse::Value(FCommandLine::Get(), Key, Seconds);
		return Seconds;
	}

	template <typename T>
	T* FindFirst(UWorld* World)
	{
		TActorIterator<T> It(World);
		return It ? *It : nullptr;
	}

	ADeliveryDropoffZone* FindZoneFor(UWorld* World, const ADeliveryPackage* Package)
	{
		for (TActorIterator<ADeliveryDropoffZone> It(World); It; ++It)
		{
			if (Package && It->DeliveryAddressId == Package->DeliveryAddressId)
			{
				return *It;
			}
		}
		return nullptr;
	}
}

void UWeirdPackageAutoTestSubsystem::Check(const TCHAR* What, bool bPassed, const FString& Detail) const
{
	Log(FString::Printf(TEXT("%s loop v%d d%d %s %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), LoopVisit, LoopDelivery, What, *Detail));
}

FString UWeirdPackageAutoTestSubsystem::DescribeLoopGoods() const
{
	int32 Carts = 0, InTruck = 0, Boxes = 0, HealthLevels = 0;
	for (TActorIterator<ADeliveryHandCart> It(GetWorld()); It; ++It)
	{
		++Carts;
		// Attached as well: a docked cart that is not would stay behind when the truck drives.
		InTruck += It->IsDocked() && It->GetAttachParentActor() == It->GetDockedTruck() ? 1 : 0;
	}
	for (TActorIterator<AShopItemBox> It(GetWorld()); It; ++It)
	{
		Boxes += It->IsOpened() ? 0 : 1;
	}
	// The client is the one who opened the upgrade.
	const AWeirdPackageCharacter* Client = bServer ? GetRemoteCharacter() : GetLocalCharacter();
	if (Client && Client->StatsComponent)
	{
		HealthLevels = Client->StatsComponent->Upgrades.HealthLevel;
	}
	return FString::Printf(TEXT("carts=%d in_truck=%d boxes=%d health_level=%d"), Carts, InTruck, Boxes, HealthLevels);
}

void UWeirdPackageAutoTestSubsystem::TickLoop(float DeltaTime)
{
	if (MapKind == EMapKind::Menu)
	{
		LoopVisit = GLoopWarehouseVisits;
		LoopDelivery = GLoopDeliveries;
		TickLoopMenu();
		return;
	}
	GLoopWasServer = bServer;
	if (LoopVisit == 0)
	{
		MapKind == EMapKind::Warehouse ? ++GLoopWarehouseVisits : ++GLoopDeliveries;
		LoopVisit = GLoopWarehouseVisits;
		LoopDelivery = GLoopDeliveries;
	}
	LoopTimer += DeltaTime;
	const bool bArrived = TickLoopArrival();
	if (TickLoopStall())
	{
		return;
	}
	if (!bServer)
	{
		if (bArrived)
		{
			TickLoopClient();
		}
		return;
	}
	if (MapKind == EMapKind::Warehouse)
	{
		TickLoopServerWarehouse();
	}
	else
	{
		TickLoopServerDelivery();
	}
}

// True while it replaces the normal test (the guest waits, or the first delivery map has been reached).
bool UWeirdPackageAutoTestSubsystem::TickLoopStall()
{
	const float HostStall = GetStallSeconds(TEXT("WPStallHost="));
	const float GuestStall = GetStallSeconds(TEXT("WPStallGuest="));
	if (HostStall <= 0.0f && GuestStall <= 0.0f)
	{
		return false;
	}
	if (MapKind == EMapKind::Warehouse)
	{
		if (!bServer && GuestStall > 0.0f && !bLoopStalled && LoopVisit == 1 && ServerTime() >= StallGuestAt)
		{
			bLoopStalled = true;
			Log(FString::Printf(TEXT("STATE guest freezes for %.1f s"), GuestStall));
			FPlatformProcess::Sleep(GuestStall);
		}
		return false;
	}
	const bool bTogether = bLoopArrivalDone && GetRemoteCharacter();
	if (bServer && (bTogether || WorldTime > 40.0f))
	{
		Check(TEXT("guest_came_along"), bTogether, FString::Printf(TEXT("host_stall=%.1f guest_stall=%.1f"), HostStall, GuestStall));
		Log(TEXT("DONE server exiting"));
		bActive = false;
		FPlatformMisc::RequestExit(false);
	}
	return true;
}

// Both machines, every map: the own character is alive and really walks (input is not left locked by the last round).
bool UWeirdPackageAutoTestSubsystem::TickLoopArrival()
{
	if (bLoopArrivalDone)
	{
		return true;
	}
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	AWeirdPackagePlayerController* Controller = Cast<AWeirdPackagePlayerController>(GetWorld()->GetFirstPlayerController());
	const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	if (!Me || !Controller || !GameState)
	{
		if (WorldTime > 20.0f)
		{
			bLoopArrivalDone = true;
			Check(TEXT("arrival_pawn"), false, TEXT("no character or game state after 20 s"));
		}
		return bLoopArrivalDone;
	}
	// Behind the loading screen nobody can walk yet.
	const UTravelLoadingScreenSubsystem* Loading = GetWorld()->GetGameInstance()->GetSubsystem<UTravelLoadingScreenSubsystem>();
	if (Loading && Loading->IsCovering())
	{
		return false;
	}
	LoopArrivalTime += GetWorld()->GetDeltaSeconds();
	if (LoopArrivalTime < 2.5f)
	{
		LoopWalkStart = Me->GetActorLocation();
		return false;
	}
	// Four directions of 0.6 s, so a wall or the truck on one side does not matter.
	const float WalkTime = LoopArrivalTime - 2.5f;
	if (WalkTime < 2.4f)
	{
		const float Yaw = FMath::FloorToFloat(WalkTime / 0.6f) * 90.0f;
		Me->AddMovementInput(FRotator(0.0f, Yaw, 0.0f).Vector(), 1.0f);
		LoopWalkBest = FMath::Max(LoopWalkBest, static_cast<float>(FVector::Dist2D(Me->GetActorLocation(), LoopWalkStart)));
		return false;
	}
	bLoopArrivalDone = true;
	Check(TEXT("walks"), LoopWalkBest > 60.0f, FString::Printf(TEXT("moved=%.0f move_ignored=%d cursor=%d mode=%d"), LoopWalkBest,
		Controller->IsMoveInputIgnored() ? 1 : 0, Controller->bShowMouseCursor ? 1 : 0, static_cast<int32>(Me->GetCharacterMovement()->MovementMode)));
	Check(TEXT("input_free"), !Controller->IsMoveInputIgnored() && !Controller->IsLookInputIgnored() && !Controller->bShowMouseCursor);
	Check(TEXT("alive"), Me->HealthComponent && !Me->HealthComponent->bIsDowned && Me->HealthComponent->CurrentHealth > 0.0f,
		FString::Printf(TEXT("health=%.0f/%.0f"), Me->HealthComponent ? Me->HealthComponent->CurrentHealth : -1.0f, Me->HealthComponent ? Me->HealthComponent->MaxHealth : -1.0f));
	int32 Packages = 0, Stored = 0;
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		++Packages;
		Stored += It->IsStoredInCargo() ? 1 : 0;
	}
	// What the first warehouse bought: in round 1 the cart and the upgrade, in the next warehouse the tape as well (its box
	// has come out by now), after the game over nothing.
	if (LoopDelivery == 1)
	{
		const FString Goods = DescribeLoopGoods();
		const FString Expected = MapKind == EMapKind::Warehouse ? TEXT("carts=1 in_truck=1 boxes=1 health_level=1") : TEXT("carts=1 in_truck=1 boxes=0 health_level=1");
		Check(TEXT("goods_kept"), Goods == Expected, Goods);
	}
	else if (LoopVisit == 3 && MapKind == EMapKind::Warehouse)
	{
		const FString Goods = DescribeLoopGoods();
		Check(TEXT("goods_gone_with_the_run"), Goods == TEXT("carts=0 in_truck=0 boxes=0 health_level=0"), Goods);
	}
	// The same line on both machines: compared by the run script.
	Log(FString::Printf(TEXT("SYNC v%d d%d phase=%d rating=%.2f money=%d day=%d manifest=%d required=%d delivered=%d failed=%d packages=%d stored=%d players=%d"),
		LoopVisit, LoopDelivery, static_cast<int32>(GameState->DeliveryPhase), GameState->TeamRating, GameState->TeamMoney, GameState->DeliveryDay,
		GameState->DeliveryManifest.Num(), GameState->RequiredPackageCount, GameState->DeliveredPackageCount, GameState->bDeliveryFailed ? 1 : 0,
		Packages, Stored, GameState->PlayerArray.Num()));
	return true;
}

void UWeirdPackageAutoTestSubsystem::TickLoopServerWarehouse()
{
	// 5: the client has left and joins again. 6: opened again from the menu.
	const bool bAlone = LoopVisit >= 5;
	const AWeirdPackageCharacter* Client = GetRemoteCharacter();
	const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	const UWeirdPackageGameInstance* GameInstance = GetWorld()->GetGameInstance<UWeirdPackageGameInstance>();
	if (!GameState || !GameInstance)
	{
		return;
	}
	switch (Step)
	{
	case 0:
		if (bLoopArrivalDone && (Client || bAlone))
		{
			SetStep(1);
		}
		else if (StepTime > 90.0f)
		{
			Check(TEXT("client_here"), false, TEXT("no client character in 90 s"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		break;

	case 1:
		if (StepTime > 4.0f)
		{
			const int32 Round = GameInstance->GetDeliveryRoundNumber();
			// Visit 2 follows the good round; 3, 4 and 5 each follow a failed one.
			const int32 Expected = LoopVisit == 2 ? 2 : 1;
			Check(TEXT("round_number"), Round == Expected, FString::Printf(TEXT("round=%d expected=%d"), Round, Expected));
			if (LoopVisit == 2)
			{
				Check(TEXT("money_kept"), GameState->TeamMoney > 0 && GameState->TeamMoney == GLoopMoneyBefore,
					FString::Printf(TEXT("money=%d after_round=%d rating=%.2f"), GameState->TeamMoney, GLoopMoneyBefore, GameState->TeamRating));
			}
			else
			{
				Check(TEXT("fresh_run"), GameState->TeamMoney == 0 && FMath::IsNearlyEqual(GameState->TeamRating, 3.0f, 0.01f),
					FString::Printf(TEXT("money=%d rating=%.2f"), GameState->TeamMoney, GameState->TeamRating));
			}
			if (LoopVisit >= 6)
			{
				Log(TEXT("DONE server exiting"));
				bActive = false;
				FPlatformMisc::RequestExit(false);
				return;
			}
			// In the warehouse a hit costs no health.
			if (AWeirdPackageCharacter* Host = GetLocalCharacter())
			{
				UGameplayStatics::ApplyDamage(Host, 100000.0f, nullptr, nullptr, nullptr);
				Check(TEXT("no_damage_in_warehouse"), Host->HealthComponent->CurrentHealth >= Host->HealthComponent->MaxHealth && !Host->HealthComponent->bIsDowned);
			}
			if (bAlone)
			{
				SetStep(3);
				return;
			}
			if (LoopVisit == 1)
			{
				// Bought by the client, standing at the shop.
				AWeirdPackageCharacter* Buyer = GetRemoteCharacter();
				AShopCatalogTerminal* Shop = FindFirst<AShopCatalogTerminal>(GetWorld());
				GetWorld()->GetGameState<AWeirdPackageGameState>()->AddTeamMoney(2000);
				int32 Ordered = 0;
				if (Buyer && Shop)
				{
					TeleportCharacter(Buyer, Shop->GetActorLocation() + Shop->GetActorForwardVector() * 230.0f + FVector(0.0f, 0.0f, 40.0f), Buyer->GetActorRotation());
					for (const EShopItemEffect Effect : { EShopItemEffect::HealthUpgrade, EShopItemEffect::HandCart, EShopItemEffect::Tape })
					{
						for (UShopItemDefinition* Item : Shop->CatalogItems)
						{
							FText Message;
							if (Item && Item->Effect == Effect)
							{
								Ordered += Shop->TryPurchase(Cast<AWeirdPackagePlayerController>(Buyer->GetController()), Item, INDEX_NONE, Message) ? 1 : 0;
								break;
							}
						}
					}
				}
				Check(TEXT("orders"), Ordered == 3, FString::Printf(TEXT("ordered=%d"), Ordered));
				SetStep(4);
				return;
			}
			SetStep(6);
		}
		break;

	case 4: // The boxes are out: open two, the cart goes into the truck.
		if (StepTime > 6.5f)
		{
			AWeirdPackageCharacter* Buyer = GetRemoteCharacter();
			for (TActorIterator<AShopItemBox> It(GetWorld()); It && Buyer; ++It)
			{
				if (It->GetItem() && It->GetItem()->Effect != EShopItemEffect::Tape)
				{
					IInteractable::Execute_Interact(*It, Buyer);
				}
			}
			ADeliveryHandCart* Cart = FindFirst<ADeliveryHandCart>(GetWorld());
			if (ADeliveryTruck* Truck = FindTruck(); Cart && Truck && Buyer)
			{
				const FTransform UnscaledTruck(Truck->GetActorQuat(), Truck->GetActorLocation());
				Cart->Body->SetWorldLocationAndRotation(UnscaledTruck.TransformPosition(FVector(-150.0f, 0.0f, 97.0f)), Truck->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
				TeleportCharacter(Buyer, UnscaledTruck.TransformPosition(FVector(-275.0f, 0.0f, 195.0f)), Truck->GetActorRotation());
				Cart->StartPushing(Buyer);
			}
			SetStep(5);
		}
		break;

	case 5: // Hands still on the handle.
		if (StepTime > 0.4f)
		{
			const ADeliveryHandCart* Cart = FindFirst<ADeliveryHandCart>(GetWorld());
			const ADeliveryTruck* Truck = FindTruck();
			Check(TEXT("leaves_while_pushing"), Cart && Truck && Cart->GetPusher() && !Cart->IsDocked() && Truck->IsInCargoArea(Cart->GetActorLocation()), DescribeLoopGoods());
			SetStep(6);
		}
		break;

	case 6:
		if (LoopVisit > 1 || GetStallSeconds(TEXT("WPStallGuest=")) <= 0.0f || ServerTime() > StallGuestAt + 1.0f)
		{
			ADeliveryTruck* Truck = FindTruck();
			int32 Loaded = 0;
			// Required boxes first, then two optional ones.
			for (int32 Pass = 0; Truck && Pass < 2; ++Pass)
			{
				int32 Optional = 0;
				for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
				{
					if (It->IsStoredInCargo() || It->bRequiredForRound != (Pass == 0) || (Pass == 1 && Optional >= 2))
					{
						continue;
					}
					for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount(); ++Slot)
					{
						if (Truck->IsCargoSlotFree(Slot) && Truck->StorePackageInCargoSlot(*It, Slot, false))
						{
							++Loaded;
							Optional += Pass;
							break;
						}
					}
				}
			}
			AWeirdPackageGameMode* GameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>();
			Check(TEXT("dispatch"), GameMode && Truck && GameMode->BeginDispatchFromTruck(Truck), FString::Printf(TEXT("loaded=%d"), Loaded));
			SetStep(2);
			if (const float Stall = GetStallSeconds(TEXT("WPStallHost=")); Stall > 0.0f && LoopVisit == 1)
			{
				Log(FString::Printf(TEXT("STATE host freezes for %.1f s"), Stall));
				FPlatformProcess::Sleep(Stall);
			}
		}
		break;

	case 3: // Visit 5: wait for the client to come back, then leave to the menu in the middle of a run.
		if ((Client && StepTime > 12.0f) || StepTime > 60.0f)
		{
			Check(TEXT("client_joins_again"), Client != nullptr, FString::Printf(TEXT("players=%d"), GameState->PlayerArray.Num()));
			UWeirdPackageGameInstance* Run = GetWorld()->GetGameInstance<UWeirdPackageGameInstance>();
			Run->StoreTeamMoney(777);
			Run->StoreTeamRating(1.5f);
			Run->AdvanceDeliveryRoundNumber();
			Log(TEXT("SRV leaves to the main menu with round 2, money 777, rating 1.5"));
			bActive = false;
			UGameplayStatics::OpenLevel(GetWorld(), TEXT("/Game/Maps/L_MainMenu"));
		}
		break;

	default:
		if (StepTime > 30.0f)
		{
			Check(TEXT("dispatch_travel"), false, TEXT("still in the warehouse 30 s after the dispatch"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		break;
	}
}

void UWeirdPackageAutoTestSubsystem::TickLoopMenu()
{
	if (Step == 0)
	{
		++GLoopMenuVisits;
		SetStep(1);
	}
	UMainMenuWidget* Menu = nullptr;
	for (TObjectIterator<UMainMenuWidget> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->IsInViewport())
		{
			Menu = *It;
		}
	}
	if (Step != 1 || StepTime < (GLoopWasServer || GLoopMenuVisits > 1 ? 3.0f : 9.0f))
	{
		return;
	}
	SetStep(2);
	if (GetStallSeconds(TEXT("WPStallHost=")) > 0.0f || GetStallSeconds(TEXT("WPStallGuest=")) > 0.0f)
	{
		// Thrown out by the freeze. Do not join again: the host would take that for having come along.
		Check(TEXT("guest_thrown_out"), false, Menu ? Menu->GetJoinStatusText().ToString() : FString());
		bActive = false;
		FPlatformMisc::RequestExit(false);
		return;
	}
	Check(TEXT("menu_shown"), Menu != nullptr);
	const FString Status = Menu ? Menu->GetJoinStatusText().ToString() : FString();
	if (GLoopWasServer)
	{
		Check(TEXT("no_error_for_leaving"), Status.IsEmpty(), Status);
		if (Menu)
		{
			Menu->HostGame();
		}
	}
	else if (GLoopMenuVisits == 1)
	{
		Check(TEXT("no_error_for_leaving"), Status.IsEmpty(), Status);
		if (Menu)
		{
			Menu->JoinGame(TEXT("127.0.0.1:7787"));
		}
	}
	else
	{
		Check(TEXT("told_host_left"), !Status.IsEmpty(), Status);
		Log(TEXT("DONE client exiting"));
		bActive = false;
		FPlatformMisc::RequestExit(false);
	}
}

void UWeirdPackageAutoTestSubsystem::TickLoopServerDelivery()
{
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	AWeirdPackageCharacter* Host = GetLocalCharacter();
	AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	ADeliveryTruck* Truck = FindTruck();
	if (!GameState || !Host || !Truck)
	{
		return;
	}
	const bool bResolved = GameState->DeliveryPhase == EDeliveryRoundPhase::Resolved;

	switch (Step)
	{
	case 0:
		if (bLoopArrivalDone && Client && StepTime > 7.5f)
		{
			SetStep(LoopDelivery == 1 ? 1 : LoopDelivery == 2 ? 5 : 10);
		}
		else if (StepTime > 60.0f)
		{
			Check(TEXT("client_here"), false, TEXT("no client character in 60 s"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		break;

	case 1: // Client into the cargo bay, facing the shelves; it takes the nearest box itself.
	{
		LoopPackage = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (It->IsStoredInCargo() && !It->bIsDelivered && !LoopTried.Contains(*It))
			{
				LoopPackage = *It;
				break;
			}
		}
		if (!LoopPackage.IsValid() || !Client)
		{
			SetStep(5);
			break;
		}
		if (Client->HealthComponent)
		{
			Client->HealthComponent->Heal(1000.0f);
		}
		const FVector Forward = Truck->GetActorForwardVector().GetSafeNormal2D();
		const FVector Box = LoopPackage->GetActorLocation();
		// The middle of the bay beside the box, on the deck under it.
		const FVector Local = Truck->GetActorTransform().InverseTransformPosition(Box);
		FVector Stand = Truck->GetActorTransform().TransformPosition(FVector(Local.X, 0.0f, Local.Z));
		FHitResult Deck;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LoopDeck), false, Client);
		if (GetWorld()->LineTraceSingleByChannel(Deck, Stand + FVector(0.0f, 0.0f, 60.0f), Stand - FVector(0.0f, 0.0f, 400.0f), ECC_Pawn, Params))
		{
			Stand.Z = Deck.ImpactPoint.Z;
		}
		Stand.Z += Client->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0f;
		TeleportCharacter(Client, Stand, (Box - Stand).GetSafeNormal2D().Rotation());
		SetStep(2);
		break;
	}

	case 2: // Whichever box it took is the one to deliver.
	{
		ADeliveryPackage* Held = Client ? Client->GetHeldPackage() : nullptr;
		if (Held && StepTime > 1.0f)
		{
			LoopPackage = Held;
			LoopTried.Add(Held);
			ADeliveryDropoffZone* Zone = FindZoneFor(GetWorld(), Held);
			if (!Zone)
			{
				Check(TEXT("zone"), false, FString::Printf(TEXT("%s has no door for %s"), *Held->GetName(), *Held->DeliveryAddressId.ToString()));
				Client->ForceReleasePackage(Held);
				SetStep(1);
				break;
			}
			// Stand on the side of the door area with the most room, facing its middle.
			const FVector Centre = Zone->AcceptanceVolume->GetComponentLocation();
			FVector BestSide = FVector::ForwardVector;
			float BestRoom = -1.0f;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(LoopZone), false, Client);
			Params.AddIgnoredActor(Held);
			for (int32 Index = 0; Index < 8; ++Index)
			{
				const FVector Side = FRotator(0.0f, Index * 45.0f, 0.0f).Vector();
				FHitResult Hit;
				const float Room = GetWorld()->LineTraceSingleByChannel(Hit, Centre, Centre + Side * 260.0f, ECC_Pawn, Params) ? Hit.Distance : 260.0f;
				if (Room > BestRoom + 5.0f)
				{
					BestRoom = Room;
					BestSide = Side;
				}
			}
			FVector Stand = Centre + BestSide * FMath::Clamp(BestRoom - 60.0f, 0.0f, 110.0f);
			FHitResult Floor;
			if (GetWorld()->LineTraceSingleByChannel(Floor, Stand + FVector(0.0f, 0.0f, 60.0f), Stand - FVector(0.0f, 0.0f, 400.0f), ECC_Pawn, Params))
			{
				Stand.Z = Floor.ImpactPoint.Z;
			}
			Stand.Z += Client->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0f;
			TeleportCharacter(Client, Stand, (-BestSide).Rotation());
			if (APlayerController* Controller = Cast<APlayerController>(Client->GetController()))
			{
				Controller->ClientSetRotation(FRotator(-45.0f, (-BestSide).Rotation().Yaw, 0.0f), true);
			}
			SetStep(3);
		}
		else if (StepTime > 8.0f)
		{
			Check(TEXT("take_from_shelf"), false, FString::Printf(TEXT("%s dist=%.0f"), *GetNameSafe(LoopPackage.Get()),
				LoopPackage.IsValid() && Client ? FVector::Dist(Client->GetActorLocation(), LoopPackage->GetActorLocation()) : -1.0f));
			LoopTried.Add(LoopPackage);
			SetStep(1);
		}
		break;
	}

	case 3:
	{
		ADeliveryPackage* Package = LoopPackage.Get();
		if (!Package || Package->bIsDelivered || StepTime > 10.0f)
		{
			const ADeliveryDropoffZone* Zone = FindZoneFor(GetWorld(), Package);
			Check(TEXT("deliver_by_hand"), Package && Package->bIsDelivered, FString::Printf(TEXT("%s required=%d damaged=%d after %.1fs box=%s zone=%s held=%d"),
				*GetNameSafe(Package), Package && Package->bRequiredForRound ? 1 : 0, Package && Package->bIsDamaged ? 1 : 0, StepTime,
				Package ? *Package->GetActorLocation().ToCompactString() : TEXT("-"), Zone ? *Zone->GetActorLocation().ToCompactString() : TEXT("-"),
				Package && Package->HoldingCharacter ? 1 : 0));
			if (Package && Client && Package->HoldingCharacter == Client)
			{
				Client->ForceReleasePackage(Package);
			}
			SetStep(1);
		}
		break;
	}

	case 5: // The client into the end area; it confirms the end itself.
	{
		LogRoundState(TEXT("before_end"));
		if (LoopDelivery == 2 && GameState->TeamRating + GameState->MissingRequiredPackagePenalty * GameState->RequiredPackageCount > GameState->MinTeamRating)
		{
			GameState->AddRoundRatingDelta(-10.0f);  // few required boxes: make sure this round is lost
		}
		if (const ADeliveryRoundEndZone* EndZone = FindFirst<ADeliveryRoundEndZone>(GetWorld()); EndZone && Client)
		{
			TeleportCharacter(Client, EndZone->EndVolume->GetComponentLocation(), Client->GetActorRotation());
		}
		else
		{
			Check(TEXT("end_zone"), false);
		}
		SetStep(6);
		break;
	}

	case 6:
		if (bResolved || StepTime > 12.0f)
		{
			Check(TEXT("client_ends_round"), bResolved);
			if (!bResolved)
			{
				GameState->TryEndDeliveryRound();
			}
			SetStep(7);
		}
		break;

	case 7: // Resolved: result, then the votes (the client votes by itself).
		if (StepTime > 3.0f)
		{
			LogRoundState(TEXT("resolved"));
			GLoopMoneyBefore = GameState->TeamMoney;
			const bool bShouldFail = LoopDelivery != 1;
			Check(TEXT("result"), GameState->bDeliveryFailed == bShouldFail && GameState->bDeliverySucceeded != bShouldFail,
				FString::Printf(TEXT("failed=%d succeeded=%d money=%d"), GameState->bDeliveryFailed ? 1 : 0, GameState->bDeliverySucceeded ? 1 : 0, GameState->TeamMoney));
			if (LoopDelivery != 2)
			{
				if (AWeirdPackagePlayerController* Controller = Cast<AWeirdPackagePlayerController>(GetWorld()->GetFirstPlayerController()))
				{
					Controller->HandleReturnVoteKey();
				}
			}
			SetStep(8);
		}
		break;

	case 8:
		if (StepTime > 25.0f)
		{
			LogRoundState(TEXT("stuck"));
			Check(TEXT("return_travel"), false, TEXT("no travel 25 s after the vote"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		break;

	case 10: // Rounds 3 and 4: the first one down. The round must go on.
	{
		AWeirdPackageCharacter* First = LoopDelivery == 3 ? Client : Host;
		if (First && First->HealthComponent)
		{
			First->HealthComponent->ApplyDamage(100000.0f);
		}
		SetStep(11);
		break;
	}

	case 11:
		if (StepTime > 3.0f)
		{
			Check(TEXT("one_down_goes_on"), !bResolved);
			if (LoopDelivery == 3)
			{
				Host->HealthComponent->ApplyDamage(100000.0f);
				SetStep(12);
			}
			else
			{
				SetStep(13);
			}
		}
		break;

	case 12:
		if (bResolved || StepTime > 5.0f)
		{
			Check(TEXT("all_down_fails"), bResolved && GameState->bDeliveryFailed);
			SetStep(7);
		}
		break;

	default: // 13: the client sees the host down and leaves by itself.
		if (Client)
		{
			LoopTimer = 0.0f;
			if (StepTime > 20.0f)
			{
				Check(TEXT("client_leaves"), false);
				SetStep(7);
			}
		}
		else if (bResolved || LoopTimer > 5.0f)
		{
			Check(TEXT("last_standing_left_fails"), bResolved && GameState->bDeliveryFailed, FString::Printf(TEXT("%.1f s after leaving"), LoopTimer));
			if (!bResolved)
			{
				GameState->TryEndDeliveryRound();
			}
			SetStep(7);
		}
		break;
	}
}

void UWeirdPackageAutoTestSubsystem::TickLoopClient()
{
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	AWeirdPackagePlayerController* Controller = Cast<AWeirdPackagePlayerController>(GetWorld()->GetFirstPlayerController());
	const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	if (MapKind != EMapKind::Delivery || !Me || !Controller || !GameState)
	{
		return;
	}
	if (GameState->DeliveryPhase == EDeliveryRoundPhase::Resolved)
	{
		if (Step < 100)
		{
			SetStep(100);
		}
		else if (!bLoopVoted && StepTime > 5.0f)
		{
			bLoopVoted = true;
			LogRoundState(TEXT("resolved"));
			Check(TEXT("result_screen"), Controller->bRoundResultInputLocked && Controller->bShowMouseCursor);
			Controller->HandleReturnVoteKey();
		}
		return;
	}

	// Round 4: the host is down; go back to the main menu like the pause menu does.
	if (LoopDelivery == 4)
	{
		for (TActorIterator<AWeirdPackageCharacter> It(GetWorld()); It; ++It)
		{
			if (*It != Me && It->HealthComponent && It->HealthComponent->bIsDowned)
			{
				LoopHostDownTime += GetWorld()->GetDeltaSeconds();
			}
		}
		if (LoopHostDownTime > 5.0f)
		{
			Log(TEXT("DONE client leaving to the main menu"));
			bActive = false;
			UGameplayStatics::OpenLevel(GetWorld(), TEXT("/Game/Maps/L_MainMenu"));
		}
		return;
	}

	ADeliveryPackage* Held = Me->GetHeldPackage();
	switch (Step)
	{
	case 0: // Next to the shelves: take the nearest box.
	{
		if (Held)
		{
			SetStep(1);
			break;
		}
		ADeliveryPackage* Nearest = nullptr;
		float Best = 225.0f;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			const float Distance = FVector::Dist(It->GetActorLocation(), Me->GetActorLocation());
			if (It->IsStoredInCargo() && !It->bIsDelivered && Distance < Best)
			{
				Best = Distance;
				Nearest = *It;
			}
		}
		if (LoopDelivery == 1 && Nearest && StepTime > 1.5f)
		{
			Me->ServerRequestGrabPackage(Nearest);
			SetStep(0);
		}
		// In the end area: confirm the end of the round.
		if (const ADeliveryRoundEndZone* EndZone = FindFirst<ADeliveryRoundEndZone>(GetWorld()); EndZone && StepTime > 1.5f && LoopDelivery <= 2
			&& EndZone->EndVolume->IsOverlappingActor(Me))
		{
			Controller->ServerConfirmRoundEnd(const_cast<ADeliveryRoundEndZone*>(EndZone));
			SetStep(0);
		}
		break;
	}

	case 1: // At its door: let go after looking at it for a moment.
	{
		const ADeliveryDropoffZone* Zone = FindZoneFor(GetWorld(), Held);
		if (!Held)
		{
			SetStep(0);
		}
		else if (!Zone || FVector::Dist(Zone->GetActorLocation(), Me->GetActorLocation()) > 260.0f)
		{
			StepTime = 0.0f;
		}
		else if (StepTime > 1.5f)
		{
			Me->ServerReleasePackage();
			SetStep(2);
		}
		break;
	}

	default:
		if (StepTime > 1.0f)
		{
			SetStep(0);
		}
		break;
	}
}
