// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DeliveryWorldBand.generated.h"

/** Front-yard hazards a generated house can carry. */
UENUM(BlueprintType)
enum class EYardHazardType : uint8
{
	/** Reacts to certain package smells and chases running players. */
	GuardDog,
	/** Local downpour that harms paper and electronic packages. */
	Downpour,
	/** Gate that opens by itself, locks at random and slams shut. Looks like an ordinary gate. */
	FaultyGate,
	/** Motion sensor; the real front door is visible only while it sees nobody move. */
	MotionLight,
	/** Garden ornaments that drag packages away or block the path while unobserved. */
	GardenOrnament,
	/** Hedge maze filling the front yard. */
	HedgeMaze,
	/** A parcel box by the door that swallows packages put into it. */
	MimicParcelBox,
	/** The house number plate changes while nobody is looking. */
	ShiftingHouseNumber,
	/** Traps hidden in the front lawn grab a player's leg until they struggle (or a teammate pries them) free. */
	HiddenTrap,
	/** A robot lawn mower roams the front yard, hurting players and knocking packages away. */
	RobotMower,
	/** The gate carries current in pulses; touching it while live shocks the player. Looks like an ordinary gate. */
	ElectricFence
};

/** Hazards inside the villa's straight corridors. Several can share one corridor. */
UENUM(BlueprintType)
enum class EVillaHazardType : uint8
{
	/** The corridor's light is dead for good: door numbers need a flashlight (and flowers count it as dark). */
	Blackout,
	/** A freshly mopped stretch: running or landing a jump on it makes the player slip and drop their package. */
	SlipperyFloor,
	/** A cracked stretch that creaks and gives way under someone standing on it, leaving a jumpable hole. */
	FloorTrap,
	/** A hole too wide to jump, bridged by one narrow plank. */
	CollapsedFloor
};

USTRUCT(BlueprintType)
struct FVillaHazardWeight
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard")
	EVillaHazardType Hazard = EVillaHazardType::Blackout;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;
};

/** One tuning value per hazard strength level (1 = gentle, 3 = hardest). */
USTRUCT(BlueprintType)
struct FYardHazardLevelValue
{
	GENERATED_BODY()

	FYardHazardLevelValue() = default;
	FYardHazardLevelValue(float InLevel1, float InLevel2, float InLevel3)
		: Level1(InLevel1), Level2(InLevel2), Level3(InLevel3)
	{
	}

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hazard Level")
	float Level1 = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hazard Level")
	float Level2 = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hazard Level")
	float Level3 = 0.0f;

	float Get(int32 Level) const
	{
		return Level <= 1 ? Level1 : (Level == 2 ? Level2 : Level3);
	}
};

USTRUCT(BlueprintType)
struct FYardHazardWeight
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard")
	EYardHazardType Hazard = EYardHazardType::GuardDog;

	/** Relative chance among this band's hazards. Zero disables the hazard for the band. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;
};

/**
 * Size and strangeness of the delivery world for one range of rounds. Early rounds use a small
 * neighbourhood and villa; later bands grow both and add hazards up to the last band's limits.
 */
USTRUCT(BlueprintType)
struct FDeliveryWorldBand
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band", meta = (ClampMin = "1"))
	int32 MinimumRoundNumber = 1;

	/** Zero means there is no final round. Rounds past every band use the band with the highest minimum. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band", meta = (ClampMin = "0"))
	int32 MaximumRoundNumber = 0;

	/** Houses in the neighbourhood (the villa is extra). Only some of them receive orders. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "0", ClampMax = "30"))
	int32 MinimumHouseCount = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "0", ClampMax = "30"))
	int32 MaximumHouseCount = 2;

	/**
	 * Share of the round's order addresses that become houses (the rest are villa units). Decoys must
	 * outnumber deliveries, so at most (houses - 1) / 2 houses get an address; addresses the villa cannot
	 * take (MaximumVillaAddresses) also move to houses. The villa always keeps at least one address.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HouseAddressShare = 0.5f;

	/**
	 * Most order addresses the villa takes. Each needs a decoy door too (decoys outnumber deliveries), so keep
	 * this at or below (fewest unit doors this villa size builds - 1) / 2 (verify_villa_door_capacity.py).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "1", ClampMax = "50"))
	int32 MaximumVillaAddresses = 5;

	/** Road grid cells grown from the start point (straights, corners, T and cross junctions). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MinimumRoadCells = 4;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaximumRoadCells = 6;

	/** Chance that a side road becomes a narrow alley the truck cannot enter. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AlleyChance = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "2", ClampMax = "200"))
	int32 MinimumVillaModules = 12;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "2", ClampMax = "200"))
	int32 MaximumVillaModules = 18;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MinimumVillaFloors = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaximumVillaFloors = 2;

	/**
	 * Chance (per villa order) that its unit number goes on a door of another floor than the one it names (304 is
	 * normally on floor 3): the villa is twisted, but only now and then (진우, 2026-11-24: "기본 일치 + 가끔 어긋남",
	 * any other floor). 0 keeps every number on its own floor and leaves the generation exactly as before.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MisplacedUnitChance = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MinimumVillaAnomalies = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaximumVillaAnomalies = 1;

	/** Total yard hazards spread over the neighbourhood's houses. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Hazards", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MinimumYardHazards = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Hazards", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaximumYardHazards = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Hazards", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaximumHazardsPerHouse = 1;

	/** Strength of every yard hazard in this band (speeds, chances, timings, sizes). See FYardHazardLevelValue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Hazards", meta = (ClampMin = "1", ClampMax = "3"))
	int32 HazardLevel = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Hazards")
	TArray<FYardHazardWeight> HazardWeights;

	/** Total hazards inside the villa's straight corridors (strength = HazardLevel). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa Hazards", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MinimumVillaHazards = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa Hazards", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaximumVillaHazards = 0;

	/** Hazards that may stack in one corridor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa Hazards", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaximumVillaHazardsPerCorridor = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Villa Hazards")
	TArray<FVillaHazardWeight> VillaHazardWeights;
};

/**
 * The game has no last round: past the last band the world keeps growing every round until the caps.
 * "Rounds past" counts from the last band's MinimumRoundNumber.
 */
USTRUCT(BlueprintType)
struct FDeliveryEndlessGrowth
{
	GENERATED_BODY()

	/** Added to the last contract band's mandatory share per round past it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Orders", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MandatorySharePerRound = 0.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Orders", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaximumMandatoryShare = 1.0f;

	/** One more house (both ends of the range) every this many rounds. Zero stops growth. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Neighbourhood", meta = (ClampMin = "0"))
	int32 RoundsPerExtraHouse = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Neighbourhood", meta = (ClampMin = "0", ClampMax = "30"))
	int32 MaximumHouseCount = 12;

	/** Road cells added per extra house, so the new houses have lots. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Neighbourhood", meta = (ClampMin = "0"))
	int32 RoadCellsPerExtraHouse = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Neighbourhood", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaximumRoadCells = 30;

	/** One more yard hazard (both ends of the range) every this many rounds. Zero stops growth. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Hazards", meta = (ClampMin = "0"))
	int32 RoundsPerExtraHazard = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Hazards", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaximumYardHazards = 12;

	/** Hazards per house rise as needed to fit the hazard count, up to this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Hazards", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MaximumHazardsPerHouse = 3;

	/** Villa modules added (both ends of the range) per round past the last band. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Villa", meta = (ClampMin = "0"))
	int32 VillaModulesPerRound = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Villa", meta = (ClampMin = "2", ClampMax = "200"))
	int32 MaximumVillaModules = 70;

	/** One more villa floor (maximum of the range) every this many rounds. Zero stops growth. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Villa", meta = (ClampMin = "0"))
	int32 RoundsPerExtraVillaFloor = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Villa", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaximumVillaFloors = 6;

	/** Rounds past the last band per extra villa corridor hazard (0 = no growth). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Villa", meta = (ClampMin = "0"))
	int32 RoundsPerExtraVillaHazard = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Endless Growth|Villa", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaximumVillaHazards = 12;
};
