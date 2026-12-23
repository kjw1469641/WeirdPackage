// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "DownpourHazard.generated.h"

class UInstancedStaticMeshComponent;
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

	/** Flattened spheres making up the cloud. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UInstancedStaticMeshComponent> CloudPuffs;

	/** Thin falling streaks shown while it rains. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	TObjectPtr<UInstancedStaticMeshComponent> RainStreaks;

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0", ClampMax = "400"))
	int32 RainStreakCount = 90;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.0"))
	float RainFallSpeed = 1100.0f;

	/** Server: how often packages are checked for rain (seconds). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour", meta = (ClampMin = "0.02"))
	float ExposureCheckInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	FLinearColor DryCloudColor = FLinearColor(0.55f, 0.57f, 0.6f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	FLinearColor RainCloudColor = FLinearColor(0.08f, 0.09f, 0.11f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Downpour")
	FLinearColor RainColor = FLinearColor(0.55f, 0.65f, 0.8f);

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
	void UpdateCloudColor();
	void UpdateRainStreaks(float DeltaSeconds);
	void UpdateRainSound();

	/** Rain area in the hazard's local frame (the actor sits at the area centre on the ground). */
	FVector2D AreaHalfSize = FVector2D(200.0f, 200.0f);

	/** Server: seconds left in the current state. */
	float StateTimeLeft = 0.0f;
	float ExposureAccumulator = 0.0f;
	/** Local: seconds since the state last changed here (for the gathering fade). */
	float LocalStateTime = 0.0f;
	bool bVisualsBuilt = false;

	TArray<FVector> StreakLocations;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> RainSound;

	/** The state the sound was last set for. */
	EDownpourState HeardState = EDownpourState::Dry;
};
