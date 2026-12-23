// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "ElectricFenceHazard.generated.h"

class AWeirdPackageCharacter;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EElectricFenceCharge : uint8
{
	Off,
	/** Humming and flickering just before the current comes on. */
	Warning,
	Live
};

/**
 * Yard hazard: the front fence carries a live wire and the gate in its gap is a manual one (interact to open; it
 * swings shut on its own). The current pulses: off, a short warning hum, then live. Touching the front fence or the
 * closed gate, or working the gate, while live shocks the player: damage, dropped package, thrown back. Higher
 * levels keep it live longer, warn later and pulse less regularly.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AElectricFenceHazard : public AYardHazard, public IInteractable
{
	GENERATED_BODY()

public:
	AElectricFenceHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence")
	TObjectPtr<UStaticMeshComponent> GatePanel;

	/** Two live wires along the top of the front fence on each side of the gate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence")
	TArray<TObjectPtr<UStaticMeshComponent>> Wires;

	/** Yellow diamond warning plate on the gate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence")
	TObjectPtr<UStaticMeshComponent> WarningPlate;

	/** Signal lamp on the hinge post: dim green off, flashing amber while warning, solid red while live. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence")
	TObjectPtr<UStaticMeshComponent> SignalLamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence")
	TObjectPtr<UPointLightComponent> SignalLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence|Level")
	FYardHazardLevelValue OffDurationByLevel = FYardHazardLevelValue(5.0f, 3.5f, 2.5f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence|Level")
	FYardHazardLevelValue WarningDurationByLevel = FYardHazardLevelValue(2.0f, 1.4f, 0.9f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence|Level")
	FYardHazardLevelValue LiveDurationByLevel = FYardHazardLevelValue(2.5f, 3.5f, 4.5f);

	/** Random +- share applied to every off/live duration (0 = a steady rhythm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence|Level")
	FYardHazardLevelValue RhythmJitterByLevel = FYardHazardLevelValue(0.0f, 0.2f, 0.4f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence|Level")
	FYardHazardLevelValue DamageByLevel = FYardHazardLevelValue(15.0f, 20.0f, 25.0f);

	/** Distance from the fence line (either side) that counts as touching it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "10.0"))
	float TouchDistance = 55.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "0.0"))
	float ShockKnockbackSpeed = 500.0f;

	/** Seconds before the same player can be shocked again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "0.0"))
	float ShockCooldown = 1.5f;

	/** An open gate swings shut after this many seconds, once nobody stands in the gateway. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "0.0"))
	float AutoCloseDelay = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "1.0"))
	float SwingSpeed = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "50.0"))
	float FallbackGateWidth = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence", meta = (ClampMin = "50.0"))
	float PanelHeight = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Electric Fence")
	FLinearColor PanelColor = FLinearColor(0.2f, 0.22f, 0.2f);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_ChargeState, Category = "Yard Hazard|Electric Fence")
	EElectricFenceCharge Charge = EElectricFenceCharge::Off;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, Category = "Yard Hazard|Electric Fence")
	bool bGateOpen = false;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_ChargeState();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShock(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Electric Fence", meta = (DisplayName = "On Charge Changed"))
	void BP_OnChargeChanged(EElectricFenceCharge NewCharge);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Electric Fence", meta = (DisplayName = "On Shock"))
	void BP_OnShock(FVector Location);

private:
	void UpdateCharge(float DeltaSeconds);
	void UpdateGate(float DeltaSeconds);
	void ShockTouchingPlayers();
	void Shock(AWeirdPackageCharacter* Character);
	bool IsTouchingFenceOrGate(const FVector& WorldLocation) const;
	bool IsInGateway(const FVector& WorldLocation) const;
	float RandomizedDuration(float Base) const;
	void UpdateWireLook();
	void UpdateHum();

	float OffDuration = 3.5f;
	float WarningDuration = 0.7f;
	float LiveDuration = 3.5f;
	float RhythmJitter = 0.2f;
	float Damage = 20.0f;

	float GateWidth = 220.0f;
	float StateTimeLeft = 0.0f;
	float OpenTime = 0.0f;
	TMap<TWeakObjectPtr<AWeirdPackageCharacter>, float> LastShockTimes;

	// Local looks.
	float SwingAngle = 0.0f;
	float FlashTimeLeft = 0.0f;
	float LookTime = 0.0f;

	/** The charge the hum was last set for. */
	EElectricFenceCharge HumCharge = EElectricFenceCharge::Off;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> Hum;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WireMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LampMaterial;
};
