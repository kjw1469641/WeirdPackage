// Copyright Epic Games, Inc. All Rights Reserved.

#include "HedgeMazeHazard.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Used for a maze placed by hand in a map (no generator yard): the generator's default lot. */
	constexpr float FallbackYardHalfSize = 1140.0f;
	constexpr float FallbackHouseFrontOffset = 300.0f;
}

AHedgeMazeHazard::AHedgeMazeHazard()
{
	PrimaryActorTick.bCanEverTick = false;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Hedges = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Hedges"));
	Hedges->SetupAttachment(HazardRoot);
	Hedges->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Hedges->SetCanEverAffectNavigation(false);
	if (CubeMesh.Succeeded())
	{
		Hedges->SetStaticMesh(CubeMesh.Object);
	}
}

void AHedgeMazeHazard::ApplyHazardLevel(int32 Level)
{
	Columns = FMath::Clamp(FMath::RoundToInt(ColumnsByLevel.Get(Level)), 1, 31);
}

void AHedgeMazeHazard::BeginPlay()
{
	// Root on the ground at the middle of the house front wall, X toward the road.
	if (HasAuthority())
	{
		if (HasYard())
		{
			SetActorLocationAndRotation(YardToWorld(FVector(HouseFrontOffset, 0.0f, 0.0f)), YardFrame.GetRotation());
		}
		// New every round (the neighbourhood seed changes), different per house, the same on every machine.
		MazeSeed = IsValid(Generator)
			? static_cast<int32>(HashCombine(GetTypeHash(Generator->GenerationSeed), GetTypeHash(HouseIndex)))
			: FMath::Rand();
	}
	Super::BeginPlay();

	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Material->SetVectorParameterValue(TEXT("Color"), HedgeColor);
		Hedges->SetMaterial(0, Material);
	}
	BuildMaze();
}

void AHedgeMazeHazard::OnRep_MazeSeed()
{
	// The seed normally arrives with the actor; rebuild only if it changed after BeginPlay.
	if (HasActorBegunPlay())
	{
		BuildMaze();
	}
}

void AHedgeMazeHazard::BuildMaze()
{
	Hedges->ClearInstances();
	const int32 RowCount = FMath::Max(Rows, 1);
	const int32 ColumnCount = FMath::Max(Columns, 1);

	const float HalfSize = HasYard() ? YardHalfSize : FallbackYardHalfSize;
	const float FrontOffset = HasYard() ? HouseFrontOffset : FallbackHouseFrontOffset;
	// Maze area in the actor frame (X from the house front wall): porch edge to just inside the front fence.
	const float BackX = PorchDepth;
	const float FrontX = HalfSize - FrontOffset - FenceThickness * 0.5f - HedgeThickness * 0.5f;
	const float HalfY = HalfSize - FenceThickness * 0.5f - HedgeThickness * 0.5f;
	if (FrontX <= BackX + HedgeThickness || HalfY <= HedgeThickness)
	{
		return;
	}
	const float CellX = (FrontX - BackX) / RowCount;
	const float CellY = HalfY * 2.0f / ColumnCount;
	const int32 DoorColumn = ColumnCount / 2;

	FRandomStream Random(MazeSeed);
	TArray<uint8> Links;
	CarveMaze(Random, Links);
	SolutionLength = CountSolutionCells(Links);

	TArray<FTransform> Boxes;
	auto AddHedge = [this, &Boxes](const FVector& Center, const FVector& Size)
	{
		Boxes.Add(FTransform(FRotator::ZeroRotator, Center, Size / 100.0f));
	};
	const float Z = HedgeHeight * 0.5f;

	// Hedges across X (between rows). Line 0 is the porch edge (exit gap), the last line the fence (entrance gap).
	for (int32 Line = 0; Line <= RowCount; ++Line)
	{
		const float X = BackX + Line * CellX;
		for (int32 Column = 0; Column < ColumnCount; ++Column)
		{
			bool bWall;
			if (Line == 0 || Line == RowCount)
			{
				bWall = Column != DoorColumn;
			}
			else
			{
				bWall = !(Links[(Line - 1) * ColumnCount + Column] & LinkFront);
			}
			if (bWall)
			{
				AddHedge(FVector(X, -HalfY + (Column + 0.5f) * CellY, Z), FVector(HedgeThickness, CellY + HedgeThickness, HedgeHeight));
			}
		}
	}
	// Hedges along X (between columns), closed at both sides.
	for (int32 Line = 0; Line <= ColumnCount; ++Line)
	{
		const float Y = -HalfY + Line * CellY;
		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const bool bWall = Line == 0 || Line == ColumnCount || !(Links[Row * ColumnCount + Line - 1] & LinkLeft);
			if (bWall)
			{
				AddHedge(FVector(BackX + (Row + 0.5f) * CellX, Y, Z), FVector(CellX + HedgeThickness, HedgeThickness, HedgeHeight));
			}
		}
	}
	Hedges->AddInstances(Boxes, false);
	bMazeBuilt = true;

	if (HasAuthority())
	{
		UE_LOG(LogTemp, Log, TEXT("[HedgeMaze] house %d seed %d: %dx%d, %d hedges, route %d cells"),
			HouseIndex, MazeSeed, RowCount, ColumnCount, Boxes.Num(), SolutionLength);
	}
	BP_OnMazeBuilt();
}

void AHedgeMazeHazard::CarveMaze(FRandomStream& Random, TArray<uint8>& Links) const
{
	const int32 RowCount = FMath::Max(Rows, 1);
	const int32 ColumnCount = FMath::Max(Columns, 1);
	Links.Init(0, RowCount * ColumnCount);
	TArray<bool> Visited;
	Visited.Init(false, RowCount * ColumnCount);

	struct FStep
	{
		int32 DeltaRow;
		int32 DeltaColumn;
		uint8 Link;
		uint8 Opposite;
	};
	static const FStep Steps[] = {
		{1, 0, LinkFront, LinkBack},
		{-1, 0, LinkBack, LinkFront},
		{0, 1, LinkLeft, LinkRight},
		{0, -1, LinkRight, LinkLeft},
	};

	// Depth-first from the gate cell: every cell is reached exactly once, so there is exactly one route.
	TArray<int32> Stack;
	const int32 Start = (RowCount - 1) * ColumnCount + ColumnCount / 2;
	Stack.Add(Start);
	Visited[Start] = true;
	while (!Stack.IsEmpty())
	{
		const int32 Cell = Stack.Last();
		const int32 Row = Cell / ColumnCount;
		const int32 Column = Cell % ColumnCount;
		int32 Options[4];
		int32 OptionCount = 0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 NextRow = Row + Steps[Index].DeltaRow;
			const int32 NextColumn = Column + Steps[Index].DeltaColumn;
			if (NextRow >= 0 && NextRow < RowCount && NextColumn >= 0 && NextColumn < ColumnCount
				&& !Visited[NextRow * ColumnCount + NextColumn])
			{
				Options[OptionCount++] = Index;
			}
		}
		if (OptionCount == 0)
		{
			Stack.Pop();
			continue;
		}
		const FStep& Step = Steps[Options[Random.RandRange(0, OptionCount - 1)]];
		const int32 Next = (Row + Step.DeltaRow) * ColumnCount + Column + Step.DeltaColumn;
		Links[Cell] |= Step.Link;
		Links[Next] |= Step.Opposite;
		Visited[Next] = true;
		Stack.Add(Next);
	}
}

int32 AHedgeMazeHazard::CountSolutionCells(const TArray<uint8>& Links) const
{
	const int32 RowCount = FMath::Max(Rows, 1);
	const int32 ColumnCount = FMath::Max(Columns, 1);
	const int32 Start = (RowCount - 1) * ColumnCount + ColumnCount / 2;
	const int32 Goal = ColumnCount / 2;
	TArray<int32> Distance;
	Distance.Init(INDEX_NONE, Links.Num());
	TArray<int32> Queue = {Start};
	Distance[Start] = 1;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 Cell = Queue[Head];
		if (Cell == Goal)
		{
			return Distance[Cell];
		}
		const int32 Row = Cell / ColumnCount;
		const int32 Column = Cell % ColumnCount;
		auto Visit = [&](bool bLinked, int32 Next)
		{
			if (bLinked && Distance[Next] == INDEX_NONE)
			{
				Distance[Next] = Distance[Cell] + 1;
				Queue.Add(Next);
			}
		};
		Visit((Links[Cell] & LinkFront) && Row + 1 < RowCount, Cell + ColumnCount);
		Visit((Links[Cell] & LinkBack) && Row > 0, Cell - ColumnCount);
		Visit((Links[Cell] & LinkLeft) && Column + 1 < ColumnCount, Cell + 1);
		Visit((Links[Cell] & LinkRight) && Column > 0, Cell - 1);
	}
	return 0;
}

void AHedgeMazeHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHedgeMazeHazard, MazeSeed);
}
