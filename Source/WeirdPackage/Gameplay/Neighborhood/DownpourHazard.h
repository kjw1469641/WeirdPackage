// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "DownpourHazard.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDownpourState : uint8
{
	Dry UMETA(DisplayName = "Dry"),
	/** The cloud darkens: rain is about to start. */
	Gathering UMETA(DisplayName = "Gathering"),
	Raining UMETA(DisplayName = "Raining"),
};

/**
 * Yard hazard: a small rain cloud hangs over the front yard (house front wall to fence). It cycles dry, gathering
 * and raining. While it rains, every water-sensitive package (paper, electronics) in the rain area with open sky
 * above soaks up wetness, held or not, and is ruined once full. Roof overhangs and the like keep it dry.
 * The cycle runs on the server; the cloud and rain streaks are drawn locally from the replicated state.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADownpourHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	ADownpourHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	/** The box the cloud is drawn in: its material marches through a baked cloud volume (/Game/Neighborhood/RainCloud). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UStaticMeshComponent> Cloud;

	/** Falling drops shown while it rains; the material moves them. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UStaticMeshComponent> RainStreaks;

	/** Little crowns and rings where drops land. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UStaticMeshComponent> RainSplashes;

	/** Wet ground: one decal darkens it, the other makes it gloss and pool. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UDecalComponent> WetGround;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UDecalComponent> WetShine;

	/** Generator-placed hazards take it from the ByLevel value for the round's hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.0"))
	float DryDuration = 6.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour|Level")
	FYardHazardLevelValue DryDurationByLevel = FYardHazardLevelValue(8.0f, 6.0f, 4.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.0"))
	float GatheringDuration = 2.0f;

	/** Generator-placed hazards take it from the ByLevel value for the round's hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.1"))
	float RainDuration = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour|Level")
	FYardHazardLevelValue RainDurationByLevel = FYardHazardLevelValue(6.0f, 8.0f, 10.0f);

	/** Cloud bottom height above the yard ground; also how far up the open-sky check looks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "100.0"))
	float CloudHeight = 600.0f;

	/** Rain area margin inside the fence line and off the house front wall (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.0"))
	float AreaInset = 10.0f;

	/** Looks only: how long the ground takes to get wet in the rain, and to dry afterwards (seconds). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.1"))
	float GroundWetTime = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.1"))
	float GroundDryTime = 7.0f;

	/** Server: how often packages are checked for rain (seconds). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.02"))
	float ExposureCheckInterval = 0.1f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_RainState, Category = "Yard Hazard|Downpour")
	EDownpourState RainState = EDownpourState::Dry;

	UFUNCTION(BlueprintPure, Category = "Yard Hazard|Downpour")
	bool IsRaining() const { return RainState == EDownpourState::Raining; }

	/** True when the location is under the cloud (front yard between the house front wall and the fence). */
	UFUNCTION(BlueprintPure, Category = "Yard Hazard|Downpour")
	bool IsInRainArea(const FVector& WorldLocation) const;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_RainState();

	/** For thunder, rain loops or a Niagara system. Runs on every machine. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Downpour", meta = (DisplayName = "On Rain State Changed"))
	void BP_OnRainStateChanged(EDownpourState NewState);

private:
	void SetRainState(EDownpourState NewState);
	float GetStateDuration(EDownpourState State) const;
	void SoakExposedPackages(float DeltaSeconds);
	bool HasOpenSkyAbove(const AActor* Package) const;
	void BuildCloud();
	/** Local: cloud darkness, how many drops fall and how wet the ground is. */
	void UpdateVisuals(float DeltaSeconds);
	float GetCloudDarkness() const;
	void UpdateRainSound();

	/** Rain area in the hazard's local frame (the actor sits at the area centre on the ground). */
	FVector2D AreaHalfSize = FVector2D(200.0f, 200.0f);

	/** Server: seconds left in the current state. */
	float StateTimeLeft = 0.0f;
	float ExposureAccumulator = 0.0f;
	/** Local: seconds since the state last changed here (for the gathering fade). */
	float LocalStateTime = 0.0f;
	bool bVisualsBuilt = false;

	/** Local looks, 0..1. */
	float RainShown = 0.0f;
	float GroundWetness = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;

	/** Streaks and splashes. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RainMaterials;

	/** Both wet ground decals. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> WetMaterials;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> RainSound;

	/** The state the sound was last set for. */
	EDownpourState HeardState = EDownpourState::Dry;
};
