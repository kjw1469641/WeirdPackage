// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageAutoTest.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "ChaosVehicleMovementComponent.h"
#include "WeirdPackageGameInstance.h"
#include "WeirdPackageGameMode.h"
#include "WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Gameplay/Villa/VillaModule.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Warehouse visits in this process, so the second visit (after the return vote) ends the test. */
	int32 GAutoTestWarehouseVisits = 0;
	/** Hard stop for each process, in case a step never completes. */
	constexpr double AutoTestProcessTimeout = 420.0;
	double GAutoTestProcessStart = 0.0;

	FString Vec(const FVector& V)
	{
		return FString::Printf(TEXT("(%.1f,%.1f,%.1f)"), V.X, V.Y, V.Z);
	}

	const TCHAR* SizeName(EPackageSize Size)
	{
		switch (Size)
		{
		case EPackageSize::Medium: return TEXT("M");
		case EPackageSize::Large: return TEXT("L");
		default: return TEXT("S");
		}
	}
}

bool UWeirdPackageAutoTestSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->WorldType == EWorldType::Game && FParse::Param(FCommandLine::Get(), TEXT("WPAutoTest"));
}

void UWeirdPackageAutoTestSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const ENetMode NetMode = InWorld.GetNetMode();
	if (NetMode != NM_ListenServer && NetMode != NM_Client)
	{
		return;
	}
	const FString MapName = InWorld.GetMapName();
	MapKind = MapName.Contains(TEXT("DeliveryTestMap")) ? EMapKind::Warehouse
		: (MapName.Contains(TEXT("Neighborhood")) || MapName.Contains(TEXT("Villa")) ? EMapKind::Delivery : EMapKind::Unknown);
	if (MapKind == EMapKind::Unknown)
	{
		return;
	}

	bActive = true;
	bServer = NetMode == NM_ListenServer;
	if (GAutoTestProcessStart <= 0.0)
	{
		GAutoTestProcessStart = FPlatformTime::Seconds();
	}
	if (MapKind == EMapKind::Warehouse)
	{
		++GAutoTestWarehouseVisits;
	}
	Log(FString::Printf(TEXT("BEGIN map=%s visit=%d"), *MapName, GAutoTestWarehouseVisits));
}

TStatId UWeirdPackageAutoTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWeirdPackageAutoTestSubsystem, STATGROUP_Tickables);
}

void UWeirdPackageAutoTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || !GetWorld() || !GetWorld()->HasBegunPlay())
	{
		return;
	}
	if (FPlatformTime::Seconds() - GAutoTestProcessStart > AutoTestProcessTimeout)
	{
		Log(TEXT("TIMEOUT process, exiting"));
		bActive = false;
		FPlatformMisc::RequestExit(false);
		return;
	}

	WorldTime += DeltaTime;
	StepTime += DeltaTime;
	SampleTimer += DeltaTime;
	if (MapKind == EMapKind::Warehouse)
	{
		bServer ? TickServerWarehouse(DeltaTime) : TickClientWarehouse(DeltaTime);
	}
	else
	{
		bServer ? TickServerDelivery(DeltaTime) : TickClientDelivery(DeltaTime);
	}
}

void UWeirdPackageAutoTestSubsystem::SetStep(int32 NewStep)
{
	Step = NewStep;
	StepTime = 0.0f;
	SampleTimer = 0.0f;
}

void UWeirdPackageAutoTestSubsystem::Log(const FString& Message) const
{
	UE_LOG(LogTemp, Display, TEXT("[WPAutoTest][%s][%s] st=%.2f %s"),
		bServer ? TEXT("SRV") : TEXT("CLI"),
		MapKind == EMapKind::Warehouse ? TEXT("WAREHOUSE") : TEXT("DELIVERY"),
		ServerTime(), *Message);
}

float UWeirdPackageAutoTestSubsystem::ServerTime() const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : -1.0f;
}

AWeirdPackageCharacter* UWeirdPackageAutoTestSubsystem::GetLocalCharacter() const
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	return PlayerController ? Cast<AWeirdPackageCharacter>(PlayerController->GetPawn()) : nullptr;
}

AWeirdPackageCharacter* UWeirdPackageAutoTestSubsystem::GetRemoteCharacter() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		if (PlayerController && !PlayerController->IsLocalController())
		{
			return Cast<AWeirdPackageCharacter>(PlayerController->GetPawn());
		}
	}
	return nullptr;
}

ADeliveryTruck* UWeirdPackageAutoTestSubsystem::FindTruck() const
{
	for (TActorIterator<ADeliveryTruck> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

ADeliveryPackage* UWeirdPackageAutoTestSubsystem::FindNearestFreePackage(const FVector& Location, float MaxDistance) const
{
	ADeliveryPackage* Best = nullptr;
	float BestDistance = MaxDistance;
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		ADeliveryPackage* Package = *It;
		if (!IsValid(Package) || Package->IsStoredInCargo() || IsValid(Package->HoldingCharacter) || Package->bIsLost
			|| Package->bIsDelivered || Package->bIsDetonated)
		{
			continue;
		}
		const float Distance = FVector::Dist(Package->GetActorLocation(), Location);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Package;
		}
	}
	return Best;
}

void UWeirdPackageAutoTestSubsystem::LogSpawnOverlaps() const
{
	TArray<ADeliveryPackage*> Packages;
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		Packages.Add(*It);
	}
	int32 PackageOverlaps = 0;
	for (int32 A = 0; A < Packages.Num(); ++A)
	{
		const FBox BoxA = Packages[A]->PackageMesh->Bounds.GetBox().ExpandBy(-2.0f);
		Log(FString::Printf(TEXT("PACKAGE %s size=%s required=%d addr=%s loc=%s"), *Packages[A]->GetName(),
			SizeName(Packages[A]->PackageSize), Packages[A]->bRequiredForRound ? 1 : 0,
			*Packages[A]->DeliveryAddressId.ToString(), *Vec(Packages[A]->GetActorLocation())));
		for (int32 B = A + 1; B < Packages.Num(); ++B)
		{
			if (BoxA.Intersect(Packages[B]->PackageMesh->Bounds.GetBox().ExpandBy(-2.0f)))
			{
				++PackageOverlaps;
				Log(FString::Printf(TEXT("OVERLAP package %s <-> %s"), *Packages[A]->GetName(), *Packages[B]->GetName()));
			}
		}
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (Pawn && BoxA.Intersect(Pawn->GetComponentsBoundingBox()))
			{
				++PackageOverlaps;
				Log(FString::Printf(TEXT("OVERLAP package %s <-> pawn %s"), *Packages[A]->GetName(), *Pawn->GetName()));
			}
		}
	}
	Log(FString::Printf(TEXT("RESULT spawn_overlaps=%d packages=%d"), PackageOverlaps, Packages.Num()));
}

void UWeirdPackageAutoTestSubsystem::LogWorldFingerprint() const
{
	TArray<FString> Modules;
	for (TActorIterator<AVillaModule> It(GetWorld()); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		const int32 Yaw = (FMath::RoundToInt(FRotator::ClampAxis(It->GetActorRotation().Yaw)) % 360);
		Modules.Add(FString::Printf(TEXT("%s@%d,%d,%d/%d"), *It->GetClass()->GetName(),
			FMath::RoundToInt(L.X), FMath::RoundToInt(L.Y), FMath::RoundToInt(L.Z), Yaw));
	}
	TArray<FString> Zones;
	for (TActorIterator<ADeliveryDropoffZone> It(GetWorld()); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		Zones.Add(FString::Printf(TEXT("%s|%s@%d,%d,%d"), *It->DeliveryAddressId.ToString(), *It->PlateLabel.ToString(),
			FMath::RoundToInt(L.X), FMath::RoundToInt(L.Y), FMath::RoundToInt(L.Z)));
	}
	Modules.Sort();
	Zones.Sort();
	const FString ModuleText = FString::Join(Modules, TEXT(";"));
	const FString ZoneText = FString::Join(Zones, TEXT(";"));
	Log(FString::Printf(TEXT("FINGERPRINT modules=%d module_crc=%08x zones=%d zone_crc=%08x"),
		Modules.Num(), FCrc::StrCrc32(*ModuleText), Zones.Num(), FCrc::StrCrc32(*ZoneText)));
	for (const FString& Module : Modules)
	{
		Log(TEXT("MODULE ") + Module);
	}
	for (const FString& Zone : Zones)
	{
		Log(TEXT("ZONE ") + Zone);
	}
}

void UWeirdPackageAutoTestSubsystem::LogRoundState(const TCHAR* Label) const
{
	const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	if (!GameState)
	{
		Log(FString::Printf(TEXT("STATE %s no game state"), Label));
		return;
	}
	Log(FString::Printf(TEXT("STATE %s phase=%d rating=%.2f delta=%.2f delivered=%d/%d failed=%d succeeded=%d manifest=%d vote=%d/%d players=%d"),
		Label, static_cast<int32>(GameState->DeliveryPhase), GameState->TeamRating, GameState->RoundRatingDelta,
		GameState->DeliveredPackageCount, GameState->RequiredPackageCount, GameState->bDeliveryFailed ? 1 : 0,
		GameState->bDeliverySucceeded ? 1 : 0, GameState->DeliveryManifest.Num(),
		GameState->WarehouseReturnVoteState.VoteCount, GameState->WarehouseReturnVoteState.TotalPlayerCount,
		GameState->PlayerArray.Num()));
}

bool UWeirdPackageAutoTestSubsystem::PlacePackageOnFloor(ADeliveryPackage* Package, const FVector& Location) const
{
	if (!IsValid(Package) || !Package->PackageMesh)
	{
		return false;
	}
	const float HalfHeight = Package->PackageMesh->Bounds.BoxExtent.Z;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestFloor), false);
	Params.AddIgnoredActor(Package);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		Params.AddIgnoredActor(It->Get() ? It->Get()->GetPawn() : nullptr);
	}
	FVector Target = Location;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.0f, 0.0f, 150.0f), Location - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
	{
		Target.Z = Hit.ImpactPoint.Z + HalfHeight + 3.0f;
	}
	Package->SetActorLocationAndRotation(Target, FRotator(0.0f, Package->GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	Package->PackageMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Package->PackageMesh->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	Package->ForceNetUpdate();
	return true;
}

void UWeirdPackageAutoTestSubsystem::TeleportCharacter(AWeirdPackageCharacter* Character, const FVector& Location, const FRotator& Rotation) const
{
	if (!Character)
	{
		return;
	}
	Character->TeleportWithHeldPackage(FTransform(Rotation, Location));
	if (APlayerController* PlayerController = Cast<APlayerController>(Character->GetController()))
	{
		PlayerController->ClientSetLocation(Location, Rotation);
		PlayerController->ClientSetRotation(Rotation, true);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Warehouse, server: spawn check, hand the client a box, watch the carry, set up the truck test, then dispatch.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickServerWarehouse(float DeltaTime)
{
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	if (GAutoTestWarehouseVisits >= 2)
	{
		if (Step == 0 && StepTime > 5.0f)
		{
			LogRoundState(TEXT("return"));
			if (const UWeirdPackageGameInstance* GameInstance = GetWorld()->GetGameInstance<UWeirdPackageGameInstance>())
			{
				Log(FString::Printf(TEXT("RESULT returned_round=%d"), GameInstance->GetDeliveryRoundNumber()));
			}
			SetStep(1);
		}
		else if (Step == 1 && StepTime > 8.0f)
		{
			Log(TEXT("DONE server exiting"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	switch (Step)
	{
	case 0: // Wait for the client.
		if (Client && StepTime > 4.0f)
		{
			LogSpawnOverlaps();
			LogRoundState(TEXT("warehouse_start"));
			SetStep(1);
		}
		else if (StepTime > 90.0f)
		{
			Log(TEXT("FAIL no client joined"));
			FPlatformMisc::RequestExit(false);
			bActive = false;
		}
		break;

	case 1: // Put the biggest free box in front of the client.
	{
		if (!Client)
		{
			break;
		}
		ADeliveryPackage* Best = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && (!Best || It->PackageSize > Best->PackageSize))
			{
				Best = *It;
			}
		}
		const FVector Forward = FRotator(0.0f, Client->GetControlRotation().Yaw, 0.0f).Vector();
		if (Best && Best->PackageSize != EPackageSize::Large)
		{
			// The carry test is about the heaviest case.
			Best->PackageSize = EPackageSize::Large;
			Best->PackageMesh->SetWorldScale3D(Best->GetFullSizeMeshScale());
			Best->ForceNetUpdate();
		}
		if (Best && PlacePackageOnFloor(Best, Client->GetActorLocation() + Forward * 140.0f))
		{
			TrackedPackage = Best;
			Log(FString::Printf(TEXT("PLACED carry box %s size=%s mass=%.1f at %s"), *Best->GetName(), SizeName(Best->PackageSize),
				Best->PackageMesh->GetMass(), *Vec(Best->GetActorLocation())));
		}
		SetStep(2);
		break;
	}

	case 2: // Watch whatever the client carries.
	{
		UPrimitiveComponent* Held = Client ? Client->NetworkHeldComponent.Get() : nullptr;
		if (Held)
		{
			bTrackedWasHeld = true;
			TrackedPackage = Cast<ADeliveryPackage>(Held->GetOwner());
			if (SampleTimer >= 0.25f)
			{
				SampleTimer = 0.0f;
				const ADeliveryTruck* Truck = FindTruck();
				Log(FString::Printf(TEXT("SRV_HOLD box=%s target_err=%.1f vel=%.0f sim=%d grav=%d truck=%s truck_v=%.1f"), *Vec(Held->GetComponentLocation()),
					FVector::Dist(Held->GetComponentLocation(), Client->HeldTargetLocation), Held->GetPhysicsLinearVelocity().Size(),
					Held->IsSimulatingPhysics() ? 1 : 0, Held->IsGravityEnabled() ? 1 : 0,
					Truck ? *Vec(Truck->GetActorLocation()) : TEXT("-"), Truck ? Truck->GetVelocity().Size() : -1.0f));
			}
		}
		else if (bTrackedWasHeld)
		{
			Log(TEXT("SRV client released the box"));
			SetStep(3);
		}
		else if (StepTime > 60.0f)
		{
			Log(TEXT("FAIL client never picked up a box"));
			SetStep(4);
		}
		break;
	}

	case 3: // Let the thrown box land.
		if (StepTime > 4.0f)
		{
			if (TrackedPackage.IsValid())
			{
				Log(FString::Printf(TEXT("SRV_THROWN_REST box=%s at %s"), *TrackedPackage->GetName(), *Vec(TrackedPackage->GetActorLocation())));
			}
			SetStep(4);
		}
		break;

	case 4: // Put the client in the cargo bay with one box.
	{
		ADeliveryTruck* Truck = FindTruck();
		if (!Truck || !Client || Truck->GetCargoSlotCount() <= 0)
		{
			Log(TEXT("FAIL no truck for the cargo test"));
			SetStep(6);
			break;
		}
		FVector SlotCentre = FVector::ZeroVector;
		float MinSlotZ = TNumericLimits<float>::Max();
		for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount(); ++Slot)
		{
			const FVector SlotLocation = Truck->GetCargoSlotTransform(Slot).GetLocation();
			SlotCentre += SlotLocation;
			MinSlotZ = FMath::Min(MinSlotZ, SlotLocation.Z);
		}
		SlotCentre /= Truck->GetCargoSlotCount();
		const float DeckZ = MinSlotZ - 30.0f;
		const FVector Forward = Truck->GetActorForwardVector().GetSafeNormal2D();
		const float HalfHeight = Client->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector PawnLocation = FVector(SlotCentre.X, SlotCentre.Y, DeckZ + HalfHeight + 5.0f) - Forward * 70.0f;
		TeleportCharacter(Client, PawnLocation, Forward.Rotation());

		ADeliveryPackage* Box = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && *It != TrackedPackage.Get() && !IsValid(It->HoldingCharacter)
				&& (!Box || It->PackageSize < Box->PackageSize))
			{
				Box = *It;
			}
		}
		if (Box)
		{
			PlacePackageOnFloor(Box, FVector(SlotCentre.X, SlotCentre.Y, DeckZ + 40.0f) + Forward * 40.0f);
			TruckTestPackage = Box;
			Log(FString::Printf(TEXT("PLACED cargo box %s at %s pawn=%s deck=%.1f"), *Box->GetName(), *Vec(Box->GetActorLocation()), *Vec(PawnLocation), DeckZ));
		}
		SetStep(5);
		break;
	}

	case 5: // Watch the client store, take back and store again.
	{
		ADeliveryPackage* Box = TruckTestPackage.Get();
		if (Box)
		{
			const bool bStored = Box->IsStoredInCargo();
			const bool bHeld = IsValid(Box->HoldingCharacter);
			if (bStored && !bTruckTestWasStored)
			{
				++TruckTestStoreCount;
				Log(FString::Printf(TEXT("SRV cargo box stored (%d)"), TruckTestStoreCount));
			}
			if (bHeld && !bTruckTestWasHeld)
			{
				++TruckTestHoldCount;
				Log(FString::Printf(TEXT("SRV cargo box held (%d)"), TruckTestHoldCount));
			}
			bTruckTestWasStored = bStored;
			bTruckTestWasHeld = bHeld;
		}
		if (TruckTestStoreCount >= 2 && StepTime > 3.0f)
		{
			Log(FString::Printf(TEXT("RESULT cargo store=%d hold=%d"), TruckTestStoreCount, TruckTestHoldCount));
			SetStep(6);
		}
		else if (StepTime > 45.0f)
		{
			Log(FString::Printf(TEXT("FAIL cargo test timed out store=%d hold=%d"), TruckTestStoreCount, TruckTestHoldCount));
			SetStep(6);
		}
		break;
	}

	case 6: // Contest: the host and the client grab the same box in the same server frame, twice.
	{
		if (StepTime < 4.0f)
		{
			break; // let the client finish its cargo step first
		}
		AWeirdPackageCharacter* Host = GetLocalCharacter();
		if (!Host || !Client)
		{
			Log(TEXT("FAIL contest test has no host or client"));
			SetStep(8);
			break;
		}
		ADeliveryPackage* Box = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && !IsValid(It->HoldingCharacter) && (!Box || It->PackageSize < Box->PackageSize))
			{
				Box = *It;
			}
		}
		if (!Box)
		{
			Log(TEXT("FAIL contest test has no free box"));
			SetStep(8);
			break;
		}
		ContestPackage = Box;
		const float FloorZ = Client->GetActorLocation().Z;
		TeleportCharacter(Client, FVector(ContestSpot.X, ContestSpot.Y, FloorZ), FRotator::ZeroRotator);
		TeleportCharacter(Host, FVector(ContestSpot.X + 160.0f, ContestSpot.Y, FloorZ), FRotator(0.0f, 180.0f, 0.0f));
		PlacePackageOnFloor(Box, FVector(ContestSpot.X + 80.0f, ContestSpot.Y, FloorZ));
		Log(FString::Printf(TEXT("CONTEST setup box=%s"), *Box->GetName()));
		SetStep(7);
		break;
	}

	case 7:
	{
		AWeirdPackageCharacter* Host = GetLocalCharacter();
		ADeliveryPackage* Box = ContestPackage.Get();
		auto Report = [&](int32 Round)
		{
			const bool bHostHolds = Host && Host->NetworkHeldComponent && Host->NetworkHeldComponent->GetOwner() == Box;
			const bool bClientHolds = Client && Client->NetworkHeldComponent && Client->NetworkHeldComponent->GetOwner() == Box;
			Log(FString::Printf(TEXT("RESULT contest_round=%d host_holds=%d client_holds=%d holder=%s exactly_one=%d"), Round,
				bHostHolds ? 1 : 0, bClientHolds ? 1 : 0, Box && Box->HoldingCharacter ? *Box->HoldingCharacter->GetName() : TEXT("-"),
				(bHostHolds != bClientHolds) ? 1 : 0));
		};
		auto ReleaseAll = [&]()
		{
			if (Host && Host->HasHeldPackage()) { Host->ReleaseHeldPackage(); }
			if (Client && Box && Client->NetworkHeldComponent && Client->NetworkHeldComponent->GetOwner() == Box) { Client->ForceReleasePackage(Box); }
		};
		// Both requests are handled in the same server frame, which is what "at the same time" means to the server:
		// round 1 host first, round 2 client first. The client process only watches what replicates to it.
		if (!bContestHostGrab1 && StepTime > 2.0f && Host && Box && Client)
		{
			bContestHostGrab1 = true;
			Log(TEXT("CONTEST round 1: host then client, same frame"));
			Host->ServerRequestGrabPackage_Implementation(Box);
			Client->ServerRequestGrabPackage_Implementation(Box);
		}
		if (!bContestReport1 && StepTime > 3.0f)
		{
			bContestReport1 = true;
			Report(1);
		}
		if (!bContestReset && StepTime > 4.0f)
		{
			bContestReset = true;
			ReleaseAll();
			if (Box && Client)
			{
				PlacePackageOnFloor(Box, FVector(ContestSpot.X + 80.0f, ContestSpot.Y, Client->GetActorLocation().Z));
			}
		}
		if (!bContestHostGrab2 && StepTime > 6.0f && Host && Box && Client)
		{
			bContestHostGrab2 = true;
			Log(TEXT("CONTEST round 2: client then host, same frame"));
			Client->ServerRequestGrabPackage_Implementation(Box);
			Host->ServerRequestGrabPackage_Implementation(Box);
		}
		if (!bContestReport2 && StepTime > 7.0f)
		{
			bContestReport2 = true;
			Report(2);
		}
		if (StepTime > 8.0f)
		{
			ReleaseAll();
			SetStep(8);
		}
		break;
	}

	case 8: // Driving test: put the client at the driver's door.
	{
		ADeliveryTruck* Truck = FindTruck();
		if (!Truck || !Client)
		{
			SetStep(10);
			break;
		}
		const FVector Entry = Truck->EntryPoint ? Truck->EntryPoint->GetComponentLocation() : Truck->GetActorLocation();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestEntryFloor), false, Client);
		Params.AddIgnoredActor(Truck);
		float FloorZ = Client->GetActorLocation().Z;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Entry + FVector(0.0f, 0.0f, 200.0f), Entry - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
		{
			FloorZ = Hit.ImpactPoint.Z + Client->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0f;
		}
		TeleportCharacter(Client, FVector(Entry.X, Entry.Y, FloorZ), Client->GetActorRotation());
		Log(FString::Printf(TEXT("DRIVE setup client at entry %s parked_damping=%d"), *Vec(FVector(Entry.X, Entry.Y, FloorZ)), Truck->bParkedDampingApplied ? 1 : 0));
		bClientWasDriver = false;
		SetStep(9);
		break;
	}

	case 9: // Watch the drive: speed with and without throttle, then parking after the client leaves.
	{
		ADeliveryTruck* Truck = FindTruck();
		const bool bDriven = Truck && Truck->GetController() != nullptr;
		if (bDriven && !bClientWasDriver)
		{
			bClientWasDriver = true;
			Log(TEXT("DRIVE client is driving"));
		}
		if (bClientWasDriver && !bDriven && DriveExitTime < 0.0f)
		{
			DriveExitTime = StepTime;
			Log(TEXT("DRIVE client left the truck"));
		}
		if (Truck && SampleTimer >= 0.5f)
		{
			SampleTimer = 0.0f;
			UPrimitiveComponent* Body = Truck->GetMesh();
			Log(FString::Printf(TEXT("SRV_DRIVE driven=%d fwd=%.0f speed=%.0f parked_damping=%d lin_damp=%.1f at=%s"), bDriven ? 1 : 0,
				Truck->GetVehicleMovementComponent()->GetForwardSpeed(), Truck->GetVelocity().Size(), Truck->bParkedDampingApplied ? 1 : 0,
				Body ? Body->GetLinearDamping() : -1.0f, *Vec(Truck->GetActorLocation())));
		}
		if ((DriveExitTime >= 0.0f && StepTime > DriveExitTime + 8.0f) || StepTime > 45.0f)
		{
			Log(FString::Printf(TEXT("RESULT drive driver_seen=%d exited=%d parked_damping=%d final_speed=%.1f"), bClientWasDriver ? 1 : 0,
				DriveExitTime >= 0.0f ? 1 : 0, Truck && Truck->bParkedDampingApplied ? 1 : 0, Truck ? Truck->GetVelocity().Size() : -1.0f));
			SetStep(10);
		}
		break;
	}

	case 10: // Load every remaining box and dispatch.
		if (StepTime > 2.0f)
		{
			ADeliveryTruck* Truck = FindTruck();
			int32 Loaded = 0;
			int32 NoRoom = 0;
			if (Truck)
			{
				for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
				{
					ADeliveryPackage* Package = *It;
					if (Package->IsStoredInCargo() || !Package->bRequiredForRound)
					{
						continue;
					}
					if (IsValid(Package->HoldingCharacter))
					{
						Package->HoldingCharacter->ForceReleasePackage(Package);
					}
					bool bStored = false;
					for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount() && !bStored; ++Slot)
					{
						bStored = Truck->IsCargoSlotFree(Slot) && Truck->StorePackageInCargoSlot(Package, Slot, false);
					}
					bStored ? ++Loaded : ++NoRoom;
				}
			}
			LogRoundState(TEXT("before_dispatch"));
			AWeirdPackageGameMode* GameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>();
			const bool bDispatched = GameMode && Truck && GameMode->BeginDispatchFromTruck(Truck);
			Log(FString::Printf(TEXT("RESULT dispatch=%d loaded_now=%d no_room=%d required_loaded=%d"),
				bDispatched ? 1 : 0, Loaded, NoRoom, Truck && Truck->AreRequiredPackagesLoaded() ? 1 : 0));
			SetStep(11);
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Warehouse, client: pick up the box, hold still, walk it into a wall, throw it, then store one in the truck.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickClientWarehouse(float DeltaTime)
{
	if (GAutoTestWarehouseVisits >= 2)
	{
		if (Step == 0 && StepTime > 5.0f)
		{
			LogRoundState(TEXT("return"));
			Log(TEXT("DONE client exiting"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	if (Step >= 31 && Step <= 35)
	{
		// While driving the pawn is the truck, not the character.
		TickClientDriving(DeltaTime);
		return;
	}

	AWeirdPackageCharacter* Me = GetLocalCharacter();
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!Me || !PlayerController)
	{
		return;
	}
	UPrimitiveComponent* Held = Me->NetworkHeldComponent.Get();

	auto HoldPoint = [Me, PlayerController]()
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		float HoldDistance, DownOffset;
		Me->GetEffectiveCarryOffsets(HoldDistance, DownOffset);
		return Me->KeepHoldPointClearOfBody(ViewLocation + ViewRotation.Vector() * HoldDistance - FVector::UpVector * DownOffset);
	};

	switch (Step)
	{
	case 0:
		if (StepTime > 3.0f)
		{
			Log(FString::Printf(TEXT("CLI ready pawn=%s"), *Vec(Me->GetActorLocation())));
			LogRoundState(TEXT("warehouse_start"));
			SetStep(1);
		}
		break;

	case 1: // Grab the box the server put in front of us.
	{
		ADeliveryPackage* Package = FindNearestFreePackage(Me->GetActorLocation(), 200.0f);
		if (Package && StepTime > 2.0f)
		{
			ClientPackage = Package;
			Log(FString::Printf(TEXT("CLI grab %s size=%s dist=%.0f"), *Package->GetName(), SizeName(Package->PackageSize),
				FVector::Dist(Package->GetActorLocation(), Me->GetActorLocation())));
			Me->ServerRequestGrabPackage(Package);
			SetStep(2);
		}
		else if (StepTime > 40.0f)
		{
			Log(TEXT("FAIL CLI no box within reach"));
			SetStep(10);
		}
		break;
	}

	case 2: // Wait for the replicated hold.
		if (Held)
		{
			Log(FString::Printf(TEXT("CLI holding after %.2fs"), StepTime));
			StillSamples.Reset();
			SagSamples.Reset();
			SetStep(3);
		}
		else if (StepTime > 5.0f)
		{
			Log(TEXT("FAIL CLI grab never replicated"));
			SetStep(10);
		}
		break;

	case 3: // Stand still: the box should rest at the hold point without sag or shake.
		if (!Held)
		{
			Log(TEXT("FAIL CLI dropped the box while standing still"));
			SetStep(10);
			break;
		}
		if (StepTime > 1.0f)
		{
			StillSamples.Add(Held->GetComponentLocation());
			SagSamples.Add(HoldPoint().Z - Held->GetComponentLocation().Z);
		}
		if (StepTime > 4.0f)
		{
			FVector Mean = FVector::ZeroVector;
			for (const FVector& Sample : StillSamples) { Mean += Sample; }
			Mean /= FMath::Max(StillSamples.Num(), 1);
			float MaxDeviation = 0.0f;
			float FrameJitter = 0.0f;
			for (int32 Index = 0; Index < StillSamples.Num(); ++Index)
			{
				MaxDeviation = FMath::Max(MaxDeviation, FVector::Dist(StillSamples[Index], Mean));
				if (Index > 0)
				{
					FrameJitter = FMath::Max(FrameJitter, FVector::Dist(StillSamples[Index], StillSamples[Index - 1]));
				}
			}
			float MeanSag = 0.0f;
			for (float Sag : SagSamples) { MeanSag += Sag; }
			MeanSag /= FMath::Max(SagSamples.Num(), 1);
			Log(FString::Printf(TEXT("RESULT still samples=%d mean_sag=%.1f max_dev=%.2f max_frame_step=%.2f box=%s grav=%d"),
				StillSamples.Num(), MeanSag, MaxDeviation, FrameJitter, *Vec(Mean), Held->IsGravityEnabled() ? 1 : 0));

			// The warehouse is open, so the "wall" is the truck's side: the box must stop there and the truck must not move.
			ADeliveryTruck* Truck = FindTruck();
			const FVector ToTruck = Truck ? (Truck->GetActorLocation() - Me->GetActorLocation()) : FVector::ForwardVector;
			WallYaw = FRotator(0.0f, ToTruck.GetSafeNormal2D().Rotation().Yaw, 0.0f);
			WallStartDistance = ToTruck.Size2D();
			TruckStartLocation = Truck ? Truck->GetActorLocation() : FVector::ZeroVector;
			PlayerController->SetControlRotation(WallYaw);
			Log(FString::Printf(TEXT("CLI walking into truck yaw=%.0f dist=%.0f truck=%s"), WallYaw.Yaw, WallStartDistance, *Vec(TruckStartLocation)));
			WallFrames = WallPenetrationFrames = BodyOverlapFrames = 0;
			SetStep(4);
		}
		break;

	case 4: // Walk into the wall carrying the box.
	{
		if (!Held)
		{
			Log(FString::Printf(TEXT("FAIL CLI lost the box while walking after %.2fs"), StepTime));
			StepTime = 100.0f;
		}
		PlayerController->SetControlRotation(WallYaw);
		Me->AddMovementInput(WallYaw.Vector(), 1.0f);
		if (Held)
		{
			++WallFrames;
			const FVector Extent = Held->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Held->GetComponentScale())).BoxExtent * 0.85f;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestPenetration), false, Held->GetOwner());
			FCollisionObjectQueryParams StaticTypes;
			StaticTypes.AddObjectTypesToQuery(ECC_WorldStatic);
			StaticTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
			StaticTypes.AddObjectTypesToQuery(ECC_Vehicle);
			Params.AddIgnoredActor(Me);
			if (GetWorld()->OverlapAnyTestByObjectType(Held->GetComponentLocation(), Held->GetComponentQuat(), StaticTypes, FCollisionShape::MakeBox(Extent), Params))
			{
				++WallPenetrationFrames;
			}
			FCollisionObjectQueryParams PawnTypes;
			PawnTypes.AddObjectTypesToQuery(ECC_Pawn);
			FCollisionQueryParams PawnParams(SCENE_QUERY_STAT(AutoTestBody), false, Held->GetOwner());
			if (GetWorld()->OverlapAnyTestByObjectType(Held->GetComponentLocation(), Held->GetComponentQuat(), PawnTypes, FCollisionShape::MakeBox(Extent), PawnParams))
			{
				++BodyOverlapFrames;
			}
		}
		if (SampleTimer >= 0.25f && Held)
		{
			SampleTimer = 0.0f;
			Log(FString::Printf(TEXT("CLI_WALL pawn=%s box=%s box_from_pawn=%.1f"), *Vec(Me->GetActorLocation()), *Vec(Held->GetComponentLocation()),
				FVector::Dist2D(Me->GetActorLocation(), Held->GetComponentLocation())));
		}
		if (StepTime > 7.0f)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestWallEnd), false, Me);
			if (Held) { Params.AddIgnoredActor(Held->GetOwner()); }
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Me->GetActorLocation(), Me->GetActorLocation() + WallYaw.Vector() * 900.0f, ECC_Visibility, Params);
			const ADeliveryTruck* Truck = FindTruck();
			Log(FString::Printf(TEXT("RESULT wall frames=%d penetration_frames=%d body_overlap_frames=%d still_holding=%d pawn_to_wall=%.0f start=%.0f box_from_pawn=%.1f truck_moved=%.1f"),
				WallFrames, WallPenetrationFrames, BodyOverlapFrames, Held ? 1 : 0, bHit ? Hit.Distance : -1.0f, WallStartDistance,
				Held ? FVector::Dist2D(Me->GetActorLocation(), Held->GetComponentLocation()) : -1.0f,
				Truck ? FVector::Dist(Truck->GetActorLocation(), TruckStartLocation) : -1.0f));
			SetStep(Held ? 5 : 10);
		}
		break;
	}

	case 5: // Back off, then throw.
		Me->AddMovementInput(-WallYaw.Vector(), 1.0f);
		if (StepTime > 1.5f && Held)
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			const FVector Direction = -WallYaw.Vector() + FVector(0.0f, 0.0f, 0.3f);
			PlayerController->SetControlRotation((-WallYaw.Vector()).Rotation());
			Log(FString::Printf(TEXT("CLI throw from %s"), *Vec(Held->GetComponentLocation())));
			Me->ServerThrowHeldPackage(Direction.GetSafeNormal());
			SetStep(6);
		}
		else if (StepTime > 3.0f)
		{
			SetStep(10);
		}
		break;

	case 6:
		if (StepTime > 4.0f)
		{
			if (ClientPackage.IsValid())
			{
				Log(FString::Printf(TEXT("CLI_THROWN_REST box=%s at %s"), *ClientPackage->GetName(), *Vec(ClientPackage->GetActorLocation())));
			}
			SetStep(10);
		}
		break;

	case 10: // Cargo test: wait to be put into the truck next to a box.
	{
		ADeliveryTruck* Truck = FindTruck();
		ADeliveryPackage* Package = FindNearestFreePackage(Me->GetActorLocation(), 200.0f);
		if (Truck && Package && FVector::Dist(Me->GetActorLocation(), Truck->GetActorLocation()) < 600.0f && StepTime > 2.0f && !Held)
		{
			ClientPackage = Package;
			Log(FString::Printf(TEXT("CLI cargo grab %s pawn=%s"), *Package->GetName(), *Vec(Me->GetActorLocation())));
			Me->ServerRequestGrabPackage(Package);
			SetStep(11);
		}
		else if (StepTime > 40.0f)
		{
			Log(TEXT("FAIL CLI never got the cargo box"));
			SetStep(20);
		}
		break;
	}

	case 11: // Store the held box in the nearest free slot.
		if (Held && StepTime > 1.0f)
		{
			ADeliveryTruck* Truck = FindTruck();
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			float Best = TNumericLimits<float>::Max();
			ClientSlot = INDEX_NONE;
			for (int32 Slot = 0; Truck && Slot < Truck->GetCargoSlotCount(); ++Slot)
			{
				const float Distance = FVector::Dist(ViewLocation, Truck->GetCargoSlotTransform(Slot).GetLocation());
				if (Truck->IsCargoSlotFree(Slot) && Distance < Best)
				{
					Best = Distance;
					ClientSlot = Slot;
				}
			}
			Log(FString::Printf(TEXT("CLI store into slot %d dist=%.0f"), ClientSlot, Best));
			Me->ServerStoreHeldPackageInCargo(Truck, ClientSlot);
			SetStep(12);
		}
		else if (StepTime > 6.0f)
		{
			Log(TEXT("FAIL CLI cargo grab never replicated"));
			SetStep(20);
		}
		break;

	case 12: // Check the stored state replicated, then take it back out (once).
		if (StepTime > 2.5f)
		{
			ADeliveryPackage* Package = ClientPackage.Get();
			const bool bStored = Package && Package->IsStoredInCargo();
			++ClientStoreCount;
			Log(FString::Printf(TEXT("RESULT cli_store_%d stored=%d held=%d box=%s"), ClientStoreCount, bStored ? 1 : 0, Held ? 1 : 0,
				Package ? *Vec(Package->GetActorLocation()) : TEXT("-")));
			if (bStored && ClientStoreCount < 2)
			{
				Me->ServerRequestGrabPackage(Package);
				Log(TEXT("CLI take back from slot"));
				SetStep(11);
			}
			else
			{
				SetStep(20);
			}
		}
		break;

	case 20: // Contest: wait to be put at the contest spot, opposite the host.
		if (FVector2D::Distance(FVector2D(Me->GetActorLocation()), ContestSpot) < 50.0f && !Held && StepTime > 0.5f)
		{
			Log(TEXT("CLI at contest spot"));
			SetStep(21);
		}
		else if (StepTime > 60.0f)
		{
			Log(TEXT("FAIL CLI never reached the contest spot"));
			SetStep(30);
		}
		break;

	case 21:
	{
		// The box may already be claimed by the host, so look for it regardless of its holder.
		auto ContestBox = [this, Me]() -> ADeliveryPackage*
		{
			ADeliveryPackage* Best = nullptr;
			float BestDistance = 220.0f;
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				const float Distance = FVector::Dist(It->GetActorLocation(), Me->GetActorLocation());
				if (!It->IsStoredInCargo() && Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = *It;
				}
			}
			return Best;
		};
		// The server decides both requests in one frame; here only the replicated outcome is checked.
		// Expected: round 1 the host holds it, round 2 this client holds it.
		auto ReportView = [&](int32 Round)
		{
			const ADeliveryPackage* Box = ContestBox();
			const AWeirdPackageCharacter* Holder = Box ? Box->HoldingCharacter.Get() : nullptr;
			Log(FString::Printf(TEXT("RESULT cli_contest_view round=%d i_hold=%d holder=%s"), Round, Held ? 1 : 0,
				!Holder ? TEXT("none") : (Holder == Me ? TEXT("me") : TEXT("other"))));
		};
		if (ClientMark < 1.0f && StepTime > 2.8f)
		{
			ClientMark = 1.0f;
			ReportView(1);
		}
		if (ClientMark < 2.0f && StepTime > 6.8f)
		{
			ClientMark = 2.0f;
			ReportView(2);
		}
		if (StepTime > 8.5f)
		{
			ClientMark = 0.0f;
			SetStep(30);
		}
		break;
	}

	case 30: // Driving: wait to be put at the driver's door, then get in.
	{
		ADeliveryTruck* Truck = FindTruck();
		const FVector Entry = Truck && Truck->EntryPoint ? Truck->EntryPoint->GetComponentLocation() : FVector::ZeroVector;
		if (Truck && !Held && StepTime > 1.0f && FVector::Dist2D(Me->GetActorLocation(), Entry) < 120.0f)
		{
			Log(TEXT("CLI enter truck"));
			Me->ServerInteractWithActor(Truck);
			SetStep(31);
		}
		else if (StepTime > 40.0f)
		{
			Log(TEXT("FAIL CLI never reached the truck door"));
			SetStep(40);
		}
		break;
	}

	default:
		break;
	}
}

void UWeirdPackageAutoTestSubsystem::TickClientDriving(float DeltaTime)
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	ADeliveryTruck* Truck = FindTruck();
	if (!PlayerController || !Truck)
	{
		return;
	}
	UChaosVehicleMovementComponent* Movement = Truck->GetVehicleMovementComponent();
	const bool bDriving = PlayerController->GetPawn() == Truck;

	switch (Step)
	{
	case 31:
		if (bDriving)
		{
			Log(FString::Printf(TEXT("CLI driving after %.2fs"), StepTime));
			SetStep(32);
		}
		else if (StepTime > 5.0f)
		{
			Log(TEXT("FAIL CLI could not get into the truck"));
			SetStep(40);
		}
		break;

	case 32: // Full throttle for 2.5 s.
		Movement->SetSteeringInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		Movement->SetThrottleInput(1.0f);
		if (StepTime > 1.5f)
		{
			Log(FString::Printf(TEXT("CLI throttle end fwd=%.0f"), Movement->GetForwardSpeed()));
			CoastSpeeds.Reset();
			SetStep(33);
		}
		break;

	case 33: // Let go of W: the truck should coast, not brake.
		Movement->SetThrottleInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		if (CoastSpeeds.Num() == 0 || SampleTimer >= 0.5f)
		{
			SampleTimer = 0.0f;
			CoastSpeeds.Add(Movement->GetForwardSpeed());
		}
		if (StepTime > 3.0f)
		{
			FString Speeds;
			for (float Speed : CoastSpeeds) { Speeds += FString::Printf(TEXT(" %.0f"), Speed); }
			const float Start = CoastSpeeds.Num() > 0 ? CoastSpeeds[0] : 0.0f;
			const float End = Movement->GetForwardSpeed();
			Log(FString::Printf(TEXT("RESULT coast start=%.0f end=%.0f decel_per_s=%.0f samples:%s"), Start, End, (Start - End) / 3.0f, *Speeds));
			SetStep(34);
		}
		break;

	case 34: // Brake (S) to a crawl, then get out.
		Movement->SetThrottleInput(0.0f);
		Movement->SetBrakeInput(1.0f);
		if (FMath::Abs(Movement->GetForwardSpeed()) < 60.0f || StepTime > 6.0f)
		{
			Movement->SetBrakeInput(0.0f);
			Truck->ServerRequestExitVehicle();
			Log(FString::Printf(TEXT("CLI exit truck fwd=%.0f after braking %.2fs"), Movement->GetForwardSpeed(), StepTime));
			SetStep(35);
		}
		break;

	case 35:
		if (!bDriving && ClientMark < 1.0f)
		{
			ClientMark = 1.0f;
			Log(FString::Printf(TEXT("CLI back on foot after %.2fs truck_speed=%.0f"), StepTime, Truck->GetVelocity().Size()));
		}
		if (StepTime > 8.0f)
		{
			Log(FString::Printf(TEXT("RESULT cli_after_exit on_foot=%d truck_speed=%.1f"), bDriving ? 0 : 1, Truck->GetVelocity().Size()));
			ClientMark = 0.0f;
			SetStep(40);
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Delivery map, server: watch the arrival, compare the world, deliver, end the round and vote to return.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickServerDelivery(float DeltaTime)
{
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	if (SampleTimer >= 0.5f && WorldTime < 15.0f)
	{
		SampleTimer = 0.0f;
		Log(FString::Printf(TEXT("SRV_ARRIVE client_pawn=%s"), Client ? *Vec(Client->GetActorLocation()) : TEXT("-")));
	}

	switch (Step)
	{
	case 0:
		if (StepTime > 8.0f)
		{
			LogWorldFingerprint();
			LogRoundState(TEXT("arrival"));
			int32 Packages = 0, Stored = 0;
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				++Packages;
				Stored += It->IsStoredInCargo() ? 1 : 0;
			}
			Log(FString::Printf(TEXT("RESULT srv_packages=%d stored=%d"), Packages, Stored));

			// Far drop-off zones are not network-relevant to the client yet; walk the client to the villa so it
			// receives them, and compare again later.
			for (TActorIterator<ADeliveryDropoffZone> It(GetWorld()); It; ++It)
			{
				if (FVector::Dist2D(It->GetActorLocation(), Client ? Client->GetActorLocation() : FVector::ZeroVector) > 50000.0f)
				{
					const FVector Destination = It->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
					TeleportCharacter(Client, Destination, Client ? Client->GetActorRotation() : FRotator::ZeroRotator);
					Log(FString::Printf(TEXT("SRV moved client to villa zone %s at %s"), *It->DeliveryAddressId.ToString(), *Vec(Destination)));
					break;
				}
			}
			SetStep(1);
		}
		break;

	case 1: // Put every required box into its own drop-off zone.
		if (StepTime > 4.0f)
		{
			int32 Moved = 0, NoZone = 0;
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				ADeliveryPackage* Package = *It;
				if (!Package->bRequiredForRound || Package->bIsDelivered || Package->bIsLost)
				{
					continue;
				}
				ADeliveryDropoffZone* Zone = nullptr;
				for (TActorIterator<ADeliveryDropoffZone> ZoneIt(GetWorld()); ZoneIt; ++ZoneIt)
				{
					if (ZoneIt->DeliveryAddressId == Package->DeliveryAddressId)
					{
						Zone = *ZoneIt;
						break;
					}
				}
				if (!Zone)
				{
					++NoZone;
					Log(FString::Printf(TEXT("NOZONE %s addr=%s"), *Package->GetName(), *Package->DeliveryAddressId.ToString()));
					continue;
				}
				if (ADeliveryTruck* Truck = Package->StoredInTruck)
				{
					Truck->RemovePackageFromCargo(Package);
				}
				Package->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
				PlacePackageOnFloor(Package, Zone->AcceptanceVolume->GetComponentLocation());
				++Moved;
			}
			Log(FString::Printf(TEXT("RESULT deliver_moved=%d no_zone=%d"), Moved, NoZone));
			SetStep(2);
		}
		break;

	case 2:
		if (StepTime > 6.0f)
		{
			LogRoundState(TEXT("after_delivery"));
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				FString ZoneText = TEXT("-");
				for (TActorIterator<ADeliveryDropoffZone> ZoneIt(GetWorld()); ZoneIt; ++ZoneIt)
				{
					if (ZoneIt->DeliveryAddressId == It->DeliveryAddressId)
					{
						ZoneText = FString::Printf(TEXT("%s vol=%s ext=%s"), *ZoneIt->PlateLabel.ToString(),
							*Vec(ZoneIt->AcceptanceVolume->GetComponentLocation()), *Vec(ZoneIt->AcceptanceVolume->GetScaledBoxExtent()));
						break;
					}
				}
				Log(FString::Printf(TEXT("DELIVERY %s addr=%s required=%d delivered=%d lost=%d damaged=%d sim=%d at=%s v=%.0f zone=%s"),
					*It->GetName(), *It->DeliveryAddressId.ToString(), It->bRequiredForRound ? 1 : 0, It->bIsDelivered ? 1 : 0,
					It->bIsLost ? 1 : 0, It->bIsDamaged ? 1 : 0, It->PackageMesh->IsSimulatingPhysics() ? 1 : 0,
					*Vec(It->GetActorLocation()), It->PackageMesh->GetPhysicsLinearVelocity().Size(), *ZoneText));
			}
			AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
			const bool bEnded = GameState && GameState->TryEndDeliveryRound();
			Log(FString::Printf(TEXT("RESULT round_end=%d"), bEnded ? 1 : 0));
			SetStep(3);
		}
		break;

	case 3:
		if (StepTime > 4.0f)
		{
			LogRoundState(TEXT("resolved"));
			AWeirdPackageGameMode* GameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>();
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (GameMode && It->Get())
				{
					GameMode->RegisterReturnToWarehouseVote(It->Get());
				}
			}
			Log(TEXT("SRV voted to return"));
			SetStep(4);
		}
		break;

	case 4:
		if (StepTime > 30.0f)
		{
			Log(TEXT("FAIL return travel did not happen"));
			LogRoundState(TEXT("stuck"));
			FPlatformMisc::RequestExit(false);
			bActive = false;
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Delivery map, client: does the pawn land on a floor, is the world identical, do the results replicate.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickClientDelivery(float DeltaTime)
{
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	if (Me)
	{
		if (ArrivalZ == 0.0f)
		{
			ArrivalZ = Me->GetActorLocation().Z;
			Log(FString::Printf(TEXT("CLI first pawn at %s after %.2fs"), *Vec(Me->GetActorLocation()), WorldTime));
		}
		MinPawnZ = FMath::Min(MinPawnZ, Me->GetActorLocation().Z);
		if (!bReportedFall && Me->GetActorLocation().Z < ArrivalZ - 400.0f)
		{
			bReportedFall = true;
			Log(FString::Printf(TEXT("FAIL CLI pawn fell from z=%.0f to %.0f"), ArrivalZ, Me->GetActorLocation().Z));
		}
	}
	if (SampleTimer >= 0.5f && WorldTime < 15.0f)
	{
		SampleTimer = 0.0f;
		int32 Modules = 0;
		for (TActorIterator<AVillaModule> It(GetWorld()); It; ++It) { ++Modules; }
		int32 Packages = 0, Stored = 0, BelowWorld = 0;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			++Packages;
			Stored += It->IsStoredInCargo() ? 1 : 0;
			BelowWorld += It->GetActorLocation().Z < -2000.0f ? 1 : 0;
		}
		bool bFloor = false;
		if (Me)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestFloorCheck), false, Me);
			bFloor = GetWorld()->LineTraceSingleByChannel(Hit, Me->GetActorLocation(), Me->GetActorLocation() - FVector(0.0f, 0.0f, 300.0f), ECC_Visibility, Params);
		}
		Log(FString::Printf(TEXT("CLI_ARRIVE pawn=%s floor=%d vz=%.0f modules=%d packages=%d stored=%d below_world=%d"),
			Me ? *Vec(Me->GetActorLocation()) : TEXT("-"), bFloor ? 1 : 0, Me ? Me->GetVelocity().Z : 0.0f, Modules, Packages, Stored, BelowWorld));
	}

	switch (Step)
	{
	case 0:
		if (StepTime > 8.0f)
		{
			LogWorldFingerprint();
			LogRoundState(TEXT("arrival"));
			Log(FString::Printf(TEXT("RESULT cli_arrival fell=%d min_z=%.0f arrival_z=%.0f"), bReportedFall ? 1 : 0, MinPawnZ, ArrivalZ));
			SetStep(1);
		}
		break;
	case 1:
		if (StepTime > 9.0f)
		{
			LogWorldFingerprint();
			LogRoundState(TEXT("after_delivery"));
			SetStep(2);
		}
		break;
	case 2:
		if (StepTime > 5.0f)
		{
			LogRoundState(TEXT("resolved"));
			SetStep(3);
		}
		break;
	default:
		break;
	}
}
