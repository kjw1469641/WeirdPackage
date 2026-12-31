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

	/** House walls in the other pastel colours (HouseWallMesh holds HouseWallColors[0]; these hold [1..]). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> HouseWallVariantMeshes;

	/** Window panes of houses and the villa tower (no collision). M_NeighborhoodWindow: per-instance custom data 0 is
	 *  the light behind the pane (0 off, 1 on), switched on and off over time by UpdateWindowLights. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> WindowMesh;

	/** White picket fences round the yards (no collision; FenceCollisionMesh blocks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> PicketMesh;

	/** Invisible solid fence lines behind the pickets. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> FenceCollisionMesh;

	/** Meadow ground under the whole neighbourhood off the roads (no collision; the map floor holds the players). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> MeadowMesh;

	/** Street lamp poles and heads (no collision). The lights themselves are runtime components (NightLights). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> LampPoleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> LampHeadMesh;

	/**
	 * Pre-dawn lighting (진우 2026-11-25, DREAMCORE_LOOK.md): orange sodium street lamps along the roads (two per road
	 * cell, alternating sides; one in an alley) and a warm porch light over every front door. Values from the
	 * look previews: dim lamp heads, wide glow in the fog.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights")
	bool bNightLights = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights")
	FLinearColor StreetLightColor = FLinearColor(1.0f, 0.52f, 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "0.0"))
	float StreetLightCandela = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "0.0"))
	float StreetLightRadius = 3200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "1.0", ClampMax = "89.0"))
	float StreetLightConeAngle = 75.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "100.0"))
	float StreetLightHeight = 620.0f;

	/** The small light at each lamp head that makes the fog glow round it (off: only the lamp's own spot scatters). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights")
	bool bStreetLightGlow = true;

	/** The small light at each lamp head that makes the fog glow round it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "0.0"))
	float StreetLightGlowCandela = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "0.0"))
	float StreetLightGlowRadius = 1900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights")
	FLinearColor PorchLightColor = FLinearColor(1.0f, 0.7f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "0.0"))
	float PorchLightCandela = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Lights", meta = (ClampMin = "0.0"))
	float PorchLightRadius = 900.0f;

	/** Grass clumps planted over the meadow and yards, off roads, paths and buildings (no collision). Made when the
	 *  plan is planted: strips of the near layer (GrassChunkClumps each), then the far layer, one per clump mesh.
	 *  Far grass: the same clumps, bigger and sparse, drawn only from GrassFarStartDistance out, always at their
	 *  cheapest LOD, so the field reads as grass to the horizon (진우 2026-11-25: not a ground texture). */
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TArray<TObjectPtr<class UInstancedStaticMeshComponent>> GrassMeshes;

	/** Near grass is handed to the renderer in strips of about this many clumps, one strip per frame, so arriving
	 *  does not stutter (2026-12-27: all at once was 1-2 s of 100-300 ms frames). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "10000"))
	int32 GrassChunkClumps = 100000;

	/** In play the grass within this distance of the player (cm) goes in first, in small pieces; the rest follows once
	 *  those have been left alone for GrassSettleSeconds, so shaders getting ready do not recreate the whole meadow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassStarterRadius = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassSettleSeconds = 0.5f;

	/** The rest goes in after this long even if the starters are still changing (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassSettleMaxSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "40.0"))
	float GrassFarSpacing = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	FVector2D GrassFarScale = FVector2D(1.1f, 1.6f);

	/** The far layer starts a little inside the near layer's cull distance, so there is no gap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassFarStartDistance = 5500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassFarCullDistance = 25000.0f;

	/** How far past the outermost lots the far layer is planted (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassFarMargin = 25000.0f;

	/** Grass clump meshes, mixed at random. Empty: the home-made GrassFallbackMesh.
	 *  진우 2026-11-25: the grass of the Cozy Nature pack (Fab), grass only, no flowers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	TArray<TSoftObjectPtr<UStaticMesh>> GrassClumpMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	TObjectPtr<UStaticMesh> GrassFallbackMesh;

	/** Grass: about one clump per GrassSpacing square (cm), as far as GrassMargin past the outermost lots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "40.0"))
	float GrassSpacing = 28.0f;  // 진우 2026-11-25 picked "C": small pastel clumps, close together

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassMargin = 2400.0f;

	/** Grass colours (the clump material's Color_Top / Color_Bottom): plain green, without the pack's yellow-orange
	 *  tips (진우 2026-11-25: "노란끼 빼 주고"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	FLinearColor GrassTopColor = FLinearColor(0.46f, 0.72f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	FLinearColor GrassBottomColor = FLinearColor(0.16f, 0.46f, 0.12f);

	/** Random clump scale (min, max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	FVector2D GrassScale = FVector2D(0.45f, 0.7f);

	/** Clumps fade out beyond this distance (cm); the fog hides them well before. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassCullDistance = 6000.0f;  // the far layer takes over from GrassFarStartDistance

	/**
	 * Grass in hardware ray tracing (Lumen HWRT) and the Lumen / distance field scene. Off since 2026-12-09: ~760k
	 * masked two-sided clumps in the ray tracing scene cost a lot every frame, and grass this small adds nothing
	 * visible to bounce light or reflections. Test the old way with "-WPGrassOld".
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass")
	bool bGrassInLumenScene = false;

	/** Near grass sways in the wind (material world position offset) only this close (cm); 0 = at every distance.
	 *  The far layer never sways (55 m+ away it is not visible). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Grass", meta = (ClampMin = "0.0"))
	float GrassWindDistance = 3000.0f;

	/** Floor ledges around the villa tower. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neighborhood|Blockout")
	TObjectPtr<UInstancedStaticMeshComponent> VillaLedgeMesh;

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
	float FenceHeight = 180.0f;  // 130 until 2026-11-25 (진우: bigger picket fences)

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

	/** Share of houses without a gate hazard that get an ordinary, harmless gate, so a gate alone gives nothing away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Hazards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrdinaryGateChance = 0.4f;

	/** Reserve one lot for the villa exterior and link it to the map's villa generator. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	bool bPlaceVilla = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	TSubclassOf<AVillaEntrancePortal> VillaPortalClass;

	/** Villa footprint: width along the road (X) and depth away from it (Y). Height follows the floor count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	FVector2D VillaSize = FVector2D(2200.0f, 2000.0f);  // 1600 x 1400 until 2026-11-25 (진우: bigger tower)

	/** Distance from the lot centre to the villa's front wall, toward the road. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa")
	float VillaFrontOffset = 900.0f;  // 400 until 2026-11-25: the deeper tower keeps its back inside the lot

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa", meta = (ClampMin = "100.0"))
	float VillaFloorHeight = 420.0f;

	/** Exterior floor count when no round world band applies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa", meta = (ClampMin = "1"))
	int32 FallbackVillaFloors = 3;

	/** Concrete tower (진우 2026-11-25, Docs/Claude/DREAMCORE_LOOK.md: V2 concrete apartment block). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor VillaWallColor = FLinearColor(0.36f, 0.36f, 0.35f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor VillaLedgeColor = FLinearColor(0.5f, 0.5f, 0.48f);

	/** The villa exterior is at least this many floors tall, whatever the interior has. 60 x 4.2 m: its top is
	 *  lost in the fog and the sky (진우 2026-11-25: "높이를 최대로 키워서 시야에 끝이 안 보이게"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Villa", meta = (ClampMin = "1"))
	int32 VillaExteriorMinFloors = 60;

	/** House walls, one picked per house: pale creams and a light sage, as in the dreamcore village 진우 picked (H2). Up to 5. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	TArray<FLinearColor> HouseWallColors = {
		FLinearColor(0.78f, 0.74f, 0.55f), FLinearColor(0.68f, 0.72f, 0.56f), FLinearColor(0.84f, 0.82f, 0.7f),
		FLinearColor(0.8f, 0.7f, 0.56f), FLinearColor(0.74f, 0.76f, 0.64f)};

	/** Window pane, dark when its light is off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor WindowColor = FLinearColor(0.025f, 0.03f, 0.045f);

	/** Warm light of a lit window (M_NeighborhoodWindow). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Windows")
	FLinearColor LitWindowColor = FLinearColor(1.0f, 0.55f, 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Windows", meta = (ClampMin = "0.0"))
	float LitWindowIntensity = 2.5f;

	/** Any window's light goes on and off by itself during play; on average this share of all windows is lit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Windows", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LitWindowShare = 0.1f;

	/** Limits: at most this many lit windows per house, and at most this share of the tower's windows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Windows", meta = (ClampMin = "0"))
	int32 HouseMaxLitWindows = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Windows", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TowerMaxLitShare = 0.12f;

	/** A window keeps its light on or off for a random time in this range (s) before it may change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Windows", meta = (ClampMin = "0.5"))
	FVector2D WindowLightHoldSeconds = FVector2D(8.0f, 40.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor HouseWallColor = FLinearColor(0.72f, 0.66f, 0.56f);

	/** Coral roofs of the dreamcore village (진우 H2). Dark red-brown until 2026-11-25. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor HouseRoofColor = FLinearColor(0.78f, 0.27f, 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor HouseDoorColor = FLinearColor(0.25f, 0.14f, 0.07f);

	/** White picket fences and gates. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor FenceColor = FLinearColor(0.88f, 0.88f, 0.85f);

	/** Pale footpaths, like the white winding paths of the village. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor PathColor = FLinearColor(0.78f, 0.77f, 0.72f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor YardColor = FLinearColor(0.2f, 0.42f, 0.1f);

	/** Meadow off the roads (진우 2026-11-25: "길이 아닌 곳에는 드림코어처럼 초원밭 같은 느낌으로"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout")
	FLinearColor MeadowColor = FLinearColor(0.12f, 0.36f, 0.08f);  // under the grass, close to its root colour

	/** How far the meadow reaches past the outermost lots (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Blockout", meta = (ClampMin = "0.0"))
	float MeadowMargin = 30000.0f;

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

	/**
	 * The neighbourhood goes out day by day (진우 2026-12-31, "B 꺼져 가는 동네", "조금씩 매일"): up to GloomStartRound it
	 * looks as placed in the map, from GloomFullRound on it has the values below, in between a step every round.
	 * Same dawn all through a round. Outside only: the villa interior keeps the map's fog and sky light.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "1"))
	int32 GloomStartRound = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "2"))
	int32 GloomFullRound = 9;

	/** Share of the street lamps that are out. Porch lights stay on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GloomDeadLampShare = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "0.0"))
	float GloomFogDensity = 0.17f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look")
	FLinearColor GloomFogColor = FLinearColor(0.022f, 0.028f, 0.042f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "0.0"))
	float GloomSkyLightIntensity = 0.025f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GloomLitWindowShare = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "0"))
	int32 GloomHouseMaxLitWindows = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neighborhood|Round Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GloomTowerMaxLitShare = 0.02f;

	/** How far this round's neighbourhood has gone out: 0 as in the map, 1 the values above. Set by the server. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Gloom, Category = "Neighborhood|Generated")
	float Gloom = 0.0f;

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

	UFUNCTION()
	void OnRep_Gloom();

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

	/**
	 * Switches window lights on and off. Each window keeps its state for a random hold time and then draws again
	 * (LitWindowShare), within the limits (HouseMaxLitWindows, TowerMaxLitShare). Everything is a function of the
	 * window, the hold slot and the synced server time, so every machine shows the same windows lit.
	 */
	void UpdateWindowLights();

	/** Plants the grass clumps (seeded by the cells, the same on every machine). Needs the roads and the lots. */
	void RebuildGrass();

	/** Lumen / ray tracing membership and wind distance of one grass layer (see bGrassInLumenScene). */
	void ApplyGrassRenderCost(class UInstancedStaticMeshComponent* Grass, bool bFarLayer) const;

	/** Per WindowMesh instance: the house it belongs to (INDEX_NONE for the villa tower), and its current light. */
	TArray<int32> WindowOwners;
	TArray<uint8> WindowLit;

public:
	/** The neighbourhood has arrived on this machine and all its grass is in (the travel loading screen waits for it). */
	bool IsFullyPlanted() const;

private:
	/** The road and lot plan the grass was last planted for: unchanged, RebuildGrass does nothing (clients rebuild
	 *  roads and houses several times while the plan replicates, and planting costs about half a second). */
	uint32 GrassPlanHash = 0;
	FTimerHandle WindowLightTimer;

	/** Plants the grass once the plan has settled: in play, half a second after the last road or house rebuild
	 *  (clients rebuild several times while the plan replicates); in the editor at once. */
	void RequestGrassRebuild();
	FTimerHandle GrassRebuildTimer;

	/** The planting in progress: spots and instance trees are worked out on background threads, then the finished
	 *  strips are handed over one per frame (AddNextGrassChunk, polled every frame until it is done). */
	TSharedPtr<struct FNeighborhoodGrassJob> GrassJob;
	void AddNextGrassChunk();
	void ClearGrass();
	/** The starter pieces have kept the same render state for GrassSettleSeconds (their shaders are ready). */
	bool AreGrassStartersSettled(double Now);
	double GrassStartersSince = 0.0;
	double GrassStartersQuietSince = 0.0;
	uint32 GrassStarterProxies = 0;
	/** Small copies of the further grass, only there until its shaders are ready. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UInstancedStaticMeshComponent>> GrassSamples;
	FTimerHandle GrassAddTimer;
	UMaterialInterface* GetGrassMaterial(UStaticMesh* ClumpMesh);
	/** The coloured grass material per clump mesh, shared by its strips. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UStaticMesh>, TObjectPtr<UMaterialInterface>> GrassMaterials;
	/** "-WPNoGrass" (profiling). */
	bool bNoGrass = false;

	/** Street lamps and porch lights for the current plan (every machine; cosmetic). */
	void RebuildNightLights();

	/** Fog and sky light of the Gloom look, on this machine: only while its camera is outside the villa interior. */
	void UpdateGloomAir();
	FTimerHandle GloomTimer;
	TWeakObjectPtr<class UExponentialHeightFogComponent> GloomFog;
	TWeakObjectPtr<class USkyLightComponent> GloomSkyLight;
	TWeakObjectPtr<class AVillaLayoutGenerator> GloomVilla;
	/** The map's own values, read before the first change. */
	float MapFogDensity = 0.0f;
	FLinearColor MapFogColor = FLinearColor::Black;
	float MapSkyLightIntensity = 0.0f;
	/** Gloom now on this machine's fog and sky light (0 inside the villa). */
	float AppliedAirGloom = 0.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class ULocalLightComponent>> NightLights;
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

	/** Ordinary gates. They come and go with the hazards but do not count as any. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AYardHazard>> SpawnedGates;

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
