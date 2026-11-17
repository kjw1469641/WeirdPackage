// Copyright Epic Games, Inc. All Rights Reserved.

#include "NeighborhoodGenerator.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Gameplay/Villa/VillaEntrancePortal.h"
#include "WeirdPackage/Gameplay/GuardDog.h"
#include "YardHazard.h"
#include "ShiftingHouseNumberHazard.h"
#include "MimicParcelBoxHazard.h"
#include "FaultyGateHazard.h"
#include "MotionLightHazard.h"
#include "GardenOrnamentHazard.h"
#include "DownpourHazard.h"
#include "HedgeMazeHazard.h"
#include "HiddenTrapHazard.h"
#include "RobotMowerHazard.h"
#include "ElectricFenceHazard.h"
#include "WeirdPackage/Gameplay/Villa/VillaLayoutGenerator.h"
#include "EngineUtils.h"

namespace
{
	/** Keeps the neighbourhood stream independent from other generators seeded by the same round seed. */
	constexpr uint32 NeighborhoodSeedSalt = 0x4E42484Fu;

	/** Road slabs sit this far above the ground plane so they never z-fight with it. */
	constexpr float RoadSurfaceLift = 2.0f;
	constexpr float RoadSlabThickness = 20.0f;
	constexpr float BollardDiameter = 20.0f;
	constexpr float BollardHeight = 100.0f;

	constexpr float FenceThickness = 15.0f;
	constexpr float GatePostSize = 25.0f;
	/** Gate posts and the number board above the gate clear a walking player. */
	constexpr float GatePostHeight = 260.0f;
	constexpr float GateBoardHeight = 45.0f;
	constexpr float PorchDepth = 200.0f;
	constexpr float PorchWidth = 300.0f;
	constexpr float PorchHeight = 15.0f;
	constexpr float PathWidth = 150.0f;
	constexpr float DoorWidth = 120.0f;
	constexpr float DoorHeight = 220.0f;
	constexpr float RoofOverhang = 40.0f;
	constexpr float RoofThickness = 40.0f;
	/** Villa entrance canopy and the portal door height (its door mesh is centred on the actor). */
	constexpr float CanopyDepth = 250.0f;
	constexpr float CanopyWidth = 360.0f;
	constexpr float CanopyHeight = 300.0f;
	constexpr float PortalCenterHeight = 110.0f;

	FText MakeHouseLabel(int32 HouseNumber)
	{
		return FText::Format(NSLOCTEXT("DeliveryAddress", "GeneratedHouseNumber", "{0}번지"), FText::AsNumber(HouseNumber));
	}

	/** Adds a box instance given in a lot-local frame (centre and full size in cm). */
	void AddBox(UInstancedStaticMeshComponent* Mesh, const FTransform& Frame, const FVector& Center, const FVector& Size)
	{
		Mesh->AddInstance(FTransform(FRotator::ZeroRotator, Center, Size / 100.0f) * Frame);
	}

	int32 CountConnections(uint8 Connections)
	{
		return FMath::CountBits(static_cast<uint64>(Connections));
	}
}

ANeighborhoodGenerator::ANeighborhoodGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	GeneratorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("GeneratorRoot"));
	SetRootComponent(GeneratorRoot);

	auto MakeBlockout = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Mesh->SetupAttachment(GeneratorRoot);
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		return Mesh;
	};
	RoadMesh = MakeBlockout(TEXT("RoadMesh"));
	AlleyMesh = MakeBlockout(TEXT("AlleyMesh"));
	BollardMesh = MakeBlockout(TEXT("BollardMesh"));
	HouseWallMesh = MakeBlockout(TEXT("HouseWallMesh"));
	HouseRoofMesh = MakeBlockout(TEXT("HouseRoofMesh"));
	HouseDoorMesh = MakeBlockout(TEXT("HouseDoorMesh"));
	FenceMesh = MakeBlockout(TEXT("FenceMesh"));
	PathMesh = MakeBlockout(TEXT("PathMesh"));
	YardMesh = MakeBlockout(TEXT("YardMesh"));
	VillaWallMesh = MakeBlockout(TEXT("VillaWallMesh"));
	AddressPlateMesh = MakeBlockout(TEXT("AddressPlateMesh"));
	AddressPlateFrameMesh = MakeBlockout(TEXT("AddressPlateFrameMesh"));
	AddressPlateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AddressPlateFrameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	YardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HouseDoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DropoffZoneClass = ADeliveryDropoffZone::StaticClass();
	VillaPortalClass = AVillaEntrancePortal::StaticClass();
	static ConstructorHelpers::FClassFinder<AGuardDog> GuardDogClassFinder(TEXT("/Game/testBP/BP_GuardDog"));
	TSubclassOf<AYardHazard> GuardDogClass = AGuardDog::StaticClass();
	if (GuardDogClassFinder.Succeeded())
	{
		GuardDogClass = GuardDogClassFinder.Class;
	}
	HazardClasses.Add(EYardHazardType::GuardDog, GuardDogClass);
	// No visuals of its own (it changes the gate plate), so the C++ class is used directly.
	HazardClasses.Add(EYardHazardType::ShiftingHouseNumber, AShiftingHouseNumberHazard::StaticClass());
	// Blockout box built in C++; a BP child can replace the look later.
	HazardClasses.Add(EYardHazardType::MimicParcelBox, AMimicParcelBoxHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::FaultyGate, AFaultyGateHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::MotionLight, AMotionLightHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::GardenOrnament, AGardenOrnamentHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::Downpour, ADownpourHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::HedgeMaze, AHedgeMazeHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::HiddenTrap, AHiddenTrapHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::RobotMower, ARobotMowerHazard::StaticClass());
	HazardClasses.Add(EYardHazardType::ElectricFence, AElectricFenceHazard::StaticClass());
	static ConstructorHelpers::FClassFinder<AVillaEntrancePortal> PortalClassFinder(TEXT("/Game/Villa/BP_VillaEntrancePortal"));
	if (PortalClassFinder.Succeeded())
	{
		VillaPortalClass = PortalClassFinder.Class;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		for (UInstancedStaticMeshComponent* Mesh : {RoadMesh, AlleyMesh, HouseWallMesh, HouseRoofMesh, HouseDoorMesh, FenceMesh, PathMesh, YardMesh, VillaWallMesh,
			AddressPlateMesh, AddressPlateFrameMesh})
		{
			Mesh->SetStaticMesh(CubeMesh.Object);
		}
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		BollardMesh->SetStaticMesh(CylinderMesh.Object);
	}
}

void ANeighborhoodGenerator::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && bGenerateOnBeginPlay)
	{
		int32 Seed = GenerationSeed;
		UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
		if (bUseRoundSeed && PackageGameInstance)
		{
			Seed = static_cast<int32>(HashCombine(static_cast<uint32>(PackageGameInstance->GetOrCreateRoundWorldSeed()), NeighborhoodSeedSalt));
		}
		GenerateNeighborhood(Seed);
	}
	else if (!HasAuthority())
	{
		if (!RoadCells.IsEmpty())
		{
			RebuildRoadMeshes();
		}
		if (!Houses.IsEmpty())
		{
			RebuildHouseMeshes();
		}
	}
}

void ANeighborhoodGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		ClearHouseDropoffZones();
		ClearVillaPortals();
		ClearYardHazards();
	}
	Super::EndPlay(EndPlayReason);
}

FIntPoint ANeighborhoodGenerator::DirectionOffset(int32 Direction)
{
	switch (((Direction % 4) + 4) % 4)
	{
	case 0: return FIntPoint(1, 0);
	case 1: return FIntPoint(0, 1);
	case 2: return FIntPoint(-1, 0);
	default: return FIntPoint(0, -1);
	}
}

FVector ANeighborhoodGenerator::GetCellWorldLocation(FIntPoint Cell) const
{
	return GetActorTransform().TransformPosition(FVector(Cell.X * CellSize, Cell.Y * CellSize, 0.0f));
}

bool ANeighborhoodGenerator::GenerateNeighborhood(int32 Seed)
{
	if (!HasAuthority())
	{
		return false;
	}

	GenerationSeed = Seed;
	int32 MinRoadCells = FallbackMinRoadCells;
	int32 MaxRoadCells = FallbackMaxRoadCells;
	float AlleyChance = FallbackAlleyChance;
	int32 MinHouses = FallbackMinHouseCount;
	int32 MaxHouses = FallbackMaxHouseCount;
	VillaFloors = FallbackVillaFloors;
	int32 MinHazards = FallbackMinYardHazards;
	int32 MaxHazards = FallbackMaxYardHazards;
	int32 MaxHazardsPerHouse = FallbackMaxHazardsPerHouse;
	HazardLevel = FMath::Clamp(FallbackHazardLevel, 1, 3);
	TArray<FYardHazardWeight> HazardWeights;
	for (const TPair<EYardHazardType, TSubclassOf<AYardHazard>>& HazardClass : HazardClasses)
	{
		FYardHazardWeight& Weight = HazardWeights.AddDefaulted_GetRef();
		Weight.Hazard = HazardClass.Key;
		Weight.Weight = 1.0f;
	}
	const UWorld* World = GetWorld();
	const AWeirdPackageGameMode* DeliveryGameMode = World ? World->GetAuthGameMode<AWeirdPackageGameMode>() : nullptr;
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	FDeliveryWorldBand ResolvedBand;
	if (const FDeliveryWorldBand* Band = DeliveryGameMode && DeliveryGameMode->RoundDefinition
		&& DeliveryGameMode->RoundDefinition->ResolveWorldBand(PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1, ResolvedBand)
		? &ResolvedBand
		: nullptr)
	{
		MinRoadCells = Band->MinimumRoadCells;
		MaxRoadCells = Band->MaximumRoadCells;
		AlleyChance = Band->AlleyChance;
		MinHouses = Band->MinimumHouseCount;
		MaxHouses = Band->MaximumHouseCount;
		VillaFloors = FMath::Max(1, Band->MaximumVillaFloors);
		MinHazards = Band->MinimumYardHazards;
		MaxHazards = Band->MaximumYardHazards;
		MaxHazardsPerHouse = Band->MaximumHazardsPerHouse;
		HazardWeights = Band->HazardWeights;
		HazardLevel = FMath::Clamp(Band->HazardLevel, 1, 3);
	}

	FRandomStream RandomStream(Seed);
	// The start plaza counts as one cell; the band's road cells come after it.
	const int32 TargetRoadCells = 1 + RandomStream.RandRange(FMath::Max(1, MinRoadCells), FMath::Max(MinRoadCells, MaxRoadCells));
	BuildRoadPlan(RandomStream, TargetRoadCells, AlleyChance);
	CollectLotSlots();
	// The warehouse already fixed this round's house count when it printed the house addresses.
	const int32 HouseCount = PackageGameInstance && PackageGameInstance->GetRoundHouseCount() != INDEX_NONE
		? PackageGameInstance->GetRoundHouseCount()
		: RandomStream.RandRange(FMath::Max(0, MinHouses), FMath::Max(MinHouses, MaxHouses));
	PlaceVillaLot(RandomStream);
	PlaceHouses(RandomStream, HouseCount);
	const int32 HazardCount = RandomStream.RandRange(FMath::Max(0, MinHazards), FMath::Max(MinHazards, MaxHazards));
	PlaceHazards(RandomStream, HazardCount, FMath::Max(1, MaxHazardsPerHouse), HazardWeights);
	if (!DebugForcedHazards.IsEmpty() && !Houses.IsEmpty())
	{
		// Test aid: exactly the listed hazards, dealt to houses with orders first, one type per house in turn.
		TArray<int32> HouseOrder;
		for (int32 Index = 0; Index < Houses.Num(); ++Index)
		{
			Houses[Index].Hazards.Reset();
			if (!Houses[Index].DeliveryAddressId.IsNone())
			{
				HouseOrder.Add(Index);
			}
		}
		for (int32 Index = 0; Index < Houses.Num(); ++Index)
		{
			HouseOrder.AddUnique(Index);
		}
		int32 Slot = 0;
		for (const EYardHazardType ForcedHazard : DebugForcedHazards)
		{
			if (HazardClasses.FindRef(ForcedHazard))
			{
				Houses[HouseOrder[Slot++ % HouseOrder.Num()]].Hazards.AddUnique(ForcedHazard);
			}
		}
	}
	if (UWeirdPackageGameInstance* RecordingGameInstance = HasAuthority() ? GetGameInstance<UWeirdPackageGameInstance>() : nullptr)
	{
		TArray<FName> PlacedKinds;
		for (const FNeighborhoodHouse& House : Houses)
		{
			for (const EYardHazardType Hazard : House.Hazards)
			{
				PlacedKinds.AddUnique(FName(*StaticEnum<EYardHazardType>()->GetNameStringByValue(static_cast<int64>(Hazard))));
			}
		}
		RecordingGameInstance->RecordRoundHazards(TEXT("Yard"), PlacedKinds);
	}
	RebuildRoadMeshes();
	RebuildHouseMeshes();
	SpawnHouseDropoffZones();
	SpawnVillaPortals();
	SpawnYardHazards();
	ForceNetUpdate();

	int32 AlleyCells = 0;
	int32 Junctions = 0;
	int32 DeadEnds = 0;
	for (int32 Index = 1; Index < RoadCells.Num(); ++Index)
	{
		const int32 ConnectionCount = CountConnections(RoadCells[Index].Connections);
		AlleyCells += RoadCells[Index].bAlley ? 1 : 0;
		Junctions += ConnectionCount >= 3 ? 1 : 0;
		DeadEnds += ConnectionCount == 1 ? 1 : 0;
	}
	int32 AddressedHouses = 0;
	int32 PlacedHazards = 0;
	for (const FNeighborhoodHouse& House : Houses)
	{
		AddressedHouses += House.DeliveryAddressId.IsNone() ? 0 : 1;
		PlacedHazards += House.Hazards.Num();
	}
	UE_LOG(LogTemp, Display, TEXT("Neighborhood generated: Seed=%d RoadCells=%d/%d Alleys=%d Junctions=%d DeadEnds=%d LotSlots=%d Houses=%d/%d Addressed=%d Villa=%s VillaNumber=%d Portals=%d Hazards=%d/%d Spawned=%d"),
		Seed, RoadCells.Num(), TargetRoadCells, AlleyCells, Junctions, DeadEnds, LotSlots.Num(), Houses.Num(), HouseCount, AddressedHouses,
		bHasVillaLot ? *VillaLot.Cell.ToString() : TEXT("none"), VillaNumber, SpawnedPortals.Num(), PlacedHazards, HazardCount, SpawnedHazards.Num());
	return true;
}

void ANeighborhoodGenerator::PreviewInEditor()
{
	GenerateNeighborhood(GenerationSeed);
}

void ANeighborhoodGenerator::BuildRoadPlan(FRandomStream& RandomStream, int32 TargetRoadCells, float AlleyChance)
{
	RoadCells.Reset();
	TMap<FIntPoint, int32> CellIndices;

	auto AddCell = [this, &CellIndices](FIntPoint Cell, bool bAlley)
	{
		FNeighborhoodRoadCell NewCell;
		NewCell.Cell = Cell;
		NewCell.bAlley = bAlley;
		const int32 Index = RoadCells.Add(NewCell);
		CellIndices.Add(Cell, Index);
		return Index;
	};
	auto Connect = [this](int32 FromIndex, int32 ToIndex, int32 Direction)
	{
		RoadCells[FromIndex].Connections |= static_cast<uint8>(1 << Direction);
		RoadCells[ToIndex].Connections |= static_cast<uint8>(1 << ((Direction + 2) % 4));
	};
	// A new road cell may only touch the cell it grows from. Roads therefore never run side by side,
	// the plan stays a tree, and every road keeps free cells beside it for lots.
	auto CanPlace = [this, &CellIndices](FIntPoint Next, FIntPoint From)
	{
		if (CellIndices.Contains(Next) || FMath::Abs(Next.X) > MaxGridRadius || FMath::Abs(Next.Y) > MaxGridRadius)
		{
			return false;
		}
		for (int32 Direction = 0; Direction < 4; ++Direction)
		{
			const FIntPoint Neighbor = Next + DirectionOffset(Direction);
			if (Neighbor != From && CellIndices.Contains(Neighbor))
			{
				return false;
			}
		}
		return true;
	};

	struct FPendingSideRoad
	{
		int32 FromIndex = INDEX_NONE;
		int32 Direction = 0;
		int32 Length = 1;
		bool bAlley = false;
	};
	TArray<FPendingSideRoad> SideRoads;

	// Main road: leaves the start plaza along +X, then wanders with occasional turns.
	const int32 StartIndex = AddCell(FIntPoint::ZeroValue, false);
	const int32 MainRoadCells = FMath::Clamp(FMath::RoundToInt(TargetRoadCells * MainRoadShare), 2, TargetRoadCells);
	int32 CurrentIndex = StartIndex;
	int32 Heading = 0;
	while (RoadCells.Num() < MainRoadCells)
	{
		TArray<int32, TInlineAllocator<3>> Choices;
		if (CurrentIndex != StartIndex && RandomStream.FRand() < TurnChance)
		{
			const int32 Turn = RandomStream.FRand() < 0.5f ? 1 : 3;
			Choices = {(Heading + Turn) % 4, Heading, (Heading + 4 - Turn) % 4};
		}
		else
		{
			Choices = {Heading, (Heading + 1) % 4, (Heading + 3) % 4};
		}

		bool bPlaced = false;
		for (const int32 Direction : Choices)
		{
			// The truck drives straight out of the plaza.
			if (CurrentIndex == StartIndex && Direction != 0)
			{
				continue;
			}
			const FIntPoint From = RoadCells[CurrentIndex].Cell;
			const FIntPoint Next = From + DirectionOffset(Direction);
			if (!CanPlace(Next, From))
			{
				continue;
			}
			const int32 NewIndex = AddCell(Next, false);
			Connect(CurrentIndex, NewIndex, Direction);
			CurrentIndex = NewIndex;
			Heading = Direction;
			bPlaced = true;
			break;
		}
		if (!bPlaced)
		{
			break;
		}

		for (const int32 Side : {(Heading + 1) % 4, (Heading + 3) % 4})
		{
			if (RandomStream.FRand() < SideRoadChance * 0.5f)
			{
				const bool bAlley = RandomStream.FRand() < AlleyChance;
				SideRoads.Add({CurrentIndex, Side, RandomStream.RandRange(1, bAlley ? MaxAlleyLength : MaxSideRoadLength), bAlley});
			}
		}
	}

	// Side roads and alleys run straight and end in a dead end where a house can sit.
	for (const FPendingSideRoad& SideRoad : SideRoads)
	{
		int32 FromIndex = SideRoad.FromIndex;
		for (int32 Step = 0; Step < SideRoad.Length && RoadCells.Num() < TargetRoadCells; ++Step)
		{
			const FIntPoint From = RoadCells[FromIndex].Cell;
			const FIntPoint Next = From + DirectionOffset(SideRoad.Direction);
			if (!CanPlace(Next, From))
			{
				break;
			}
			const int32 NewIndex = AddCell(Next, SideRoad.bAlley);
			Connect(FromIndex, NewIndex, SideRoad.Direction);
			FromIndex = NewIndex;
		}
	}
}

void ANeighborhoodGenerator::CollectLotSlots()
{
	LotSlots.Reset();
	TSet<FIntPoint> RoadSet;
	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		RoadSet.Add(Road.Cell);
	}

	TSet<FIntPoint> TakenLots;
	for (int32 RoadIndex = 0; RoadIndex < RoadCells.Num(); ++RoadIndex)
	{
		const FNeighborhoodRoadCell& Road = RoadCells[RoadIndex];
		for (int32 Direction = 0; Direction < 4; ++Direction)
		{
			// Behind the start plaza is the depot side; no lot there.
			if (RoadIndex == 0 && Direction == 2)
			{
				continue;
			}
			const FIntPoint LotCell = Road.Cell + DirectionOffset(Direction);
			if ((Road.Connections & (1 << Direction)) || RoadSet.Contains(LotCell) || TakenLots.Contains(LotCell))
			{
				continue;
			}

			FNeighborhoodLotSlot& Slot = LotSlots.AddDefaulted_GetRef();
			Slot.Cell = LotCell;
			Slot.FacingDirection = (Direction + 2) % 4;
			Slot.bOnAlley = Road.bAlley;
			// A dead end's only connection is behind it, so the lot straight ahead closes the road.
			Slot.bAtDeadEnd = RoadIndex != 0
				&& CountConnections(Road.Connections) == 1
				&& (Road.Connections & (1 << ((Direction + 2) % 4)));
			TakenLots.Add(LotCell);
		}
	}
}

void ANeighborhoodGenerator::PlaceVillaLot(FRandomStream& RandomStream)
{
	bHasVillaLot = false;
	VillaLot = FNeighborhoodLotSlot();
	if (!bPlaceVilla)
	{
		return;
	}

	// The villa stands on a truck-reachable road, away from the plaza; dead ends are kept for houses.
	TArray<const FNeighborhoodLotSlot*> Preferred;
	TArray<const FNeighborhoodLotSlot*> OnRoad;
	TArray<const FNeighborhoodLotSlot*> Any;
	for (const FNeighborhoodLotSlot& Lot : LotSlots)
	{
		if (Lot.Cell + DirectionOffset(Lot.FacingDirection) == FIntPoint::ZeroValue)
		{
			continue;
		}
		Any.Add(&Lot);
		if (!Lot.bOnAlley)
		{
			OnRoad.Add(&Lot);
			if (!Lot.bAtDeadEnd)
			{
				Preferred.Add(&Lot);
			}
		}
	}
	const TArray<const FNeighborhoodLotSlot*>& Pool = !Preferred.IsEmpty() ? Preferred : (!OnRoad.IsEmpty() ? OnRoad : Any);
	if (Pool.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("Neighborhood: no lot left for the villa."));
		return;
	}
	VillaLot = *Pool[RandomStream.RandRange(0, Pool.Num() - 1)];
	bHasVillaLot = true;
}

void ANeighborhoodGenerator::PlaceHouses(FRandomStream& RandomStream, int32 HouseCount)
{
	Houses.Reset();

	// Alley and road dead ends get houses first (that is what they lead to), then any other lot.
	// Lots beside the start plaza stay free.
	TArray<const FNeighborhoodLotSlot*> AlleyEnds;
	TArray<const FNeighborhoodLotSlot*> RoadEnds;
	TArray<const FNeighborhoodLotSlot*> OtherLots;
	for (const FNeighborhoodLotSlot& Lot : LotSlots)
	{
		if (Lot.Cell + DirectionOffset(Lot.FacingDirection) == FIntPoint::ZeroValue
			|| (bHasVillaLot && Lot.Cell == VillaLot.Cell))
		{
			continue;
		}
		(Lot.bAtDeadEnd ? (Lot.bOnAlley ? AlleyEnds : RoadEnds) : OtherLots).Add(&Lot);
	}
	auto Shuffle = [&RandomStream](TArray<const FNeighborhoodLotSlot*>& Lots)
	{
		for (int32 Index = Lots.Num() - 1; Index > 0; --Index)
		{
			Lots.Swap(Index, RandomStream.RandRange(0, Index));
		}
	};
	Shuffle(AlleyEnds);
	Shuffle(RoadEnds);
	Shuffle(OtherLots);
	TArray<const FNeighborhoodLotSlot*> Candidates = AlleyEnds;
	Candidates.Append(RoadEnds);
	Candidates.Append(OtherLots);

	// House addresses printed in the warehouse, in a stable order.
	TArray<TPair<FName, int32>> AddressedNumbers;
	TSet<int32> UsedNumbers;
	if (const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		for (const TPair<FName, int32>& House : PackageGameInstance->GetRoundHouseNumbers())
		{
			AddressedNumbers.Add(House);
			UsedNumbers.Add(House.Value);
		}
	}
	AddressedNumbers.Sort([](const TPair<FName, int32>& A, const TPair<FName, int32>& B) { return A.Value < B.Value; });

	// The villa's lot number comes from the round (it is on the package labels); otherwise pick a free one.
	VillaNumber = 0;
	if (bHasVillaLot)
	{
		const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
		VillaNumber = PackageGameInstance ? PackageGameInstance->GetRoundVillaNumber() : INDEX_NONE;
		if (VillaNumber <= 0 || UsedNumbers.Contains(VillaNumber))
		{
			TArray<int32> FreeNumbers;
			for (int32 Number = 1; Number <= UWeirdPackageGameInstance::MaxHouseNumber; ++Number)
			{
				if (!UsedNumbers.Contains(Number))
				{
					FreeNumbers.Add(Number);
				}
			}
			VillaNumber = FreeNumbers.IsEmpty() ? 0 : FreeNumbers[RandomStream.RandRange(0, FreeNumbers.Num() - 1)];
		}
		UsedNumbers.Add(VillaNumber);
	}

	const int32 WantedHouses = FMath::Max(HouseCount, AddressedNumbers.Num());
	if (Candidates.Num() < WantedHouses)
	{
		UE_LOG(LogTemp, Warning, TEXT("Neighborhood: %d houses wanted (%d with orders) but only %d lots."),
			WantedHouses, AddressedNumbers.Num(), Candidates.Num());
	}
	const int32 PlacedCount = FMath::Min(WantedHouses, Candidates.Num());
	for (int32 Index = 0; Index < PlacedCount; ++Index)
	{
		FNeighborhoodHouse& House = Houses.AddDefaulted_GetRef();
		House.Cell = Candidates[Index]->Cell;
		House.FacingDirection = Candidates[Index]->FacingDirection;
		House.bOnAlley = Candidates[Index]->bOnAlley;
	}

	// Order addresses go to random houses; every other house is a decoy with its own number.
	TArray<int32> HouseOrder;
	for (int32 Index = 0; Index < Houses.Num(); ++Index)
	{
		HouseOrder.Add(Index);
	}
	for (int32 Index = HouseOrder.Num() - 1; Index > 0; --Index)
	{
		HouseOrder.Swap(Index, RandomStream.RandRange(0, Index));
	}
	for (int32 Index = 0; Index < HouseOrder.Num(); ++Index)
	{
		FNeighborhoodHouse& House = Houses[HouseOrder[Index]];
		if (AddressedNumbers.IsValidIndex(Index))
		{
			House.DeliveryAddressId = AddressedNumbers[Index].Key;
			House.HouseNumber = AddressedNumbers[Index].Value;
		}
		else
		{
			TArray<int32> FreeNumbers;
			for (int32 Number = 1; Number <= UWeirdPackageGameInstance::MaxHouseNumber; ++Number)
			{
				if (!UsedNumbers.Contains(Number))
				{
					FreeNumbers.Add(Number);
				}
			}
			House.HouseNumber = FreeNumbers.IsEmpty() ? 0 : FreeNumbers[RandomStream.RandRange(0, FreeNumbers.Num() - 1)];
			UsedNumbers.Add(House.HouseNumber);
		}
		House.DisplayAddress = MakeHouseLabel(House.HouseNumber);
	}
}

FTransform ANeighborhoodGenerator::GetHouseLocalFrame(const FNeighborhoodHouse& House) const
{
	return GetLotLocalFrame(House.Cell, House.FacingDirection);
}

FTransform ANeighborhoodGenerator::GetLotLocalFrame(FIntPoint Cell, int32 FacingDirection) const
{
	return FTransform(
		FRotator(0.0f, FacingDirection * 90.0f, 0.0f),
		FVector(Cell.X * CellSize, Cell.Y * CellSize, 0.0f));
}

void ANeighborhoodGenerator::RebuildHouseMeshes()
{
	for (UInstancedStaticMeshComponent* Mesh : {HouseWallMesh, HouseRoofMesh, HouseDoorMesh, FenceMesh, PathMesh, YardMesh, VillaWallMesh,
		AddressPlateMesh, AddressPlateFrameMesh})
	{
		Mesh->ClearInstances();
	}
	for (UTextRenderComponent* Text : HouseNumberTexts)
	{
		if (IsValid(Text))
		{
			Text->DestroyComponent();
		}
	}
	HouseNumberTexts.Reset();
	HousePlateTexts.Reset();
	HousePlateTexts.SetNum(Houses.Num());
	HouseDoorTransforms.Reset();

	HouseWallMesh->SetMaterial(0, MakeColorMaterial(HouseWallColor));
	HouseRoofMesh->SetMaterial(0, MakeColorMaterial(HouseRoofColor));
	HouseDoorMesh->SetMaterial(0, MakeColorMaterial(HouseDoorColor));
	FenceMesh->SetMaterial(0, MakeColorMaterial(FenceColor));
	PathMesh->SetMaterial(0, MakeColorMaterial(PathColor));
	YardMesh->SetMaterial(0, MakeColorMaterial(YardColor));
	VillaWallMesh->SetMaterial(0, MakeColorMaterial(VillaWallColor));
	AddressPlateMesh->SetMaterial(0, MakeColorMaterial(AddressPlateColor));
	AddressPlateFrameMesh->SetMaterial(0, MakeColorMaterial(AddressPlateFrameColor));

	// Number plate facing lot-local +X at FrontX: white frame, blue face, white number. Numbers only, because the
	// TextRender font has no Hangul; the full "12번지" address is on the package label.
	auto AddAddressPlate = [this](const FTransform& Frame, float FrontX, float Z, const FVector2D& FaceSize, float TextSize, int32 Number)
		-> UTextRenderComponent*
	{
		constexpr float FrameBorder = 4.0f;
		AddBox(AddressPlateFrameMesh, Frame, FVector(FrontX + 1.0f, 0.0f, Z), FVector(2.0f, FaceSize.X + FrameBorder * 2.0f, FaceSize.Y + FrameBorder * 2.0f));
		AddBox(AddressPlateMesh, Frame, FVector(FrontX + 2.25f, 0.0f, Z), FVector(1.5f, FaceSize.X, FaceSize.Y));

		UTextRenderComponent* NumberText = NewObject<UTextRenderComponent>(this, NAME_None, RF_Transient);
		NumberText->SetupAttachment(GeneratorRoot);
		NumberText->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(FrontX + 3.2f, 0.0f, Z)) * Frame);
		NumberText->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
		NumberText->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
		NumberText->SetWorldSize(TextSize);
		NumberText->SetTextRenderColor(FColor(245, 245, 245));
		NumberText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NumberText->SetText(UWeirdPackageGameInstance::MakeUnitPlateText(Number));
		NumberText->RegisterComponent();
		HouseNumberTexts.Add(NumberText);
		return NumberText;
	};

	// Lot-local frame: X points at the road, Y runs along it.
	const float FenceLine = CellSize * 0.5f - FenceInset;
	const float FrontX = HouseFrontOffset;
	const float Depth = HouseSize.Y;
	const float Width = HouseSize.X;
	const float WallHeight = HouseSize.Z;
	const float HalfGate = GateWidth * 0.5f;
	for (const FNeighborhoodHouse& House : Houses)
	{
		const FTransform Frame = GetHouseLocalFrame(House);

		AddBox(YardMesh, Frame, FVector(0.0f, 0.0f, 1.0f), FVector(FenceLine * 2.0f, FenceLine * 2.0f, 2.0f));

		// Building, roof, door, porch.
		AddBox(HouseWallMesh, Frame, FVector(FrontX - Depth * 0.5f, 0.0f, WallHeight * 0.5f), FVector(Depth, Width, WallHeight));
		AddBox(HouseRoofMesh, Frame, FVector(FrontX - Depth * 0.5f, 0.0f, WallHeight + RoofThickness * 0.5f),
			FVector(Depth + RoofOverhang * 2.0f, Width + RoofOverhang * 2.0f, RoofThickness));
		AddBox(HouseDoorMesh, Frame, FVector(FrontX + 4.0f, 0.0f, PorchHeight + DoorHeight * 0.5f), FVector(8.0f, DoorWidth, DoorHeight));
		HouseDoorTransforms.Add(FTransform(FRotator::ZeroRotator, FVector(FrontX + 4.0f, 0.0f, PorchHeight + DoorHeight * 0.5f),
			FVector(8.0f, DoorWidth, DoorHeight) / 100.0f) * Frame);
		AddBox(PathMesh, Frame, FVector(FrontX + PorchDepth * 0.5f, 0.0f, PorchHeight * 0.5f), FVector(PorchDepth, PorchWidth, PorchHeight));

		// Footpath from the porch through the gate to the road edge. A hedge maze yard keeps only the part outside the gate.
		const float RoadEdge = CellSize - (House.bOnAlley ? AlleyWidth : RoadWidth) * 0.5f;
		const float PathStart = House.Hazards.Contains(EYardHazardType::HedgeMaze) ? FenceLine : FrontX + PorchDepth;
		if (RoadEdge > PathStart)
		{
			AddBox(PathMesh, Frame, FVector((PathStart + RoadEdge) * 0.5f, 0.0f, 1.5f), FVector(RoadEdge - PathStart, PathWidth, 3.0f));
		}

		// Fence: back, both sides, and the front split by the gate.
		const float FenceZ = FenceHeight * 0.5f;
		AddBox(FenceMesh, Frame, FVector(-FenceLine, 0.0f, FenceZ), FVector(FenceThickness, FenceLine * 2.0f, FenceHeight));
		AddBox(FenceMesh, Frame, FVector(0.0f, FenceLine, FenceZ), FVector(FenceLine * 2.0f, FenceThickness, FenceHeight));
		AddBox(FenceMesh, Frame, FVector(0.0f, -FenceLine, FenceZ), FVector(FenceLine * 2.0f, FenceThickness, FenceHeight));
		const float FrontPieceLength = FenceLine - HalfGate - GatePostSize;
		if (FrontPieceLength > 0.0f)
		{
			for (const float Side : {1.0f, -1.0f})
			{
				AddBox(FenceMesh, Frame, FVector(FenceLine, Side * (HalfGate + GatePostSize + FrontPieceLength * 0.5f), FenceZ),
					FVector(FenceThickness, FrontPieceLength, FenceHeight));
			}
		}
		for (const float Side : {1.0f, -1.0f})
		{
			AddBox(FenceMesh, Frame, FVector(FenceLine, Side * (HalfGate + GatePostSize * 0.5f), GatePostHeight * 0.5f),
				FVector(GatePostSize, GatePostSize, GatePostHeight));
		}
		const float BoardZ = GatePostHeight - GateBoardHeight * 0.5f;
		AddBox(FenceMesh, Frame, FVector(FenceLine, 0.0f, BoardZ), FVector(8.0f, GateWidth, GateBoardHeight));

		// House number plate on the gate board, readable from the road.
		const int32 HouseIndex = static_cast<int32>(&House - Houses.GetData());
		const int32* OverrideNumber = HousePlateNumberOverrides.Find(HouseIndex);
		HousePlateTexts[HouseIndex] = AddAddressPlate(Frame, FenceLine + 4.0f, BoardZ, FVector2D(64.0f, 34.0f), 26.0f,
			OverrideNumber ? *OverrideNumber : House.HouseNumber);
	}

	const TSet<int32> DoorsToHide = HiddenHouseDoors;
	for (const int32 HiddenDoor : DoorsToHide)
	{
		SetHouseDoorHidden(HiddenDoor, true);
	}

	// Villa exterior: a taller block with an entrance canopy. Its door is the exterior portal actor.
	if (bHasVillaLot)
	{
		const FTransform Frame = GetLotLocalFrame(VillaLot.Cell, VillaLot.FacingDirection);
		const float VillaHeight = FMath::Max(1, VillaFloors) * VillaFloorHeight + 60.0f;
		const float VillaCenterX = VillaFrontOffset - VillaSize.Y * 0.5f;
		AddBox(VillaWallMesh, Frame, FVector(VillaCenterX, 0.0f, VillaHeight * 0.5f), FVector(VillaSize.Y, VillaSize.X, VillaHeight));
		AddBox(HouseRoofMesh, Frame, FVector(VillaCenterX, 0.0f, VillaHeight + RoofThickness * 0.5f),
			FVector(VillaSize.Y + RoofOverhang * 2.0f, VillaSize.X + RoofOverhang * 2.0f, RoofThickness));
		AddBox(HouseRoofMesh, Frame, FVector(VillaFrontOffset + CanopyDepth * 0.5f, 0.0f, CanopyHeight),
			FVector(CanopyDepth, CanopyWidth, 20.0f));
		AddBox(PathMesh, Frame, FVector(VillaFrontOffset + PorchDepth * 0.5f, 0.0f, PorchHeight * 0.5f), FVector(PorchDepth, CanopyWidth, PorchHeight));
		const float RoadEdge = CellSize - (VillaLot.bOnAlley ? AlleyWidth : RoadWidth) * 0.5f;
		const float PathStart = VillaFrontOffset + PorchDepth;
		if (RoadEdge > PathStart)
		{
			AddBox(PathMesh, Frame, FVector((PathStart + RoadEdge) * 0.5f, 0.0f, 1.5f), FVector(RoadEdge - PathStart, PathWidth * 2.0f, 3.0f));
		}

		// Lot number plate above the entrance canopy, bigger than a house gate plate.
		if (VillaNumber > 0)
		{
			AddAddressPlate(Frame, VillaFrontOffset, CanopyHeight + 90.0f, FVector2D(110.0f, 56.0f), 44.0f, VillaNumber);
		}
	}
}

void ANeighborhoodGenerator::SetHousePlateNumber(int32 HouseIndex, int32 Number)
{
	if (!Houses.IsValidIndex(HouseIndex))
	{
		return;
	}
	if (Number > 0)
	{
		HousePlateNumberOverrides.Add(HouseIndex, Number);
	}
	else
	{
		HousePlateNumberOverrides.Remove(HouseIndex);
	}
	if (HousePlateTexts.IsValidIndex(HouseIndex) && IsValid(HousePlateTexts[HouseIndex]))
	{
		HousePlateTexts[HouseIndex]->SetText(UWeirdPackageGameInstance::MakeUnitPlateText(Number > 0 ? Number : Houses[HouseIndex].HouseNumber));
	}
}

void ANeighborhoodGenerator::SetHouseDoorHidden(int32 HouseIndex, bool bDoorHidden)
{
	if (bDoorHidden)
	{
		HiddenHouseDoors.Add(HouseIndex);
	}
	else
	{
		HiddenHouseDoors.Remove(HouseIndex);
	}
	if (!HouseDoorTransforms.IsValidIndex(HouseIndex) || HouseIndex >= HouseDoorMesh->GetInstanceCount())
	{
		return;
	}
	FTransform DoorTransform = HouseDoorTransforms[HouseIndex];
	if (bDoorHidden)
	{
		DoorTransform.SetScale3D(FVector(0.001f));
	}
	HouseDoorMesh->UpdateInstanceTransform(HouseIndex, DoorTransform, false, true, true);
}

FVector ANeighborhoodGenerator::GetHousePlateLocation(int32 HouseIndex) const
{
	if (!Houses.IsValidIndex(HouseIndex))
	{
		return GetActorLocation();
	}
	// Same spot as the gate plate text in RebuildHouseMeshes.
	const float FenceLine = CellSize * 0.5f - FenceInset;
	const FVector PlateLocal(FenceLine + 7.2f, 0.0f, GatePostHeight - GateBoardHeight * 0.5f);
	return (GetHouseLocalFrame(Houses[HouseIndex]) * GetActorTransform()).TransformPosition(PlateLocal);
}

void ANeighborhoodGenerator::SpawnHouseDropoffZones()
{
	ClearHouseDropoffZones();
	UWorld* World = GetWorld();
	if (!HasAuthority() || !DropoffZoneClass || !World || !World->IsGameWorld())
	{
		return;
	}

	const FTransform ActorTransform = GetActorTransform();
	for (const FNeighborhoodHouse& House : Houses)
	{
		// Delivery zones show their address text on local +Y, so turning them -90 makes it face the road.
		const FTransform ZoneTransform = FTransform(
			FRotator(0.0f, -90.0f, 0.0f),
			FVector(HouseFrontOffset + DoorZoneDistance, 0.0f, PorchHeight + 75.0f)) * GetHouseLocalFrame(House) * ActorTransform;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADeliveryDropoffZone* Zone = World->SpawnActor<ADeliveryDropoffZone>(DropoffZoneClass, ZoneTransform, SpawnParameters))
		{
			Zone->ConfigureDeliveryAddress(House.DeliveryAddressId, House.DisplayAddress, FText::GetEmpty());
			Zone->SetAddressPlateVisible(false);
			SpawnedDropoffZones.Add(Zone);
		}
	}
}

void ANeighborhoodGenerator::PlaceHazards(FRandomStream& RandomStream, int32 HazardCount, int32 MaxPerHouse, const TArray<FYardHazardWeight>& Weights)
{
	for (FNeighborhoodHouse& House : Houses)
	{
		House.Hazards.Reset();
	}

	// Pairs that do not work in one yard: gnomes walk straight lines and the guard dog cannot path through a maze.
	auto AreCompatible = [](EYardHazardType A, EYardHazardType B)
	{
		auto IsPair = [A, B](EYardHazardType X, EYardHazardType Y) { return (A == X && B == Y) || (A == Y && B == X); };
		// The maze fills the front yard (no lawn for traps or the mower); both gates use the same fence gap.
		return !IsPair(EYardHazardType::HedgeMaze, EYardHazardType::GardenOrnament)
			&& !IsPair(EYardHazardType::HedgeMaze, EYardHazardType::GuardDog)
			&& !IsPair(EYardHazardType::HedgeMaze, EYardHazardType::HiddenTrap)
			&& !IsPair(EYardHazardType::HedgeMaze, EYardHazardType::RobotMower)
			&& !IsPair(EYardHazardType::FaultyGate, EYardHazardType::ElectricFence);
	};
	auto CanAdd = [&AreCompatible](const FNeighborhoodHouse& House, EYardHazardType Hazard)
	{
		for (const EYardHazardType Existing : House.Hazards)
		{
			if (Existing == Hazard || !AreCompatible(Existing, Hazard))
			{
				return false;
			}
		}
		return true;
	};

	// Only hazards that have an actor class can be rolled.
	TArray<FYardHazardWeight> Usable;
	for (const FYardHazardWeight& Weight : Weights)
	{
		const TSubclassOf<AYardHazard>* HazardClass = HazardClasses.Find(Weight.Hazard);
		if (Weight.Weight > 0.0f && HazardClass && *HazardClass)
		{
			Usable.Add(Weight);
		}
	}
	if (Usable.IsEmpty() || HazardCount <= 0 || Houses.IsEmpty())
	{
		return;
	}

	// Delivery and decoy houses are treated alike: a hazard in the yard must not give the delivery away.
	TArray<int32> HouseOrder;
	for (int32 Index = 0; Index < Houses.Num(); ++Index)
	{
		HouseOrder.Add(Index);
	}
	for (int32 Index = HouseOrder.Num() - 1; Index > 0; --Index)
	{
		HouseOrder.Swap(Index, RandomStream.RandRange(0, Index));
	}

	// Variety across rounds: kinds seen in the last two rounds (and kinds already picked here) weigh less.
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	TMap<EYardHazardType, int32> PickedCounts;
	auto EffectiveWeight = [&](const FYardHazardWeight& Weight)
	{
		const FName Kind(*StaticEnum<EYardHazardType>()->GetNameStringByValue(static_cast<int64>(Weight.Hazard)));
		return Weight.Weight * (PackageGameInstance
			? PackageGameInstance->GetHazardRepeatScale(TEXT("Yard"), Kind, PickedCounts.FindRef(Weight.Hazard))
			: 1.0f);
	};

	// One hazard per house per pass; later passes stack up to MaxPerHouse, never the same type twice or an incompatible pair.
	int32 Placed = 0;
	for (int32 Pass = 0; Pass < MaxPerHouse && Placed < HazardCount; ++Pass)
	{
		for (const int32 HouseIndex : HouseOrder)
		{
			if (Placed >= HazardCount)
			{
				break;
			}
			FNeighborhoodHouse& House = Houses[HouseIndex];
			float TotalWeight = 0.0f;
			for (const FYardHazardWeight& Weight : Usable)
			{
				TotalWeight += CanAdd(House, Weight.Hazard) ? EffectiveWeight(Weight) : 0.0f;
			}
			if (TotalWeight <= 0.0f)
			{
				continue;
			}
			float Roll = RandomStream.FRandRange(0.0f, TotalWeight);
			for (const FYardHazardWeight& Weight : Usable)
			{
				if (!CanAdd(House, Weight.Hazard))
				{
					continue;
				}
				Roll -= EffectiveWeight(Weight);
				if (Roll <= 0.0f)
				{
					House.Hazards.Add(Weight.Hazard);
					++PickedCounts.FindOrAdd(Weight.Hazard);
					++Placed;
					break;
				}
			}
		}
	}
}

void ANeighborhoodGenerator::SpawnYardHazards()
{
	ClearYardHazards();
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !World->IsGameWorld())
	{
		return;
	}

	const float FenceLine = CellSize * 0.5f - FenceInset;
	for (int32 HouseIndex = 0; HouseIndex < Houses.Num(); ++HouseIndex)
	{
		const FNeighborhoodHouse& House = Houses[HouseIndex];
		const FTransform YardFrame = GetHouseLocalFrame(House) * GetActorTransform();
		for (int32 HazardIndex = 0; HazardIndex < House.Hazards.Num(); ++HazardIndex)
		{
			const TSubclassOf<AYardHazard>* HazardClass = HazardClasses.Find(House.Hazards[HazardIndex]);
			if (!HazardClass || !*HazardClass)
			{
				continue;
			}
			// Front yard, beside the footpath; a second hazard takes the other side. Hazards may move themselves.
			const float Side = (HazardIndex % 2 == 0) ? 1.0f : -1.0f;
			const FVector YardLocation((HouseFrontOffset + FenceLine) * 0.5f, Side * HouseSize.X * 0.3f, 60.0f);
			const FTransform SpawnTransform(YardFrame.GetRotation(), YardFrame.TransformPosition(YardLocation));
			AYardHazard* Hazard = World->SpawnActorDeferred<AYardHazard>(
				*HazardClass, SpawnTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!Hazard)
			{
				continue;
			}
			Hazard->ConfigureForYard(this, House.Hazards[HazardIndex], HouseIndex, YardFrame, FenceLine, HouseFrontOffset,
				House.HouseNumber, House.DeliveryAddressId, HazardLevel);
			Hazard->FinishSpawning(SpawnTransform);
			SpawnedHazards.Add(Hazard);
		}
	}
}

void ANeighborhoodGenerator::ClearYardHazards()
{
	if (HasAuthority())
	{
		for (AYardHazard* Hazard : SpawnedHazards)
		{
			if (IsValid(Hazard))
			{
				Hazard->Destroy();
			}
		}
	}
	SpawnedHazards.Reset();
}

void ANeighborhoodGenerator::SpawnVillaPortals()
{
	ClearVillaPortals();
	UWorld* World = GetWorld();
	if (!bHasVillaLot || !HasAuthority() || !VillaPortalClass || !World || !World->IsGameWorld())
	{
		return;
	}
	TActorIterator<AVillaLayoutGenerator> VillaIterator(World);
	if (!VillaIterator)
	{
		UE_LOG(LogTemp, Warning, TEXT("Neighborhood: no VillaLayoutGenerator in the map; the villa door leads nowhere."));
		return;
	}

	// Exterior portals arrive on their local -X, so the door turns to put that side toward the road.
	const FTransform ExteriorTransform = FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(VillaFrontOffset + 15.0f, 0.0f, PortalCenterHeight))
		* GetLotLocalFrame(VillaLot.Cell, VillaLot.FacingDirection) * GetActorTransform();
	// The villa's root entrance sits at the generator origin and the interior runs along its +X.
	const FTransform InteriorTransform = FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, PortalCenterHeight)) * (*VillaIterator)->GetActorTransform();

	AVillaEntrancePortal* Exterior = World->SpawnActorDeferred<AVillaEntrancePortal>(
		VillaPortalClass, ExteriorTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	AVillaEntrancePortal* Interior = World->SpawnActorDeferred<AVillaEntrancePortal>(
		VillaPortalClass, InteriorTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Exterior || !Interior)
	{
		UE_LOG(LogTemp, Error, TEXT("Neighborhood: could not spawn the villa door portals."));
		for (AVillaEntrancePortal* Portal : {Exterior, Interior})
		{
			if (Portal)
			{
				Portal->Destroy();
			}
		}
		return;
	}
	Exterior->bInteriorSide = false;
	Interior->bInteriorSide = true;
	Exterior->PairedPortal = Interior;
	Interior->PairedPortal = Exterior;
	Exterior->FinishSpawning(ExteriorTransform);
	Interior->FinishSpawning(InteriorTransform);
	SpawnedPortals.Add(Exterior);
	SpawnedPortals.Add(Interior);
}

void ANeighborhoodGenerator::ClearVillaPortals()
{
	if (HasAuthority())
	{
		for (AVillaEntrancePortal* Portal : SpawnedPortals)
		{
			if (IsValid(Portal))
			{
				Portal->Destroy();
			}
		}
	}
	SpawnedPortals.Reset();
}

void ANeighborhoodGenerator::ClearHouseDropoffZones()
{
	if (HasAuthority())
	{
		for (ADeliveryDropoffZone* Zone : SpawnedDropoffZones)
		{
			if (IsValid(Zone))
			{
				Zone->Destroy();
			}
		}
	}
	SpawnedDropoffZones.Reset();
}

UMaterialInterface* ANeighborhoodGenerator::MakeColorMaterial(const FLinearColor& Color)
{
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMaterial)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	return Material;
}

void ANeighborhoodGenerator::RebuildRoadMeshes()
{
	RoadMesh->ClearInstances();
	AlleyMesh->ClearInstances();
	BollardMesh->ClearInstances();
	RoadMesh->SetMaterial(0, MakeColorMaterial(RoadColor));
	AlleyMesh->SetMaterial(0, MakeColorMaterial(AlleyColor));

	TMap<FIntPoint, const FNeighborhoodRoadCell*> CellLookup;
	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		CellLookup.Add(Road.Cell, &Road);
	}

	auto AddSlab = [](UInstancedStaticMeshComponent* Mesh, const FVector2D& Center, const FVector2D& Size)
	{
		Mesh->AddInstance(FTransform(
			FRotator::ZeroRotator,
			FVector(Center.X, Center.Y, RoadSurfaceLift - RoadSlabThickness * 0.5f),
			FVector(Size.X / 100.0f, Size.Y / 100.0f, RoadSlabThickness / 100.0f)));
	};

	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		const float Width = Road.bAlley ? AlleyWidth : RoadWidth;
		const FVector2D Center(Road.Cell.X * CellSize, Road.Cell.Y * CellSize);
		AddSlab(Road.bAlley ? AlleyMesh : RoadMesh, Center, FVector2D(Width, Width));

		for (int32 Direction = 0; Direction < 4; ++Direction)
		{
			if (!(Road.Connections & (1 << Direction)))
			{
				continue;
			}
			const FIntPoint Offset = DirectionOffset(Direction);
			const FNeighborhoodRoadCell* const* Neighbor = CellLookup.Find(Road.Cell + Offset);
			const bool bNeighborAlley = Neighbor && (*Neighbor)->bAlley;
			// Each cell paves half of every connection, narrowing to the alley width where one meets an alley.
			const float ArmWidth = (Road.bAlley || bNeighborAlley) ? AlleyWidth : RoadWidth;
			const float ArmLength = CellSize * 0.5f - Width * 0.5f;
			if (ArmLength > KINDA_SMALL_NUMBER)
			{
				const FVector2D Axis(Offset.X, Offset.Y);
				const FVector2D ArmCenter = Center + Axis * (Width * 0.5f + ArmLength * 0.5f);
				const FVector2D ArmSize = Offset.X != 0 ? FVector2D(ArmLength, ArmWidth) : FVector2D(ArmWidth, ArmLength);
				AddSlab((Road.bAlley || bNeighborAlley) ? AlleyMesh : RoadMesh, ArmCenter, ArmSize);
			}

			// Bollards across an alley mouth: players pass between them, the truck does not.
			if (!Road.bAlley && bNeighborAlley)
			{
				const FVector2D Axis(Offset.X, Offset.Y);
				const FVector2D Across(-Axis.Y, Axis.X);
				const FVector2D Mouth = Center + Axis * (CellSize * 0.5f);
				for (const float Lateral : {-AlleyWidth * 0.5f + 35.0f, 0.0f, AlleyWidth * 0.5f - 35.0f})
				{
					const FVector2D Post = Mouth + Across * Lateral;
					BollardMesh->AddInstance(FTransform(
						FRotator::ZeroRotator,
						FVector(Post.X, Post.Y, RoadSurfaceLift + BollardHeight * 0.5f),
						FVector(BollardDiameter / 100.0f, BollardDiameter / 100.0f, BollardHeight / 100.0f)));
				}
			}
		}
	}
}

void ANeighborhoodGenerator::OnRep_RoadCells()
{
	RebuildRoadMeshes();
}

void ANeighborhoodGenerator::OnRep_Houses()
{
	RebuildHouseMeshes();
}

void ANeighborhoodGenerator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANeighborhoodGenerator, GenerationSeed);
	DOREPLIFETIME(ANeighborhoodGenerator, RoadCells);
	DOREPLIFETIME(ANeighborhoodGenerator, Houses);
	DOREPLIFETIME(ANeighborhoodGenerator, bHasVillaLot);
	DOREPLIFETIME(ANeighborhoodGenerator, VillaLot);
	DOREPLIFETIME(ANeighborhoodGenerator, VillaFloors);
	DOREPLIFETIME(ANeighborhoodGenerator, VillaNumber);
}
