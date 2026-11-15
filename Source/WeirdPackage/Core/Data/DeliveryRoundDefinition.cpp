// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryRoundDefinition.h"

namespace
{
	/**
	 * The band for a round and how many rounds past the last band it is. Rounds past every band (or inside an
	 * open-ended last band) use the band with the highest MinimumRoundNumber.
	 */
	template <typename BandType>
	const BandType* FindBandForRound(const TArray<BandType>& Bands, int32 RoundNumber, int32& OutRoundsPastLast)
	{
		OutRoundsPastLast = 0;
		const BandType* LastBand = nullptr;
		const BandType* Match = nullptr;
		for (const BandType& Band : Bands)
		{
			if (!Match && RoundNumber >= FMath::Max(1, Band.MinimumRoundNumber)
				&& (Band.MaximumRoundNumber <= 0 || RoundNumber <= Band.MaximumRoundNumber))
			{
				Match = &Band;
			}
			if (!LastBand || Band.MinimumRoundNumber > LastBand->MinimumRoundNumber)
			{
				LastBand = &Band;
			}
		}
		if (!Match)
		{
			Match = LastBand;
		}
		if (Match && Match == LastBand)
		{
			OutRoundsPastLast = FMath::Max(0, RoundNumber - FMath::Max(1, LastBand->MinimumRoundNumber));
		}
		return Match;
	}

	/** Grows both ends of a range by Extra, never past Cap (or the band's own maximum when that is higher). */
	void GrowRange(int32& Minimum, int32& Maximum, int32 Extra, int32 Cap)
	{
		const int32 NewMaximum = FMath::Min(Maximum + Extra, FMath::Max(Cap, Maximum));
		Minimum = FMath::Min(Minimum + Extra, NewMaximum);
		Maximum = NewMaximum;
	}
}

bool UDeliveryRoundDefinition::ResolveWorldBand(int32 RoundNumber, FDeliveryWorldBand& OutBand) const
{
	int32 RoundsPast = 0;
	const FDeliveryWorldBand* Band = FindBandForRound(WorldBands, RoundNumber, RoundsPast);
	if (!Band)
	{
		return false;
	}
	OutBand = *Band;
	if (RoundsPast <= 0)
	{
		return true;
	}

	const FDeliveryEndlessGrowth& Growth = EndlessGrowth;
	const int32 OldMaximumHouses = OutBand.MaximumHouseCount;
	GrowRange(OutBand.MinimumHouseCount, OutBand.MaximumHouseCount,
		Growth.RoundsPerExtraHouse > 0 ? RoundsPast / Growth.RoundsPerExtraHouse : 0, Growth.MaximumHouseCount);
	const int32 AddedHouses = OutBand.MaximumHouseCount - OldMaximumHouses;
	GrowRange(OutBand.MinimumRoadCells, OutBand.MaximumRoadCells, AddedHouses * Growth.RoadCellsPerExtraHouse, Growth.MaximumRoadCells);

	GrowRange(OutBand.MinimumYardHazards, OutBand.MaximumYardHazards,
		Growth.RoundsPerExtraHazard > 0 ? RoundsPast / Growth.RoundsPerExtraHazard : 0, Growth.MaximumYardHazards);
	// More hazards than houses can hold would be dropped, so allow more per house as the count grows.
	const int32 HazardsPerHouseNeeded = FMath::DivideAndRoundUp(OutBand.MaximumYardHazards, FMath::Max(1, OutBand.MinimumHouseCount));
	OutBand.MaximumHazardsPerHouse = FMath::Max(OutBand.MaximumHazardsPerHouse,
		FMath::Min(HazardsPerHouseNeeded, Growth.MaximumHazardsPerHouse));

	GrowRange(OutBand.MinimumVillaModules, OutBand.MaximumVillaModules, RoundsPast * Growth.VillaModulesPerRound, Growth.MaximumVillaModules);
	const int32 ExtraFloors = Growth.RoundsPerExtraVillaFloor > 0 ? RoundsPast / Growth.RoundsPerExtraVillaFloor : 0;
	OutBand.MaximumVillaFloors = FMath::Min(OutBand.MaximumVillaFloors + ExtraFloors,
		FMath::Max(Growth.MaximumVillaFloors, OutBand.MaximumVillaFloors));
	GrowRange(OutBand.MinimumVillaHazards, OutBand.MaximumVillaHazards,
		Growth.RoundsPerExtraVillaHazard > 0 ? RoundsPast / Growth.RoundsPerExtraVillaHazard : 0, Growth.MaximumVillaHazards);
	return true;
}

bool UDeliveryRoundDefinition::ResolveContractBand(int32 RoundNumber, FDeliveryContractBand& OutBand) const
{
	int32 RoundsPast = 0;
	const FDeliveryContractBand* Band = FindBandForRound(ContractBands, RoundNumber, RoundsPast);
	if (!Band)
	{
		return false;
	}
	OutBand = *Band;
	if (RoundsPast > 0)
	{
		OutBand.MandatoryShare = FMath::Min(OutBand.MandatoryShare + RoundsPast * EndlessGrowth.MandatorySharePerRound,
			FMath::Max(EndlessGrowth.MaximumMandatoryShare, OutBand.MandatoryShare));
	}
	return true;
}
