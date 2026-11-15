// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Core/Data/DeliveryWorldBand.h"
#include "NeighborhoodGenerator.generated.h"

class ADeliveryDropoffZone;
class AVillaEntrancePortal;
class AYardHazard;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class UTextRenderComponent;

/** One road cell of the neighbourhood grid. Directions: 0 = +X, 1 = +Y, 2 = -X, 3 = -Y. */
USTRUCT(BlueprintType)
struct FNeighborhoodRoadCell
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	FIntPoint Cell = FIntPoint::ZeroValue;

	/** Bit (1 << Direction) for each neighbouring road cell this one connects to. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	uint8 Connections = 0;

	/** Narrow pedestrian alley. Bollards at its mouth keep the truck out. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	bool bAlley = false;
};

/** A free grid cell beside a road where a house (or the villa) can be built. */
USTRUCT(BlueprintType)
struct FNeighborhoodLotSlot
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	FIntPoint Cell = FIntPoint::ZeroValue;

	/** Direction from the lot to the road it faces. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	int32 FacingDirection = 0;

	/** Reached only on foot, through an alley. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	bool bOnAlley = false;

	/** Sits at the far end of a dead-end road or alley. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	bool bAtDeadEnd = false;
};

/** A generated house: blockout building, fenced yard with a gate, and a delivery zone at the front door. */
USTRUCT(BlueprintType)
struct FNeighborhoodHouse
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	FIntPoint Cell = FIntPoint::ZeroValue;

	/** Direction from the house to the road it faces (0 = +X, 1 = +Y, 2 = -X, 3 = -Y). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	int32 FacingDirection = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	bool bOnAlley = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	int32 HouseNumber = 0;

	/** Order address delivered here. None for a decoy house that receives no package. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	FName DeliveryAddressId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	FText DisplayAddress;

	/** Yard hazards placed at this house. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	TArray<EYardHazardType> Hazards;
};

/**
 * Server-authoritative, seed-based neighbourhood generator: a road tree on a square grid grown from
 * the start plaza at this actor's origin (truck arrival + round end, placed in the map), with side roads,
 * T/cross junctions and narrow alleys. Size follows the round's world band (UDeliveryRoundDefinition).
 *
 * Only the road plan replicates; every machine builds the road meshes locally, like the villa.
 * Lot slots beside the roads hold houses (and later the villa). Each house gets a fenced yard whose gate
 * is too narrow for the truck, and a delivery zone at its front door. Round house addresses come from the
 * warehouse (UWeirdPackageGameInstance::BuildRoundHouseAddresses); the remaining houses are decoys.
 *
 * One lot holds the villa's exterior. Its door is a pair of AVillaEntrancePortal actors spawned here: the
 * exterior one at the facade, the interior one at the AVillaLayoutGenerator placed far away in the same map.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ANeighborhoodGenerator : public AActor
{
	GENERATED_BODY()

public:
	ANeighborhoodGenerator();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood")
	TObjectPtr<USceneComponent> GeneratorRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> RoadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> AlleyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> BollardMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> HouseWallMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> HouseRoofMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> HouseDoorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> FenceMesh;

	/** Porch and footpath from the road to the front door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> PathMesh;

	/** Lawn tint inside the fence (no collision). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> YardMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> VillaWallMesh;

	/** Lot number plates (house gates, villa entrance): a blue face inside a white frame, numbers only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> AddressPlateMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> AddressPlateFrameMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation")
	bool bGenerateOnBeginPlay = true;

	/** True: seed from the round's world seed (UWeirdPackageGameInstance). False: use GenerationSeed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation")
	bool bUseRoundSeed = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Neighborhood|Generation")
	int32 GenerationSeed = 1;

	/** Road size used when no round world band applies (editor previews, maps without a round definition). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation", meta = (ClampMin = "1"))
	int32 FallbackMinRoadCells = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation", meta = (ClampMin = "1"))
	int32 FallbackMaxRoadCells = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FallbackAlleyChance = 0.3f;

	/** House count used when the warehouse decided none (editor previews, maps played directly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation", meta = (ClampMin = "0"))
	int32 FallbackMinHouseCount = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Generation", meta = (ClampMin = "0"))
	int32 FallbackMaxHouseCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses")
	TSubclassOf<ADeliveryDropoffZone> DropoffZoneClass;

	/** Building width along the road (X), depth away from the road (Y) and wall height (Z). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses")
	FVector HouseSize = FVector(1000.0f, 900.0f, 600.0f);

	/** Distance from the lot centre to the front wall, toward the road. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses")
	float HouseFrontOffset = 300.0f;

	/** The fence runs this far inside the lot edge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses", meta = (ClampMin = "0.0"))
	float FenceInset = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses", meta = (ClampMin = "50.0"))
	float FenceHeight = 130.0f;

	/** Front gate gap: people walk through, the 3.3 m truck does not fit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses", meta = (ClampMin = "100.0"))
	float GateWidth = 220.0f;

	/** Delivery zone centre distance in front of the door. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Houses", meta = (ClampMin = "0.0"))
	float DoorZoneDistance = 120.0f;

	/** Actor spawned for each hazard type. Types without a class are never rolled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards")
	TMap<EYardHazardType, TSubclassOf<AYardHazard>> HazardClasses;

	/** Hazard totals when no round world band applies. Every type in HazardClasses gets weight 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards", meta = (ClampMin = "0"))
	int32 FallbackMinYardHazards = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards", meta = (ClampMin = "0"))
	int32 FallbackMaxYardHazards = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards", meta = (ClampMin = "1"))
	int32 FallbackMaxHazardsPerHouse = 1;

	/** Hazard strength (1-3) when no round world band applies (editor preview, test maps). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards", meta = (ClampMin = "1", ClampMax = "3"))
	int32 FallbackHazardLevel = 2;

	/** Server: strength handed to every yard hazard this generation (from the world band). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Generated")
	int32 HazardLevel = 2;

	/**
	 * Test aid: when not empty, the band's hazards are replaced by exactly these (each placed once, houses with
	 * orders first). Types without a class are skipped. Leave empty for normal play.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards|Debug")
	TArray<EYardHazardType> DebugForcedHazards;

	/** Reserve one lot for the villa exterior and link it to the map's villa generator. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	bool bPlaceVilla = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	TSubclassOf<AVillaEntrancePortal> VillaPortalClass;

	/** Villa footprint: width along the road (X) and depth away from it (Y). Height follows the floor count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	FVector2D VillaSize = FVector2D(1600.0f, 1400.0f);

	/** Distance from the lot centre to the villa's front wall, toward the road. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	float VillaFrontOffset = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa", meta = (ClampMin = "100.0"))
	float VillaFloorHeight = 420.0f;

	/** Exterior floor count when no round world band applies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa", meta = (ClampMin = "1"))
	int32 FallbackVillaFloors = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor VillaWallColor = FLinearColor(0.55f, 0.57f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor HouseWallColor = FLinearColor(0.72f, 0.66f, 0.56f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor HouseRoofColor = FLinearColor(0.32f, 0.12f, 0.09f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor HouseDoorColor = FLinearColor(0.25f, 0.14f, 0.07f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor FenceColor = FLinearColor(0.85f, 0.85f, 0.82f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor PathColor = FLinearColor(0.45f, 0.44f, 0.42f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor YardColor = FLinearColor(0.16f, 0.3f, 0.12f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor AddressPlateColor = FLinearColor(0.01f, 0.08f, 0.32f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor AddressPlateFrameColor = FLinearColor(0.9f, 0.9f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "500.0"))
	float CellSize = 2400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "400.0"))
	float RoadWidth = 1200.0f;

	/** Wide enough for two players, too narrow (with bollards) for the 3.3 m truck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "200.0"))
	float AlleyWidth = 500.0f;

	/** Chance per step that the main road turns left or right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TurnChance = 0.25f;

	/** Chance per main-road cell to start a side road (T junction; two sides make a cross). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SideRoadChance = 0.35f;

	/** Share of the road cells used by the main road before side roads grow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MainRoadShare = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "1"))
	int32 MaxSideRoadLength = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "1"))
	int32 MaxAlleyLength = 2;

	/** Roads stay within this many cells of the start plaza. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Layout", meta = (ClampMin = "2"))
	int32 MaxGridRadius = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor RoadColor = FLinearColor(0.05f, 0.05f, 0.055f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor AlleyColor = FLinearColor(0.22f, 0.2f, 0.18f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_RoadCells, Category = "Neighborhood|Generated")
	TArray<FNeighborhoodRoadCell> RoadCells;

	/** Server-side lot candidates for houses and the villa. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Generated")
	TArray<FNeighborhoodLotSlot> LotSlots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Houses, Category = "Neighborhood|Generated")
	TArray<FNeighborhoodHouse> Houses;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Houses, Category = "Neighborhood|Generated")
	bool bHasVillaLot = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Houses, Category = "Neighborhood|Generated")
	FNeighborhoodLotSlot VillaLot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Houses, Category = "Neighborhood|Generated")
	int32 VillaFloors = 3;

	/** The villa's lot number (번지), shown on its entrance plate. Comes from the round when it has one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Houses, Category = "Neighborhood|Generated")
	int32 VillaNumber = 0;

	/**
	 * Changes the number on a house's gate plate on this machine only (the ShiftingHouseNumber hazard replicates
	 * its own value and calls this everywhere). Number <= 0 restores the real house number.
	 */
	void SetHousePlateNumber(int32 HouseIndex, int32 Number);

	/** Hides or shows a house's front door panel on this machine only (MotionLight hazard). Kept across rebuilds. */
	void SetHouseDoorHidden(int32 HouseIndex, bool bDoorHidden);

	/** World location of a house's gate plate text. */
	FVector GetHousePlateLocation(int32 HouseIndex) const;

	/** Builds a new road plan from the seed. Has an effect only with authority (server or editor). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Neighborhood")
	bool GenerateNeighborhood(int32 Seed);

	/** Editor preview with GenerationSeed and the fallback size. */
	UFUNCTION(CallInEditor, Category = "Neighborhood")
	void PreviewInEditor();

	UFUNCTION(BlueprintPure, Category = "Neighborhood")
	FVector GetCellWorldLocation(FIntPoint Cell) const;

	static FIntPoint DirectionOffset(int32 Direction);

protected:
	UFUNCTION()
	void OnRep_RoadCells();

	UFUNCTION()
	void OnRep_Houses();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BuildRoadPlan(FRandomStream& RandomStream, int32 TargetRoadCells, float AlleyChance);
	void CollectLotSlots();
	void PlaceVillaLot(FRandomStream& RandomStream);
	void PlaceHouses(FRandomStream& RandomStream, int32 HouseCount);
	void SpawnVillaPortals();
	void ClearVillaPortals();
	/** Rolls hazard types onto houses (houses with orders first). Fills FNeighborhoodHouse::Hazards. */
	void PlaceHazards(FRandomStream& RandomStream, int32 HazardCount, int32 MaxPerHouse, const TArray<FYardHazardWeight>& Weights);
	void SpawnYardHazards();
	void ClearYardHazards();
	/** Lot-local frame of the villa lot (same axes as GetHouseLocalFrame). */
	FTransform GetLotLocalFrame(FIntPoint Cell, int32 FacingDirection) const;
	void RebuildRoadMeshes();
	void RebuildHouseMeshes();
	void SpawnHouseDropoffZones();
	void ClearHouseDropoffZones();
	/** Lot-local frame of a house: origin at the lot centre, X toward the road, Y along it. */
	FTransform GetHouseLocalFrame(const FNeighborhoodHouse& House) const;
	UMaterialInterface* MakeColorMaterial(const FLinearColor& Color);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADeliveryDropoffZone>> SpawnedDropoffZones;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVillaEntrancePortal>> SpawnedPortals;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AYardHazard>> SpawnedHazards;

	/** House numbers on the gate posts, built locally on every machine. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> HouseNumberTexts;

	/** Gate plate text per house index (null where a house has none yet). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> HousePlateTexts;

	/** House index -> number shown instead of the real one, kept across plate rebuilds. */
	TMap<int32, int32> HousePlateNumberOverrides;

	/** HouseDoorMesh instance transform per house index (one door per house, added in house order). */
	TArray<FTransform> HouseDoorTransforms;

	/** Houses whose door panel is hidden, kept across rebuilds. */
	TSet<int32> HiddenHouseDoors;
};
