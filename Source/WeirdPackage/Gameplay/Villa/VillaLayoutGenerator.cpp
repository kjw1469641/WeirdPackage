// Copyright Epic Games, Inc. All Rights Reserved.

#include "VillaLayoutGenerator.h"

#include "VillaModule.h"
#include "VillaCorridorHazards.h"
#include "WeirdPackage/Core/Data/DeliveryRoundDefinition.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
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
#if !UE_BUILD_SHIPPING
		// Comparisons and profiling: the same villa every run ("-WPVillaSeed=1234").
		FParse::Value(FCommandLine::Get(), TEXT("WPVillaSeed="), RequestedSeed);
#endif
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
	// Decoy doors must outnumber order doors; only if no plan manages that is a villa with fewer decoys accepted.
	for (const bool bStrictDecoys : {true, false})
	{
		bRequireDecoyMajority = bStrictDecoys;
		for (const FGenerationPlan& Plan : Plans)
		{
			ActiveDefinition = Plan.Definition;
			GenerationSeed = Plan.Seed;
			if (TryGenerateWithActiveDefinition(FailureReason))
			{
				bGenerated = true;
				break;
			}
			UE_LOG(LogTemp, Warning, TEXT("Villa generation plan failed (seed %d, %s%s): %s"),
				Plan.Seed, Plan.Definition == BaseDefinition ? TEXT("base sizes") : TEXT("round sizes"),
				bStrictDecoys ? TEXT("") : TEXT(", decoys relaxed"), *FailureReason);
		}
		if (bGenerated)
		{
			break;
		}
	}
	bRequireDecoyMajority = true;

	if (!bGenerated)
	{
		GeneratedLayout.Reset();
		ReportGenerationFailure(FailureReason);
		ForceNetUpdate();
		return false;
	}

	RebuildGeneratedActors();
	SpawnDeliveryZones();
	PlaceCorridorHazards();
	ForceNetUpdate();
	int32 BranchModuleCount = 0;
	int32 AnomalyModuleCount = 0;
	int32 MaximumDepth = 0;
	int32 MaximumFloorIndex = 0;
	int32 RampStairCount = 0;
	int32 StraightStairCount = 0;
	int32 HalfTurnStairCount = 0;
	int32 GrandStairCount = 0;
	int32 LoopExitCount = 0;
	for (const FVillaModulePlacement& Placement : GeneratedLayout)
	{
		LoopExitCount += Placement.LoopExitConnectorIndices.Num();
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
		TEXT("Villa generation succeeded: Seed=%d Modules=%d Branches=%d Anomalies=%d Floors=%d MaxDepth=%d Stairs(Ramp=%d Straight=%d HalfTurn=%d Grand=%d) Loops=%d DeliveryZones=%d"),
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
		LoopExitCount / 2,
		SpawnedDropoffZones.Num());
	BP_OnVillaLayoutGenerated(GenerationSeed, GeneratedLayout.Num());
	return true;
}

UVillaGenerationDefinition* AVillaLayoutGenerator::MakeBaseDefinition()
{
	// Doors only for this round's villa addresses (the definition lists every order slot). In the neighbourhood
	// map, house addresses get houses instead; a villa-only map still takes them.
	UWorld* World = GetWorld();
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	if (!World || !PackageGameInstance || !PackageGameInstance->HasRoundDisplayAddresses())
	{
		return GenerationDefinition;
	}
	const bool bHasNeighbourhood = static_cast<bool>(TActorIterator<ANeighborhoodGenerator>(World));
	UVillaGenerationDefinition* BaseDefinition = DuplicateObject<UVillaGenerationDefinition>(GenerationDefinition, this);
	BaseDefinition->RemoveGatedModules(bDebugUnlockRoundGatedModules ? MAX_int32 : PackageGameInstance->GetDeliveryRoundNumber());
	BaseDefinition->DeliveryAddresses.RemoveAll([PackageGameInstance, bHasNeighbourhood](const FGeneratedVillaAddress& Address)
	{
		if (PackageGameInstance->IsRoundHouseAddress(Address.AddressId))
		{
			return bHasNeighbourhood;
		}
		int32 UnitNumber = 0;
		return !PackageGameInstance->FindRoundDisplayUnitNumber(Address.AddressId, UnitNumber);
	});
	return BaseDefinition;
}

UVillaGenerationDefinition* AVillaLayoutGenerator::MakeRoundDefinition(UVillaGenerationDefinition* BaseDefinition)
{
	const UWorld* World = GetWorld();
	const AWeirdPackageGameMode* DeliveryGameMode = World ? World->GetAuthGameMode<AWeirdPackageGameMode>() : nullptr;
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	FDeliveryWorldBand ResolvedBand;
	const FDeliveryWorldBand* Band = DeliveryGameMode && DeliveryGameMode->RoundDefinition
		&& DeliveryGameMode->RoundDefinition->ResolveWorldBand(PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1, ResolvedBand)
		? &ResolvedBand
		: nullptr;
	if (!Band)
	{
		return BaseDefinition;
	}

	UVillaGenerationDefinition* RoundDefinition = DuplicateObject<UVillaGenerationDefinition>(BaseDefinition, this);
	RoundDefinition->RemoveGatedModules(bDebugUnlockRoundGatedModules ? MAX_int32
		: PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1);
	RoundDefinition->MinModuleCount = FMath::Max(2, Band->MinimumVillaModules);
	RoundDefinition->MaxModuleCount = FMath::Max(RoundDefinition->MinModuleCount, Band->MaximumVillaModules);
	RoundDefinition->MinFloors = FMath::Max(1, Band->MinimumVillaFloors);
	RoundDefinition->MaxFloors = FMath::Max(RoundDefinition->MinFloors, Band->MaximumVillaFloors);
	RoundDefinition->MinAnomalyModules = FMath::Max(0, Band->MinimumVillaAnomalies);
	RoundDefinition->MaxAnomalyModules = FMath::Max(RoundDefinition->MinAnomalyModules, Band->MaximumVillaAnomalies);
	RoundDefinition->MisplacedUnitChance = FMath::Clamp(Band->MisplacedUnitChance, 0.0f, 1.0f);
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

	// Heights are counted in half floors: even levels are whole floors, odd ones half floors.
	const float HalfFloorHeight = FMath::Max(ActiveDefinition->FloorHeight, 2.0f) * 0.5f;
	auto LevelAt = [HalfFloorHeight](float Z) { return FMath::RoundToInt(Z / HalfFloorHeight); };
	auto LevelRise = [HalfFloorHeight](const AVillaModule* ModuleCDO)
	{
		return ModuleCDO ? FMath::RoundToInt(ModuleCDO->VerticalRise / HalfFloorHeight) : 0;
	};
	const int32 TopLevel = (TargetFloorCount - 1) * 2;
	TArray<TSubclassOf<AVillaModule>> FullStairPool;
	TArray<TSubclassOf<AVillaModule>> HalfStairPool;
	for (const TSubclassOf<AVillaModule>& StairClass : ActiveDefinition->StairModules)
	{
		const AVillaModule* StairCDO = StairClass ? StairClass->GetDefaultObject<AVillaModule>() : nullptr;
		if (StairCDO)
		{
			(LevelRise(StairCDO) % 2 != 0 ? HalfStairPool : FullStairPool).Add(StairClass);
		}
	}

	// 0 at the entrance, 1 at DepthWeightFullDepth and deeper.
	auto DepthAlpha = [this](int32 Depth)
	{
		return FMath::Clamp(static_cast<float>(Depth) / static_cast<float>(FMath::Max(1, DepthWeightFullDepth)), 0.0f, 1.0f);
	};
	auto ModuleWeight = [&DepthAlpha](const AVillaModule* ModuleCDO, int32 Depth)
	{
		return FMath::Max(0.01f, ModuleCDO->SelectionWeight
			* FMath::Lerp(ModuleCDO->ShallowWeightScale, ModuleCDO->DeepWeightScale, DepthAlpha(Depth)));
	};
	auto ChooseWeightedClass = [&RandomStream, &ModuleWeight](const TArray<TSubclassOf<AVillaModule>>& Pool, int32 Depth)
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
				TotalWeight += ModuleWeight(ModuleCDO, Depth);
			}
		}
		if (EligibleClasses.IsEmpty())
		{
			return nullptr;
		}

		float Pick = RandomStream.FRandRange(0.0f, TotalWeight);
		for (const TSubclassOf<AVillaModule>& ModuleClass : EligibleClasses)
		{
			Pick -= ModuleWeight(ModuleClass->GetDefaultObject<AVillaModule>(), Depth);
			if (Pick <= 0.0f)
			{
				return ModuleClass;
			}
		}
		return EligibleClasses.Last();
	};
	// Link bans and per-villa caps: classes that may not go behind this parent, or have hit their limit.
	// A climb that has run out of slots may chain stairs: reaching every floor matters more than the ban.
	bool bStairChainAllowed = false;
	auto IsClassAllowedHere = [this, &bStairChainAllowed](const AVillaModule* CandidateCDO, const AVillaModule* ParentCDO)
	{
		if (CandidateCDO->MaxPerVilla > 0)
		{
			int32 Used = 0;
			for (const FVillaModulePlacement& Existing : GeneratedLayout)
			{
				Used += Existing.ModuleClass == CandidateCDO->GetClass() ? 1 : 0;
			}
			if (Used >= CandidateCDO->MaxPerVilla)
			{
				return false;
			}
		}
		if (!ParentCDO)
		{
			return true;
		}
		return !(bDisallowStairAfterStair && !bStairChainAllowed && ParentCDO->ModuleKind == EVillaModuleKind::Stair && CandidateCDO->ModuleKind == EVillaModuleKind::Stair)
			&& !(bDisallowAnomalyAfterAnomaly && ParentCDO->bIsAnomalyModule && CandidateCDO->bIsAnomalyModule);
	};

	auto TryPlaceModule = [&](const TArray<TSubclassOf<AVillaModule>>& Pool, const FOpenVillaConnector& Connector,
		bool bMainPath, int32& OutPlacementIndex) -> bool
	{
		TArray<TSubclassOf<AVillaModule>> RemainingClasses = Pool;
		const int32 AttemptCount = FMath::Min(
			FMath::Max(1, ActiveDefinition->MaxPlacementAttemptsPerModule),
			FMath::Max(1, RemainingClasses.Num()));
		// The same module twice in a row reads as one long copy-paste; the parent's class is tried only
		// after every other class in the pool has failed here.
		const TSubclassOf<AVillaModule> ParentClass = GeneratedLayout.IsValidIndex(Connector.ParentPlacementIndex)
			? GeneratedLayout[Connector.ParentPlacementIndex].ModuleClass
			: nullptr;
		const AVillaModule* ParentCDO = ParentClass ? ParentClass->GetDefaultObject<AVillaModule>() : nullptr;
		RemainingClasses.RemoveAll([&IsClassAllowedHere, ParentCDO](const TSubclassOf<AVillaModule>& ModuleClass)
		{
			const AVillaModule* ModuleCDO = ModuleClass ? ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
			return !ModuleCDO || !IsClassAllowedHere(ModuleCDO, ParentCDO);
		});
		bool bHoldingBackParentClass = ParentClass && RemainingClasses.Num() > 1 && RemainingClasses.Remove(ParentClass) > 0;
		for (int32 AttemptIndex = 0; AttemptIndex < AttemptCount; ++AttemptIndex)
		{
			TSubclassOf<AVillaModule> CandidateClass = ChooseWeightedClass(RemainingClasses, Connector.Depth);
			if (!CandidateClass && bHoldingBackParentClass)
			{
				bHoldingBackParentClass = false;
				RemainingClasses.Add(ParentClass);
				CandidateClass = ChooseWeightedClass(RemainingClasses, Connector.Depth);
			}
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
			// From a half floor only another half flight leads on; a whole flight would end between floors again.
			const int32 CandidateLevel = FMath::Max(0, LevelAt(CandidateTransform.GetLocation().Z));
			const int32 CandidateRise = LevelRise(CandidateCDO);
			if (CandidateLevel % 2 != 0 && CandidateRise != 0 && CandidateRise % 2 == 0)
			{
				continue;
			}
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
			Placement.LevelIndex = CandidateLevel;
			Placement.FloorIndex = CandidateLevel / 2;
			Placement.bHalfFloor = CandidateLevel % 2 != 0;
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
	int32 HighestReachedLevel = 0;
	int32 MainPathLevel = 0;
	int32 MainModulesOnLevel = 1;

	// Build the guaranteed route first. Extra exits from junctions stay in the
	// open list and become optional branches only after this route succeeds.
	const int32 MinMainPathModules = FMath::Clamp(ActiveDefinition->MinMainPathModules, 3, TargetModuleCount);
	const int32 MaxMainPathModules = FMath::Clamp(
		ActiveDefinition->MaxMainPathModules, MinMainPathModules, TargetModuleCount);
	const int32 TargetMainPathModules = RandomStream.RandRange(MinMainPathModules, MaxMainPathModules);
	int32 CurrentMainPlacementIndex = RootPlacementIndex;
	FString MainPathFailure;
	int32 ConsecutiveBacktracks = 0;
	int32 TotalBacktracks = 0;
	// Test aid: modules that must appear once; a forced placement undone by backtracking goes back on the list.
	TArray<TSubclassOf<AVillaModule>> PendingForcedModules = DebugForcedModules;
	PendingForcedModules.RemoveAll([](const TSubclassOf<AVillaModule>& ModuleClass) { return !ModuleClass; });
	TMap<int32, TSubclassOf<AVillaModule>> ForcedPlacements;
	auto TryPlaceForced = [&](const FOpenVillaConnector& Connector, bool bMainPath, int32& OutPlacementIndex)
	{
		for (int32 ForcedIndex = 0; ForcedIndex < PendingForcedModules.Num(); ++ForcedIndex)
		{
			const TSubclassOf<AVillaModule> ForcedClass = PendingForcedModules[ForcedIndex];
			const AVillaModule* ForcedCDO = ForcedClass->GetDefaultObject<AVillaModule>();
			if (Connector.Depth >= ForcedCDO->MinimumDepth
				&& TryPlaceModule(TArray<TSubclassOf<AVillaModule>>{ForcedClass}, Connector, bMainPath, OutPlacementIndex))
			{
				ForcedPlacements.Add(OutPlacementIndex, ForcedClass);
				PendingForcedModules.RemoveAt(ForcedIndex);
				return true;
			}
		}
		return false;
	};
	auto AnomalyChanceAt = [this, &DepthAlpha](int32 Depth)
	{
		return 0.22f * FMath::Lerp(AnomalyChanceDepthScale.X, AnomalyChanceDepthScale.Y, DepthAlpha(Depth));
	};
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
			// Backtrack (DunGen): take the stuck module out; its parent then tries its remaining exits.
			if (CurrentMainPlacementIndex == RootPlacementIndex
				|| CurrentMainPlacementIndex != GeneratedLayout.Num() - 1
				|| ConsecutiveBacktracks >= BacktrackConsecutiveLimit
				|| TotalBacktracks >= BacktrackTotalLimit)
			{
				OutFailureReason = MainPathFailure.IsEmpty()
					? TEXT("The guaranteed main path reached a module with no usable exit.")
					: MainPathFailure;
				return false;
			}
			const int32 RemovedIndex = CurrentMainPlacementIndex;
			const FVillaModulePlacement Removed = GeneratedLayout[RemovedIndex];
			OpenConnectors.RemoveAll([RemovedIndex](const FOpenVillaConnector& Open) { return Open.ParentPlacementIndex == RemovedIndex; });
			OccupiedBounds.RemoveAll([RemovedIndex](const FPlacedVillaBounds& Bounds) { return Bounds.PlacementIndex == RemovedIndex; });
			GeneratedLayout[Removed.ParentModuleIndex].OpenExitConnectorIndices.Remove(Removed.ParentExitConnectorIndex);
			if (const TSubclassOf<AVillaModule>* ForcedClass = ForcedPlacements.Find(RemovedIndex))
			{
				PendingForcedModules.Add(*ForcedClass);
				ForcedPlacements.Remove(RemovedIndex);
			}
			PlacedAnomalyCount -= Removed.bAnomaly ? 1 : 0;
			GeneratedLayout.RemoveAt(RemovedIndex);
			CurrentMainPlacementIndex = Removed.ParentModuleIndex;
			HighestReachedLevel = 0;
			MainPathLevel = 0;
			MainModulesOnLevel = 0;
			for (const FVillaModulePlacement& MainPlacement : GeneratedLayout)
			{
				HighestReachedLevel = FMath::Max(HighestReachedLevel, MainPlacement.LevelIndex);
				MainModulesOnLevel = MainPlacement.LevelIndex == MainPathLevel ? MainModulesOnLevel + 1 : 1;
				MainPathLevel = MainPlacement.LevelIndex;
			}
			++ConsecutiveBacktracks;
			++TotalBacktracks;
			continue;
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
		const int32 ConnectorLevel = FMath::Max(0, LevelAt(Connector.RelativeTransform.GetLocation().Z));
		const bool bOnHalfFloor = ConnectorLevel % 2 != 0;
		const int32 RemainingLevels = FMath::Max(0, TopLevel - ConnectorLevel);
		// Slots the climb still needs: a few corridors before leaving a half floor, then about three per floor.
		const int32 HalfFloorStay = bOnHalfFloor ? FMath::Max(0, MinHalfFloorMainModules - MainModulesOnLevel) + 1 : 0;
		const int32 NeededSlots = HalfFloorStay + (RemainingLevels / 2) * 3;
		const bool bForceStair = RemainingLevels > 0 && RemainingSlots <= NeededSlots;
		bool bChooseStair = false;
		const TArray<TSubclassOf<AVillaModule>>* StairPool = nullptr;
		const TArray<TSubclassOf<AVillaModule>>* FallbackStairPool = nullptr;
		if (bOnHalfFloor)
		{
			// Half floors on the main path always lie between two whole floors, so a half flight leads on up.
			StairPool = &HalfStairPool;
			bChooseStair = RemainingLevels > 0 && !HalfStairPool.IsEmpty()
				&& (bForceStair || (MainModulesOnLevel >= MinHalfFloorMainModules && RandomStream.FRand() < 0.35f));
		}
		else
		{
			const bool bViaHalfFloor = !HalfStairPool.IsEmpty() && RandomStream.FRand() < HalfFloorChance;
			StairPool = bViaHalfFloor || FullStairPool.IsEmpty() ? &HalfStairPool : &FullStairPool;
			FallbackStairPool = StairPool == &HalfStairPool ? &FullStairPool : &HalfStairPool;
			bChooseStair = RemainingLevels > 0 && !StairPool->IsEmpty()
				&& (bForceStair || RandomStream.FRand() < 0.28f);
		}
		const bool bForceAnomaly = RemainingAnomalies > 0 && RemainingSlots <= RemainingAnomalies;
		const bool bChooseAnomaly = !bChooseStair && RemainingAnomalies > 0
			&& (bForceAnomaly || RandomStream.FRand() < AnomalyChanceAt(Connector.Depth));
		const TArray<TSubclassOf<AVillaModule>>& SelectedPool = bChooseStair
			? *StairPool
			: (bChooseAnomaly ? ActiveDefinition->AnomalyModules : ExpansionPool);
		int32 NewPlacementIndex = INDEX_NONE;
		bStairChainAllowed = bForceStair;
		// A stair or anomaly that does not fit here (too shallow, no room) does not end the attempt:
		// a plain module carries the route on, and the stair or anomaly comes later.
		const bool bPlaced = TryPlaceForced(Connector, true, NewPlacementIndex)
			|| TryPlaceModule(SelectedPool, Connector, true, NewPlacementIndex)
			|| (bChooseStair && FallbackStairPool && !FallbackStairPool->IsEmpty()
				&& TryPlaceModule(*FallbackStairPool, Connector, true, NewPlacementIndex))
			|| ((bChooseStair || bChooseAnomaly) && TryPlaceModule(ExpansionPool, Connector, true, NewPlacementIndex));
		bStairChainAllowed = false;
		if (!bPlaced)
		{
			// That exit stays a wall; the loop tries the module's other exits before giving up.
			MainPathFailure = FString::Printf(
				TEXT("Could not continue the guaranteed main path at depth %d."), Connector.Depth);
			continue;
		}
		CurrentMainPlacementIndex = NewPlacementIndex;
		ConsecutiveBacktracks = 0;
		if (GeneratedLayout[NewPlacementIndex].bAnomaly)
		{
			++PlacedAnomalyCount;
		}
		const int32 NewLevel = GeneratedLayout[NewPlacementIndex].LevelIndex;
		HighestReachedLevel = FMath::Max(HighestReachedLevel, NewLevel);
		MainModulesOnLevel = NewLevel == MainPathLevel ? MainModulesOnLevel + 1 : 1;
		MainPathLevel = NewLevel;
	}

	if (HighestReachedLevel < TopLevel)
	{
		OutFailureReason = FString::Printf(
			TEXT("The guaranteed main path reached only %d/%d floors."), HighestReachedLevel / 2 + 1, TargetFloorCount);
		return false;
	}

	// Door demand: every floor named on a warehouse label needs unit doors of its own (plus a few spare), or the
	// order ends up on another floor's door. Branches grow from short floors first. A villa played on its own has
	// no labels, so nothing changes there.
	TMap<int32, int32> DoorDeficitByFloor;
	if (const UWeirdPackageGameInstance* LabelGameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		for (const FGeneratedVillaAddress& Address : ActiveDefinition->DeliveryAddresses)
		{
			int32 UnitNumber = 0;
			if (LabelGameInstance->FindRoundDisplayUnitNumber(Address.AddressId, UnitNumber) && UnitNumber / 100 >= 1)
			{
				DoorDeficitByFloor.FindOrAdd(UnitNumber / 100) += 1;
			}
		}
		for (TPair<int32, int32>& Deficit : DoorDeficitByFloor)
		{
			Deficit.Value += FMath::Max(0, LabelFloorSpareDoors);
		}
	}
	auto CountPlacementDoors = [this, &DoorDeficitByFloor](int32 PlacementIndex)
	{
		const FVillaModulePlacement& Placement = GeneratedLayout[PlacementIndex];
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		if (int32* Deficit = ModuleCDO ? DoorDeficitByFloor.Find(Placement.FloorIndex + 1) : nullptr)
		{
			*Deficit -= ModuleCDO->DoorSlots.Num();
		}
	};
	for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
	{
		CountPlacementDoors(PlacementIndex);
	}
	auto IsShortFloorConnector = [&DoorDeficitByFloor, &LevelAt](const FOpenVillaConnector& Connector)
	{
		const int32* Deficit = DoorDeficitByFloor.Find(FMath::Max(0, LevelAt(Connector.RelativeTransform.GetLocation().Z)) / 2 + 1);
		return Deficit && *Deficit > 0;
	};
	auto HasDoorDeficit = [&DoorDeficitByFloor]()
	{
		for (const TPair<int32, int32>& Deficit : DoorDeficitByFloor)
		{
			if (Deficit.Value > 0)
			{
				return true;
			}
		}
		return false;
	};
	// On a short floor a branch stays on that floor (no stairs), so its doors count there.
	TArray<TSubclassOf<AVillaModule>> FlatExpansionPool = ExpansionPool.FilterByPredicate([](const TSubclassOf<AVillaModule>& ModuleClass)
	{
		const AVillaModule* ModuleCDO = ModuleClass ? ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		return ModuleCDO && ModuleCDO->ModuleKind != EVillaModuleKind::Stair;
	});
	const int32 MaxDoorBranchModuleCount = TargetModuleCount + FMath::Max(0, LabelFloorExtraModules);

	// Grow optional branches from the spare main-path sockets. Branch failures
	// are harmless: the owning module simply keeps that socket blocked.
	while (!OpenConnectors.IsEmpty()
		&& (GeneratedLayout.Num() < TargetModuleCount || (HasDoorDeficit() && GeneratedLayout.Num() < MaxDoorBranchModuleCount)))
	{
		TArray<int32> ShortFloorConnectors;
		for (int32 OpenIndex = 0; OpenIndex < OpenConnectors.Num(); ++OpenIndex)
		{
			if (IsShortFloorConnector(OpenConnectors[OpenIndex]))
			{
				ShortFloorConnectors.Add(OpenIndex);
			}
		}
		if (ShortFloorConnectors.IsEmpty() && GeneratedLayout.Num() >= TargetModuleCount)
		{
			break;
		}
		const bool bForShortFloor = !ShortFloorConnectors.IsEmpty();
		const int32 ConnectorIndex = bForShortFloor
			? ShortFloorConnectors[RandomStream.RandRange(0, ShortFloorConnectors.Num() - 1)]
			: RandomStream.RandRange(0, OpenConnectors.Num() - 1);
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
			&& (bForceAnomaly || RandomStream.FRand() < AnomalyChanceAt(Connector.Depth));
		const TArray<TSubclassOf<AVillaModule>>& SelectedPool = bChooseAnomaly
			? ActiveDefinition->AnomalyModules
			: (bForShortFloor && !FlatExpansionPool.IsEmpty() ? FlatExpansionPool : ExpansionPool);
		int32 NewPlacementIndex = INDEX_NONE;
		if (!TryPlaceForced(Connector, false, NewPlacementIndex)
			&& !TryPlaceModule(SelectedPool, Connector, false, NewPlacementIndex))
		{
			continue;
		}
		if (GeneratedLayout[NewPlacementIndex].bAnomaly)
		{
			++PlacedAnomalyCount;
		}
		CountPlacementDoors(NewPlacementIndex);

		// Excess open sockets are dropped at random, but never the ones a short floor still grows from.
		while (OpenConnectors.Num() > ActiveDefinition->MaxOpenConnectorCount)
		{
			TArray<int32> Droppable;
			for (int32 OpenIndex = 0; OpenIndex < OpenConnectors.Num(); ++OpenIndex)
			{
				if (!IsShortFloorConnector(OpenConnectors[OpenIndex]))
				{
					Droppable.Add(OpenIndex);
				}
			}
			if (Droppable.IsEmpty())
			{
				break;
			}
			OpenConnectors.RemoveAtSwap(Droppable[RandomStream.RandRange(0, Droppable.Num() - 1)]);
		}
	}

	for (const TSubclassOf<AVillaModule>& Missing : PendingForcedModules)
	{
		UE_LOG(LogTemp, Warning, TEXT("Villa: forced module %s found no place in this attempt."), *GetNameSafe(Missing));
	}

	if (GeneratedLayout.Num() < MinModuleCount
		|| PlacedAnomalyCount < TargetAnomalyCount
		|| HighestReachedLevel < TopLevel)
	{
		OutFailureReason = FString::Printf(
			TEXT("The tree stopped early (modules %d/%d, anomalies %d/%d, floors %d/%d)."),
			GeneratedLayout.Num(), MinModuleCount, PlacedAnomalyCount, TargetAnomalyCount,
			HighestReachedLevel / 2 + 1, TargetFloorCount);
		return false;
	}

	// Loops. The tree never meets itself, so unused exits are joined afterwards. Every socket sits on the 600 cm
	// lattice, which lets a short chain of corridors and corners land exactly on another free exit.
	struct FFreeVillaExit
	{
		int32 PlacementIndex = INDEX_NONE;
		int32 ExitIndex = INDEX_NONE;
		FTransform Socket;
		FVector Location = FVector::ZeroVector;
		FVector Forward = FVector::ForwardVector;
		FVillaModuleConnector Definition;
	};
	auto CollectFreeExits = [this]()
	{
		TArray<FFreeVillaExit> Result;
		for (int32 PlacementIndex = 0; PlacementIndex < GeneratedLayout.Num(); ++PlacementIndex)
		{
			const FVillaModulePlacement& Placement = GeneratedLayout[PlacementIndex];
			const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
			if (!ModuleCDO || ModuleCDO->bTerminalModule)
			{
				continue;
			}
			const TArray<FVillaModuleConnector> Exits = ModuleCDO->GetExitConnectorDefinitions();
			for (int32 ExitIndex = 0; ExitIndex < Exits.Num(); ++ExitIndex)
			{
				if (Placement.OpenExitConnectorIndices.Contains(ExitIndex))
				{
					continue;
				}
				FFreeVillaExit& FreeExit = Result.AddDefaulted_GetRef();
				FreeExit.PlacementIndex = PlacementIndex;
				FreeExit.ExitIndex = ExitIndex;
				FreeExit.Socket = FTransform(Exits[ExitIndex].RelativeRotation, Exits[ExitIndex].RelativeLocation) * Placement.RelativeTransform;
				FreeExit.Location = FreeExit.Socket.GetLocation();
				FreeExit.Forward = FreeExit.Socket.GetRotation().GetForwardVector();
				FreeExit.Definition = Exits[ExitIndex];
			}
		}
		return Result;
	};
	auto SameProfile = [](const FVillaModuleConnector& A, const FVillaModuleConnector& B)
	{
		return FMath::IsNearlyEqual(A.OpeningWidth, B.OpeningWidth, 1.0f)
			&& FMath::IsNearlyEqual(A.OpeningHeight, B.OpeningHeight, 1.0f)
			&& A.ConnectionType == B.ConnectionType;
	};

	// 1) Bridges: a depth-first search over plain flat corridors and corners from one free exit to another.
	TArray<TSubclassOf<AVillaModule>> BridgePool;
	float MaxBridgeReach = 0.0f;
	for (const TSubclassOf<AVillaModule>& ModuleClass : ExpansionPool)
	{
		const AVillaModule* ModuleCDO = ModuleClass ? ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		if (ModuleCDO && !ModuleCDO->bTerminalModule && !ModuleCDO->bIsAnomalyModule && FMath::IsNearlyZero(ModuleCDO->VerticalRise)
			&& (ModuleCDO->ModuleKind == EVillaModuleKind::Corridor || ModuleCDO->ModuleKind == EVillaModuleKind::Corner)
			&& ModuleCDO->GetExitConnectorDefinitions().Num() == 1)
		{
			BridgePool.AddUnique(ModuleClass);
			MaxBridgeReach = FMath::Max(MaxBridgeReach, ModuleCDO->ModuleLength + ModuleCDO->ModuleWidth);
		}
	}
	auto TreeDistance = [this](int32 First, int32 Second)
	{
		TMap<int32, int32> FirstAncestors;
		int32 Steps = 0;
		for (int32 Index = First; Index != INDEX_NONE; Index = GeneratedLayout[Index].ParentModuleIndex)
		{
			FirstAncestors.Add(Index, Steps++);
		}
		Steps = 0;
		for (int32 Index = Second; Index != INDEX_NONE; Index = GeneratedLayout[Index].ParentModuleIndex, ++Steps)
		{
			if (const int32* FirstSteps = FirstAncestors.Find(Index))
			{
				return *FirstSteps + Steps;
			}
		}
		return MAX_int32;
	};
	auto OverlapsPlaced = [&OccupiedBounds](const TArray<FBox>& Boxes)
	{
		for (const FPlacedVillaBounds& Existing : OccupiedBounds)
		{
			for (const FBox& Box : Boxes)
			{
				for (const FBox& ExistingBox : Existing.Boxes)
				{
					if (Box.Intersect(ExistingBox))
					{
						return true;
					}
				}
			}
		}
		return false;
	};
	struct FBridgeStep
	{
		TSubclassOf<AVillaModule> ModuleClass;
		FTransform Transform;
		TArray<FBox> Boxes;
	};
	TArray<FBridgeStep> Chain;
	const FFreeVillaExit* BridgeTarget = nullptr;
	TFunction<bool(const FTransform&, const FVillaModuleConnector&, int32)> SearchBridge;
	SearchBridge = [&](const FTransform& Socket, const FVillaModuleConnector& SocketDefinition, int32 StepsLeft) -> bool
	{
		if (StepsLeft <= 0 || FVector::Dist2D(Socket.GetLocation(), BridgeTarget->Location) > StepsLeft * MaxBridgeReach)
		{
			return false;
		}
		TArray<TSubclassOf<AVillaModule>> Order = BridgePool;
		for (int32 Index = Order.Num() - 1; Index > 0; --Index)
		{
			Order.Swap(Index, RandomStream.RandRange(0, Index));
		}
		for (const TSubclassOf<AVillaModule>& ModuleClass : Order)
		{
			const AVillaModule* ModuleCDO = ModuleClass->GetDefaultObject<AVillaModule>();
			if (!SameProfile(SocketDefinition, ModuleCDO->GetEntryConnectorDefinition()))
			{
				continue;
			}
			const FTransform Transform = ModuleCDO->GetEntryConnectorRelativeTransform().Inverse() * Socket;
			if (Transform.GetLocation().Size2D() > ActiveDefinition->MaxGenerationRadius)
			{
				continue;
			}
			TArray<FBox> Boxes = ModuleCDO->GetPlacementBoundsList(Transform, ActiveDefinition->PlacementBoundsInset);
			bool bBlocked = OverlapsPlaced(Boxes);
			for (int32 StepIndex = 0; !bBlocked && StepIndex < Chain.Num(); ++StepIndex)
			{
				for (const FBox& Box : Boxes)
				{
					for (const FBox& ChainBox : Chain[StepIndex].Boxes)
					{
						bBlocked |= Box.Intersect(ChainBox);
					}
				}
			}
			if (bBlocked)
			{
				continue;
			}
			const FVillaModuleConnector Exit = ModuleCDO->GetExitConnectorDefinitions()[0];
			const FTransform ExitSocket = FTransform(Exit.RelativeRotation, Exit.RelativeLocation) * Transform;
			Chain.Add({ModuleClass, Transform, MoveTemp(Boxes)});
			if (ExitSocket.GetLocation().Equals(BridgeTarget->Location, 1.0f)
				&& FVector::DotProduct(ExitSocket.GetRotation().GetForwardVector(), BridgeTarget->Forward) < -0.999f
				&& SameProfile(Exit, BridgeTarget->Definition))
			{
				return true;
			}
			if (SearchBridge(ExitSocket, Exit, StepsLeft - 1))
			{
				return true;
			}
			Chain.Pop();
		}
		return false;
	};

	int32 BridgeLoops = 0;
	if (MaxLoopsPerVilla > 0 && !BridgePool.IsEmpty())
	{
		const TArray<FFreeVillaExit> BridgeExits = CollectFreeExits();
		TArray<FIntPoint> Pairs;
		for (int32 FirstIndex = 0; FirstIndex < BridgeExits.Num(); ++FirstIndex)
		{
			for (int32 SecondIndex = FirstIndex + 1; SecondIndex < BridgeExits.Num(); ++SecondIndex)
			{
				const FFreeVillaExit& First = BridgeExits[FirstIndex];
				const FFreeVillaExit& Second = BridgeExits[SecondIndex];
				if (FMath::IsNearlyEqual(First.Location.Z, Second.Location.Z, 1.0f)
					&& FVector::Dist2D(First.Location, Second.Location) <= MaxLoopBridgeModules * MaxBridgeReach
					&& TreeDistance(First.PlacementIndex, Second.PlacementIndex) >= MinLoopTreeDistance)
				{
					Pairs.Add(FIntPoint(FirstIndex, SecondIndex));
				}
			}
		}
		for (int32 Index = Pairs.Num() - 1; Index > 0; --Index)
		{
			Pairs.Swap(Index, RandomStream.RandRange(0, Index));
		}
		TSet<int32> UsedExits;
		for (const FIntPoint& Pair : Pairs)
		{
			if (BridgeLoops >= MaxLoopsPerVilla)
			{
				break;
			}
			if (UsedExits.Contains(Pair.X) || UsedExits.Contains(Pair.Y))
			{
				continue;
			}
			// Try the shortest bridge first, from either end.
			const FFreeVillaExit* From = nullptr;
			for (int32 Steps = 1; !From && Steps <= MaxLoopBridgeModules; ++Steps)
			{
				for (const FIntPoint Ends : {Pair, FIntPoint(Pair.Y, Pair.X)})
				{
					Chain.Reset();
					BridgeTarget = &BridgeExits[Ends.Y];
					if (SearchBridge(BridgeExits[Ends.X].Socket, BridgeExits[Ends.X].Definition, Steps))
					{
						From = &BridgeExits[Ends.X];
						break;
					}
				}
			}
			if (!From)
			{
				continue;
			}

			int32 ParentIndex = From->PlacementIndex;
			int32 ParentExitIndex = From->ExitIndex;
			for (FBridgeStep& Step : Chain)
			{
				const int32 ParentDepth = GeneratedLayout[ParentIndex].Depth;
				GeneratedLayout[ParentIndex].OpenExitConnectorIndices.AddUnique(ParentExitIndex);
				FVillaModulePlacement& Placement = GeneratedLayout.AddDefaulted_GetRef();
				const int32 NewIndex = GeneratedLayout.Num() - 1;
				const int32 Level = FMath::Max(0, LevelAt(Step.Transform.GetLocation().Z));
				Placement.ModuleClass = Step.ModuleClass;
				Placement.RelativeTransform = Step.Transform;
				Placement.ParentModuleIndex = ParentIndex;
				Placement.ParentExitConnectorIndex = ParentExitIndex;
				Placement.Depth = ParentDepth + 1;
				Placement.bMainPath = false;
				Placement.LevelIndex = Level;
				Placement.FloorIndex = Level / 2;
				Placement.bHalfFloor = Level % 2 != 0;
				Placement.ModuleId = FName(*FString::Printf(TEXT("Depth_%02d_Module_%03d"), Placement.Depth, GeneratedLayout.Num()));
				Placement.bAnomaly = false;
				FPlacedVillaBounds& NewBounds = OccupiedBounds.AddDefaulted_GetRef();
				NewBounds.PlacementIndex = NewIndex;
				NewBounds.Boxes = MoveTemp(Step.Boxes);
				ParentIndex = NewIndex;
				ParentExitIndex = 0;
			}
			const FFreeVillaExit& To = BridgeExits[From == &BridgeExits[Pair.X] ? Pair.Y : Pair.X];
			GeneratedLayout[ParentIndex].OpenExitConnectorIndices.AddUnique(0);
			GeneratedLayout[ParentIndex].LoopExitConnectorIndices.AddUnique(0);
			GeneratedLayout[To.PlacementIndex].OpenExitConnectorIndices.AddUnique(To.ExitIndex);
			GeneratedLayout[To.PlacementIndex].LoopExitConnectorIndices.AddUnique(To.ExitIndex);
			UsedExits.Add(Pair.X);
			UsedExits.Add(Pair.Y);
			++BridgeLoops;
		}
	}

	// 2) Exits that already meet face to face are opened into each other (DunGen's ConnectOverlappingDoorways).
	const TArray<FFreeVillaExit> FreeExits = CollectFreeExits();
	for (int32 FirstIndex = 0; FirstIndex < FreeExits.Num(); ++FirstIndex)
	{
		const FFreeVillaExit& First = FreeExits[FirstIndex];
		for (int32 SecondIndex = FirstIndex + 1; SecondIndex < FreeExits.Num(); ++SecondIndex)
		{
			const FFreeVillaExit& Second = FreeExits[SecondIndex];
			FVillaModulePlacement& FirstPlacement = GeneratedLayout[First.PlacementIndex];
			FVillaModulePlacement& SecondPlacement = GeneratedLayout[Second.PlacementIndex];
			if (First.PlacementIndex == Second.PlacementIndex
				|| FirstPlacement.OpenExitConnectorIndices.Contains(First.ExitIndex)
				|| SecondPlacement.OpenExitConnectorIndices.Contains(Second.ExitIndex)
				|| !First.Location.Equals(Second.Location, 1.0f)
				|| FVector::DotProduct(First.Forward, Second.Forward) > -0.999f
				|| !FMath::IsNearlyEqual(First.Definition.OpeningWidth, Second.Definition.OpeningWidth, 1.0f)
				|| !FMath::IsNearlyEqual(First.Definition.OpeningHeight, Second.Definition.OpeningHeight, 1.0f)
				|| First.Definition.ConnectionType != Second.Definition.ConnectionType
				|| RandomStream.FRand() >= LoopConnectionChance)
			{
				continue;
			}
			FirstPlacement.OpenExitConnectorIndices.Add(First.ExitIndex);
			FirstPlacement.LoopExitConnectorIndices.Add(First.ExitIndex);
			SecondPlacement.OpenExitConnectorIndices.Add(Second.ExitIndex);
			SecondPlacement.LoopExitConnectorIndices.Add(Second.ExitIndex);
		}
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
			if (!UsedParentSockets.Contains(SocketKey)
				&& !GeneratedLayout[PlacementIndex].LoopExitConnectorIndices.Contains(OpenExitIndex))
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
		/** The floor above too, for a half-floor door; otherwise equal to Floor. */
		int32 AltFloor = 1;
		/** Door position in generator space. */
		FVector Location = FVector::ZeroVector;

		bool IsOnFloor(int32 Wanted) const { return Floor == Wanted || AltFloor == Wanted; }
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
				Placement.FloorIndex + (ModuleCDO->DoorSlots[SlotIndex].bHalfFloor ? 2 : 1),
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
		int32 Chosen = FreeDoors.IndexOfByPredicate([&](const FDoorCandidate& Door) { return Door.IsOnFloor(PreferredFloor) && IsSpaced(Door); });
		if (Chosen == INDEX_NONE && !bSpacedOnly)
		{
			Chosen = FreeDoors.IndexOfByPredicate([PreferredFloor](const FDoorCandidate& Door) { return Door.IsOnFloor(PreferredFloor); });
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

	// Room numbers for plates. A villa played on its own has no warehouse labels, so its order doors take plate
	// numbers from the same range as decoys; widen it so both always find free numbers.
	const int32 MinRoomNumber = PackageGameInstance ? PackageGameInstance->GetRoundAddressMinRoomNumber() : 1;
	const int32 MaxRoomNumber = PackageGameInstance && PackageGameInstance->HasRoundDisplayAddresses()
		? PackageGameInstance->GetRoundAddressMaxRoomNumber()
		: FMath::Max(PackageGameInstance ? PackageGameInstance->GetRoundAddressMaxRoomNumber() : 8, MinRoomNumber + 19);

	// Now and then (MisplacedUnitChance, by round band) an order number goes on another floor than it names: any floor
	// that still has a free door. The roll only happens when the chance is above 0, so villas of rounds without it
	// come out exactly as before for the same seed.
	const float MisplacedChance = FMath::Clamp(ActiveDefinition->MisplacedUnitChance, 0.0f, 1.0f);
	auto RollMisplacedFloor = [&FreeDoors, &RandomStream, MisplacedChance](int32 NamedFloor) -> int32
	{
		if (MisplacedChance <= 0.0f || RandomStream.FRand() >= MisplacedChance)
		{
			return INDEX_NONE;
		}
		TArray<int32> OtherFloors;
		for (const FDoorCandidate& Free : FreeDoors)
		{
			if (!Free.IsOnFloor(NamedFloor))
			{
				OtherFloors.AddUnique(Free.Floor);
			}
		}
		OtherFloors.Sort();
		return OtherFloors.IsEmpty() ? INDEX_NONE : OtherFloors[RandomStream.RandRange(0, OtherFloors.Num() - 1)];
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
		const int32 MisplacedFloor = bHasRoundLabel ? RollMisplacedFloor(UnitNumber / 100) : INDEX_NONE;
		TakeDoor(MisplacedFloor != INDEX_NONE ? MisplacedFloor : bHasRoundLabel ? UnitNumber / 100 : INDEX_NONE, false, Door);
		const bool bMisplaced = MisplacedFloor != INDEX_NONE && !Door.IsOnFloor(UnitNumber / 100);
		if (bMisplaced)
		{
			UE_LOG(LogTemp, Log, TEXT("Villa: %s placed on floor %d on purpose (twisted villa, chance %.2f)."), *Label.ToString(), Door.Floor, MisplacedChance);
		}
		if (!bHasRoundLabel)
		{
			// No warehouse label (villa played on its own): the plate shows a number of the door's floor, or now and
			// then (MisplacedUnitChance) of another floor of the villa.
			int32 PlateFloor = Door.Floor;
			if (MisplacedChance > 0.0f && RandomStream.FRand() < MisplacedChance)
			{
				TArray<int32> OtherFloors;
				for (const FVillaModulePlacement& Placement : GeneratedLayout)
				{
					if (Placement.FloorIndex + 1 != Door.Floor && Placement.FloorIndex + 1 != Door.AltFloor)
					{
						OtherFloors.AddUnique(Placement.FloorIndex + 1);
					}
				}
				OtherFloors.Sort();
				PlateFloor = OtherFloors.IsEmpty() ? Door.Floor : OtherFloors[RandomStream.RandRange(0, OtherFloors.Num() - 1)];
			}
			TArray<int32> FreeUnitNumbers;
			for (int32 RoomNumber = MinRoomNumber; RoomNumber <= MaxRoomNumber; ++RoomNumber)
			{
				if (!UsedUnitNumbers.Contains(PlateFloor * 100 + RoomNumber))
				{
					FreeUnitNumbers.Add(PlateFloor * 100 + RoomNumber);
				}
			}
			const int32 PlateNumber = FreeUnitNumbers.IsEmpty() ? 0 : FreeUnitNumbers[RandomStream.RandRange(0, FreeUnitNumbers.Num() - 1)];
			UsedUnitNumbers.Add(PlateNumber);
			AddDoor(Door, Address.AddressId, Label, PlateNumber);
			continue;
		}
		if (bHasRoundLabel && !bMisplaced && !Door.IsOnFloor(UnitNumber / 100))
		{
			// The label names a floor this layout has no free door on: try another layout. Only the last-resort pass
			// accepts a door on another floor.
			if (bRequireDecoyMajority)
			{
				OutFailureReason = FString::Printf(TEXT("No free door on floor %d for %s."), UnitNumber / 100, *Label.ToString());
				return false;
			}
			UE_LOG(LogTemp, Warning, TEXT("Villa: no free door on floor %d for %s; placed on floor %d."),
				UnitNumber / 100, *Label.ToString(), Door.Floor);
		}
		if (bHasRoundLabel)
		{
			UsedUnitNumbers.Add(UnitNumber);
			UE_LOG(LogTemp, Log, TEXT("Villa unit %d (%s): door on floor %d%s"), UnitNumber, *Address.AddressId.ToString(), Door.Floor,
				Door.IsOnFloor(UnitNumber / 100) ? TEXT("") : TEXT(" [other floor]"));
		}
		AddDoor(Door, Address.AddressId, Label, bHasRoundLabel ? UnitNumber : 0);
	}

	// A few decoy doors carry real-looking numbers for the floor they are on.
	// Decoys outnumber order doors, so finding the villa's order doors still means checking numbers.
	const int32 RequiredDecoys = ActiveDefinition->DeliveryAddresses.Num() + FMath::Max(0, ActiveDefinition->MinDecoyDoorsOverAddresses);
	const int32 DecoyCount = FMath::Min(FMath::Max(FMath::Max(0, ActiveDefinition->MaxDecoyDoors), RequiredDecoys), FreeDoors.Num());
	int32 PlacedDecoys = 0;
	for (int32 DecoyIndex = 0; DecoyIndex < DecoyCount; ++DecoyIndex)
	{
		FDoorCandidate Door;
		if (!TakeDoor(INDEX_NONE, true, Door))
		{
			break;
		}
		// A half-floor decoy takes the number of the floor below or above at random.
		const int32 DecoyFloor = Door.AltFloor != Door.Floor && RandomStream.FRand() < 0.5f ? Door.AltFloor : Door.Floor;
		TArray<int32> FreeUnitNumbers;
		for (int32 RoomNumber = MinRoomNumber; RoomNumber <= MaxRoomNumber; ++RoomNumber)
		{
			const int32 UnitNumber = DecoyFloor * 100 + RoomNumber;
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
		++PlacedDecoys;
	}
	if (bRequireDecoyMajority && PlacedDecoys < RequiredDecoys)
	{
		OutFailureReason = FString::Printf(TEXT("Only %d spaced decoy doors fit, but %d order doors need at least %d."),
			PlacedDecoys, ActiveDefinition->DeliveryAddresses.Num(), RequiredDecoys);
		return false;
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
		for (AVillaCorridorHazards* Hazards : SpawnedCorridorHazards)
		{
			if (IsValid(Hazards))
			{
				Hazards->Destroy();
			}
		}
	}
	SpawnedDropoffZones.Reset();
	SpawnedCorridorHazards.Reset();
}

AVillaModule* AVillaLayoutGenerator::FindSpawnedModule(int32 PlacementIndex) const
{
	if (!GeneratedLayout.IsValidIndex(PlacementIndex))
	{
		return nullptr;
	}
	const FName ModuleId = GeneratedLayout[PlacementIndex].ModuleId;
	for (AVillaModule* Module : SpawnedModules)
	{
		if (IsValid(Module) && Module->GeneratedModuleId == ModuleId)
		{
			return Module;
		}
	}
	return nullptr;
}

void AVillaLayoutGenerator::PlaceCorridorHazards()
{
	if (!HasAuthority())
	{
		return;
	}
	for (AVillaCorridorHazards* Hazards : SpawnedCorridorHazards)
	{
		if (IsValid(Hazards))
		{
			Hazards->Destroy();
		}
	}
	SpawnedCorridorHazards.Reset();

	// The round's world band decides how many, how many per corridor, which kinds and how strong.
	int32 MinHazards = FallbackMinVillaHazards;
	int32 MaxHazards = FallbackMaxVillaHazards;
	int32 MaxPerCorridor = FallbackMaxVillaHazardsPerCorridor;
	int32 Level = FallbackVillaHazardLevel;
	TArray<FVillaHazardWeight> Weights;
	for (const EVillaHazardType Type : {EVillaHazardType::Blackout, EVillaHazardType::SlipperyFloor, EVillaHazardType::FloorTrap, EVillaHazardType::CollapsedFloor})
	{
		Weights.Add({Type, 1.0f});
	}
	const AWeirdPackageGameMode* DeliveryGameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>() : nullptr;
	const UWeirdPackageGameInstance* PackageGameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	FDeliveryWorldBand Band;
	if (DeliveryGameMode && DeliveryGameMode->RoundDefinition
		&& DeliveryGameMode->RoundDefinition->ResolveWorldBand(PackageGameInstance ? PackageGameInstance->GetDeliveryRoundNumber() : 1, Band))
	{
		MinHazards = Band.MinimumVillaHazards;
		MaxHazards = Band.MaximumVillaHazards;
		MaxPerCorridor = Band.MaximumVillaHazardsPerCorridor;
		Level = Band.HazardLevel;
		Weights = Band.VillaHazardWeights;
	}
	Level = FMath::Clamp(Level, 1, 3);
	MaxPerCorridor = FMath::Max(1, MaxPerCorridor);

	FRandomStream Stream(GenerationSeed + 7717);
	// Forced test hazards go first so the random ones cannot take their corridors.
	TArray<EVillaHazardType> Wanted = DebugForcedVillaHazards;
#if !UE_BUILD_SHIPPING
	// "-WPVillaBlackout": one dead corridor for lighting tests (-WPVillaLightShot).
	if (FParse::Param(FCommandLine::Get(), TEXT("WPVillaBlackout")) && !Wanted.Contains(EVillaHazardType::Blackout))
	{
		Wanted.Insert(EVillaHazardType::Blackout, 0);
	}
#endif
	const int32 ForcedCount = Wanted.Num();
	const int32 Count = Stream.RandRange(FMath::Max(0, MinHazards), FMath::Max(MinHazards, MaxHazards));
	// Variety across rounds: kinds seen in the last two rounds (and kinds already picked here) weigh less.
	auto KindName = [](EVillaHazardType Type)
	{
		return FName(*StaticEnum<EVillaHazardType>()->GetNameStringByValue(static_cast<int64>(Type)));
	};
	auto EffectiveWeight = [&](const FVillaHazardWeight& Weight)
	{
		const int32 Picked = Wanted.FilterByPredicate([&Weight](EVillaHazardType Type) { return Type == Weight.Hazard; }).Num();
		return FMath::Max(0.0f, Weight.Weight)
			* (PackageGameInstance ? PackageGameInstance->GetHazardRepeatScale(TEXT("Villa"), KindName(Weight.Hazard), Picked) : 1.0f);
	};
	for (int32 Index = 0; Index < Count; ++Index)
	{
		float TotalWeight = 0.0f;
		for (const FVillaHazardWeight& Weight : Weights)
		{
			TotalWeight += EffectiveWeight(Weight);
		}
		if (TotalWeight <= 0.0f)
		{
			break;
		}
		float Roll = Stream.FRandRange(0.0f, TotalWeight);
		for (const FVillaHazardWeight& Weight : Weights)
		{
			Roll -= EffectiveWeight(Weight);
			if (Roll <= 0.0f)
			{
				Wanted.Add(Weight.Hazard);
				break;
			}
		}
	}
	if (Wanted.IsEmpty())
	{
		return;
	}

	// Straight, flat corridors past the entrance. Holes keep clear of the ends and of numbered doors' zones.
	struct FCorridor
	{
		int32 Index = INDEX_NONE;
		float Length = 0.0f;
		float Width = 0.0f;
		TArray<FVector2D> DoorBlocks;
		TArray<FVector2D> Taken;
		TArray<FVillaHazardEntry> Entries;
		int32 Level = 1;
		float DepthAlpha = 0.0f;
	};
	constexpr float EndMargin = 120.0f;
	constexpr float DoorZoneMargin = 110.0f;
	TArray<FCorridor> Corridors;
	int32 DeepestDepth = 1;
	for (const FVillaModulePlacement& Placement : GeneratedLayout)
	{
		DeepestDepth = FMath::Max(DeepestDepth, Placement.Depth);
	}
	for (int32 Index = 0; Index < GeneratedLayout.Num(); ++Index)
	{
		const FVillaModulePlacement& Placement = GeneratedLayout[Index];
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		// The way in stays calm: nothing within HazardSafeDepth modules of the entrance.
		if (!ModuleCDO || ModuleCDO->ModuleKind != EVillaModuleKind::Corridor || !FMath::IsNearlyZero(ModuleCDO->VerticalRise)
			|| ModuleCDO->bIsAnomalyModule || Placement.bAnomaly || Placement.Depth < FMath::Max(1, HazardSafeDepth))
		{
			continue;
		}
		FCorridor& Corridor = Corridors.AddDefaulted_GetRef();
		Corridor.Index = Index;
		// Deeper in, hazards are likelier and, in the deepest third, a level stronger.
		Corridor.DepthAlpha = static_cast<float>(Placement.Depth) / static_cast<float>(DeepestDepth);
		Corridor.Level = FMath::Clamp(Level + (Corridor.DepthAlpha >= 2.0f / 3.0f ? DeepHazardLevelBonus : 0), 1, 3);
		Corridor.Length = ModuleCDO->ModuleLength;
		Corridor.Width = ModuleCDO->ModuleWidth;
		for (const FVillaDoorAssignment& Door : Placement.Doors)
		{
			if (ModuleCDO->DoorSlots.IsValidIndex(Door.DoorSlotIndex))
			{
				const float DoorX = ModuleCDO->DoorSlots[Door.DoorSlotIndex].RelativeLocation.X;
				const float Half = ModuleCDO->DoorWidth * 0.5f + DoorZoneMargin;
				Corridor.DoorBlocks.Add(FVector2D(DoorX - Half, DoorX + Half));
			}
		}
	}
	if (Corridors.IsEmpty())
	{
		return;
	}

	auto Overlaps = [](const TArray<FVector2D>& Spans, float Start, float End)
	{
		return Spans.ContainsByPredicate([Start, End](const FVector2D& Span) { return Start < Span.Y && End > Span.X; });
	};
	// A random start for a stretch of Length that avoids Taken (and door zones when it is a hole).
	auto FindStretch = [&Stream, &Overlaps](const FCorridor& Corridor, float Length, bool bHole, float& OutStart)
	{
		const float First = EndMargin;
		const float Last = Corridor.Length - EndMargin - Length;
		if (Last < First)
		{
			return false;
		}
		for (int32 Attempt = 0; Attempt < 24; ++Attempt)
		{
			const float Start = Stream.FRandRange(First, Last);
			if (!Overlaps(Corridor.Taken, Start, Start + Length) && !(bHole && Overlaps(Corridor.DoorBlocks, Start, Start + Length)))
			{
				OutStart = Start;
				return true;
			}
		}
		return false;
	};

	// Where each kind already sits, so two of a kind keep MinSameHazardSpacing apart.
	TMap<EVillaHazardType, TArray<FVector>> PlacedCentres;
	auto EntryCentre = [this](const FCorridor& Corridor, const FVillaHazardEntry& Entry)
	{
		const FVillaModulePlacement& Placement = GeneratedLayout[Corridor.Index];
		const float LocalX = Entry.Type == EVillaHazardType::Blackout ? Corridor.Length * 0.5f : Entry.StartX + Entry.Length * 0.5f;
		return Placement.RelativeTransform.TransformPosition(FVector(LocalX, 0.0f, 0.0f));
	};

	int32 Placed = 0;
	auto TryPlace = [&](const EVillaHazardType Type) -> bool
	{
		// Weighted shuffle (key = u^(1/w)): deeper corridors come first more often.
		TArray<TPair<float, int32>> Keyed;
		for (int32 Index = 0; Index < Corridors.Num(); ++Index)
		{
			const float CorridorWeight = FMath::Lerp(1.0f, FMath::Max(1.0f, DeepHazardPreference), Corridors[Index].DepthAlpha);
			Keyed.Emplace(FMath::Pow(FMath::Max(Stream.FRand(), KINDA_SMALL_NUMBER), 1.0f / CorridorWeight), Index);
		}
		Keyed.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key > B.Key; });
		TArray<int32> Order;
		for (const TPair<float, int32>& Pair : Keyed)
		{
			Order.Add(Pair.Value);
		}
		// When stacking is allowed, half the picks join a corridor that already has hazards (long corridors first),
		// so three or four really do end up together instead of spreading one per corridor.
		if (MaxPerCorridor > 1 && Stream.FRand() < 0.5f)
		{
			Order.StableSort([&Corridors](int32 A, int32 B)
			{
				const bool bA = !Corridors[A].Entries.IsEmpty();
				const bool bB = !Corridors[B].Entries.IsEmpty();
				return bA != bB ? bA : Corridors[A].Length > Corridors[B].Length;
			});
		}
		for (const int32 CorridorIndex : Order)
		{
			FCorridor& Corridor = Corridors[CorridorIndex];
			if (Corridor.Entries.Num() >= MaxPerCorridor
				|| Corridor.Entries.ContainsByPredicate([Type](const FVillaHazardEntry& Entry) { return Entry.Type == Type; }))
			{
				continue;
			}
			FVillaHazardEntry Entry;
			Entry.Type = Type;
			bool bFits = true;
			switch (Type)
			{
			case EVillaHazardType::SlipperyFloor:
				Entry.Length = FMath::Min(200.0f + 100.0f * Corridor.Level, Corridor.Length - EndMargin * 2.0f);
				bFits = Entry.Length > 100.0f && FindStretch(Corridor, Entry.Length, false, Entry.StartX);
				break;
			case EVillaHazardType::FloorTrap:
				// Jumpable once it has given way, but only with a running jump.
				Entry.Length = FloorTrapLengthByLevel.Get(Corridor.Level);
				bFits = FindStretch(Corridor, Entry.Length, true, Entry.StartX);
				break;
			case EVillaHazardType::CollapsedFloor:
				// Wider than any jump; the plank is the only way over.
				Entry.Length = CollapsedFloorLengthByLevel.Get(Corridor.Level);
				Entry.PlankWidth = 40.0f - 6.0f * Corridor.Level;
				Entry.PlankY = Stream.FRandRange(-1.0f, 1.0f) * FMath::Max(0.0f, Corridor.Width * 0.5f - 80.0f);
				bFits = FindStretch(Corridor, Entry.Length, true, Entry.StartX);
				break;
			default:
				break;
			}
			if (!bFits)
			{
				continue;
			}
			const FVector Centre = EntryCentre(Corridor, Entry);
			const TArray<FVector>* SameKind = PlacedCentres.Find(Type);
			if (SameKind && SameKind->ContainsByPredicate([this, &Centre](const FVector& Other)
				{
					return FVector::Dist(Centre, Other) < MinSameHazardSpacing;
				}))
			{
				continue;
			}
			PlacedCentres.FindOrAdd(Type).Add(Centre);
			if (Entry.Type != EVillaHazardType::Blackout)
			{
				Corridor.Taken.Add(FVector2D(Entry.StartX - 40.0f, Entry.StartX + Entry.Length + 40.0f));
			}
			Corridor.Entries.Add(Entry);
			++Placed;
			return true;
		}
		return false;
	};
	for (int32 WantedIndex = 0; WantedIndex < Wanted.Num(); ++WantedIndex)
	{
		const EVillaHazardType Type = Wanted[WantedIndex];
		if (TryPlace(Type))
		{
			continue;
		}
		if (WantedIndex < ForcedCount)
		{
			const FString Name = StaticEnum<EVillaHazardType>()->GetNameStringByValue(static_cast<int64>(Type));
			UE_LOG(LogTemp, Warning, TEXT("Villa hazards: forced %s fits in no corridor of this layout."), *Name);
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 12.0f, FColor::Orange,
					FString::Printf(TEXT("Villa: forced %s fits nowhere (needs a longer corridor; try another seed or bDebugUnlockRoundGatedModules)"), *Name));
			}
			continue;
		}
		// No corridor fits this kind (a collapsed floor needs a long corridor without doors): take another the band allows.
		TArray<EVillaHazardType> Others;
		for (const FVillaHazardWeight& Weight : Weights)
		{
			if (Weight.Weight > 0.0f && Weight.Hazard != Type)
			{
				Others.AddUnique(Weight.Hazard);
			}
		}
		for (int32 Index = Others.Num() - 1; Index > 0; --Index)
		{
			Others.Swap(Index, Stream.RandRange(0, Index));
		}
		for (const EVillaHazardType Other : Others)
		{
			if (TryPlace(Other))
			{
				break;
			}
		}
	}

#if !UE_BUILD_SHIPPING
	// "-WPVillaDeadHole": the dead corridor also has a hole with a plank (lighting tests).
	if (FParse::Param(FCommandLine::Get(), TEXT("WPVillaDeadHole")))
	{
		for (FCorridor& Corridor : Corridors)
		{
			const auto IsKind = [&Corridor](EVillaHazardType Kind)
			{
				return Corridor.Entries.ContainsByPredicate([Kind](const FVillaHazardEntry& Entry) { return Entry.Type == Kind; });
			};
			if (IsKind(EVillaHazardType::Blackout) && !IsKind(EVillaHazardType::CollapsedFloor) && !IsKind(EVillaHazardType::FloorTrap))
			{
				FVillaHazardEntry& Hole = Corridor.Entries.AddDefaulted_GetRef();
				Hole.Type = EVillaHazardType::CollapsedFloor;
				Hole.Length = 260.0f;
				Hole.StartX = Corridor.Length * 0.5f - Hole.Length * 0.5f;
				Hole.PlankY = 0.0f;
				Hole.PlankWidth = 60.0f;
			}
		}
	}
#endif

	const FTransform GeneratorTransform = GetActorTransform();
	const TSubclassOf<AVillaCorridorHazards> HazardClass = CorridorHazardClass ? CorridorHazardClass : TSubclassOf<AVillaCorridorHazards>(AVillaCorridorHazards::StaticClass());
	for (const FCorridor& Corridor : Corridors)
	{
		if (Corridor.Entries.IsEmpty())
		{
			continue;
		}
		const FVillaModulePlacement& Placement = GeneratedLayout[Corridor.Index];
		const FTransform WorldTransform = Placement.RelativeTransform * GeneratorTransform;
		AVillaCorridorHazards* Hazards = GetWorld()->SpawnActorDeferred<AVillaCorridorHazards>(HazardClass, WorldTransform, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Hazards)
		{
			continue;
		}
		Hazards->Configure(this, Corridor.Index, Placement.LevelIndex, Corridor.Level, Corridor.Entries);
		Hazards->FinishSpawning(WorldTransform);
		SpawnedCorridorHazards.Add(Hazards);
	}
	UE_LOG(LogTemp, Display, TEXT("Villa hazards: %d of %d placed in %d corridors (level %d, up to %d per corridor)."),
		Placed, Wanted.Num(), SpawnedCorridorHazards.Num(), Level, MaxPerCorridor);
	if (UWeirdPackageGameInstance* RecordingGameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		TArray<FName> PlacedKinds;
		for (const FCorridor& Corridor : Corridors)
		{
			for (const FVillaHazardEntry& Entry : Corridor.Entries)
			{
				PlacedKinds.AddUnique(KindName(Entry.Type));
			}
		}
		RecordingGameInstance->RecordRoundHazards(TEXT("Villa"), PlacedKinds);
	}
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
