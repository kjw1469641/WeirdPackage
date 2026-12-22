// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VillaModule.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EVillaModuleKind : uint8
{
	Entrance,
	Lobby,
	Corridor,
	Corner,
	Junction,
	Stair,
	Anomaly,
	EndCap
};

UENUM(BlueprintType)
enum class EVillaStairStyle : uint8
{
	Ramp,
	StraightSteps,
	HalfTurn,
	Grand,
	/** Half a floor up, a flat corridor with unit doors (the "half floor"), then the other half up. */
	SplitLevel
};

USTRUCT(BlueprintType)
struct FVillaModuleConnector
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FName ConnectorId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FVector RelativeLocation = FVector(600.0f, 0.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FRotator RelativeRotation = FRotator::ZeroRotator;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections", meta = (ClampMin = "100.0"))
	float OpeningWidth = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections", meta = (ClampMin = "100.0"))
	float OpeningHeight = 400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FName ConnectionType = TEXT("Interior");
};

/** A place on a wall where a villa unit door can be shown and receive a unit number. */
USTRUCT(BlueprintType)
struct FVillaDoorSlot
{
	GENERATED_BODY()

	/** On the inner face of the wall, at floor level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors")
	FVector RelativeLocation = FVector(300.0f, -280.0f, 0.0f);

	/** X points away from the wall into the walkable space. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors")
	FRotator RelativeRotation = FRotator(0.0f, 90.0f, 0.0f);

	/** On a half floor (split-level landing): the door may carry a unit number of the floor below or above. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors")
	bool bHalfFloor = false;
};

/** One conservative occupancy region. Multiple regions approximate T/Y-shaped modules. */
USTRUCT(BlueprintType)
struct FVillaModuleOccupancyBox
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Placement")
	FVector RelativeCenter = FVector(300.0f, 0.0f, 150.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Placement")
	FVector Extent = FVector(300.0f, 200.0f, 150.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Placement")
	FRotator RelativeRotation = FRotator::ZeroRotator;
};

/**
 * One runtime-placeable piece of a generated villa interior.
 *
 * The native meshes are intentionally simple production blockout geometry.
 * Blueprint children can replace or hide them while retaining the same entry,
 * exit, bounds, and delivery-marker contract.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AVillaModule : public AActor
{
	GENERATED_BODY()

public:
	AVillaModule();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module")
	TObjectPtr<USceneComponent> ModuleRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module")
	TObjectPtr<USceneComponent> EntryConnector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module")
	TObjectPtr<USceneComponent> ExitConnector;

	/** Outputs available after entering this module. Empty uses the legacy single exit settings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	TArray<FVillaModuleConnector> ExitConnectors;

	/** Optional detailed placement volumes. Empty uses ModuleLength/Width/Height. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Placement")
	TArray<FVillaModuleOccupancyBox> OccupancyBoxes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module")
	TObjectPtr<USceneComponent> DeliveryMarker;

	/** Editor-only placement bounds. Collision is disabled. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module")
	TObjectPtr<UBoxComponent> ModuleBounds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> LeftWallMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> RightWallMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> CeilingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> EndWallMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> LeftWallAfterMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> RightWallAfterMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> FrontWallSecondMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> BackWallFirstMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> BackWallSecondMesh;

	/** Repeated blockout treads used by stepped stair variants. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> StairStepsMesh;

	/** Deterministic wall pieces owned by this module's fixed connector contract. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> FixedShellMesh;

	/** Divider between the two flights of a half-turn stair. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> StairDividerMesh;

	/** Invisible walkable ramps; visible stair treads do not provide collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> StairRampCollisionA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> StairRampCollisionB;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UStaticMeshComponent> StairLandingCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UPointLightComponent> CeilingLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module")
	EVillaModuleKind ModuleKind = EVillaModuleKind::Corridor;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Dimensions", meta = (ClampMin = "20.0"))
	float ModuleLength = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Dimensions", meta = (ClampMin = "150.0"))
	float ModuleWidth = 400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Dimensions", meta = (ClampMin = "200.0"))
	float ModuleHeight = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Dimensions", meta = (ClampMin = "5.0"))
	float SurfaceThickness = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FVector EntryRelativeLocation = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FRotator EntryRelativeRotation = FRotator::ZeroRotator;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections", meta = (ClampMin = "100.0"))
	float EntryOpeningWidth = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections", meta = (ClampMin = "100.0"))
	float EntryOpeningHeight = 400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	FName EntryConnectionType = TEXT("Interior");

	/** Height gained by this module. A positive value produces a walkable blockout ramp. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	float VerticalRise = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Stairs")
	EVillaStairStyle StairStyle = EVillaStairStyle::Ramp;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Stairs", meta = (ClampMin = "4", ClampMax = "32"))
	int32 StairStepCount = 14;

	/** Rotation applied to the next module after reaching this module's exit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Connections")
	float ExitYawOffset = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation", meta = (ClampMin = "0.01"))
	float SelectionWeight = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation", meta = (ClampMin = "0"))
	int32 MinimumDepth = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation", meta = (ClampMin = "0"))
	int32 MaximumDepth = 100;

	/** At most this many of this module in one villa (a special room should stay special). 0 = no limit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation", meta = (ClampMin = "0"))
	int32 MaxPerVilla = 0;

	/**
	 * Depth weighting: SelectionWeight is scaled from ShallowWeightScale at the entrance to DeepWeightScale at
	 * the generator's DepthWeightFullDepth and beyond, so some modules gather deep inside the villa.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation", meta = (ClampMin = "0.0"))
	float ShallowWeightScale = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation", meta = (ClampMin = "0.0"))
	float DeepWeightScale = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation")
	bool bIsAnomalyModule = false;

	/** Terminal pieces deliberately expose no further connectors. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Generation")
	bool bTerminalModule = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	bool bHasLeftWall = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	bool bHasRightWall = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	bool bHasCeiling = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	bool bClosesExit = false;

	/** Builds a sealed room shell with openings cut only where its connectors meet a wall. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	bool bBuildConnectorShell = false;

	/** Small floor extension beyond connectors that hides numerical seams, especially on ramps. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout", meta = (ClampMin = "0.0", ClampMax = "50.0"))
	float FloorConnectorOverlap = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting")
	bool bHasCeilingLight = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "0.0"))
	float CeilingLightIntensity = 1800.0f;

	/** Old yellowish fluorescent tubes (진우 2026-11-25, Docs/Claude/DREAMCORE_LOOK.md: villa "3b"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting")
	FLinearColor CeilingLightColor = FLinearColor(1.0f, 0.86f, 0.52f);

	/** Multiplies CeilingLightIntensity and the reach, so a corridor reads evenly lit rather than a pool under each lamp. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "0.0"))
	float CeilingLightBrightness = 3.0f;

	/** Legacy reach (only with -WPVillaLightsOld): radius = the module's longer side x 0.9 x this, through the walls. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "0.1"))
	float CeilingLightReach = 1.6f;

	/**
	 * Lamps cast shadows and the villa's walls, floors and ceilings block them, so light stays in its room and a dead
	 * (blackout) corridor is dark just by switching its lamps off (진우 2026-11-16 / 2026-12-22).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting")
	bool bCeilingLightShadows = true;

	/** One lamp per this much length and width: a long corridor gets a row of lamps, a wide hall a grid. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "100.0"))
	float CeilingLightSpacing = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxCeilingLights = 6;

	/** Lamp radius over the distance from the lamp to the far floor corner of its own patch of the module. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "0.5"))
	float CeilingLightRadiusScale = 1.15f;

	/** Lamps further than this from the camera fade out (over the last 500 cm). 0 = always on. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Lighting", meta = (ClampMin = "0.0"))
	float CeilingLightMaxDrawDistance = 4000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	TObjectPtr<UMaterialInterface> BlockoutMaterial;

	/** Flat surface colours instead of the green blockout checker: worn beige walls, red carpet, off-white ceiling
	 *  (진우 2026-11-25, villa "3b" in the look previews). Off: BlockoutMaterial everywhere, as before. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	bool bInteriorColors = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	FLinearColor InteriorWallColor = FLinearColor(0.78f, 0.64f, 0.38f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	FLinearColor InteriorFloorColor = FLinearColor(0.36f, 0.08f, 0.06f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Blockout")
	FLinearColor InteriorCeilingColor = FLinearColor(0.8f, 0.76f, 0.62f);

	/** Legacy: one delivery zone in the middle of the module. The generator now uses DoorSlots instead. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Delivery")
	bool bCanHostDelivery = false;

	/** Wall spots where a unit door may appear. Only straight corridors and halls should have them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors")
	TArray<FVillaDoorSlot> DoorSlots;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors", meta = (ClampMin = "50.0"))
	float DoorWidth = 120.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors", meta = (ClampMin = "100.0"))
	float DoorHeight = 220.0f;

	/** Unit door panels stick out this far from their slot; the door face is at Slot + Outward * this. */
	static constexpr float DoorPanelThickness = 6.0f;

	/** Distance from the door to the centre of its delivery zone. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors", meta = (ClampMin = "0.0"))
	float DoorZoneDistance = 70.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Doors")
	FLinearColor DoorColor = FLinearColor(0.25f, 0.14f, 0.08f);

	/** Door panels for the slots that received a unit number. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Doors")
	TObjectPtr<UInstancedStaticMeshComponent> DoorPanelsMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Delivery")
	FVector DeliveryMarkerLocation = FVector(300.0f, 0.0f, 75.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Module|Delivery")
	FRotator DeliveryMarkerRotation = FRotator::ZeroRotator;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Generated")
	FName GeneratedModuleId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Generated")
	int32 GeneratedFloorIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Generated")
	FName GeneratedDeliveryAddressId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Generated")
	FText GeneratedDisplayAddress;

	/** Runtime connector state supplied by the generated proxy plan. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Module|Generated")
	TArray<int32> GeneratedOpenExitConnectorIndices;

	FTransform GetExitConnectorRelativeTransform() const;
	FTransform GetEntryConnectorRelativeTransform() const;
	FVillaModuleConnector GetEntryConnectorDefinition() const;
	TArray<FVillaModuleConnector> GetExitConnectorDefinitions() const;
	TArray<FTransform> GetExitConnectorRelativeTransforms() const;
	FTransform GetDeliveryMarkerRelativeTransform() const;
	/** Delivery zone in front of a door slot. Its address text faces away from the wall. */
	FTransform GetDoorZoneRelativeTransform(int32 DoorSlotIndex) const;
	FBox GetPlacementBounds(const FTransform& RelativePlacement, float BoundsInset) const;
	TArray<FBox> GetPlacementBoundsList(const FTransform& RelativePlacement, float BoundsInset) const;
	void ApplyGeneratedPlacement(FName ModuleId, int32 FloorIndex, FName DeliveryAddressId, const FText& DisplayAddress,
		const TArray<int32>& OpenExitConnectorIndices, const TArray<int32>& LabeledDoorSlots);
	/** Must be called before FinishSpawning so static shell components are constructed only once. */
	void PrepareGeneratedConnectorState(const TArray<int32>& OpenExitConnectorIndices);

	/** CeilingLight and, in play, the extra lamps of a long or wide module. */
	TArray<UPointLightComponent*> GetCeilingLights() const;

	/** Test aid "-WPVillaLightsOld": the lighting before 2026-12-22 (no shadows, one lamp reaching through walls,
	 *  blackout darkened by a post process), for before/after comparisons. */
	static bool UsesLegacyLighting();

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa Module|Generated", meta = (DisplayName = "On Generated Placement Applied"))
	void BP_OnGeneratedPlacementApplied();

private:
	bool bHasGeneratedConnectorState = false;
	void UpdateBlockoutGeometry();
	void RebuildFixedConnectorShell(float SafeLength, float SafeWidth, float SafeHeight, float SafeThickness);
	void ConfigureBlockoutMesh(UStaticMeshComponent* MeshComponent, bool bVisible) const;
	void UpdateCeilingLights(float SafeLength, float SafeWidth, float SafeHeight);

	/** Lamps after the first in a long or wide module (play only; the editor shows CeilingLight alone). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> ExtraCeilingLights;

	/** BlockoutMaterial, or with bInteriorColors the flat colour for this surface (floor and stairs, ceiling, wall). */
	UMaterialInterface* GetSurfaceMaterial(const UStaticMeshComponent* MeshComponent) const;

};
