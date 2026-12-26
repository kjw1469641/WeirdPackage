// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "MotionLightHazard.generated.h"

class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Yard hazard: a small motion sensor beside the front door, without a lamp (진우 2026-12-26). While anyone in the yard
 * moves, its little red light glows, the real door panel is hidden (the generator stops drawing it) and a fake door
 * shows on the front wall instead. Once everyone in range has stood still for a while the sensor goes dark and the
 * real door shows again. The real dropoff zone never moves. (The class keeps its old name for the world band assets.)
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AMotionLightHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	AMotionLightHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Motion Light")
	TObjectPtr<UStaticMeshComponent> FakeDoor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Motion Light")
	TObjectPtr<UStaticMeshComponent> FakeStep;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Motion Light")
	TObjectPtr<UStaticMeshComponent> Sensor;

	/** Players in the yard and within this distance of the sensor are watched. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light", meta = (ClampMin = "0.0"))
	float DetectDistance = 800.0f;

	/** A watched player moving faster than this (cm/s) sets the sensor off. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light", meta = (ClampMin = "0.0"))
	float MoveSpeedThreshold = 20.0f;

	/** Seconds of nobody moving before the sensor goes dark. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light", meta = (ClampMin = "0.0"))
	float OffDelay = 3.0f;

	/** OffDelay per hazard level: the longer the sensor stays on, the longer the real door stays hidden. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light|Level")
	FYardHazardLevelValue OffDelayByLevel = FYardHazardLevelValue(2.0f, 3.0f, 5.0f);

	/** Fake door distance from the real door along the front wall; the side follows the house number. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light", meta = (ClampMin = "0.0"))
	float FakeDoorOffset = 350.0f;

	/** Must match the generator's house door and porch (NeighborhoodGenerator.cpp constants). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light")
	FVector2D DoorSize = FVector2D(120.0f, 220.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light", meta = (ClampMin = "0.0"))
	float PorchHeight = 15.0f;

	/**
	 * Sensor on the front wall: X from the middle of the door (away from the fake door), Y up from the ground. Right over
	 * the door the porch light washes it out.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Motion Light")
	FVector2D SensorPlace = FVector2D(95.0f, 225.0f);

	/** The sensor has seen somebody move. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_LightOn, Category = "Yard Hazard|Motion Light")
	bool bLightOn = false;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_LightOn();

	/** For a click when the sensor switches. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Motion Light", meta = (DisplayName = "On Light Switched"))
	void BP_OnLightSwitched(bool bOn);

private:
	bool IsAnyWatchedPlayerMoving() const;
	void ApplyLightState();
	/** Hides or shows the real door on the generator; false while the generator or its houses are not here yet. */
	bool ApplyRealDoorState();

	float StillTime = 0.0f;
	/** Last door state written to the generator (-1 none, 0 shown, 1 hidden). */
	int32 AppliedDoorHidden = -1;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LedMaterial;
};
