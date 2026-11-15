// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "FaultyGateHazard.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Yard hazard: a sliding automatic gate in the fence gap. It opens when a player comes near, but now and then it
 * locks for a few seconds instead (knocking opens it), and while open it may slam shut, shoving packages and
 * players out of the gateway. The server owns the state; every machine slides the panel locally.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AFaultyGateHazard : public AYardHazard, public IInteractable
{
	GENERATED_BODY()

public:
	AFaultyGateHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate")
	TObjectPtr<UStaticMeshComponent> GatePanel;

	/** Small lamp on the panel: green open, red locked, dim otherwise. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate")
	TObjectPtr<UStaticMeshComponent> StatusLamp;

	/** The gate opens while a player is within this distance of the gateway, on either side. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float OpenDistance = 200.0f;

	/** Chance that the gate locks instead of opening when someone walks up to it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LockChance = 0.25f;

	/** LockChance per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate|Level")
	FYardHazardLevelValue LockChanceByLevel = FYardHazardLevelValue(0.15f, 0.25f, 0.4f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float LockDuration = 4.0f;

	/** Seconds with nobody near before an open gate closes normally. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float CloseDelay = 1.5f;

	/** Seconds between slam rolls while the gate is open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.1"))
	float SlamCheckInterval = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlamChance = 0.15f;

	/** SlamChance per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate|Level")
	FYardHazardLevelValue SlamChanceByLevel = FYardHazardLevelValue(0.1f, 0.15f, 0.25f);

	/** After any close the gate waits this long before it reacts to players again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float ReopenDelay = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "1.0"))
	float SlideSpeed = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "1.0"))
	float SlamSpeed = 900.0f;

	/** Velocity given to packages in the gateway when it slams (away from the gate, plus a little up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float SlamPackageSpeed = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float SlamPlayerSpeed = 500.0f;

	/** Used when the gate has no generator to read the gap width from (placed by hand). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "50.0"))
	float FallbackGateWidth = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "50.0"))
	float PanelHeight = 190.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate")
	FLinearColor PanelColor = FLinearColor(0.18f, 0.2f, 0.22f);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_GateState, Category = "Yard Hazard|Faulty Gate")
	bool bOpen = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_GateState, Category = "Yard Hazard|Faulty Gate")
	bool bLocked = false;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_GateState();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastSlam();

	/** Opened, closed (normally or by a slam), locked or unlocked. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Faulty Gate", meta = (DisplayName = "On Gate State Changed"))
	void BP_OnGateStateChanged(bool bIsOpen, bool bIsLocked);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Faulty Gate", meta = (DisplayName = "On Gate Slammed"))
	void BP_OnGateSlammed();

private:
	void UpdateGateLogic(float DeltaSeconds);
	void UpdatePanel(float DeltaSeconds);
	void SetGateState(bool bNewOpen, bool bNewLocked);
	void Slam();
	void ShoveGatewayOccupants();
	bool IsAnyPlayerNear() const;
	void UpdateLampColor();
	float GetGateWidth() const;

	// Server state machine.
	float LockTimeLeft = 0.0f;
	float IdleTime = 0.0f;
	float SlamTimer = 0.0f;
	float Cooldown = 0.0f;
	bool bSkipLockRoll = false;

	// Local panel animation.
	float PanelOffset = 0.0f;
	bool bSlamming = false;
	float GateWidth = 220.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LampMaterial;
};
