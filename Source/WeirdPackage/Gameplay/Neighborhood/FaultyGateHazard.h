// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardGate.h"
#include "FaultyGateHazard.generated.h"

/**
 * Yard hazard: a gate that looks like any other garden gate, but moves on its own. It opens when a player comes near,
 * now and then it locks for a few seconds instead (knocking opens it), and while open it may slam shut, shoving
 * packages and players out of the gateway.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AFaultyGateHazard : public AYardGate
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return !IsGateOpen(); }
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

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

	/** Degrees per second when it slams. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "1.0"))
	float SlamSwingSpeed = 700.0f;

	/** Velocity given to packages in the gateway when it slams (away from the gate, plus a little up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float SlamPackageSpeed = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Faulty Gate", meta = (ClampMin = "0.0"))
	float SlamPlayerSpeed = 500.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Locked, Category = "Yard Hazard|Faulty Gate")
	bool bLocked = false;

protected:
	virtual void ApplyHazardLevel(int32 Level) override;
	virtual void OnGateMoved() override;
	virtual bool CanPushOpen() const override { return !bLocked; }
	/** It closes by its own rules (UpdateGateLogic). */
	virtual void UpdateAutoClose(float DeltaSeconds) override {}
	virtual float GetSwingSpeed() const override { return bSlamming ? SlamSwingSpeed : Super::GetSwingSpeed(); }

	UFUNCTION()
	void OnRep_Locked();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastSlam();

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Faulty Gate", meta = (DisplayName = "On Gate Lock Changed"))
	void BP_OnGateLockChanged(bool bIsLocked);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Faulty Gate", meta = (DisplayName = "On Gate Slammed"))
	void BP_OnGateSlammed();

private:
	void UpdateGateLogic(float DeltaSeconds);
	void SetLocked(bool bNewLocked);
	void Slam();
	void ShoveGatewayOccupants();
	/** Nearest player within OpenDistance of the gateway, or null. */
	const APawn* FindNearPlayer() const;

	// Server state machine.
	float LockTimeLeft = 0.0f;
	float IdleTime = 0.0f;
	float SlamTimer = 0.0f;
	float Cooldown = 0.0f;
	bool bSkipLockRoll = false;

	/** Local: the leaves are being thrown shut. */
	bool bSlamming = false;
};
