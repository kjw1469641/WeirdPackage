// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "ShiftingHouseNumberHazard.generated.h"

class USceneComponent;

/**
 * Yard hazard: the house's gate plate shows a wrong number now and then. It only changes while nobody is watching
 * it, and a player who comes close and looks at it sees the real number. The server decides the shown number and
 * replicates it; every machine writes it onto the generator's gate plate.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AShiftingHouseNumberHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	AShiftingHouseNumberHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** A player within this distance who looks at the plate makes it show the real number. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number", meta = (ClampMin = "0.0"))
	float RevealDistance = 600.0f;

	/** Half angle of the view cone that counts as looking at the plate, in degrees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float LookHalfAngle = 25.0f;

	/** The plate never changes while a player within this distance looks at it, so nobody sees it flip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number", meta = (ClampMin = "0.0"))
	float WatchDistance = 4000.0f;

	/** Seconds between attempts to change the plate while unwatched. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number", meta = (ClampMin = "0.1"))
	float ShiftInterval = 4.0f;

	/** Chance that an attempt (and the first state) shows a wrong number instead of the real one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FakeChance = 0.6f;

	/** ShiftInterval per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number|Level")
	FYardHazardLevelValue ShiftIntervalByLevel = FYardHazardLevelValue(6.0f, 4.0f, 2.5f);

	/** FakeChance per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number|Level")
	FYardHazardLevelValue FakeChanceByLevel = FYardHazardLevelValue(0.4f, 0.6f, 0.8f);

	/** Chance that a wrong number is borrowed from another house in the neighbourhood rather than made up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Shifting Number", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OtherHouseNumberChance = 0.5f;

	/** Number currently on the plate. Equals HouseNumber when it tells the truth. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_DisplayedNumber, Category = "Yard Hazard|Shifting Number")
	int32 DisplayedNumber = 0;

	UFUNCTION(BlueprintPure, Category = "Yard Hazard|Shifting Number")
	bool IsShowingFakeNumber() const { return DisplayedNumber > 0 && DisplayedNumber != HouseNumber; }

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_DisplayedNumber();

	/** Runs on every machine when the plate changes. For a sound or flicker. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Shifting Number", meta = (DisplayName = "On Displayed Number Changed"))
	void BP_OnDisplayedNumberChanged(int32 NewNumber, bool bIsFake);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

private:
	/** Server. */
	void SetDisplayedNumber(int32 NewNumber);
	/** Writes DisplayedNumber onto the generator's plate; false while the generator or its houses are not here yet. */
	bool ApplyDisplayedNumber();
	int32 PickFakeNumber() const;
	bool IsAnyPlayerLooking(float MaxDistance) const;

	float ShiftTimer = 0.0f;
	int32 AppliedNumber = INDEX_NONE;
};
