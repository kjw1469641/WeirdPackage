// Copyright Epic Games, Inc. All Rights Reserved.

#include "NeighborhoodGenerator.h"

#include "Async/ParallelFor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "GrassInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "StaticMeshResources.h"
#include "Tasks/Task.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Gameplay/Villa/VillaEntrancePortal.h"
#include "WeirdPackage/Gameplay/GuardDog.h"
#include "YardHazard.h"
#include "ShiftingHouseNumberHazard.h"
#include "MimicParcelBoxHazard.h"
#include "YardGate.h"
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
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif

namespace
{
	/** Keeps the neighbourhood stream independent from other generators seeded by the same round seed. */
	constexpr uint32 NeighborhoodSeedSalt = 0x4E42484Fu;

	/** Road slabs sit this far above the ground plane so they never z-fight with it. */
	constexpr float RoadSurfaceLift = 2.0f;
	constexpr float RoadSlabThickness = 20.0f;
	constexpr float BollardDiameter = 20.0f;
	constexpr float BollardHeight = 100.0f;

	/** Half size of the villa interior round its generator: the map's "VillaInterior" post process box. */
	const FVector VillaInteriorExtent(15000.0f, 15000.0f, 6000.0f);

	constexpr float FenceThickness = 15.0f;
	constexpr float GatePostSize = 25.0f;
	/** Gate posts and the number board above the gate clear a walking player. */
	constexpr float GatePostHeight = 240.0f;
	/** Picket arbour over the gate (진우 2026-11-25): a white arch from post to post, the number plate hanging under it. */
	constexpr float GateArchRise = 80.0f;
	constexpr float GateArchDepth = 40.0f;
	constexpr float GatePlateHeight = 262.0f;
	constexpr float GatePlateFront = GateArchDepth * 0.5f + 2.0f;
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

	/** Same, rolled about the lot-local X axis (positive roll tips local +Y down). */
	void AddRolledBox(UInstancedStaticMeshComponent* Mesh, const FTransform& Frame, const FVector& Center, const FVector& Size, float Roll)
	{
		Mesh->AddInstance(FTransform(FRotator(0.0f, 0.0f, Roll), Center, Size / 100.0f) * Frame);
	}

	/** Number of pastel house wall colours (HouseWallMesh + HouseWallVariantMeshes). */
	constexpr int32 HouseWallColorCount = 5;

	int32 CountConnections(uint8 Connections)
	{
		return FMath::CountBits(static_cast<uint64>(Connections));
	}
}

/**
 * One planting of the grass, worked out off the game thread: picks the spots, sorts them into the instance trees and
 * fills the instance buffers. It only touches its own copy of the plan, so the generator may change or go meanwhile.
 */
struct FNeighborhoodGrassJob
{
	struct FLayer
	{
		float Spacing = 0.0f;
		float Margin = 0.0f;
		FVector2D ScaleRange = FVector2D::UnitVector;
		uint32 Salt = 0;
		/** Clumps per component; 0 = one component per mesh. */
		int32 ChunkClumps = 0;
		bool bFar = false;
	};

	struct FMesh
	{
		FBox Box = FBox(ForceInit);
		int32 ClumpsPerLeaf = 16;
	};

	/** One finished component's worth of grass. */
	struct FChunk
	{
		int32 MeshIndex = 0;
		bool bFar = false;
		bool bSample = false;  // copies, there only until the shaders are ready
		TArray<FTransform> Clumps;
		TArray<FClusterNode> Tree;
		int32 OcclusionNodes = 0;
		TUniquePtr<FStaticMeshInstanceData> Instances;
	};

	// The plan.
	float CellSize = 0.0f;
	float RoadWidth = 0.0f;
	float AlleyWidth = 0.0f;
	FVector HouseSize = FVector::ZeroVector;
	float HouseFrontOffset = 0.0f;
	FVector2D VillaSize = FVector2D::ZeroVector;
	float VillaFrontOffset = 0.0f;
	TMap<FIntPoint, FNeighborhoodRoadCell> RoadAt;
	TMap<FIntPoint, FTransform> HouseAt;
	bool bHasVillaLot = false;
	FIntPoint VillaCell = FIntPoint::ZeroValue;
	FTransform VillaFrame;
	/** The step to the neighbour cell in each connection direction (DirectionOffset). */
	FIntPoint DirectionSteps[4];
	/** Footpaths run from each front door out to the road edge, past the lot into the road cell, so they are checked
	 *  for every lot wherever the point is (the lot cell check alone left grass on the path outside the gate). */
	TArray<FTransform> PathFrames;
	TArray<FVector2D> PathSpans;  // X from, X to (lot-local); half width in PathHalfWidths
	TArray<float> PathHalfWidths;
	FIntPoint Min = FIntPoint::ZeroValue;
	FIntPoint Max = FIntPoint::ZeroValue;

	TArray<FMesh> Meshes;
	TArray<FLayer> Layers;

	/** The grass around the player goes in first, as small pieces (0 = no such pieces). */
	FVector StarterCenter = FVector::ZeroVector;
	float StarterRadius = 0.0f;
	/** From how far to how far the shader samples of each layer stand (cm). */
	FVector2D NearSampleRing = FVector2D::ZeroVector;
	FVector2D FarSampleRing = FVector2D::ZeroVector;

	// The result: starters, near layer, far layer.
	TArray<FChunk> Chunks;
	int32 StarterCount = 0;
	int32 NextChunk = 0;
	double WorkMs = 0.0;

	UE::Tasks::FTask Task;

	void Grow(const FIntPoint& Cell)
	{
		Min = FIntPoint(FMath::Min(Min.X, Cell.X), FMath::Min(Min.Y, Cell.Y));
		Max = FIntPoint(FMath::Max(Max.X, Cell.X), FMath::Max(Max.Y, Cell.Y));
	}

	/** Kept clear: road and alley strips (with a little verge), house, porch and footpath, the villa and its front. */
	bool IsClear(const FVector& Point) const;
	void PlantLayer(const FLayer& Layer);
	void TakeStarters();
	void BuildChunk(FChunk& Chunk) const;
	void Run();
};

bool FNeighborhoodGrassJob::IsClear(const FVector& Point) const
{
	for (int32 Index = 0; Index < PathFrames.Num(); ++Index)
	{
		const FVector Local = PathFrames[Index].InverseTransformPosition(Point);
		if (Local.X >= PathSpans[Index].X && Local.X <= PathSpans[Index].Y && FMath::Abs(Local.Y) <= PathHalfWidths[Index])
		{
			return false;
		}
	}
	const FIntPoint Cell(FMath::RoundToInt(Point.X / CellSize), FMath::RoundToInt(Point.Y / CellSize));
	if (const FNeighborhoodRoadCell* Found = RoadAt.Find(Cell))
	{
		const FNeighborhoodRoadCell& Road = *Found;
		const float Half = (Road.bAlley ? AlleyWidth : RoadWidth) * 0.5f + 40.0f;
		const float DX = Point.X - Cell.X * CellSize;
		const float DY = Point.Y - Cell.Y * CellSize;
		if (FMath::Abs(DX) <= Half && FMath::Abs(DY) <= Half)
		{
			return false;
		}
		for (int32 Direction = 0; Direction < 4; ++Direction)
		{
			if (!(Road.Connections & (1 << Direction)))
			{
				continue;
			}
			const FIntPoint Step = DirectionSteps[Direction];
			const float Along = DX * Step.X + DY * Step.Y;
			const float Across = FMath::Abs(DX * Step.Y - DY * Step.X);
			if (Along >= 0.0f && Across <= Half)
			{
				return false;
			}
		}
		return true;
	}
	if (const FTransform* Found = HouseAt.Find(Cell))
	{
		const FVector Local = Found->InverseTransformPosition(Point);
		const bool bBuilding = Local.X >= HouseFrontOffset - HouseSize.Y - 60.0f && Local.X <= HouseFrontOffset + PorchDepth + 30.0f
			&& FMath::Abs(Local.Y) <= HouseSize.X * 0.5f + 60.0f;
		const bool bPath = Local.X >= HouseFrontOffset && FMath::Abs(Local.Y) <= PathWidth * 0.5f + 25.0f;
		return !bBuilding && !bPath;
	}
	if (bHasVillaLot && Cell == VillaCell)
	{
		const FVector Local = VillaFrame.InverseTransformPosition(Point);
		return !(Local.X >= VillaFrontOffset - VillaSize.Y - 80.0f && FMath::Abs(Local.Y) <= VillaSize.X * 0.5f + 80.0f);
	}
	return true;
}

void FNeighborhoodGrassJob::PlantLayer(const FLayer& Layer)
{
	// A jittered grid over the lots plus the margin, seeded by the grid point (and Salt) so every machine plants the
	// same meadow. Rows in parallel, joined in order: the result does not depend on the threads.
	const float MinX = Min.X * CellSize - CellSize * 0.5f - Layer.Margin;
	const float MinY = Min.Y * CellSize - CellSize * 0.5f - Layer.Margin;
	const int32 CountX = FMath::CeilToInt(((Max.X - Min.X + 1) * CellSize + Layer.Margin * 2.0f) / Layer.Spacing);
	const int32 CountY = FMath::CeilToInt(((Max.Y - Min.Y + 1) * CellSize + Layer.Margin * 2.0f) / Layer.Spacing);
	const int32 MeshCount = Meshes.Num();
	TArray<TArray<FTransform>> RowClumps;
	RowClumps.SetNum(CountX * MeshCount);
	ParallelFor(CountX, [&](int32 IX)
	{
		for (int32 IY = 0; IY < CountY; ++IY)
		{
			FRandomStream Plant(static_cast<int32>(HashCombine(HashCombine(static_cast<uint32>(IX), static_cast<uint32>(IY)), Layer.Salt)));
			const FVector Point(MinX + (IX + Plant.FRand()) * Layer.Spacing, MinY + (IY + Plant.FRand()) * Layer.Spacing, 0.0f);
			if (!IsClear(Point))
			{
				continue;
			}
			const float Scale = FMath::Lerp(Layer.ScaleRange.X, Layer.ScaleRange.Y, Plant.FRand() * Plant.FRand());  // mostly small, a few tall
			RowClumps[IX * MeshCount + Plant.RandHelper(MeshCount)].Add(
				FTransform(FRotator(0.0f, Plant.FRandRange(0.0f, 360.0f), 0.0f), Point, FVector(Scale, Scale, Scale * Plant.FRandRange(0.85f, 1.2f))));
		}
	}, EParallelForFlags::BackgroundPriority);

	// Neighbouring rows together make a strip; a strip is closed once it is full.
	for (int32 MeshIndex = 0; MeshIndex < MeshCount; ++MeshIndex)
	{
		int32 Open = INDEX_NONE;
		for (int32 IX = 0; IX < CountX; ++IX)
		{
			TArray<FTransform>& Row = RowClumps[IX * MeshCount + MeshIndex];
			if (Row.IsEmpty())
			{
				continue;
			}
			if (Open == INDEX_NONE || (Layer.ChunkClumps > 0 && Chunks[Open].Clumps.Num() >= Layer.ChunkClumps))
			{
				Open = Chunks.AddDefaulted();
				Chunks[Open].MeshIndex = MeshIndex;
				Chunks[Open].bFar = Layer.bFar;
			}
			Chunks[Open].Clumps.Append(Row);
			Row.Empty();
		}
	}
}

void FNeighborhoodGrassJob::TakeStarters()
{
	// The clumps within StarterRadius of the middle move out of their strips into one small piece per mesh, put first.
	if (StarterRadius <= 0.0f)
	{
		return;
	}
	TArray<FChunk> Starters;
	for (int32 MeshIndex = 0; MeshIndex < Meshes.Num(); ++MeshIndex)
	{
		FChunk Starter;
		Starter.MeshIndex = MeshIndex;
		for (FChunk& Chunk : Chunks)
		{
			if (Chunk.bFar || Chunk.MeshIndex != MeshIndex)
			{
				continue;
			}
			TArray<FTransform> Rest;
			Rest.Reserve(Chunk.Clumps.Num());
			for (const FTransform& Clump : Chunk.Clumps)
			{
				const bool bNear = FVector::DistSquared2D(Clump.GetLocation(), StarterCenter) <= FMath::Square(StarterRadius);
				(bNear ? Starter.Clumps : Rest).Add(Clump);
			}
			Chunk.Clumps = MoveTemp(Rest);
		}
		if (!Starter.Clumps.IsEmpty())
		{
			Starters.Add(MoveTemp(Starter));
		}
	}
	Chunks.RemoveAll([](const FChunk& Chunk) { return Chunk.Clumps.IsEmpty(); });

	// Grass further out needs shaders of its own (no wind past GrassWindDistance, the far layer). A few hundred copied
	// clumps of each, on every side of the player, get those ready too; they go away when the real ones come.
	for (const bool bFar : {false, true})
	{
		const FVector2D& Ring = bFar ? FarSampleRing : NearSampleRing;
		for (int32 MeshIndex = 0; MeshIndex < Meshes.Num(); ++MeshIndex)
		{
			TArray<FTransform> Sides[4];
			for (const FChunk& Chunk : Chunks)
			{
				if (Chunk.bFar != bFar || Chunk.MeshIndex != MeshIndex)
				{
					continue;
				}
				for (const FTransform& Clump : Chunk.Clumps)
				{
					const FVector Away = Clump.GetLocation() - StarterCenter;
					const double Distance = Away.Size2D();
					if (Distance >= Ring.X && Distance <= Ring.Y)
					{
						Sides[(Away.X > FMath::Abs(Away.Y)) ? 0 : (-Away.X > FMath::Abs(Away.Y)) ? 1 : (Away.Y > 0.0) ? 2 : 3].Add(Clump);
					}
				}
			}
			for (const TArray<FTransform>& Side : Sides)
			{
				if (Side.IsEmpty())
				{
					continue;
				}
				FChunk& Sample = Starters.AddDefaulted_GetRef();
				Sample.MeshIndex = MeshIndex;
				Sample.bFar = bFar;
				Sample.bSample = true;
				const int32 Step = FMath::DivideAndRoundUp(Side.Num(), 400);
				for (int32 Index = 0; Index < Side.Num(); Index += Step)
				{
					Sample.Clumps.Add(Side[Index]);
				}
			}
		}
	}
	StarterCount = Starters.Num();
	Starters.Append(MoveTemp(Chunks));
	Chunks = MoveTemp(Starters);
}

void FNeighborhoodGrassJob::BuildChunk(FChunk& Chunk) const
{
	// As the landscape grass does it (FAsyncGrassBuilder): the tree and the instances already in the tree's order.
	const FMesh& Mesh = Meshes[Chunk.MeshIndex];
	const int32 Count = Chunk.Clumps.Num();
	TArray<FMatrix> Matrices;
	Matrices.Reserve(Count);
	for (const FTransform& Clump : Chunk.Clumps)
	{
		Matrices.Add(Clump.ToMatrixWithScale());
	}
	TArray<float> NoCustomData;
	TArray<int32> SortedInstances;
	TArray<int32> ReorderTable;
	UGrassInstancedStaticMeshComponent::BuildTreeAnyThread(Matrices, NoCustomData, 0, Mesh.Box, Chunk.Tree, SortedInstances,
		ReorderTable, Chunk.OcclusionNodes, Mesh.ClumpsPerLeaf, true);

	Chunk.Instances = MakeUnique<FStaticMeshInstanceData>(true);
	Chunk.Instances->SetAllowCPUAccess(false);
	Chunk.Instances->AllocateInstances(Count, 0, EResizeBufferFlags::AllowSlackOnGrow | EResizeBufferFlags::AllowSlackOnReduce, true);
	FRandomStream RandomStream(Chunk.MeshIndex + 1);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Chunk.Instances->SetInstance(Index, FMatrix44f(Matrices[SortedInstances[Index]]), RandomStream.GetFraction());
	}
}

void FNeighborhoodGrassJob::Run()
{
	const double Start = FPlatformTime::Seconds();
	for (const FLayer& Layer : Layers)
	{
		PlantLayer(Layer);
	}
	TakeStarters();
	ParallelFor(Chunks.Num(), [this](int32 Index) { BuildChunk(Chunks[Index]); }, EParallelForFlags::BackgroundPriority | EParallelForFlags::Unbalanced);
	WorkMs = (FPlatformTime::Seconds() - Start) * 1000.0;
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
	for (UInstancedStaticMeshComponent* Paved : {RoadMesh, AlleyMesh, PathMesh})
	{
		Paved->ComponentTags.Add(TEXT("FloorRoad"));  // footsteps (UGameSoundSet::FloorFootsteps); the rest of the ground is grass
	}
	YardMesh = MakeBlockout(TEXT("YardMesh"));
	VillaWallMesh = MakeBlockout(TEXT("VillaWallMesh"));
	AddressPlateMesh = MakeBlockout(TEXT("AddressPlateMesh"));
	AddressPlateFrameMesh = MakeBlockout(TEXT("AddressPlateFrameMesh"));
	for (int32 Index = 1; Index < HouseWallColorCount; ++Index)
	{
		HouseWallVariantMeshes.Add(MakeBlockout(*FString::Printf(TEXT("HouseWallMesh%d"), Index)));
	}
	WindowMesh = MakeBlockout(TEXT("WindowMesh"));
	VillaLedgeMesh = MakeBlockout(TEXT("VillaLedgeMesh"));
	PicketMesh = MakeBlockout(TEXT("PicketMesh"));
	FenceCollisionMesh = MakeBlockout(TEXT("FenceCollisionMesh"));
	MeadowMesh = MakeBlockout(TEXT("MeadowMesh"));
	WindowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WindowMesh->SetCastShadow(false);
	WindowMesh->NumCustomDataFloats = 1;  // the window light (M_NeighborhoodWindow)
	PicketMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FenceCollisionMesh->SetVisibility(false);  // blocks, never drawn
	MeadowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeadowMesh->SetCastShadow(false);
	LampPoleMesh = MakeBlockout(TEXT("LampPoleMesh"));
	LampHeadMesh = MakeBlockout(TEXT("LampHeadMesh"));
	LampPoleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampHeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampHeadMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GrassClump(TEXT("/Game/Neighborhood/Grass/SM_GrassClump.SM_GrassClump"));
	if (GrassClump.Succeeded())
	{
		GrassFallbackMesh = GrassClump.Object;
	}
	// The grass of the Cozy Nature pack (Fab, ATRV Studio; 진우 2026-11-25: grass only, no flowers).
	GrassClumpMeshes.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/CozyNature/Meshes/Foliage/SM_Grass1.SM_Grass1"))));
	GrassClumpMeshes.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/CozyNature/Meshes/Foliage/SM_Grass2.SM_Grass2"))));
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
			AddressPlateMesh, AddressPlateFrameMesh, WindowMesh, VillaLedgeMesh, PicketMesh, FenceCollisionMesh, MeadowMesh})
		{
			Mesh->SetStaticMesh(CubeMesh.Object);
		}
		for (UInstancedStaticMeshComponent* Mesh : HouseWallVariantMeshes)
		{
			Mesh->SetStaticMesh(CubeMesh.Object);
		}
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		BollardMesh->SetStaticMesh(CylinderMesh.Object);
		LampPoleMesh->SetStaticMesh(CylinderMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		LampHeadMesh->SetStaticMesh(SphereMesh.Object);
	}
}

void ANeighborhoodGenerator::BeginPlay()
{
	Super::BeginPlay();

	// Autotest / profiling: grass settings without a rebuild ("-WPNoGrass", "-WPGrassSpacing=35",
	// "-WPGrassFarSpacing=140", "-WPGrassFarMargin=12000").
	bNoGrass = FParse::Param(FCommandLine::Get(), TEXT("WPNoGrass"));
	// Profiling the pre-dawn lights: "-WPNoNightLights", "-WPNoLampGlow", "-WPLampGlowRadius=800".
	if (FParse::Param(FCommandLine::Get(), TEXT("WPNoNightLights")))
	{
		bNightLights = false;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("WPNoLampGlow")))
	{
		bStreetLightGlow = false;
	}
	FParse::Value(FCommandLine::Get(), TEXT("WPLampGlowRadius="), StreetLightGlowRadius);
	FParse::Value(FCommandLine::Get(), TEXT("WPGrassSpacing="), GrassSpacing);
	FParse::Value(FCommandLine::Get(), TEXT("WPGrassFarSpacing="), GrassFarSpacing);
	FParse::Value(FCommandLine::Get(), TEXT("WPGrassFarMargin="), GrassFarMargin);
	// Grass render cost (2026-12-09): "-WPGrassOld" = as before (in Lumen / ray tracing, wind everywhere);
	// "-WPGrassLumen" only puts it back in the Lumen scene; "-WPGrassWind=0" sways at every distance.
	if (FParse::Param(FCommandLine::Get(), TEXT("WPGrassOld")))
	{
		bGrassInLumenScene = true;
		GrassWindDistance = 0.0f;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("WPGrassLumen")))
	{
		bGrassInLumenScene = true;
	}
	FParse::Value(FCommandLine::Get(), TEXT("WPGrassWind="), GrassWindDistance);

	// The clump meshes load now, behind the map load, not in the middle of play when the grass is planted.
	if (!bNoGrass && FApp::CanEverRender())
	{
		for (const TSoftObjectPtr<UStaticMesh>& Clump : GrassClumpMeshes)
		{
			if (UStaticMesh* ClumpMesh = Clump.LoadSynchronous())
			{
				GetGrassMaterial(ClumpMesh);
			}
		}
	}

	if (HasAuthority() && bGenerateOnBeginPlay)
	{
		int32 Seed = GenerationSeed;
		UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
		if (bUseRoundSeed && PackageGameInstance)
		{
			Seed = static_cast<int32>(HashCombine(static_cast<uint32>(PackageGameInstance->GetOrCreateRoundWorldSeed()), NeighborhoodSeedSalt));
		}
#if !UE_BUILD_SHIPPING
		// Profiling: the same neighbourhood every run ("-WPNeighborhoodSeed=1234").
		FParse::Value(FCommandLine::Get(), TEXT("WPNeighborhoodSeed="), Seed);
#endif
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
	// Window lights change on every machine by the same clock (cosmetic, nothing replicates).
	GetWorldTimerManager().SetTimer(WindowLightTimer, this, &ANeighborhoodGenerator::UpdateWindowLights, 0.5f, true, 0.5f);

	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It && !GloomFog.IsValid(); ++It)
	{
		GloomFog = It->GetComponent();
		MapFogDensity = GloomFog->FogDensity;
		MapFogColor = GloomFog->FogInscatteringLuminance;
	}
	for (TActorIterator<ASkyLight> It(GetWorld()); It && !GloomSkyLight.IsValid(); ++It)
	{
		GloomSkyLight = It->GetLightComponent();
		MapSkyLightIntensity = GloomSkyLight->Intensity;
	}
	for (TActorIterator<AVillaLayoutGenerator> It(GetWorld()); It && !GloomVilla.IsValid(); ++It)
	{
		GloomVilla = *It;
	}
	AppliedAirGloom = 0.0f;  // OnRep_Gloom may have run before the fog was known
	UpdateGloomAir();
	// Often: walking through the villa's door is a teleport, and the fog has to change with it.
	GetWorldTimerManager().SetTimer(GloomTimer, this, &ANeighborhoodGenerator::UpdateGloomAir, 0.05f, true);
}

void ANeighborhoodGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(WindowLightTimer);
	GetWorldTimerManager().ClearTimer(GloomTimer);
	GetWorldTimerManager().ClearTimer(GrassRebuildTimer);
	GetWorldTimerManager().ClearTimer(GrassAddTimer);
	GrassJob.Reset();  // a planting still running finishes on its own copy of the plan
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
	const int32 RoundNumber = PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1;
	Gloom = FMath::Clamp(static_cast<float>(RoundNumber - GloomStartRound) / FMath::Max(1, GloomFullRound - GloomStartRound), 0.0f, 1.0f);
	FDeliveryWorldBand ResolvedBand;
	if (const FDeliveryWorldBand* Band = DeliveryGameMode && DeliveryGameMode->RoundDefinition
		&& DeliveryGameMode->RoundDefinition->ResolveWorldBand(RoundNumber, ResolvedBand)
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
		AddressPlateMesh, AddressPlateFrameMesh, WindowMesh, VillaLedgeMesh, PicketMesh, FenceCollisionMesh, MeadowMesh})
	{
		Mesh->ClearInstances();
	}
	WindowOwners.Reset();
	WindowLit.Reset();
	// Pastel wall colours: HouseWallMesh takes the first, the variant meshes the rest.
	TArray<UInstancedStaticMeshComponent*, TInlineAllocator<HouseWallColorCount>> WallMeshes;
	WallMeshes.Add(HouseWallMesh);
	for (UInstancedStaticMeshComponent* Mesh : HouseWallVariantMeshes)
	{
		if (IsValid(Mesh))
		{
			Mesh->ClearInstances();
			WallMeshes.Add(Mesh);
		}
	}
	const int32 WallColorCount = FMath::Clamp(HouseWallColors.Num(), 1, WallMeshes.Num());
	for (int32 Index = 0; Index < WallMeshes.Num(); ++Index)
	{
		WallMeshes[Index]->SetMaterial(0, MakeColorMaterial(HouseWallColors.IsValidIndex(Index) ? HouseWallColors[Index] : HouseWallColor));
	}
	VillaLedgeMesh->SetMaterial(0, MakeColorMaterial(VillaLedgeColor));
	PicketMesh->SetMaterial(0, MakeColorMaterial(FenceColor));
	// Meadow: a flat dark grass colour under the grass (진우 2026-11-25: real grass far away, not a ground texture).
	MeadowMesh->SetMaterial(0, MakeColorMaterial(MeadowColor));
	// Window panes: dark, or lit per instance (custom data 0) by M_NeighborhoodWindow; a flat dark pane without it.
	if (UMaterialInterface* WindowBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Neighborhood/Materials/M_NeighborhoodWindow.M_NeighborhoodWindow")))
	{
		UMaterialInstanceDynamic* WindowMaterial = UMaterialInstanceDynamic::Create(WindowBase, this);
		WindowMaterial->SetVectorParameterValue(TEXT("PaneColor"), WindowColor);
		WindowMaterial->SetVectorParameterValue(TEXT("LitColor"), LitWindowColor);
		WindowMaterial->SetScalarParameterValue(TEXT("Intensity"), LitWindowIntensity);
		WindowMesh->SetMaterial(0, WindowMaterial);
	}
	else
	{
		WindowMesh->SetMaterial(0, MakeColorMaterial(WindowColor));
	}
	/** A small dark window pane on a wall (light off until UpdateWindowLights). Owner: house index, INDEX_NONE for the tower. */
	auto AddWindow = [this](const FTransform& Frame, const FVector& OnWall, const FVector& Normal, float WidthCm, float HeightCm, int32 WindowOwner)
	{
		const bool bAlongX = FMath::Abs(Normal.Y) > 0.5f;
		const FVector PaneSize = bAlongX ? FVector(WidthCm, 4.0f, HeightCm) : FVector(4.0f, WidthCm, HeightCm);
		AddBox(WindowMesh, Frame, OnWall + Normal * 2.0f, PaneSize);
		WindowOwners.Add(WindowOwner);
		WindowLit.Add(0);
	};
	/**
	 * White picket fence from Start to End (lot-local, on the ground, along X or Y): pickets with diamond tips and two rails,
	 * all drawn without collision, and one invisible solid box along the line.
	 */
	auto AddPicketRun = [this](const FTransform& Frame, const FVector& Start, const FVector& End)
	{
		constexpr float PicketWidth = 14.0f;
		constexpr float PicketThickness = 5.0f;
		constexpr float PicketSpacing = 30.0f;
		const FVector Run = End - Start;
		const float Length = Run.Size();
		if (Length < 1.0f)
		{
			return;
		}
		const bool bAlongX = FMath::Abs(Run.X) > FMath::Abs(Run.Y);
		const FVector Mid = (Start + End) * 0.5f;
		const FVector Thin = bAlongX ? FVector(Length, FenceThickness, FenceHeight) : FVector(FenceThickness, Length, FenceHeight);
		AddBox(FenceCollisionMesh, Frame, Mid + FVector(0.0f, 0.0f, FenceHeight * 0.5f), Thin);
		// Rails at a third and two thirds of the height.
		for (const float RailZ : {FenceHeight * 0.33f, FenceHeight * 0.75f})
		{
			AddBox(PicketMesh, Frame, Mid + FVector(0.0f, 0.0f, RailZ), bAlongX ? FVector(Length, 3.0f, 8.0f) : FVector(3.0f, Length, 8.0f));
		}
		const int32 Count = FMath::Max(1, FMath::FloorToInt(Length / PicketSpacing));
		const float TipSide = PicketWidth / UE_SQRT_2;
		const float BodyHeight = FenceHeight - PicketWidth * 0.5f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector At = Start + Run * ((Index + 0.5f) / Count);
			const FVector Offset = bAlongX ? FVector(0.0f, 3.5f, 0.0f) : FVector(3.5f, 0.0f, 0.0f);
			AddBox(PicketMesh, Frame, At + Offset + FVector(0.0f, 0.0f, BodyHeight * 0.5f),
				bAlongX ? FVector(PicketWidth, PicketThickness, BodyHeight) : FVector(PicketThickness, PicketWidth, BodyHeight));
			// Pointed top: the same cross-section turned 45 degrees in the fence plane.
			const FVector TipCenter = At + Offset + FVector(0.0f, 0.0f, BodyHeight);
			const FTransform Tip = bAlongX
				? FTransform(FRotator(45.0f, 0.0f, 0.0f), TipCenter, FVector(TipSide, PicketThickness, TipSide) / 100.0f)
				: FTransform(FRotator(0.0f, 0.0f, 45.0f), TipCenter, FVector(PicketThickness, TipSide, TipSide) / 100.0f);
			PicketMesh->AddInstance(Tip * Frame);
		}
	};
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

		const int32 HouseIndex = static_cast<int32>(&House - Houses.GetData());
		// Building: a simple box with a 45-degree front gable and a coral roof, like the dreamcore village 진우 picked
		// (2026-11-25, H2). The gable is the same box turned 45 degrees about the depth axis (its lower half hides
		// inside the walls); the roof is two slabs on its slopes, overhanging front, back and eaves.
		// Wall colour from the lot cell, the same on every machine (the house number gave neighbours one colour).
		FRandomStream HouseLook(static_cast<int32>(HashCombine(GetTypeHash(House.Cell), 0x51A7E)));
		UInstancedStaticMeshComponent* WallMesh = WallMeshes[HouseLook.RandHelper(WallColorCount)];
		const float CenterX = FrontX - Depth * 0.5f;
		AddBox(WallMesh, Frame, FVector(CenterX, 0.0f, WallHeight * 0.5f), FVector(Depth, Width, WallHeight));
		const float GableSide = Width / UE_SQRT_2;
		AddRolledBox(WallMesh, Frame, FVector(CenterX, 0.0f, WallHeight), FVector(Depth, GableSide, GableSide), 45.0f);
		{
			constexpr float SlabThickness = 24.0f;
			const float SlopeLength = Width * 0.5f * UE_SQRT_2 + RoofOverhang;
			const float Out = (SlabThickness - RoofOverhang) * 0.5f / UE_SQRT_2;  // normal push minus the eave overhang slide
			for (const float Side : {1.0f, -1.0f})
			{
				const FVector SlabCenter(CenterX, Side * (Width * 0.25f + (SlabThickness + RoofOverhang) * 0.5f / UE_SQRT_2),
					WallHeight + Width * 0.25f + Out);
				AddRolledBox(HouseRoofMesh, Frame, SlabCenter, FVector(Depth + RoofOverhang * 2.0f, SlopeLength, SlabThickness), Side * 45.0f);
			}
		}
		// Few small dark windows: one each side of the door, two on each side wall, a small one up in the gable.
		const FVector Front(1.0f, 0.0f, 0.0f);
		for (const float Side : {1.0f, -1.0f})
		{
			AddWindow(Frame, FVector(FrontX, Side * Width * 0.3f, WallHeight * 0.62f), Front, 75.0f, 85.0f, HouseIndex);
			for (const float Along : {0.25f, -0.25f})
			{
				AddWindow(Frame, FVector(CenterX + Along * Depth, Side * Width * 0.5f, WallHeight * 0.62f), FVector(0.0f, Side, 0.0f), 75.0f, 85.0f,
					HouseIndex);
			}
		}
		AddWindow(Frame, FVector(FrontX, 0.0f, WallHeight + Width * 0.18f), Front, 60.0f, 60.0f, HouseIndex);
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

		// White picket fence (진우 2026-11-25: "드림코어 식 울타리"): back, both sides, and the front split by the gate.
		AddPicketRun(Frame, FVector(-FenceLine, -FenceLine, 0.0f), FVector(-FenceLine, FenceLine, 0.0f));
		AddPicketRun(Frame, FVector(-FenceLine, FenceLine, 0.0f), FVector(FenceLine, FenceLine, 0.0f));
		AddPicketRun(Frame, FVector(-FenceLine, -FenceLine, 0.0f), FVector(FenceLine, -FenceLine, 0.0f));
		const float FrontPieceLength = FenceLine - HalfGate - GatePostSize;
		if (FrontPieceLength > 0.0f)
		{
			for (const float Side : {1.0f, -1.0f})
			{
				AddPicketRun(Frame, FVector(FenceLine, Side * (HalfGate + GatePostSize), 0.0f), FVector(FenceLine, Side * FenceLine, 0.0f));
			}
		}
		// Gate to match the pickets (진우 2026-11-25: not the old gate): a white picket arbour. Two pairs of slim posts
		// (front and back of the fence line), a rounded arch joining them, slats across it, and the number plate
		// hanging under the arch.
		{
			constexpr float PostWidth = 14.0f;
			const float PostY = HalfGate + PostWidth * 0.5f;
			for (const float Side : {1.0f, -1.0f})
			{
				for (const float Depth2 : {GateArchDepth * 0.5f, -GateArchDepth * 0.5f})
				{
					AddBox(FenceMesh, Frame, FVector(FenceLine + Depth2, Side * PostY, GatePostHeight * 0.5f),
						FVector(PostWidth, PostWidth, GatePostHeight));
				}
				// Pickets between each post pair (the arbour's side walls).
				for (int32 Slat = 0; Slat < 2; ++Slat)
				{
					AddBox(PicketMesh, Frame, FVector(FenceLine, Side * PostY, FenceHeight * (0.35f + Slat * 0.4f)),
						FVector(GateArchDepth, 4.0f, 8.0f));
				}
			}
			// The arch: a flattened half circle from post top to post top in short straight pieces.
			constexpr int32 ArchPieces = 10;
			auto ArchPoint = [PostY](int32 Piece)
			{
				const float Angle = UE_PI * Piece / ArchPieces;
				return FVector2D(PostY * FMath::Cos(Angle), GatePostHeight + GateArchRise * FMath::Sin(Angle));
			};
			for (int32 Piece = 0; Piece < ArchPieces; ++Piece)
			{
				const FVector2D A = ArchPoint(Piece);
				const FVector2D B = ArchPoint(Piece + 1);
				const FVector2D Mid = (A + B) * 0.5f;
				const FVector2D Along = B - A;
				// Positive roll tips local +Y down: roll = atan2(-dz, dy) lays local Y along the piece.
				const float Roll = FMath::RadiansToDegrees(FMath::Atan2(-Along.Y, Along.X));
				AddRolledBox(PicketMesh, Frame, FVector(FenceLine, Mid.X, Mid.Y), FVector(GateArchDepth + PostWidth, Along.Size() + 4.0f, 12.0f), Roll);
			}
		}

		// House number plate hanging under the arch, readable from the road.
		const int32* OverrideNumber = HousePlateNumberOverrides.Find(HouseIndex);
		HousePlateTexts[HouseIndex] = AddAddressPlate(Frame, FenceLine + GatePlateFront, GatePlateHeight, FVector2D(64.0f, 34.0f), 26.0f,
			OverrideNumber ? *OverrideNumber : House.HouseNumber);
		// Two thin hangers from the plate up to the arch top.
		{
			const float PlateTop = GatePlateHeight + 21.0f;
			const float ArchUnder = GatePostHeight + GateArchRise - 6.0f;
			for (const float Side : {1.0f, -1.0f})
			{
				AddBox(PicketMesh, Frame, FVector(FenceLine + GatePlateFront - 1.0f, Side * 24.0f, (PlateTop + ArchUnder) * 0.5f),
					FVector(2.0f, 2.0f, FMath::Max(2.0f, ArchUnder - PlateTop)));
			}
		}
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
		// A concrete tower taller than the low houses (진우 2026-11-25, V2): at least VillaExteriorMinFloors floors
		// outside whatever the interior has, the same window repeated on every floor and side, a ledge at each floor.
		const int32 ExteriorFloors = FMath::Max3(1, VillaFloors, VillaExteriorMinFloors);
		const float VillaHeight = ExteriorFloors * VillaFloorHeight + 60.0f;
		const float VillaCenterX = VillaFrontOffset - VillaSize.Y * 0.5f;
		AddBox(VillaWallMesh, Frame, FVector(VillaCenterX, 0.0f, VillaHeight * 0.5f), FVector(VillaSize.Y, VillaSize.X, VillaHeight));
		{
			constexpr float WindowSpacing = 320.0f;
			constexpr float LedgeDepth = 30.0f;
			const float HalfDepth = VillaSize.Y * 0.5f;
			const float HalfWidth = VillaSize.X * 0.5f;
			for (int32 Floor = 0; Floor < ExteriorFloors; ++Floor)
			{
				const float FloorZ = Floor * VillaFloorHeight;
				if (Floor > 0)
				{
					AddBox(VillaLedgeMesh, Frame, FVector(VillaCenterX, 0.0f, FloorZ),
						FVector(VillaSize.Y + LedgeDepth * 2.0f, VillaSize.X + LedgeDepth * 2.0f, 18.0f));
				}
				const float WindowZ = FloorZ + VillaFloorHeight * 0.55f;
				// Front and back faces run along Y; the two sides run along X.
				const int32 AcrossWidth = FMath::Max(1, FMath::FloorToInt(VillaSize.X / WindowSpacing));
				for (int32 Column = 0; Column < AcrossWidth; ++Column)
				{
					const float Y = -HalfWidth + (Column + 0.5f) * VillaSize.X / AcrossWidth;
					// Keep the entrance and its canopy clear on the ground floor.
					if (!(Floor == 0 && FMath::Abs(Y) < CanopyWidth * 0.5f + 80.0f))
					{
						AddWindow(Frame, FVector(VillaFrontOffset, Y, WindowZ), FVector(1.0f, 0.0f, 0.0f), 150.0f, 170.0f, INDEX_NONE);
					}
					AddWindow(Frame, FVector(VillaCenterX - HalfDepth, Y, WindowZ), FVector(-1.0f, 0.0f, 0.0f), 150.0f, 170.0f, INDEX_NONE);
				}
				const int32 AcrossDepth = FMath::Max(1, FMath::FloorToInt(VillaSize.Y / WindowSpacing));
				for (int32 Column = 0; Column < AcrossDepth; ++Column)
				{
					const float X = VillaCenterX - HalfDepth + (Column + 0.5f) * VillaSize.Y / AcrossDepth;
					for (const float Side : {1.0f, -1.0f})
					{
						AddWindow(Frame, FVector(X, Side * HalfWidth, WindowZ), FVector(0.0f, Side, 0.0f), 150.0f, 170.0f, INDEX_NONE);
					}
				}
			}
		}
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

	// Meadow over the whole neighbourhood and well past it, just above the map floor and under roads, yards and paths.
	{
		FIntPoint Min(0, 0);
		FIntPoint Max(0, 0);
		auto Grow = [&Min, &Max](const FIntPoint& Cell)
		{
			Min = FIntPoint(FMath::Min(Min.X, Cell.X), FMath::Min(Min.Y, Cell.Y));
			Max = FIntPoint(FMath::Max(Max.X, Cell.X), FMath::Max(Max.Y, Cell.Y));
		};
		for (const FNeighborhoodRoadCell& Road : RoadCells)
		{
			Grow(Road.Cell);
		}
		for (const FNeighborhoodHouse& House : Houses)
		{
			Grow(House.Cell);
		}
		if (bHasVillaLot)
		{
			Grow(VillaLot.Cell);
		}
		const FVector Center((Min.X + Max.X) * 0.5f * CellSize, (Min.Y + Max.Y) * 0.5f * CellSize, 0.6f);
		const FVector Size((Max.X - Min.X + 1) * CellSize + MeadowMargin * 2.0f, (Max.Y - Min.Y + 1) * CellSize + MeadowMargin * 2.0f, 1.0f);
		AddBox(MeadowMesh, FTransform::Identity, Center, Size);
	}

	UpdateWindowLights();
	RebuildNightLights();
	RequestGrassRebuild();
}

void ANeighborhoodGenerator::RebuildNightLights()
{
	for (ULocalLightComponent* Light : NightLights)
	{
		if (IsValid(Light))
		{
			Light->DestroyComponent();
		}
	}
	NightLights.Reset();
	LampPoleMesh->ClearInstances();
	LampHeadMesh->ClearInstances();
	if (!bNightLights || RoadCells.IsEmpty())
	{
		return;
	}
	LampPoleMesh->SetMaterial(0, MakeColorMaterial(FLinearColor(0.05f, 0.05f, 0.055f)));
	if (UMaterialInterface* Emissive = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Neighborhood/Materials/M_NeighborhoodEmissive.M_NeighborhoodEmissive")))
	{
		UMaterialInstanceDynamic* HeadMaterial = UMaterialInstanceDynamic::Create(Emissive, this);
		HeadMaterial->SetVectorParameterValue(TEXT("Color"), StreetLightColor);
		HeadMaterial->SetScalarParameterValue(TEXT("Intensity"), 3.0f);
		LampHeadMesh->SetMaterial(0, HeadMaterial);
	}

	auto AddLight = [this](ULocalLightComponent* Light, const FVector& Location, const FRotator& Rotation, const FLinearColor& Color,
		float Candela, float Radius, float Scattering)
	{
		Light->SetupAttachment(GeneratorRoot);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocationAndRotation(Location, Rotation);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Candela);
		Light->SetLightColor(Color);
		Light->SetAttenuationRadius(Radius);
		Light->SetVolumetricScatteringIntensity(Scattering);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		NightLights.Add(Light);
	};

	// The lamps that are out this round: drawn by the lamp's place, the same ones on every machine.
	TArray<TPair<uint32, FIntVector>> LampOrder;
	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		for (int32 Lamp = 0; Lamp < (Road.bAlley ? 1 : 2); ++Lamp)
		{
			LampOrder.Emplace(HashCombine(HashCombine(GetTypeHash(Road.Cell), GetTypeHash(Lamp)), GetTypeHash(GenerationSeed)), FIntVector(Road.Cell.X, Road.Cell.Y, Lamp));
		}
	}
	LampOrder.Sort([](const TPair<uint32, FIntVector>& A, const TPair<uint32, FIntVector>& B)
	{
		return A.Key != B.Key ? A.Key < B.Key : GetTypeHash(A.Value) < GetTypeHash(B.Value);
	});
	TSet<FIntVector> DeadLamps;
	const int32 DeadLampCount = FMath::RoundToInt(LampOrder.Num() * Gloom * GloomDeadLampShare);
	for (int32 Index = 0; Index < DeadLampCount; ++Index)
	{
		DeadLamps.Add(LampOrder[Index].Value);
	}

	// Street lamps: two per road cell on alternating sides, a quarter cell either way along the road; one in an alley.
	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		const FVector Center(Road.Cell.X * CellSize, Road.Cell.Y * CellSize, 0.0f);
		const bool bAlongX = (Road.Connections & 0b0101) || !(Road.Connections & 0b1010);
		const float SideOffset = Road.bAlley ? 180.0f : 500.0f;
		for (int32 Lamp = 0; Lamp < (Road.bAlley ? 1 : 2); ++Lamp)
		{
			const float Along = (Lamp == 0 ? -0.25f : 0.25f) * CellSize;
			const float Side = Lamp == 0 ? 1.0f : -1.0f;
			const FVector Foot = Center + (bAlongX ? FVector(Along, Side * SideOffset, 0.0f) : FVector(Side * SideOffset, Along, 0.0f));
			LampPoleMesh->AddInstance(FTransform(FRotator::ZeroRotator, Foot + FVector(0.0f, 0.0f, StreetLightHeight * 0.5f),
				FVector(0.12f, 0.12f, StreetLightHeight / 100.0f)));
			const FTransform HeadTransform(FRotator::ZeroRotator, Foot + FVector(0.0f, 0.0f, StreetLightHeight + 5.0f), FVector(0.6f, 0.6f, 0.25f));
			if (DeadLamps.Contains(FIntVector(Road.Cell.X, Road.Cell.Y, Lamp)))
			{
				LampPoleMesh->AddInstance(HeadTransform);  // the pole's dark material: a lamp that is out
				continue;
			}
			LampHeadMesh->AddInstance(HeadTransform);

			USpotLightComponent* Spot = NewObject<USpotLightComponent>(this, NAME_None, RF_Transient);
			Spot->SetOuterConeAngle(StreetLightConeAngle);
			Spot->SetInnerConeAngle(20.0f);
			AddLight(Spot, Foot + FVector(0.0f, 0.0f, StreetLightHeight), FRotator(-90.0f, 0.0f, 0.0f), StreetLightColor,
				StreetLightCandela, StreetLightRadius, 0.8f);
			if (bStreetLightGlow)
			{
				UPointLightComponent* Glow = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
				AddLight(Glow, Foot + FVector(0.0f, 0.0f, StreetLightHeight - 12.0f), FRotator::ZeroRotator, StreetLightColor,
					StreetLightGlowCandela, StreetLightGlowRadius, 6.0f);
			}
		}
	}
	// Porch lights over the front doors.
	for (const FNeighborhoodHouse& House : Houses)
	{
		const FVector Location = GetHouseLocalFrame(House).TransformPosition(FVector(HouseFrontOffset + 70.0f, 0.0f, 270.0f));
		UPointLightComponent* Porch = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		AddLight(Porch, Location, FRotator::ZeroRotator, PorchLightColor, PorchLightCandela, PorchLightRadius, 2.0f);
	}
}

void ANeighborhoodGenerator::UpdateGloomAir()
{
	float Target = Gloom;
	if (Target > 0.0f && GloomVilla.IsValid())
	{
		const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
		if (Viewer && Viewer->IsLocalController() && Viewer->PlayerCameraManager)
		{
			const FVector Offset = Viewer->PlayerCameraManager->GetCameraLocation() - GloomVilla->GetActorLocation();
			if (FMath::Abs(Offset.X) < VillaInteriorExtent.X && FMath::Abs(Offset.Y) < VillaInteriorExtent.Y && FMath::Abs(Offset.Z) < VillaInteriorExtent.Z)
			{
				Target = 0.0f;
			}
		}
	}
	if (Target == AppliedAirGloom)
	{
		return;
	}
	AppliedAirGloom = Target;
	if (UExponentialHeightFogComponent* Fog = GloomFog.Get())
	{
		Fog->SetFogDensity(FMath::Lerp(MapFogDensity, GloomFogDensity, Target));
		Fog->SetFogInscatteringColor(FMath::Lerp(MapFogColor, GloomFogColor, Target));
	}
	if (USkyLightComponent* SkyLight = GloomSkyLight.Get())
	{
		SkyLight->SetIntensity(FMath::Lerp(MapSkyLightIntensity, GloomSkyLightIntensity, Target));
	}
}

void ANeighborhoodGenerator::RequestGrassRebuild()
{
	UWorld* World = GetWorld();
	if (World && World->IsGameWorld())
	{
		// Restarting the timer: only the last request in a burst plants (measured 11-25: 0.4-1.4 s per planting).
		World->GetTimerManager().SetTimer(GrassRebuildTimer, this, &ANeighborhoodGenerator::RebuildGrass, 0.5f, false);
	}
	else
	{
		RebuildGrass();
	}
}

void ANeighborhoodGenerator::ApplyGrassRenderCost(UInstancedStaticMeshComponent* Grass, bool bFarLayer) const
{
	// Out of the ray tracing / Lumen / distance field scenes (bGrassInLumenScene), and wind only up close.
	Grass->SetVisibleInRayTracing(bGrassInLumenScene);
	Grass->SetAffectDistanceFieldLighting(bGrassInLumenScene);
	Grass->SetAffectDynamicIndirectLighting(bGrassInLumenScene);
	Grass->SetEvaluateWorldPositionOffset(!bFarLayer || GrassWindDistance <= 0.0f);
	Grass->SetWorldPositionOffsetDisableDistance(bFarLayer ? 0 : FMath::RoundToInt(GrassWindDistance));
	Grass->bReceivesDecals = false;
}

void ANeighborhoodGenerator::RebuildGrass()
{
	// Same roads and lots as last time: the grass is already right.
	uint32 PlanHash = HashCombine(GetTypeHash(RoadCells.Num()), GetTypeHash(Houses.Num()));
	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		PlanHash = HashCombine(PlanHash, HashCombine(GetTypeHash(Road.Cell), GetTypeHash(Road.Connections)));
	}
	for (const FNeighborhoodHouse& House : Houses)
	{
		PlanHash = HashCombine(PlanHash, HashCombine(GetTypeHash(House.Cell), GetTypeHash(House.FacingDirection)));
	}
	PlanHash = HashCombine(PlanHash, bHasVillaLot ? HashCombine(GetTypeHash(VillaLot.Cell), GetTypeHash(VillaLot.FacingDirection)) : 0u);
	if (PlanHash == GrassPlanHash && !RoadCells.IsEmpty())
	{
		return;
	}
	GrassPlanHash = RoadCells.IsEmpty() ? 0u : PlanHash;
	ClearGrass();
	if (bNoGrass || RoadCells.IsEmpty() || !FApp::CanEverRender())
	{
		return;
	}

	UWorld* World = GetWorld();
	TSharedPtr<FNeighborhoodGrassJob> Job = MakeShared<FNeighborhoodGrassJob>();
	if (!World || !World->IsGameWorld())
	{
		GrassMaterials.Reset();  // the colours may have been edited
	}
	if (GrassClumpMeshes.IsEmpty() && GrassFallbackMesh)
	{
		GrassClumpMeshes.Add(GrassFallbackMesh.Get());
	}
	GrassClumpMeshes.RemoveAll([](const TSoftObjectPtr<UStaticMesh>& Clump) { return !Clump.LoadSynchronous(); });
	if (GrassClumpMeshes.IsEmpty())
	{
		return;
	}
	for (const TSoftObjectPtr<UStaticMesh>& Clump : GrassClumpMeshes)
	{
		UStaticMesh* ClumpMesh = Clump.Get();
#if WITH_EDITOR
		UStaticMesh* const ToFinish[] = {ClumpMesh};
		FStaticMeshCompilingManager::Get().FinishCompilation(ToFinish);
#endif
		GetGrassMaterial(ClumpMesh);  // also keeps the mesh loaded while the job runs
		UGrassInstancedStaticMeshComponent* Probe = NewObject<UGrassInstancedStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
		Probe->SetStaticMesh(ClumpMesh);
		FNeighborhoodGrassJob::FMesh& Mesh = Job->Meshes.AddDefaulted_GetRef();
		Mesh.Box = ClumpMesh->GetBounds().GetBox();
		Mesh.ClumpsPerLeaf = Probe->DesiredInstancesPerLeaf();
	}

	Job->CellSize = CellSize;
	Job->RoadWidth = RoadWidth;
	Job->AlleyWidth = AlleyWidth;
	Job->HouseSize = HouseSize;
	Job->HouseFrontOffset = HouseFrontOffset;
	Job->VillaSize = VillaSize;
	Job->VillaFrontOffset = VillaFrontOffset;
	for (int32 Direction = 0; Direction < 4; ++Direction)
	{
		Job->DirectionSteps[Direction] = DirectionOffset(Direction);
	}
	for (const FNeighborhoodRoadCell& Road : RoadCells)
	{
		Job->RoadAt.Add(Road.Cell, Road);
		Job->Grow(Road.Cell);
	}
	for (const FNeighborhoodHouse& House : Houses)
	{
		const FTransform Frame = GetHouseLocalFrame(House);
		Job->HouseAt.Add(House.Cell, Frame);
		Job->Grow(House.Cell);
		Job->PathFrames.Add(Frame);
		Job->PathSpans.Add(FVector2D(HouseFrontOffset, CellSize - (House.bOnAlley ? AlleyWidth : RoadWidth) * 0.5f + 40.0f));
		Job->PathHalfWidths.Add(PathWidth * 0.5f + 25.0f);
	}
	Job->bHasVillaLot = bHasVillaLot;
	if (bHasVillaLot)
	{
		Job->VillaCell = VillaLot.Cell;
		Job->VillaFrame = GetLotLocalFrame(VillaLot.Cell, VillaLot.FacingDirection);
		Job->Grow(VillaLot.Cell);
		Job->PathFrames.Add(Job->VillaFrame);
		Job->PathSpans.Add(FVector2D(VillaFrontOffset, CellSize - (VillaLot.bOnAlley ? AlleyWidth : RoadWidth) * 0.5f + 40.0f));
		Job->PathHalfWidths.Add(FMath::Max(PathWidth, CanopyWidth * 0.5f) + 25.0f);
	}

	// Near: dense, small, drawn to GrassCullDistance. Far: sparse, big, cheapest LOD, drawn from GrassFarStartDistance;
	// that start is measured to the middle of the component, so the far layer stays in one piece per mesh.
	Job->Layers.Add({GrassSpacing, GrassMargin, GrassScale, 0x6A55u, GrassChunkClumps, false});
	Job->Layers.Add({GrassFarSpacing, GrassFarMargin, GrassFarScale, 0xFA12u, 0, true});
	if (World && World->IsGameWorld())
	{
		// Around the player's view on this machine; the middle of the map before there is one.
		const APlayerController* Viewer = World->GetFirstPlayerController();
		FVector ViewLocation = FVector::ZeroVector;
		FRotator ViewRotation;
		if (Viewer)
		{
			Viewer->GetPlayerViewPoint(ViewLocation, ViewRotation);
		}
		Job->StarterCenter = GeneratorRoot->GetComponentTransform().InverseTransformPosition(ViewLocation);
		Job->StarterRadius = GrassStarterRadius;
		Job->NearSampleRing = FVector2D(FMath::Max(GrassWindDistance, GrassStarterRadius) + 300.0f, GrassCullDistance * 0.9f);
		Job->FarSampleRing = FVector2D(GrassFarStartDistance + 300.0f, GrassFarStartDistance + 2500.0f);
	}
	GrassJob = Job;
	Job->Task = UE::Tasks::Launch(TEXT("NeighborhoodGrass"), [Job]() { Job->Run(); }, UE::Tasks::ETaskPriority::BackgroundNormal);

	if (World && World->IsGameWorld() && HasActorBegunPlay())
	{
		GrassAddTimer = World->GetTimerManager().SetTimerForNextTick(this, &ANeighborhoodGenerator::AddNextGrassChunk);
	}
	else
	{
		Job->Task.Wait();
		while (GrassJob)
		{
			AddNextGrassChunk();
		}
	}
}

bool ANeighborhoodGenerator::IsFullyPlanted() const
{
	return GrassPlanHash != 0 && !GrassJob && !GetWorldTimerManager().IsTimerActive(GrassRebuildTimer);
}

void ANeighborhoodGenerator::ClearGrass()
{
	GrassJob.Reset();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(GrassAddTimer);
	}
	for (UInstancedStaticMeshComponent* Grass : GrassMeshes)
	{
		if (IsValid(Grass))
		{
			Grass->DestroyComponent();
		}
	}
	GrassMeshes.Reset();
	GrassSamples.Reset();
	GrassStartersSince = 0.0;
	GrassStartersQuietSince = 0.0;
	GrassStarterProxies = 0;
}

void ANeighborhoodGenerator::AddNextGrassChunk()
{
	if (!GrassJob)
	{
		return;
	}
	if (GrassJob->Task.IsCompleted())
	{
		if (GrassJob->NextChunk == 0)
		{
			int32 NearCount = 0;
			int32 FarCount = 0;
			for (const FNeighborhoodGrassJob::FChunk& Chunk : GrassJob->Chunks)
			{
				(Chunk.bFar ? FarCount : NearCount) += Chunk.bSample ? 0 : Chunk.Clumps.Num();
			}
			UE_LOG(LogTemp, Display, TEXT("[Grass] planted near %d, far %d clumps in %d pieces, %.0f ms in the background"),
				NearCount, FarCount, GrassJob->Chunks.Num(), GrassJob->WorkMs);
		}
		if (!GrassJob->Chunks.IsValidIndex(GrassJob->NextChunk))
		{
			GrassJob.Reset();
			return;
		}
		const double Start = FPlatformTime::Seconds();
		// Every shader that gets ready makes the engine recreate all the grass that is in (0.1-0.2 s with all of it in,
		// five times over, 2026-12-27). So the small starters go in first, and the rest once they have been left alone.
		if (GrassJob->NextChunk == GrassJob->StarterCount && GrassJob->StarterCount > 0 && !AreGrassStartersSettled(Start))
		{
			GrassAddTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ANeighborhoodGenerator::AddNextGrassChunk);
			return;
		}
		if (GrassJob->NextChunk == GrassJob->StarterCount)
		{
			for (UInstancedStaticMeshComponent* Sample : GrassSamples)
			{
				if (IsValid(Sample))
				{
					GrassMeshes.Remove(Sample);
					Sample->DestroyComponent();
				}
			}
			GrassSamples.Reset();
		}
		FNeighborhoodGrassJob::FChunk& Chunk = GrassJob->Chunks[GrassJob->NextChunk++];
		if (UStaticMesh* ClumpMesh = GrassClumpMeshes.IsValidIndex(Chunk.MeshIndex) ? GrassClumpMeshes[Chunk.MeshIndex].Get() : nullptr)
		{
			UGrassInstancedStaticMeshComponent* Grass = NewObject<UGrassInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
			// Static: as a movable one the renderer files every clump one by one. A static component cannot hang on the
			// movable root, so it stands on its own at the same place (the generator never moves in play).
			Grass->SetMobility(EComponentMobility::Static);
			Grass->SetRelativeTransform(GeneratorRoot->GetComponentTransform());
			Grass->SetStaticMesh(ClumpMesh);
			Grass->SetMaterial(0, GetGrassMaterial(ClumpMesh));
			Grass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Grass->SetCanEverAffectNavigation(false);
			Grass->SetCastShadow(false);
			Grass->bHasPerInstanceHitProxies = false;
			Grass->InstancingRandomSeed = GrassJob->NextChunk;  // never 0
			if (Chunk.bFar)
			{
				Grass->SetCullDistances(static_cast<int32>(GrassFarCullDistance * 0.85f), static_cast<int32>(GrassFarCullDistance));
				Grass->MinDrawDistance = Chunk.bSample ? 0.0f : GrassFarStartDistance;
				Grass->SetForcedLodModel(ClumpMesh->GetNumLODs());  // the last LOD (1-based; 0 = automatic)
			}
			else
			{
				Grass->SetCullDistances(static_cast<int32>(GrassCullDistance * 0.8f), static_cast<int32>(GrassCullDistance));
			}
			ApplyGrassRenderCost(Grass, Chunk.bFar);
			const int32 Count = Chunk.Clumps.Num();
			Grass->RegisterComponent();
			Grass->AcceptPrebuiltTree(Chunk.Tree, Chunk.OcclusionNodes, Count, Chunk.Instances.Get());
			GrassMeshes.Add(Grass);
			if (Chunk.bSample)
			{
				GrassSamples.Add(Grass);
			}
			UE_LOG(LogTemp, Display, TEXT("[Grass] added %d clumps in %.1f ms (%d pieces left)"), Count,
				(FPlatformTime::Seconds() - Start) * 1000.0, GrassJob->Chunks.Num() - GrassJob->NextChunk);
		}
		Chunk = FNeighborhoodGrassJob::FChunk();
	}
	UWorld* World = GetWorld();
	if (World && World->IsGameWorld() && HasActorBegunPlay())
	{
		GrassAddTimer = World->GetTimerManager().SetTimerForNextTick(this, &ANeighborhoodGenerator::AddNextGrassChunk);
	}
}

bool ANeighborhoodGenerator::AreGrassStartersSettled(double Now)
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return true;
	}
	// A recreated piece has a new scene proxy; one still waiting for its shaders has none.
	uint32 Proxies = 0;
	bool bWaiting = false;
	for (const UInstancedStaticMeshComponent* Grass : GrassMeshes)
	{
		if (IsValid(Grass))
		{
			Proxies = HashCombine(Proxies, GetTypeHash(Grass->SceneProxy));
			bWaiting |= Grass->SceneProxy == nullptr || Grass->IsPSOPrecaching();
		}
	}
	if (GrassStartersSince <= 0.0)
	{
		GrassStartersSince = Now;
	}
	if (Proxies != GrassStarterProxies || bWaiting)
	{
		GrassStarterProxies = Proxies;
		GrassStartersQuietSince = Now;
	}
	return Now - GrassStartersQuietSince >= GrassSettleSeconds || Now - GrassStartersSince >= GrassSettleMaxSeconds;
}

UMaterialInterface* ANeighborhoodGenerator::GetGrassMaterial(UStaticMesh* ClumpMesh)
{
	// Our colours on the clump's own material (the Cozy Nature grass has Color_Top / Color_Bottom).
	if (const TObjectPtr<UMaterialInterface>* Found = GrassMaterials.Find(ClumpMesh))
	{
		return *Found;
	}
	UMaterialInstanceDynamic* Colored = nullptr;
	if (UMaterialInterface* ClumpMaterial = ClumpMesh->GetMaterial(0))
	{
		Colored = UMaterialInstanceDynamic::Create(ClumpMaterial, this);
		Colored->SetVectorParameterValue(TEXT("Color_Top"), GrassTopColor);
		Colored->SetVectorParameterValue(TEXT("Color_Bottom"), GrassBottomColor);
	}
	GrassMaterials.Add(ClumpMesh, Colored);
	return Colored;
}

void ANeighborhoodGenerator::UpdateWindowLights()
{
	if (!IsValid(WindowMesh) || WindowOwners.Num() != WindowMesh->GetInstanceCount())
	{
		return;
	}
	// Synced clock: the server's world time on every machine (the editor preview has no game state and uses 0).
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
	const float MinHold = FMath::Max(0.5f, WindowLightHoldSeconds.X);
	const float MaxHold = FMath::Max(MinHold, WindowLightHoldSeconds.Y);

	TMap<int32, int32> LitPerHouse;
	int32 TowerWindows = 0;
	for (const int32 WindowOwner : WindowOwners)
	{
		TowerWindows += WindowOwner == INDEX_NONE ? 1 : 0;
	}
	const int32 TowerMaxLit = FMath::FloorToInt(TowerWindows * FMath::Lerp(TowerMaxLitShare, GloomTowerMaxLitShare, Gloom));
	const int32 HouseMaxLit = FMath::RoundToInt(FMath::Lerp(static_cast<float>(HouseMaxLitWindows), static_cast<float>(GloomHouseMaxLitWindows), Gloom));
	const uint32 LitThreshold = static_cast<uint32>(FMath::Lerp(LitWindowShare, GloomLitWindowShare, Gloom) * 10000.0f);
	int32 TowerLit = 0;
	bool bChanged = false;
	for (int32 Index = 0; Index < WindowOwners.Num(); ++Index)
	{
		// Each window has its own hold time and phase; within one hold slot its state is fixed, then it draws again.
		const uint32 WindowHash = HashCombine(static_cast<uint32>(Index), 0xC0FFEEu);
		const float Hold = FMath::Lerp(MinHold, MaxHold, (WindowHash & 0xFFFF) / 65535.0f);
		const double Phase = ((WindowHash >> 16) & 0xFFFF) / 65535.0 * Hold;
		const int64 Slot = static_cast<int64>(FMath::FloorToDouble((Now + Phase) / Hold));
		const uint32 SlotHash = HashCombine(WindowHash, GetTypeHash(Slot));
		bool bLit = (SlotHash % 10000) < LitThreshold;
		// Limits, in index order (the same on every machine).
		const int32 WindowOwner = WindowOwners[Index];
		if (bLit)
		{
			if (WindowOwner == INDEX_NONE)
			{
				bLit = TowerLit < TowerMaxLit;
				TowerLit += bLit ? 1 : 0;
			}
			else
			{
				int32& HouseLit = LitPerHouse.FindOrAdd(WindowOwner);
				bLit = HouseLit < HouseMaxLit;
				HouseLit += bLit ? 1 : 0;
			}
		}
		if (WindowLit[Index] != static_cast<uint8>(bLit))
		{
			WindowLit[Index] = static_cast<uint8>(bLit);
			WindowMesh->SetCustomDataValue(Index, 0, bLit ? 1.0f : 0.0f, false);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		WindowMesh->MarkRenderStateDirty();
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
	const FVector PlateLocal(FenceLine + GatePlateFront + 3.2f, 0.0f, GatePlateHeight);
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

		// Ordinary gates, from a stream of their own so they change nothing else about the layout.
		FRandomStream GateRandom(static_cast<int32>(HashCombine(GetTypeHash(GenerationSeed), GetTypeHash(HouseIndex + 0x6A7E))));
		if (!House.Hazards.Contains(EYardHazardType::FaultyGate) && !House.Hazards.Contains(EYardHazardType::ElectricFence)
			&& GateRandom.FRand() < OrdinaryGateChance)
		{
			const FTransform GateTransform(YardFrame.GetRotation(), YardFrame.TransformPosition(FVector(FenceLine, 0.0f, 0.0f)));
			if (AYardGate* Gate = World->SpawnActorDeferred<AYardGate>(AYardGate::StaticClass(), GateTransform, this, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				// The type is only a label here: an ordinary gate is no hazard and has none of its own.
				Gate->ConfigureForYard(this, EYardHazardType::FaultyGate, HouseIndex, YardFrame, FenceLine, HouseFrontOffset,
					House.HouseNumber, House.DeliveryAddressId, HazardLevel);
				Gate->FinishSpawning(GateTransform);
				SpawnedGates.Add(Gate);
			}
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
		for (AYardHazard* Gate : SpawnedGates)
		{
			if (IsValid(Gate))
			{
				Gate->Destroy();
			}
		}
	}
	SpawnedHazards.Reset();
	SpawnedGates.Reset();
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
	// Street lamps follow the roads. The grass keeps clear of the roads, so it is replanted when they arrive after the
	// houses (clients).
	RebuildNightLights();
	if (!Houses.IsEmpty())
	{
		RequestGrassRebuild();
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

void ANeighborhoodGenerator::OnRep_Gloom()
{
	RebuildNightLights();
	UpdateWindowLights();
	UpdateGloomAir();
}

void ANeighborhoodGenerator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANeighborhoodGenerator, GenerationSeed);
	DOREPLIFETIME(ANeighborhoodGenerator, RoadCells);
	DOREPLIFETIME(ANeighborhoodGenerator, Gloom);
	DOREPLIFETIME(ANeighborhoodGenerator, Houses);
	DOREPLIFETIME(ANeighborhoodGenerator, bHasVillaLot);
	DOREPLIFETIME(ANeighborhoodGenerator, VillaLot);
	DOREPLIFETIME(ANeighborhoodGenerator, VillaFloors);
	DOREPLIFETIME(ANeighborhoodGenerator, VillaNumber);
}
