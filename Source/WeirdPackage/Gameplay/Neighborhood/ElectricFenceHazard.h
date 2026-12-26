// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardGate.h"
#include "ElectricFenceHazard.generated.h"

class AWeirdPackageCharacter;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EElectricFenceCharge : uint8
{
	Off,
	/** A faint hum and a stray spark just before the current comes on. */
	Warning,
	Live
};

/**
 * Yard hazard: a gate that looks like any other garden gate, but carries current (진우 2026-12-26: a real gate with
 * electricity in it, no lamp, sign or wires; the fence itself is harmless). The current pulses: off, a short warning,
 * then live. The only tells are a faint hum and tiny sparks at the latch. Touching the shut gate or working it by hand
 * while live shocks the player: damage, dropped package, thrown back. Ways through: wait until it is quiet, or push it
 * open with a carried package (cardboard does not conduct). Higher levels stay live longer, warn later and pulse less
 * regularly. The class and enum keep their old names because world band assets refer to them.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AElectricFenceHazard : public AYardGate
{
	GENERATED_BODY()

public:
	AElectricFenceHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

	/** Tiny arcs at the latch, shown for a blink at a time. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate")
	TObjectPtr<UStaticMeshComponent> Spark;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate|Level")
	FYardHazardLevelValue OffDurationByLevel = FYardHazardLevelValue(5.0f, 3.5f, 2.5f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate|Level")
	FYardHazardLevelValue WarningDurationByLevel = FYardHazardLevelValue(2.0f, 1.4f, 0.9f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate|Level")
	FYardHazardLevelValue LiveDurationByLevel = FYardHazardLevelValue(2.5f, 3.5f, 4.5f);

	/** Random +- share applied to every off/live duration (0 = a steady rhythm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate|Level")
	FYardHazardLevelValue RhythmJitterByLevel = FYardHazardLevelValue(0.0f, 0.2f, 0.4f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate|Level")
	FYardHazardLevelValue DamageByLevel = FYardHazardLevelValue(15.0f, 20.0f, 25.0f);

	/** Distance from the shut gate (either side) that counts as touching it: a player's body plus a little. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate", meta = (ClampMin = "10.0"))
	float TouchDistance = 52.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate", meta = (ClampMin = "0.0"))
	float ShockKnockbackSpeed = 500.0f;

	/** Seconds before the same player can be shocked again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate", meta = (ClampMin = "0.0"))
	float ShockCooldown = 1.5f;

	/** The hum is meant to be noticed only by somebody who listens for it (scales the sound set's volume). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HumScale = 0.6f;

	/** Average seconds between sparks while warning and while live. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate", meta = (ClampMin = "0.05"))
	float WarningSparkInterval = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Gate", meta = (ClampMin = "0.05"))
	float LiveSparkInterval = 0.45f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_ChargeState, Category = "Yard Hazard|Electric Gate")
	EElectricFenceCharge Charge = EElectricFenceCharge::Off;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_ChargeState();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShock(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Electric Gate", meta = (DisplayName = "On Charge Changed"))
	void BP_OnChargeChanged(EElectricFenceCharge NewCharge);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Electric Gate", meta = (DisplayName = "On Shock"))
	void BP_OnShock(FVector Location);

private:
	void UpdateCharge(float DeltaSeconds);
	void ShockTouchingPlayers();
	void Shock(AWeirdPackageCharacter* Character);
	float RandomizedDuration(float Base) const;
	void UpdateSpark(float DeltaSeconds);
	void UpdateHum();

	float OffDuration = 3.5f;
	float WarningDuration = 1.4f;
	float LiveDuration = 3.5f;
	float RhythmJitter = 0.2f;
	float Damage = 20.0f;

	float StateTimeLeft = 0.0f;
	TMap<TWeakObjectPtr<AWeirdPackageCharacter>, float> LastShockTimes;

	// Local looks.
	float SparkTimeLeft = 0.0f;
	float NextSparkIn = 0.0f;

	/** The charge the hum was last set for. */
	EElectricFenceCharge HumCharge = EElectricFenceCharge::Off;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> Hum;
};
