// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PowerCircuit.generated.h"

class ALight;
class APackageEnvironmentVolume;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPowerCircuitStateChanged, bool, bPowerOn);

/**
 * Server-authoritative power state for one section of a delivery location.
 * It controls the visible lights in that section and marks its package
 * environment as dark while an outage is active.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API APowerCircuit : public AActor
{
	GENERATED_BODY()

public:
	APowerCircuit();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Power Circuit")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Lights that lose power with this circuit. Assign placed light actors here. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Power Circuit")
	TArray<TObjectPtr<ALight>> ControlledLights;

	/** Optional package-rule volume covering the powered area. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Power Circuit")
	TObjectPtr<APackageEnvironmentVolume> PackageEnvironmentVolume;

	/** Initial state used by the authority when play begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power Circuit")
	bool bStartWithPowerOn = true;

	UPROPERTY(ReplicatedUsing = OnRep_PowerOn, BlueprintReadOnly, Category = "Power Circuit")
	bool bPowerOn = true;

	UPROPERTY(BlueprintAssignable, Category = "Power Circuit")
	FPowerCircuitStateChanged OnPowerStateChanged;

	/** Authority-only state change. Safe for server-side anomaly logic and level Blueprint events. */
	UFUNCTION(BlueprintCallable, Category = "Power Circuit", BlueprintAuthorityOnly)
	void SetPowerEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "Power Circuit", BlueprintAuthorityOnly)
	void TriggerOutage();

	UFUNCTION(BlueprintCallable, Category = "Power Circuit", BlueprintAuthorityOnly)
	void RestorePower();

	UFUNCTION(BlueprintCallable, Category = "Power Circuit", BlueprintAuthorityOnly)
	void TogglePower();

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_PowerOn();

	/** Cosmetic extension point for outage sounds, flicker effects, and emergency lights. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Power Circuit", meta = (DisplayName = "On Power State Applied"))
	void BP_OnPowerStateApplied(bool bIsPowerOn);

private:
	void CacheInitialState();
	void ApplyPowerState();

	TMap<TWeakObjectPtr<ALight>, bool> InitialLightVisibility;
	bool bInitialEnvironmentDark = false;
	bool bInitialStateCached = false;
};
