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
	/** Automatic gate that opens loudly or locks at random. */
	FaultyGate,
	/** Motion light; the real front door or an object is visible only while it is off. */
	MotionLight,
	/** Garden ornaments that drag packages away or block the path while unobserved. */
	GardenOrnament,
	/** Hedge maze filling the front yard. */
	HedgeMaze,
	/** A parcel box by the door that swallows packages put into it. */
	MimicParcelBox,
	/** The house number plate changes while nobody is looking. */
	ShiftingHouseNumber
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
	 * Share of the round's order addresses that become houses (the rest are villa units). Capped by the
	 * house count, and the villa always keeps at least one address. Houses without an address are decoys.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Neighbourhood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HouseAddressShare = 0.5f;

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "World Band|Hazards")
	TArray<FYardHazardWeight> HazardWeights;
};
