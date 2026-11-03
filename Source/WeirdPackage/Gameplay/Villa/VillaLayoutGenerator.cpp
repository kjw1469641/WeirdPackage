// Copyright Epic Games, Inc. All Rights Reserved.

#include "VillaLayoutGenerator.h"

#include "VillaModule.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Gameplay/Data/VillaGenerationDefinition.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"

namespace
{
	struct FOpenVillaConnector
	{
		FTransform RelativeTransform = FTransform::Identity;
		int32 ParentPlacementIndex = INDEX_NONE;
		int32 ParentExitConnectorIndex = INDEX_NONE;
		int32 Depth = 0;
		int32 BranchDepth = 0;
		float OpeningWidth = 600.0f;
		float OpeningHeight = 400.0f;
		FName ConnectionType = TEXT("Interior");
	};

	struct FPlacedVillaBounds
	{
		int32 PlacementIndex = INDEX_NONE;
		TArray<FBox> Boxes;
	};
}

AVillaLayoutGenerator::AVillaLayoutGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	GeneratorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("GeneratorRoot"));
	SetRootComponent(GeneratorRoot);
	DropoffZoneClass = ADeliveryDropoffZone::StaticClass();
}

void AVillaLayoutGenerator::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && bGenerateOnBeginPlay)
	{
		const int32 RequestedSeed = bUseRandomSeed ? FMath::Rand() : GenerationSeed;
		GenerateVillaLayout(RequestedSeed);
	}
}

void AVillaLayoutGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearGeneratedActors();
	Super::EndPlay(EndPlayReason);
}

bool AVillaLayoutGenerator::GenerateVillaLayout(int32 RequestedSeed)
{
	if (!HasAuthority())
	{
		return false;
	}

	ClearGeneratedActors();
	GeneratedLayout.Reset();
	GenerationSeed = RequestedSeed;

	FString FailureReason;
	bool bGenerated = false;
	const int32 RetryCount = FMath::Max(1, GenerationDefinition ? GenerationDefinition->MaxLayoutRetries : 1);
	for (int32 AttemptIndex = 0; AttemptIndex < RetryCount; ++AttemptIndex)
	{
		GeneratedLayout.Reset();
		FRandomStream LayoutRandomStream(GenerationSeed + AttemptIndex * 7919);
		FRandomStream AddressRandomStream(GenerationSeed + 104729);
		if (BuildLayoutPlan(LayoutRandomStream, FailureReason)
			&& ValidateLayout(FailureReason)
			&& AssignDeliveryAddresses(AddressRandomStream, FailureReason))
		{
			bGenerated = true;
			break;
		}
	}

	if (!bGenerated)
	{
		GeneratedLayout.Reset();
		ReportGenerationFailure(FailureReason);
		ForceNetUpdate();
		return false;
	}

	RebuildGeneratedActors();
	SpawnDeliveryZones();
	ForceNetUpdate();
	int32 BranchModuleCount = 0;
	int32 AnomalyModuleCount = 0;
	int32 MaximumDepth = 0;
	int32 MaximumFloorIndex = 0;
	int32 RampStairCount = 0;
	int32 StraightStairCount = 0;
	int32 HalfTurnStairCount = 0;
	int32 GrandStairCount = 0;
	for (const FVillaModulePlacement& Placement : GeneratedLayout)
	{
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		if (ModuleCDO && ModuleCDO->GetExitConnectorRelativeTransforms().Num() > 1)
		{
			++BranchModuleCount;
		}
		AnomalyModuleCount += Placement.bAnomaly ? 1 : 0;
		MaximumDepth = FMath::Max(MaximumDepth, Placement.Depth);
		MaximumFloorIndex = FMath::Max(MaximumFloorIndex, Placement.FloorIndex);
		if (ModuleCDO && ModuleCDO->ModuleKind == EVillaModuleKind::Stair)
		{
			switch (ModuleCDO->StairStyle)
			{
			case EVillaStairStyle::Ramp: ++RampStairCount; break;
			case EVillaStairStyle::StraightSteps: ++StraightStairCount; break;
			case EVillaStairStyle::HalfTurn: ++HalfTurnStairCount; break;
			case EVillaStairStyle::Grand: ++GrandStairCount; break;
			default: break;
			}
		}
	}
	UE_LOG(
		LogTemp,
		Display,
		TEXT("Villa generation succeeded: Seed=%d Modules=%d Branches=%d Anomalies=%d Floors=%d MaxDepth=%d Stairs(Ramp=%d Straight=%d HalfTurn=%d Grand=%d) DeliveryZones=%d"),
		GenerationSeed,
		GeneratedLayout.Num(),
		BranchModuleCount,
		AnomalyModuleCount,
		MaximumFloorIndex + 1,
		MaximumDepth,
		RampStairCount,
		StraightStairCount,
		HalfTurnStairCount,
		GrandStairCount,
		SpawnedDropoffZones.Num());
	BP_OnVillaLayoutGenerated(GenerationSeed, GeneratedLayout.Num());
	return true;
}

bool AVillaLayoutGenerator::BuildLayoutPlan(FRandomStream& RandomStream, FString& OutFailureReason)
{
	if (!GenerationDefinition)
	{
		OutFailureReason = TEXT("GenerationDefinition is not assigned.");
		return false;
	}

	const TArray<TSubclassOf<AVillaModule>>& EntrancePool = GenerationDefinition->EntranceModules.IsEmpty()
		? GenerationDefinition->LobbyModules
		: GenerationDefinition->EntranceModules;
	TArray<TSubclassOf<AVillaModule>> ExpansionPool = GenerationDefinition->ExpansionModules;
	if (ExpansionPool.IsEmpty())
	{
		ExpansionPool.Append(GenerationDefinition->CorridorModules);
		ExpansionPool.Append(GenerationDefinition->StairModules);
	}

	if (EntrancePool.IsEmpty() || ExpansionPool.IsEmpty())
	{
		OutFailureReason = TEXT("Entrance and expansion module pools must contain at least one class.");
		return false;
	}

	const int32 MinModuleCount = FMath::Max(2, GenerationDefinition->MinModuleCount);
	const int32 MaxModuleCount = FMath::Max(MinModuleCount, GenerationDefinition->MaxModuleCount);
	const int32 TargetModuleCount = RandomStream.RandRange(MinModuleCount, MaxModuleCount);
	const int32 MinAnomalies = FMath::Max(0, GenerationDefinition->MinAnomalyModules);
	const int32 MaxAnomalies = FMath::Max(MinAnomalies, GenerationDefinition->MaxAnomalyModules);
	const int32 TargetAnomalyCount = RandomStream.RandRange(MinAnomalies, MaxAnomalies);
	const int32 MinFloorCount = FMath::Max(1, GenerationDefinition->MinFloors);
	const int32 MaxFloorCount = FMath::Max(MinFloorCount, GenerationDefinition->MaxFloors);
	const int32 TargetFloorCount = RandomStream.RandRange(MinFloorCount, MaxFloorCount);
	if (TargetAnomalyCount > 0 && GenerationDefinition->AnomalyModules.IsEmpty())
	{
		OutFailureReason = TEXT("The rules require anomaly modules, but the anomaly pool is empty.");
		return false;
	}

	TArray<FPlacedVillaBounds> OccupiedBounds;
	TArray<FOpenVillaConnector> OpenConnectors;

	auto ChooseWeightedClass = [&RandomStream](const TArray<TSubclassOf<AVillaModule>>& Pool, int32 Depth)
		-> TSubclassOf<AVillaModule>
	{
		float TotalWeight = 0.0f;
		TArray<TSubclassOf<AVillaModule>> EligibleClasses;
		for (const TSubclassOf<AVillaModule>& ModuleClass : Pool)
		{
			const AVillaModule* ModuleCDO = ModuleClass ? ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
			if (ModuleCDO && Depth >= ModuleCDO->MinimumDepth && Depth <= ModuleCDO->MaximumDepth)
			{
				EligibleClasses.Add(ModuleClass);
				TotalWeight += FMath::Max(0.01f, ModuleCDO->SelectionWeight);
			}
		}
		if (EligibleClasses.IsEmpty())
		{
			return nullptr;
		}

		float Pick = RandomStream.FRandRange(0.0f, TotalWeight);
		for (const TSubclassOf<AVillaModule>& ModuleClass : EligibleClasses)
		{
			const AVillaModule* ModuleCDO = ModuleClass->GetDefaultObject<AVillaModule>();
			Pick -= FMath::Max(0.01f, ModuleCDO->SelectionWeight);
			if (Pick <= 0.0f)
			{
				return ModuleClass;
			}
		}
		return EligibleClasses.Last();
	};

	auto TryPlaceModule = [&](const TArray<TSubclassOf<AVillaModule>>& Pool, const FOpenVillaConnector& Connector,
		bool bMainPath, int32& OutPlacementIndex) -> bool
	{
		TArray<TSubclassOf<AVillaModule>> RemainingClasses = Pool;
		const int32 AttemptCount = FMath::Min(
			FMath::Max(1, GenerationDefinition->MaxPlacementAttemptsPerModule),
			FMath::Max(1, RemainingClasses.Num()));
		for (int32 AttemptIndex = 0; AttemptIndex < AttemptCount; ++AttemptIndex)
		{
			const TSubclassOf<AVillaModule> CandidateClass = ChooseWeightedClass(RemainingClasses, Connector.Depth);
			if (!CandidateClass)
			{
				return false;
			}
			RemainingClasses.RemoveSingle(CandidateClass);
			const AVillaModule* CandidateCDO = CandidateClass->GetDefaultObject<AVillaModule>();
			const FVillaModuleConnector EntryDefinition = CandidateCDO->GetEntryConnectorDefinition();
			if (Connector.ParentPlacementIndex != INDEX_NONE
				&& (!FMath::IsNearlyEqual(Connector.OpeningWidth, EntryDefinition.OpeningWidth, 1.0f)
					|| !FMath::IsNearlyEqual(Connector.OpeningHeight, EntryDefinition.OpeningHeight, 1.0f)
					|| Connector.ConnectionType != EntryDefinition.ConnectionType))
			{
				continue;
			}
			// Align the candidate's actual entry socket with the selected parent
			// exit. Most modules enter at the actor origin; a half-turn stair enters
			// on its lower flight and therefore has a lateral socket offset.
			const FTransform CandidateTransform = CandidateCDO->GetEntryConnectorRelativeTransform().Inverse()
				* Connector.RelativeTransform;
			if (CandidateTransform.GetLocation().Size2D() > GenerationDefinition->MaxGenerationRadius)
			{
				continue;
			}

			const TArray<FBox> CandidateBounds = CandidateCDO->GetPlacementBoundsList(
				CandidateTransform, GenerationDefinition->PlacementBoundsInset);
			bool bOverlaps = false;
			for (const FPlacedVillaBounds& Existing : OccupiedBounds)
			{
				for (const FBox& CandidateBox : CandidateBounds)
				{
					for (const FBox& ExistingBox : Existing.Boxes)
					{
						if (CandidateBox.Intersect(ExistingBox))
						{
							bOverlaps = true;
							break;
						}
					}
					if (bOverlaps)
					{
						break;
					}
				}
				if (bOverlaps)
				{
					break;
				}
			}
			if (bOverlaps)
			{
				continue;
			}

			FVillaModulePlacement& Placement = GeneratedLayout.AddDefaulted_GetRef();
			OutPlacementIndex = GeneratedLayout.Num() - 1;
			Placement.ModuleClass = CandidateClass;
			Placement.RelativeTransform = CandidateTransform;
			Placement.ParentModuleIndex = Connector.ParentPlacementIndex;
			Placement.ParentExitConnectorIndex = Connector.ParentExitConnectorIndex;
			Placement.Depth = Connector.Depth;
			Placement.bMainPath = bMainPath;
			const float FloorHeight = FMath::Max(GenerationDefinition->FloorHeight, 1.0f);
			Placement.FloorIndex = FMath::Max(0, FMath::RoundToInt(CandidateTransform.GetLocation().Z / FloorHeight));
			Placement.ModuleId = FName(*FString::Printf(TEXT("Depth_%02d_Module_%03d"), Connector.Depth, GeneratedLayout.Num()));
			Placement.bAnomaly = CandidateCDO->bIsAnomalyModule;
			FPlacedVillaBounds& NewBounds = OccupiedBounds.AddDefaulted_GetRef();
			NewBounds.PlacementIndex = OutPlacementIndex;
			NewBounds.Boxes = CandidateBounds;

			if (Connector.ParentPlacementIndex != INDEX_NONE)
			{
				GeneratedLayout[Connector.ParentPlacementIndex].OpenExitConnectorIndices.AddUnique(
					Connector.ParentExitConnectorIndex);
			}

			if (!CandidateCDO->bTerminalModule)
			{
				const TArray<FVillaModuleConnector> CandidateExits = CandidateCDO->GetExitConnectorDefinitions();
				for (int32 ExitIndex = 0; ExitIndex < CandidateExits.Num(); ++ExitIndex)
				{
					const FVillaModuleConnector& ExitDefinition = CandidateExits[ExitIndex];
					FOpenVillaConnector& NewConnector = OpenConnectors.AddDefaulted_GetRef();
					NewConnector.RelativeTransform = FTransform(ExitDefinition.RelativeRotation, ExitDefinition.RelativeLocation)
						* CandidateTransform;
					NewConnector.ParentPlacementIndex = OutPlacementIndex;
					NewConnector.ParentExitConnectorIndex = ExitIndex;
					NewConnector.Depth = Connector.Depth + 1;
					NewConnector.BranchDepth = bMainPath ? 0 : Connector.BranchDepth + 1;
					NewConnector.OpeningWidth = ExitDefinition.OpeningWidth;
					NewConnector.OpeningHeight = ExitDefinition.OpeningHeight;
					NewConnector.ConnectionType = ExitDefinition.ConnectionType;
				}
			}
			return true;
		}
		return false;
	};

	FOpenVillaConnector RootConnector;
	RootConnector.Depth = 0;
	int32 RootPlacementIndex = INDEX_NONE;
	if (!TryPlaceModule(EntrancePool, RootConnector, true, RootPlacementIndex))
	{
		OutFailureReason = TEXT("Could not place the villa entrance module.");
		return false;
	}

	int32 PlacedAnomalyCount = GeneratedLayout[RootPlacementIndex].bAnomaly ? 1 : 0;
	int32 HighestReachedFloor = 0;

	// Build the guaranteed route first. Extra exits from junctions stay in the
	// open list and become optional branches only after this route succeeds.
	const int32 MinMainPathModules = FMath::Clamp(GenerationDefinition->MinMainPathModules, 3, TargetModuleCount);
	const int32 MaxMainPathModules = FMath::Clamp(
		GenerationDefinition->MaxMainPathModules, MinMainPathModules, TargetModuleCount);
	const int32 TargetMainPathModules = RandomStream.RandRange(MinMainPathModules, MaxMainPathModules);
	int32 CurrentMainPlacementIndex = RootPlacementIndex;
	while (GeneratedLayout.Num() < TargetMainPathModules)
	{
		TArray<int32> MainConnectorCandidates;
		for (int32 ConnectorIndex = 0; ConnectorIndex < OpenConnectors.Num(); ++ConnectorIndex)
		{
			if (OpenConnectors[ConnectorIndex].ParentPlacementIndex == CurrentMainPlacementIndex)
			{
				MainConnectorCandidates.Add(ConnectorIndex);
			}
		}
		if (MainConnectorCandidates.IsEmpty())
		{
			OutFailureReason = TEXT("The guaranteed main path reached a module with no usable exit.");
			return false;
		}
		const int32 SelectedListIndex = RandomStream.RandRange(0, MainConnectorCandidates.Num() - 1);
		const int32 ConnectorIndex = MainConnectorCandidates[SelectedListIndex];
		const FOpenVillaConnector Connector = OpenConnectors[ConnectorIndex];
		OpenConnectors.RemoveAt(ConnectorIndex);
		if (Connector.Depth > GenerationDefinition->MaxGraphDepth)
		{
			OutFailureReason = TEXT("The guaranteed main path exceeded MaxGraphDepth.");
			return false;
		}

		const int32 RemainingSlots = TargetMainPathModules - GeneratedLayout.Num();
		const int32 RemainingAnomalies = TargetAnomalyCount - PlacedAnomalyCount;
		const int32 RemainingFloorTransitions = FMath::Max(0, TargetFloorCount - 1 - HighestReachedFloor);
		const int32 ConnectorFloor = FMath::Max(0, FMath::RoundToInt(
			Connector.RelativeTransform.GetLocation().Z / FMath::Max(GenerationDefinition->FloorHeight, 1.0f)));
		const bool bForceStair = RemainingFloorTransitions > 0 && RemainingSlots <= RemainingFloorTransitions * 3;
		const bool bChooseStair = RemainingFloorTransitions > 0
			&& ConnectorFloor < TargetFloorCount - 1
			&& !GenerationDefinition->StairModules.IsEmpty()
			&& (bForceStair || RandomStream.FRand() < 0.28f);
		const bool bForceAnomaly = RemainingAnomalies > 0 && RemainingSlots <= RemainingAnomalies;
		const bool bChooseAnomaly = !bChooseStair && RemainingAnomalies > 0
			&& (bForceAnomaly || RandomStream.FRand() < 0.22f);
		const TArray<TSubclassOf<AVillaModule>>& SelectedPool = bChooseStair
			? GenerationDefinition->StairModules
			: (bChooseAnomaly ? GenerationDefinition->AnomalyModules : ExpansionPool);
		int32 NewPlacementIndex = INDEX_NONE;
		if (!TryPlaceModule(SelectedPool, Connector, true, NewPlacementIndex))
		{
			OutFailureReason = FString::Printf(
				TEXT("Could not continue the guaranteed main path at depth %d."), Connector.Depth);
			return false;
		}
		CurrentMainPlacementIndex = NewPlacementIndex;
		if (GeneratedLayout[NewPlacementIndex].bAnomaly)
		{
			++PlacedAnomalyCount;
		}
		HighestReachedFloor = FMath::Max(HighestReachedFloor, GeneratedLayout[NewPlacementIndex].FloorIndex);

	}

	if (HighestReachedFloor < TargetFloorCount - 1)
	{
		OutFailureReason = FString::Printf(
			TEXT("The guaranteed main path reached only %d/%d floors."), HighestReachedFloor + 1, TargetFloorCount);
		return false;
	}

	// Grow optional branches from the spare main-path sockets. Branch failures
	// are harmless: the owning module simply keeps that socket blocked.
	while (GeneratedLayout.Num() < TargetModuleCount && !OpenConnectors.IsEmpty())
	{
		const int32 ConnectorIndex = RandomStream.RandRange(0, OpenConnectors.Num() - 1);
		const FOpenVillaConnector Connector = OpenConnectors[ConnectorIndex];
		OpenConnectors.RemoveAtSwap(ConnectorIndex);
		if (Connector.Depth > GenerationDefinition->MaxGraphDepth
			|| Connector.BranchDepth >= GenerationDefinition->MaxBranchDepth)
		{
			continue;
		}

		const int32 RemainingSlots = TargetModuleCount - GeneratedLayout.Num();
		const int32 RemainingAnomalies = TargetAnomalyCount - PlacedAnomalyCount;
		const bool bForceAnomaly = RemainingAnomalies > 0 && RemainingSlots <= RemainingAnomalies;
		const bool bChooseAnomaly = RemainingAnomalies > 0
			&& (bForceAnomaly || RandomStream.FRand() < 0.22f);
		const TArray<TSubclassOf<AVillaModule>>& SelectedPool = bChooseAnomaly
			? GenerationDefinition->AnomalyModules
			: ExpansionPool;
		int32 NewPlacementIndex = INDEX_NONE;
		if (!TryPlaceModule(SelectedPool, Connector, false, NewPlacementIndex))
		{
			continue;
		}
		if (GeneratedLayout[NewPlacementIndex].bAnomaly)
		{
			++PlacedAnomalyCount;
		}

		while (OpenConnectors.Num() > GenerationDefinition->MaxOpenConnectorCount)
		{
			const int32 ExcessIndex = RandomStream.RandRange(0, OpenConnectors.Num() - 1);
			OpenConnectors.RemoveAtSwap(ExcessIndex);
		}
	}

	if (GeneratedLayout.Num() < MinModuleCount
		|| PlacedAnomalyCount < TargetAnomalyCount
		|| HighestReachedFloor < TargetFloorCount - 1)
	{
		OutFailureReason = FString::Printf(
			TEXT("The tree stopped early (modules %d/%d, anomalies %d/%d, floors %d/%d)."),
			GeneratedLayout.Num(), MinModuleCount, PlacedAnomalyCount, TargetAnomalyCount,
			HighestReachedFloor + 1, TargetFloorCount);
		return false;
	}

	// No end-cap actors are spawned. Any exit absent from
	// OpenExitConnectorIndices remains a solid part of the module shell.
	return true;
}

bool AVillaLayoutGenerator::ValidateLayout(FString& OutFailureReason) const
{
	if (GeneratedLayout.IsEmpty())
	{
		OutFailureReason = TEXT("The generated layout is empty.");
		return false;
	}

	TSet<int64> UsedParentSockets;
	TArray<TArray<FBox>> PlacementBounds;
	PlacementBounds.SetNum(GeneratedLayout.Num());
	for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
	{
		const FVillaModulePlacement& Placement = GeneratedLayout[PlacementIndex];
		if (!Placement.ModuleClass)
		{
			OutFailureReason = FString::Printf(TEXT("Placement %d has no module class."), PlacementIndex);
			return false;
		}
		if (PlacementIndex == 0)
		{
			if (Placement.ParentModuleIndex != INDEX_NONE || Placement.Depth != 0)
			{
				OutFailureReason = TEXT("The entrance is not the root of the layout tree.");
				return false;
			}
		}
		else if (Placement.ParentModuleIndex < 0 || Placement.ParentModuleIndex >= PlacementIndex)
		{
			OutFailureReason = FString::Printf(TEXT("Placement %d has an invalid parent."), PlacementIndex);
			return false;
		}
		else
		{
			const FVillaModulePlacement& ParentPlacement = GeneratedLayout[Placement.ParentModuleIndex];
			const AVillaModule* ParentCDO = ParentPlacement.ModuleClass
				? ParentPlacement.ModuleClass->GetDefaultObject<AVillaModule>()
				: nullptr;
			const TArray<FVillaModuleConnector> ParentExits = ParentCDO
				? ParentCDO->GetExitConnectorDefinitions()
				: TArray<FVillaModuleConnector>();
			const int32 ParentExitCount = ParentExits.Num();
			if (Placement.ParentExitConnectorIndex < 0 || Placement.ParentExitConnectorIndex >= ParentExitCount)
			{
				OutFailureReason = FString::Printf(
					TEXT("Placement %d has an invalid parent exit index %d."),
					PlacementIndex,
					Placement.ParentExitConnectorIndex);
				return false;
			}
			const int64 ParentSocketKey = (static_cast<int64>(Placement.ParentModuleIndex) << 32)
				| static_cast<uint32>(Placement.ParentExitConnectorIndex);
			if (UsedParentSockets.Contains(ParentSocketKey))
			{
				OutFailureReason = FString::Printf(
					TEXT("Parent socket %d:%d is connected more than once."),
					Placement.ParentModuleIndex, Placement.ParentExitConnectorIndex);
				return false;
			}
			UsedParentSockets.Add(ParentSocketKey);
			if (!ParentPlacement.OpenExitConnectorIndices.Contains(Placement.ParentExitConnectorIndex))
			{
				OutFailureReason = FString::Printf(
					TEXT("Placement %d uses a parent socket that is still marked blocked."), PlacementIndex);
				return false;
			}
			if (Placement.bMainPath && !ParentPlacement.bMainPath)
			{
				OutFailureReason = FString::Printf(
					TEXT("Main-path placement %d is parented to an optional branch."), PlacementIndex);
				return false;
			}

			const AVillaModule* ChildCDO = Placement.ModuleClass->GetDefaultObject<AVillaModule>();
			const FVillaModuleConnector& ParentExit = ParentExits[Placement.ParentExitConnectorIndex];
			const FVillaModuleConnector ChildEntry = ChildCDO->GetEntryConnectorDefinition();
			if (!FMath::IsNearlyEqual(ParentExit.OpeningWidth, ChildEntry.OpeningWidth, 1.0f)
				|| !FMath::IsNearlyEqual(ParentExit.OpeningHeight, ChildEntry.OpeningHeight, 1.0f)
				|| ParentExit.ConnectionType != ChildEntry.ConnectionType)
			{
				OutFailureReason = FString::Printf(
					TEXT("Placement %d connector profile does not match its parent exit."),
					PlacementIndex);
				return false;
			}

			const FTransform ParentSocketTransform = FTransform(ParentExit.RelativeRotation, ParentExit.RelativeLocation)
				* ParentPlacement.RelativeTransform;
			const FTransform ChildSocketTransform = ChildCDO->GetEntryConnectorRelativeTransform()
				* Placement.RelativeTransform;
			if (!ParentSocketTransform.GetLocation().Equals(ChildSocketTransform.GetLocation(), 1.0f)
				|| ParentSocketTransform.GetRotation().AngularDistance(ChildSocketTransform.GetRotation())
					> FMath::DegreesToRadians(0.1f))
			{
				OutFailureReason = FString::Printf(
					TEXT("Placement %d entry socket is not aligned with its parent exit."),
					PlacementIndex);
				return false;
			}
		}

		const AVillaModule* ModuleCDO = Placement.ModuleClass->GetDefaultObject<AVillaModule>();
		const int32 ExitCount = ModuleCDO->GetExitConnectorDefinitions().Num();
		TSet<int32> UniqueOpenExits;
		for (const int32 ExitIndex : Placement.OpenExitConnectorIndices)
		{
			if (ExitIndex < 0 || ExitIndex >= ExitCount || UniqueOpenExits.Contains(ExitIndex))
			{
				OutFailureReason = FString::Printf(
					TEXT("Placement %d has an invalid or duplicated open exit index %d."), PlacementIndex, ExitIndex);
				return false;
			}
			UniqueOpenExits.Add(ExitIndex);
		}
		if (Placement.RelativeTransform.GetLocation().Size2D() > GenerationDefinition->MaxGenerationRadius)
		{
			OutFailureReason = FString::Printf(TEXT("Placement %d exceeds the generation radius."), PlacementIndex);
			return false;
		}
		PlacementBounds[PlacementIndex] = ModuleCDO->GetPlacementBoundsList(
			Placement.RelativeTransform, GenerationDefinition->PlacementBoundsInset);
	}

	for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
	{
		for (const int32 OpenExitIndex : GeneratedLayout[PlacementIndex].OpenExitConnectorIndices)
		{
			const int64 SocketKey = (static_cast<int64>(PlacementIndex) << 32) | static_cast<uint32>(OpenExitIndex);
			if (!UsedParentSockets.Contains(SocketKey))
			{
				OutFailureReason = FString::Printf(
					TEXT("Placement %d exit %d is marked open without a connected child."),
					PlacementIndex, OpenExitIndex);
				return false;
			}
		}
		for (int32 OtherIndex = PlacementIndex + 1; OtherIndex < GeneratedLayout.Num(); ++OtherIndex)
		{
			for (const FBox& FirstBox : PlacementBounds[PlacementIndex])
			{
				for (const FBox& SecondBox : PlacementBounds[OtherIndex])
				{
					if (FirstBox.Intersect(SecondBox))
					{
						OutFailureReason = FString::Printf(
							TEXT("Placements %d and %d overlap after proxy generation."), PlacementIndex, OtherIndex);
						return false;
					}
				}
			}
		}
	}
	return true;
}

bool AVillaLayoutGenerator::AssignDeliveryAddresses(FRandomStream& RandomStream, FString& OutFailureReason)
{
	TArray<int32> EligiblePlacementIndices;
	for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
	{
		const FVillaModulePlacement& Placement = GeneratedLayout[PlacementIndex];
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		if (ModuleCDO && ModuleCDO->bCanHostDelivery)
		{
			EligiblePlacementIndices.Add(PlacementIndex);
		}
	}

	if (EligiblePlacementIndices.Num() < GenerationDefinition->DeliveryAddresses.Num())
	{
		OutFailureReason = FString::Printf(
			TEXT("The generated layout has %d delivery-capable modules, but %d addresses are configured."),
			EligiblePlacementIndices.Num(),
			GenerationDefinition->DeliveryAddresses.Num());
		return false;
	}

	for (int32 Index = EligiblePlacementIndices.Num() - 1; Index > 0; --Index)
	{
		EligiblePlacementIndices.Swap(Index, RandomStream.RandRange(0, Index));
	}

	for (int32 AddressIndex = 0; AddressIndex < GenerationDefinition->DeliveryAddresses.Num(); ++AddressIndex)
	{
		const FGeneratedVillaAddress& Address = GenerationDefinition->DeliveryAddresses[AddressIndex];
		if (Address.AddressId.IsNone())
		{
			OutFailureReason = FString::Printf(TEXT("Delivery address entry %d has an empty AddressId."), AddressIndex);
			return false;
		}

		FVillaModulePlacement& Placement = GeneratedLayout[EligiblePlacementIndices[AddressIndex]];
		Placement.DeliveryAddressId = Address.AddressId;
		FText RoundDisplayAddress;
		const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
		Placement.DisplayAddress = PackageGameInstance && PackageGameInstance->FindRoundDisplayAddress(Address.AddressId, RoundDisplayAddress)
			? RoundDisplayAddress
			: Address.DisplayAddress;
	}

	const int32 AssignedAddressCount = GenerationDefinition->DeliveryAddresses.Num();
	const int32 UnassignedRoomCount = EligiblePlacementIndices.Num() - AssignedAddressCount;
	TSet<FString> UsedDisplayAddresses;
	for (int32 AddressIndex = 0; AddressIndex < AssignedAddressCount; ++AddressIndex)
	{
		UsedDisplayAddresses.Add(GeneratedLayout[EligiblePlacementIndices[AddressIndex]].DisplayAddress.ToString());
	}

	TArray<FText> UnusedDisplayAddresses;
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (PackageGameInstance)
	{
		if (!PackageGameInstance->BuildUnusedRoundDisplayAddresses(
			UnassignedRoomCount,
			UsedDisplayAddresses,
			RandomStream,
			UnusedDisplayAddresses))
		{
			OutFailureReason = FString::Printf(
				TEXT("The random address pool cannot provide %d additional unique room labels."),
				UnassignedRoomCount);
			return false;
		}
	}
	else
	{
		// Construction scripts and commandlet verification run in an editor world
		// without a game instance. Keep those previews usable while reserving the
		// persisted round address mapping for actual play worlds.
		TArray<int32> CandidateUnitNumbers;
		for (int32 Floor = 1; Floor <= 9; ++Floor)
		{
			for (int32 RoomNumber = 1; RoomNumber <= 99; ++RoomNumber)
			{
				const int32 UnitNumber = (Floor * 100) + RoomNumber;
				if (!UsedDisplayAddresses.Contains(FString::Printf(TEXT("%d호"), UnitNumber)))
				{
					CandidateUnitNumbers.Add(UnitNumber);
				}
			}
		}

		for (int32 Index = CandidateUnitNumbers.Num() - 1; Index > 0; --Index)
		{
			CandidateUnitNumbers.Swap(Index, RandomStream.RandRange(0, Index));
		}
		if (CandidateUnitNumbers.Num() < UnassignedRoomCount)
		{
			OutFailureReason = FString::Printf(
				TEXT("The editor preview address pool cannot provide %d unique room labels."),
				UnassignedRoomCount);
			return false;
		}

		UnusedDisplayAddresses.Reserve(UnassignedRoomCount);
		for (int32 Index = 0; Index < UnassignedRoomCount; ++Index)
		{
			UnusedDisplayAddresses.Add(FText::Format(
				NSLOCTEXT("DeliveryAddress", "GeneratedEditorPreviewUnitNumber", "{0}호"),
				FText::AsNumber(CandidateUnitNumbers[Index])));
		}
	}

	for (int32 RoomIndex = 0; RoomIndex < UnassignedRoomCount; ++RoomIndex)
	{
		FVillaModulePlacement& Placement = GeneratedLayout[EligiblePlacementIndices[AssignedAddressCount + RoomIndex]];
		Placement.DisplayAddress = UnusedDisplayAddresses[RoomIndex];
	}

	return true;
}

void AVillaLayoutGenerator::RebuildGeneratedActors()
{
	for (AVillaModule* SpawnedModule : SpawnedModules)
	{
		if (IsValid(SpawnedModule))
		{
			SpawnedModule->Destroy();
		}
	}
	SpawnedModules.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FTransform GeneratorTransform = GetActorTransform();
	for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
	{
		const FVillaModulePlacement& Placement = GeneratedLayout[PlacementIndex];
		if (!Placement.ModuleClass)
		{
			continue;
		}

		const FTransform WorldTransform = Placement.RelativeTransform * GeneratorTransform;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AVillaModule* Module = World->SpawnActorDeferred<AVillaModule>(
			Placement.ModuleClass,
			WorldTransform,
			this,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Module)
		{
			continue;
		}

		Module->PrepareGeneratedConnectorState(Placement.OpenExitConnectorIndices);
		Module->FinishSpawning(WorldTransform);
		Module->ApplyGeneratedPlacement(
			Placement.ModuleId,
			Placement.FloorIndex,
			Placement.DeliveryAddressId,
			Placement.DisplayAddress,
			Placement.OpenExitConnectorIndices);
		SpawnedModules.Add(Module);
	}
}

void AVillaLayoutGenerator::SpawnDeliveryZones()
{
	if (!HasAuthority() || !DropoffZoneClass)
	{
		return;
	}

	for (ADeliveryDropoffZone* SpawnedZone : SpawnedDropoffZones)
	{
		if (IsValid(SpawnedZone))
		{
			SpawnedZone->Destroy();
		}
	}
	SpawnedDropoffZones.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FTransform GeneratorTransform = GetActorTransform();
	for (const FVillaModulePlacement& Placement : GeneratedLayout)
	{
		if (!Placement.ModuleClass || Placement.DisplayAddress.IsEmptyOrWhitespace())
		{
			continue;
		}

		const AVillaModule* ModuleCDO = Placement.ModuleClass->GetDefaultObject<AVillaModule>();
		if (!ModuleCDO || !ModuleCDO->bCanHostDelivery)
		{
			continue;
		}

		const FTransform ModuleWorldTransform = Placement.RelativeTransform * GeneratorTransform;
		const FTransform ZoneWorldTransform = ModuleCDO->GetDeliveryMarkerRelativeTransform() * ModuleWorldTransform;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADeliveryDropoffZone* DropoffZone = World->SpawnActor<ADeliveryDropoffZone>(DropoffZoneClass, ZoneWorldTransform, SpawnParameters);
		if (DropoffZone)
		{
			DropoffZone->ConfigureDeliveryAddress(Placement.DeliveryAddressId, Placement.DisplayAddress);
			SpawnedDropoffZones.Add(DropoffZone);
		}
	}
}

void AVillaLayoutGenerator::ClearGeneratedActors()
{
	for (AVillaModule* SpawnedModule : SpawnedModules)
	{
		if (IsValid(SpawnedModule))
		{
			SpawnedModule->Destroy();
		}
	}
	SpawnedModules.Reset();

	if (HasAuthority())
	{
		for (ADeliveryDropoffZone* SpawnedZone : SpawnedDropoffZones)
		{
			if (IsValid(SpawnedZone))
			{
				SpawnedZone->Destroy();
			}
		}
	}
	SpawnedDropoffZones.Reset();
}

void AVillaLayoutGenerator::OnRep_GeneratedLayout()
{
	RebuildGeneratedActors();
	BP_OnVillaLayoutGenerated(GenerationSeed, GeneratedLayout.Num());
}

void AVillaLayoutGenerator::ReportGenerationFailure(const FString& Reason)
{
	UE_LOG(LogTemp, Error, TEXT("Villa generation failed: %s"), *Reason);
	BP_OnVillaGenerationFailed(Reason);
}

void AVillaLayoutGenerator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVillaLayoutGenerator, GenerationSeed);
	DOREPLIFETIME(AVillaLayoutGenerator, GeneratedLayout);
}
