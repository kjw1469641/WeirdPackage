// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Core/Data/DeliveryWorldBand.h"
#include "VillaLayoutGenerator.generated.h"

class ADeliveryDropoffZone;
class AVillaCorridorHazards;
class AVillaModule;
class USceneComponent;
class UVillaGenerationDefinition;

/** One numbered unit door inside a placed module. */
USTRUCT(BlueprintType)
struct FVillaDoorAssignment
{
	GENERATED_BODY()

	/** Index into the module's DoorSlots. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 DoorSlotIndex = INDEX_NONE;

	/** Order address; None for a decoy door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FName DeliveryAddressId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FText DisplayAddress;

	/** Unit number on the door plate (207); 0 when the label did not come from a generated unit number. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 UnitNumber = 0;
};

USTRUCT(BlueprintType)
struct FVillaModulePlacement
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TSubclassOf<AVillaModule> ModuleClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FTransform RelativeTransform = FTransform::Identity;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FName ModuleId;

	/** Whole floor (0 = ground). A half floor counts as the floor below it, so its doors carry that floor's numbers. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 FloorIndex = 0;

	/** Height in half floors (0 ground, 1 the half floor above it, 2 the first floor up, ...). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 LevelIndex = 0;

	/** On a half floor (odd LevelIndex). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	bool bHalfFloor = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FName DeliveryAddressId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FText DisplayAddress;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 ParentModuleIndex = INDEX_NONE;

	/** Exact connector on the parent that owns this placement. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 ParentExitConnectorIndex = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 Depth = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	bool bAnomaly = false;

	/** Exit sockets that are connected to child modules. Every other exit stays blocked by its owning module. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TArray<int32> OpenExitConnectorIndices;

	/** Open exits that lead into another module's exit instead of a child (loops). Also listed in OpenExitConnectorIndices. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TArray<int32> LoopExitConnectorIndices;

	/** True for the guaranteed route grown before optional branches. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	bool bMainPath = false;

	/** Unit doors shown in this module. DeliveryAddressId/DisplayAddress above mirror the first one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TArray<FVillaDoorAssignment> Doors;
};

/**
 * Server-authoritative, seed-based villa layout generator.
 *
 * Only the compact placement plan is replicated. Each machine reconstructs
 * non-replicated static module actors locally, while delivery zones are spawned
 * by the server as replicated gameplay actors.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AVillaLayoutGenerator : public AActor
{
	GENERATED_BODY()

public:
	AVillaLayoutGenerator();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa")
	TObjectPtr<USceneComponent> GeneratorRoot;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa|Rules")
	TObjectPtr<UVillaGenerationDefinition> GenerationDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa|Delivery")
	TSubclassOf<ADeliveryDropoffZone> DropoffZoneClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation")
	bool bGenerateOnBeginPlay = true;

	/** True: seed from the round's world seed (UWeirdPackageGameInstance), so a round always rebuilds the same villa. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation")
	bool bUseRandomSeed = true;

	/** Extra seeds tried with the definition's own sizes when the round's layout cannot be built. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0", ClampMax = "20"))
	int32 FallbackSeedCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Villa|Generation")
	int32 GenerationSeed = 1337;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_GeneratedLayout, Category = "Villa|Generated")
	TArray<FVillaModulePlacement> GeneratedLayout;

	/** Generates a new plan. This has an effect only on the authoritative server. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Villa|Generation")
	bool GenerateVillaLayout(int32 RequestedSeed);

	UFUNCTION(BlueprintCallable, Category = "Villa|Generation")
	void RebuildGeneratedActors();

	UFUNCTION(BlueprintCallable, Category = "Villa|Generation")
	void ClearGeneratedActors();

	/** This machine's module actor for a GeneratedLayout entry, or null while it is not built. */
	AVillaModule* FindSpawnedModule(int32 PlacementIndex) const;

	/** Spawned per corridor that has hazards (blackout, slippery floor, floor trap, collapsed floor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa|Hazards")
	TSubclassOf<AVillaCorridorHazards> CorridorHazardClass;

	/** Villa hazards when no round world band applies (editor previews, maps played directly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "0"))
	int32 FallbackMinVillaHazards = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "0"))
	int32 FallbackMaxVillaHazards = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "1", ClampMax = "4"))
	int32 FallbackMaxVillaHazardsPerCorridor = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "1", ClampMax = "3"))
	int32 FallbackVillaHazardLevel = 2;

	/** Test aid: exactly these hazards (on top of the round's), placed first where they fit. Ones that fit nowhere
	 *  are named on screen (a collapsed floor needs a long corridor, which normally joins from round 5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards")
	TArray<EVillaHazardType> DebugForcedVillaHazards;

	/** Test aid: modules kept for later rounds (long corridor, half floor) may appear from round 1. Keep off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards")
	bool bDebugUnlockRoundGatedModules = false;

	/**
	 * Half floors: a stair module that rises half a floor (BP_VillaModule_SplitLevel, from round 5) leads to a whole
	 * floor of corridors in between, whose doors carry the numbers of the floor below. Chance that a floor change on
	 * the main path goes through a half floor when that module is available.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Half Floor", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HalfFloorChance = 0.5f;

	/** The main path stays at least this many modules on a half floor before it climbs on, so the half floor is big. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Half Floor", meta = (ClampMin = "1"))
	int32 MinHalfFloorMainModules = 4;

	/**
	 * Loops: two unused exits of different modules that happen to meet face to face are opened into each other with
	 * this chance, so a corridor sometimes leads back round to one already walked.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LoopConnectionChance = 0.75f;

	/**
	 * Loop bridges: after the tree is grown, up to this many pairs of unused exits on the same level are joined by a
	 * short chain of plain corridors and corners. Works because every module's sockets sit on the 600 cm lattice.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0"))
	int32 MaxLoopsPerVilla = 3;

	/** Longest chain of modules a loop bridge may use. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxLoopBridgeModules = 6;

	/** Two exits are only joined when the walk between their modules through the tree is at least this many modules, so a loop is a real detour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "2"))
	int32 MinLoopTreeDistance = 5;

	/**
	 * Every floor named on a warehouse label gets at least (its orders + this many) unit door slots: branches grow
	 * from short floors first. Without enough doors an order would end up behind another floor's door.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0"))
	int32 LabelFloorSpareDoors = 2;

	/** Branches may add up to this many modules beyond the round's module count to give short floors their doors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0"))
	int32 LabelFloorExtraModules = 8;

	/** Link bans: a stair never follows a stair directly, an anomaly never follows an anomaly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation")
	bool bDisallowStairAfterStair = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation")
	bool bDisallowAnomalyAfterAnomaly = true;

	/** Depth (modules from the entrance) at which modules' DeepWeightScale and the deep anomaly scale fully apply. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "1"))
	int32 DepthWeightFullDepth = 12;

	/** The main path's anomaly chance (22%) is scaled from the first value near the entrance to the second deep inside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0.0"))
	FVector2D AnomalyChanceDepthScale = FVector2D(0.4f, 1.6f);

	/**
	 * Main-path backtracking (as DunGen): when the route is stuck, the last main-path module is taken out and the
	 * one before it tries its other exits. Up to this many in a row, and BacktrackTotalLimit per attempt.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0"))
	int32 BacktrackConsecutiveLimit = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0"))
	int32 BacktrackTotalLimit = 20;

	/** Test aid: each listed module is placed once, at the first depth it allows (main path first, then branches). Keep empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation|Debug")
	TArray<TSubclassOf<AVillaModule>> DebugForcedModules;

	/** No hazards in corridors closer to the entrance than this (modules), so the way in stays calm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "1"))
	int32 HazardSafeDepth = 3;

	/** Two hazards of the same kind keep at least this far apart (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "0.0"))
	float MinSameHazardSpacing = 1500.0f;

	/** Deeper corridors are this many times likelier to get a hazard than the shallowest ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "1.0"))
	float DeepHazardPreference = 3.0f;

	/** Corridors in the deepest third get this much more hazard level (max 3). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards", meta = (ClampMin = "0", ClampMax = "2"))
	int32 DeepHazardLevelBonus = 1;

	/**
	 * Floor trap hole length (cm): jumpable with a running jump, not with a walking one. A jump (JumpZVelocity 420,
	 * gravity 1) stays 0.86 s in the air; with the capsule's width at take-off and landing (~70 cm) a walk (300) clears
	 * about 325 cm and a run (500) about 500 cm. 520/560/600 were set for the old 500/800 speeds and could no longer be
	 * jumped at all (진우 2026-11-24: fix only this one). Same place between the two limits as before, higher levels
	 * nearer the running limit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards")
	FYardHazardLevelValue FloorTrapLengthByLevel = FYardHazardLevelValue(340.0f, 365.0f, 395.0f);

	/** Collapsed floor hole length (cm): beyond any jump, so the plank is the only way over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Hazards")
	FYardHazardLevelValue CollapsedFloorLengthByLevel = FYardHazardLevelValue(900.0f, 940.0f, 980.0f);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa|Generation", meta = (DisplayName = "On Villa Layout Generated"))
	void BP_OnVillaLayoutGenerated(int32 Seed, int32 ModuleCount);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa|Generation", meta = (DisplayName = "On Villa Generation Failed"))
	void BP_OnVillaGenerationFailed(const FString& Reason);

protected:
	UFUNCTION()
	void OnRep_GeneratedLayout();

private:
	/** GenerationDefinition without the addresses that are neighbourhood houses this round. */
	UVillaGenerationDefinition* MakeBaseDefinition();
	/** BaseDefinition with the current round's world band applied, or BaseDefinition itself. */
	UVillaGenerationDefinition* MakeRoundDefinition(UVillaGenerationDefinition* BaseDefinition);
	bool TryGenerateWithActiveDefinition(FString& OutFailureReason);
	bool BuildLayoutPlan(FRandomStream& RandomStream, FString& OutFailureReason);
	bool ValidateLayout(FString& OutFailureReason) const;
	bool AssignDeliveryAddresses(FRandomStream& RandomStream, FString& OutFailureReason);
	void SpawnDeliveryZones();
	/** Server: picks straight corridors for the round's villa hazards and spawns their actors. */
	void PlaceCorridorHazards();
	void ReportGenerationFailure(const FString& Reason);

	/** Definition used by the generation in progress (round-scaled copy or GenerationDefinition). */
	UPROPERTY(Transient)
	TObjectPtr<UVillaGenerationDefinition> ActiveDefinition;

	/** False only on the last-resort pass, which accepts a villa with fewer decoy doors than order doors. */
	bool bRequireDecoyMajority = true;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVillaModule>> SpawnedModules;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADeliveryDropoffZone>> SpawnedDropoffZones;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVillaCorridorHazards>> SpawnedCorridorHazards;
};
