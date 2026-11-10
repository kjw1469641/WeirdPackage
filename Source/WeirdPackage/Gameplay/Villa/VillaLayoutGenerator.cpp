// Copyright Epic Games, Inc. All Rights Reserved.

#include "VillaLayoutGenerator.h"

#include "VillaModule.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Gameplay/Data/VillaGenerationDefinition.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Gameplay/Neighborhood/NeighborhoodGenerator.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"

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

	/** Keeps the villa stream independent from other generators seeded by the same round seed. */
	constexpr uint32 VillaSeedSalt = 0x56494C4Cu;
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
		int32 RequestedSeed = GenerationSeed;
		if (bUseRandomSeed)
		{
			UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
			RequestedSeed = PackageGameInstance
				? static_cast<int32>(HashCombine(static_cast<uint32>(PackageGameInstance->GetOrCreateRoundWorldSeed()), VillaSeedSalt))
				: FMath::Rand();
		}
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
	if (!GenerationDefinition)
	{
		ReportGenerationFailure(TEXT("GenerationDefinition is not assigned."));
		ForceNetUpdate();
		return false;
	}

	// The round's world band sizes the villa. If that layout cannot be built, fall back to the
	// definition's own sizes and then to a few other seeds, so a round never starts without a villa.
	struct FGenerationPlan
	{
		UVillaGenerationDefinition* Definition = nullptr;
		int32 Seed = 0;
	};
	TArray<FGenerationPlan> Plans;
	UVillaGenerationDefinition* BaseDefinition = MakeBaseDefinition();
	UVillaGenerationDefinition* RoundDefinition = MakeRoundDefinition(BaseDefinition);
	Plans.Add({RoundDefinition, RequestedSeed});
	if (RoundDefinition != BaseDefinition)
	{
		Plans.Add({BaseDefinition, RequestedSeed});
	}
	for (int32 FallbackIndex = 1; FallbackIndex <= FallbackSeedCount; ++FallbackIndex)
	{
		Plans.Add({BaseDefinition, RequestedSeed + FallbackIndex * 104729});
	}

	FString FailureReason;
	bool bGenerated = false;
	for (const FGenerationPlan& Plan : Plans)
	{
		ActiveDefinition = Plan.Definition;
		GenerationSeed = Plan.Seed;
		if (TryGenerateWithActiveDefinition(FailureReason))
		{
			bGenerated = true;
			break;
		}
		UE_LOG(LogTemp, Warning, TEXT("Villa generation plan failed (seed %d, %s): %s"),
			Plan.Seed, Plan.Definition == BaseDefinition ? TEXT("base sizes") : TEXT("round sizes"), *FailureReason);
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

UVillaGenerationDefinition* AVillaLayoutGenerator::MakeBaseDefinition()
{
	// In the neighbourhood map, house addresses get houses; the villa only builds doors for the rest.
	UWorld* World = GetWorld();
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!World || !PackageGameInstance || PackageGameInstance->GetRoundHouseNumbers().IsEmpty()
		|| !TActorIterator<ANeighborhoodGenerator>(World))
	{
		return GenerationDefinition;
	}
	UVillaGenerationDefinition* BaseDefinition = DuplicateObject<UVillaGenerationDefinition>(GenerationDefinition, this);
	BaseDefinition->DeliveryAddresses.RemoveAll([PackageGameInstance](const FGeneratedVillaAddress& Address)
	{
		return PackageGameInstance->IsRoundHouseAddress(Address.AddressId);
	});
	return BaseDefinition;
}

UVillaGenerationDefinition* AVillaLayoutGenerator::MakeRoundDefinition(UVillaGenerationDefinition* BaseDefinition)
{
	const UWorld* World = GetWorld();
	const AWeirdPackageGameMode* DeliveryGameMode = World ? World->GetAuthGameMode<AWeirdPackageGameMode>() : nullptr;
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const FDeliveryWorldBand* Band = DeliveryGameMode && DeliveryGameMode->RoundDefinition
		? DeliveryGameMode->RoundDefinition->FindWorldBand(PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1)
		: nullptr;
	if (!Band)
	{
		return BaseDefinition;
	}

	UVillaGenerationDefinition* RoundDefinition = DuplicateObject<UVillaGenerationDefinition>(BaseDefinition, this);
	RoundDefinition->MinModuleCount = FMath::Max(2, Band->MinimumVillaModules);
	RoundDefinition->MaxModuleCount = FMath::Max(RoundDefinition->MinModuleCount, Band->MaximumVillaModules);
	RoundDefinition->MinFloors = FMath::Max(1, Band->MinimumVillaFloors);
	RoundDefinition->MaxFloors = FMath::Max(RoundDefinition->MinFloors, Band->MaximumVillaFloors);
	RoundDefinition->MinAnomalyModules = FMath::Max(0, Band->MinimumVillaAnomalies);
	RoundDefinition->MaxAnomalyModules = FMath::Max(RoundDefinition->MinAnomalyModules, Band->MaximumVillaAnomalies);
	// Order labels were printed in the warehouse; the villa must reach the highest floor they name.
	if (PackageGameInstance)
	{
		for (const FGeneratedVillaAddress& Address : RoundDefinition->DeliveryAddresses)
		{
			int32 UnitNumber = 0;
			if (PackageGameInstance->FindRoundDisplayUnitNumber(Address.AddressId, UnitNumber))
			{
				RoundDefinition->MinFloors = FMath::Max(RoundDefinition->MinFloors, UnitNumber / 100);
			}
		}
		RoundDefinition->MaxFloors = FMath::Max(RoundDefinition->MaxFloors, RoundDefinition->MinFloors);
	}
	// The guaranteed main route has to fit in a smaller early-round budget.
	RoundDefinition->MinMainPathModules = FMath::Min(RoundDefinition->MinMainPathModules, RoundDefinition->MinModuleCount);
	RoundDefinition->MaxMainPathModules = FMath::Min(RoundDefinition->MaxMainPathModules, RoundDefinition->MaxModuleCount);
	return RoundDefinition;
}

bool AVillaLayoutGenerator::TryGenerateWithActiveDefinition(FString& OutFailureReason)
{
	const int32 RetryCount = FMath::Max(1, ActiveDefinition->MaxLayoutRetries);
	for (int32 AttemptIndex = 0; AttemptIndex < RetryCount; ++AttemptIndex)
	{
		GeneratedLayout.Reset();
		FRandomStream LayoutRandomStream(GenerationSeed + AttemptIndex * 7919);
		FRandomStream AddressRandomStream(GenerationSeed + 104729);
		if (BuildLayoutPlan(LayoutRandomStream, OutFailureReason)
			&& ValidateLayout(OutFailureReason)
			&& AssignDeliveryAddresses(AddressRandomStream, OutFailureReason))
		{
			return true;
		}
	}
	return false;
}

bool AVillaLayoutGenerator::BuildLayoutPlan(FRandomStream& RandomStream, FString& OutFailureReason)
{
	if (!ActiveDefinition)
	{
		OutFailureReason = TEXT("GenerationDefinition is not assigned.");
		return false;
	}

	const TArray<TSubclassOf<AVillaModule>>& EntrancePool = ActiveDefinition->EntranceModules.IsEmpty()
		? ActiveDefinition->LobbyModules
		: ActiveDefinition->EntranceModules;
	TArray<TSubclassOf<AVillaModule>> ExpansionPool = ActiveDefinition->ExpansionModules;
	if (ExpansionPool.IsEmpty())
	{
		ExpansionPool.Append(ActiveDefinition->CorridorModules);
		ExpansionPool.Append(ActiveDefinition->StairModules);
	}

	if (EntrancePool.IsEmpty() || ExpansionPool.IsEmpty())
	{
		OutFailureReason = TEXT("Entrance and expansion module pools must contain at least one class.");
		return false;
	}

	const int32 MinModuleCount = FMath::Max(2, ActiveDefinition->MinModuleCount);
	const int32 MaxModuleCount = FMath::Max(MinModuleCount, ActiveDefinition->MaxModuleCount);
	const int32 TargetModuleCount = RandomStream.RandRange(MinModuleCount, MaxModuleCount);
	const int32 MinAnomalies = FMath::Max(0, ActiveDefinition->MinAnomalyModules);
	const int32 MaxAnomalies = FMath::Max(MinAnomalies, ActiveDefinition->MaxAnomalyModules);
	const int32 TargetAnomalyCount = RandomStream.RandRange(MinAnomalies, MaxAnomalies);
	const int32 MinFloorCount = FMath::Max(1, ActiveDefinition->MinFloors);
	const int32 MaxFloorCount = FMath::Max(MinFloorCount, ActiveDefinition->MaxFloors);
	const int32 TargetFloorCount = RandomStream.RandRange(MinFloorCount, MaxFloorCount);
	if (TargetAnomalyCount > 0 && ActiveDefinition->AnomalyModules.IsEmpty())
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
			FMath::Max(1, ActiveDefinition->MaxPlacementAttemptsPerModule),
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
			if (CandidateTransform.GetLocation().Size2D() > ActiveDefinition->MaxGenerationRadius)
			{
				continue;
			}

			const TArray<FBox> CandidateBounds = CandidateCDO->GetPlacementBoundsList(
				CandidateTransform, ActiveDefinition->PlacementBoundsInset);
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
			const float FloorHeight = FMath::Max(ActiveDefinition->FloorHeight, 1.0f);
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
	const int32 MinMainPathModules = FMath::Clamp(ActiveDefinition->MinMainPathModules, 3, TargetModuleCount);
	const int32 MaxMainPathModules = FMath::Clamp(
		ActiveDefinition->MaxMainPathModules, MinMainPathModules, TargetModuleCount);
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
		if (Connector.Depth > ActiveDefinition->MaxGraphDepth)
		{
			OutFailureReason = TEXT("The guaranteed main path exceeded MaxGraphDepth.");
			return false;
		}

		const int32 RemainingSlots = TargetMainPathModules - GeneratedLayout.Num();
		const int32 RemainingAnomalies = TargetAnomalyCount - PlacedAnomalyCount;
		const int32 RemainingFloorTransitions = FMath::Max(0, TargetFloorCount - 1 - HighestReachedFloor);
		const int32 ConnectorFloor = FMath::Max(0, FMath::RoundToInt(
			Connector.RelativeTransform.GetLocation().Z / FMath::Max(ActiveDefinition->FloorHeight, 1.0f)));
		const bool bForceStair = RemainingFloorTransitions > 0 && RemainingSlots <= RemainingFloorTransitions * 3;
		const bool bChooseStair = RemainingFloorTransitions > 0
			&& ConnectorFloor < TargetFloorCount - 1
			&& !ActiveDefinition->StairModules.IsEmpty()
			&& (bForceStair || RandomStream.FRand() < 0.28f);
		const bool bForceAnomaly = RemainingAnomalies > 0 && RemainingSlots <= RemainingAnomalies;
		const bool bChooseAnomaly = !bChooseStair && RemainingAnomalies > 0
			&& (bForceAnomaly || RandomStream.FRand() < 0.22f);
		const TArray<TSubclassOf<AVillaModule>>& SelectedPool = bChooseStair
			? ActiveDefinition->StairModules
			: (bChooseAnomaly ? ActiveDefinition->AnomalyModules : ExpansionPool);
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
		if (Connector.Depth > ActiveDefinition->MaxGraphDepth
			|| Connector.BranchDepth >= ActiveDefinition->MaxBranchDepth)
		{
			continue;
		}

		const int32 RemainingSlots = TargetModuleCount - GeneratedLayout.Num();
		const int32 RemainingAnomalies = TargetAnomalyCount - PlacedAnomalyCount;
		const bool bForceAnomaly = RemainingAnomalies > 0 && RemainingSlots <= RemainingAnomalies;
		const bool bChooseAnomaly = RemainingAnomalies > 0
			&& (bForceAnomaly || RandomStream.FRand() < 0.22f);
		const TArray<TSubclassOf<AVillaModule>>& SelectedPool = bChooseAnomaly
			? ActiveDefinition->AnomalyModules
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

		while (OpenConnectors.Num() > ActiveDefinition->MaxOpenConnectorCount)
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
		if (Placement.RelativeTransform.GetLocation().Size2D() > ActiveDefinition->MaxGenerationRadius)
		{
			OutFailureReason = FString::Printf(TEXT("Placement %d exceeds the generation radius."), PlacementIndex);
			return false;
		}
		PlacementBounds[PlacementIndex] = ModuleCDO->GetPlacementBoundsList(
			Placement.RelativeTransform, ActiveDefinition->PlacementBoundsInset);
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
	struct FDoorCandidate
	{
		int32 PlacementIndex = INDEX_NONE;
		int32 DoorSlotIndex = INDEX_NONE;
		int32 Floor = 1;
		/** Door position in generator space. */
		FVector Location = FVector::ZeroVector;
	};

	// Unit doors only exist on wall slots of straight corridors and halls (AVillaModule::DoorSlots).
	TArray<FDoorCandidate> FreeDoors;
	for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
	{
		FVillaModulePlacement& Placement = GeneratedLayout[PlacementIndex];
		Placement.Doors.Reset();
		Placement.DeliveryAddressId = NAME_None;
		Placement.DisplayAddress = FText::GetEmpty();
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		for (int32 SlotIndex = 0; ModuleCDO && SlotIndex < ModuleCDO->DoorSlots.Num(); ++SlotIndex)
		{
			FreeDoors.Add({PlacementIndex, SlotIndex, Placement.FloorIndex + 1,
				Placement.RelativeTransform.TransformPosition(ModuleCDO->DoorSlots[SlotIndex].RelativeLocation)});
		}
	}
	for (int32 Index = FreeDoors.Num() - 1; Index > 0; --Index)
	{
		FreeDoors.Swap(Index, RandomStream.RandRange(0, Index));
	}

	if (FreeDoors.Num() < ActiveDefinition->DeliveryAddresses.Num())
	{
		OutFailureReason = FString::Printf(
			TEXT("The generated layout has %d unit door slots, but %d addresses are configured."),
			FreeDoors.Num(),
			ActiveDefinition->DeliveryAddresses.Num());
		return false;
	}

	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	TSet<int32> UsedUnitNumbers;
	// Numbered doors keep MinDoorSpacing apart so each has room for packages (floors are 420 cm apart,
	// so the distance check only bites within a floor). Order doors prefer, in turn: their label's floor
	// and spaced, their label's floor, spaced anywhere, anything. Decoys accept spaced doors only.
	TArray<FVector> TakenDoorLocations;
	const float MinDoorSpacingSquared = FMath::Square(FMath::Max(0.0f, ActiveDefinition->MinDoorSpacing));
	auto IsSpaced = [&TakenDoorLocations, MinDoorSpacingSquared](const FDoorCandidate& Door)
	{
		for (const FVector& TakenLocation : TakenDoorLocations)
		{
			if (FVector::DistSquared(TakenLocation, Door.Location) < MinDoorSpacingSquared)
			{
				return false;
			}
		}
		return true;
	};
	auto TakeDoor = [&FreeDoors, &TakenDoorLocations, &IsSpaced](int32 PreferredFloor, bool bSpacedOnly, FDoorCandidate& OutDoor) -> bool
	{
		int32 Chosen = FreeDoors.IndexOfByPredicate([&](const FDoorCandidate& Door) { return Door.Floor == PreferredFloor && IsSpaced(Door); });
		if (Chosen == INDEX_NONE && !bSpacedOnly)
		{
			Chosen = FreeDoors.IndexOfByPredicate([PreferredFloor](const FDoorCandidate& Door) { return Door.Floor == PreferredFloor; });
		}
		if (Chosen == INDEX_NONE)
		{
			Chosen = FreeDoors.IndexOfByPredicate(IsSpaced);
		}
		if (Chosen == INDEX_NONE && !bSpacedOnly && !FreeDoors.IsEmpty())
		{
			Chosen = 0;
		}
		if (Chosen == INDEX_NONE)
		{
			return false;
		}
		OutDoor = FreeDoors[Chosen];
		FreeDoors.RemoveAt(Chosen);
		TakenDoorLocations.Add(OutDoor.Location);
		return true;
	};
	auto AddDoor = [this](const FDoorCandidate& Door, FName AddressId, const FText& Label, int32 UnitNumber)
	{
		FVillaModulePlacement& Placement = GeneratedLayout[Door.PlacementIndex];
		FVillaDoorAssignment& Assignment = Placement.Doors.AddDefaulted_GetRef();
		Assignment.DoorSlotIndex = Door.DoorSlotIndex;
		Assignment.DeliveryAddressId = AddressId;
		Assignment.DisplayAddress = Label;
		Assignment.UnitNumber = UnitNumber;
		if (Placement.Doors.Num() == 1)
		{
			Placement.DeliveryAddressId = AddressId;
			Placement.DisplayAddress = Label;
		}
	};

	// Order addresses go to a door on the floor their warehouse label names ("304호" -> floor 3).
	for (int32 AddressIndex = 0; AddressIndex < ActiveDefinition->DeliveryAddresses.Num(); ++AddressIndex)
	{
		const FGeneratedVillaAddress& Address = ActiveDefinition->DeliveryAddresses[AddressIndex];
		if (Address.AddressId.IsNone())
		{
			OutFailureReason = FString::Printf(TEXT("Delivery address entry %d has an empty AddressId."), AddressIndex);
			return false;
		}

		FText Label = Address.DisplayAddress;
		int32 UnitNumber = 0;
		const bool bHasRoundLabel = PackageGameInstance
			&& PackageGameInstance->FindRoundDisplayAddress(Address.AddressId, Label)
			&& PackageGameInstance->FindRoundDisplayUnitNumber(Address.AddressId, UnitNumber);
		FDoorCandidate Door;
		TakeDoor(bHasRoundLabel ? UnitNumber / 100 : INDEX_NONE, false, Door);
		if (bHasRoundLabel && Door.Floor != UnitNumber / 100)
		{
			UE_LOG(LogTemp, Warning, TEXT("Villa: no free door on floor %d for %s; placed on floor %d."),
				UnitNumber / 100, *Label.ToString(), Door.Floor);
		}
		if (bHasRoundLabel)
		{
			UsedUnitNumbers.Add(UnitNumber);
		}
		AddDoor(Door, Address.AddressId, Label, bHasRoundLabel ? UnitNumber : 0);
	}

	// A few decoy doors carry real-looking numbers for the floor they are on.
	const int32 MinRoomNumber = PackageGameInstance ? PackageGameInstance->GetRoundAddressMinRoomNumber() : 1;
	const int32 MaxRoomNumber = PackageGameInstance ? PackageGameInstance->GetRoundAddressMaxRoomNumber() : 8;
	const int32 DecoyCount = FMath::Min(FMath::Max(0, ActiveDefinition->MaxDecoyDoors), FreeDoors.Num());
	for (int32 DecoyIndex = 0; DecoyIndex < DecoyCount; ++DecoyIndex)
	{
		FDoorCandidate Door;
		if (!TakeDoor(INDEX_NONE, true, Door))
		{
			break;
		}
		TArray<int32> FreeUnitNumbers;
		for (int32 RoomNumber = MinRoomNumber; RoomNumber <= MaxRoomNumber; ++RoomNumber)
		{
			const int32 UnitNumber = Door.Floor * 100 + RoomNumber;
			if (!UsedUnitNumbers.Contains(UnitNumber))
			{
				FreeUnitNumbers.Add(UnitNumber);
			}
		}
		if (FreeUnitNumbers.IsEmpty())
		{
			continue;
		}
		const int32 UnitNumber = FreeUnitNumbers[RandomStream.RandRange(0, FreeUnitNumbers.Num() - 1)];
		UsedUnitNumbers.Add(UnitNumber);
		const int32 VillaNumber = PackageGameInstance ? PackageGameInstance->GetRoundVillaNumber() : INDEX_NONE;
		AddDoor(Door, NAME_None, UWeirdPackageGameInstance::MakeVillaUnitAddress(VillaNumber, UnitNumber), UnitNumber);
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
		TArray<int32> LabeledDoorSlots;
		for (const FVillaDoorAssignment& Door : Placement.Doors)
		{
			LabeledDoorSlots.Add(Door.DoorSlotIndex);
		}
		Module->ApplyGeneratedPlacement(
			Placement.ModuleId,
			Placement.FloorIndex,
			Placement.DeliveryAddressId,
			Placement.DisplayAddress,
			Placement.OpenExitConnectorIndices,
			LabeledDoorSlots);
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
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		if (!ModuleCDO)
		{
			continue;
		}

		const FTransform ModuleWorldTransform = Placement.RelativeTransform * GeneratorTransform;
		for (const FVillaDoorAssignment& Door : Placement.Doors)
		{
			const FTransform ZoneWorldTransform = ModuleCDO->GetDoorZoneRelativeTransform(Door.DoorSlotIndex) * ModuleWorldTransform;
			FActorSpawnParameters SpawnParameters;
			SpawnParameters.Owner = this;
			SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ADeliveryDropoffZone* DropoffZone = World->SpawnActor<ADeliveryDropoffZone>(DropoffZoneClass, ZoneWorldTransform, SpawnParameters);
			if (DropoffZone)
			{
				// The door plate shows the unit number only; the full address stays on the package label.
				DropoffZone->ConfigureDeliveryAddress(Door.DeliveryAddressId, Door.DisplayAddress,
					Door.UnitNumber > 0 ? UWeirdPackageGameInstance::MakeUnitPlateText(Door.UnitNumber) : FText::GetEmpty());
				// The zone sits DoorZoneDistance out in the corridor; pull the plate back onto the door's face.
				DropoffZone->SetPlateSurfaceOffset(FMath::Max(0.0f,
					ModuleCDO->DoorZoneDistance - AVillaModule::DoorPanelThickness - ADeliveryDropoffZone::PlateDepth - 0.3f));
				SpawnedDropoffZones.Add(DropoffZone);
			}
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
