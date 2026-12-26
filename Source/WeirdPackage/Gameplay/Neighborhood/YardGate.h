// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "YardGate.generated.h"

class AWeirdPackageCharacter;
class USceneComponent;
class UStaticMeshComponent;

/**
 * A white wooden double gate in the fence gap. This class is the ordinary, harmless one that some houses get; the
 * electrified and the faulty gate derive from it, so nobody can tell them apart by looking (진우, 2026-12-26).
 * Interact opens it away from the player. Pushing a carried package or a hand cart against it, or throwing a package
 * at it, opens it too.
 * It closes by itself once everybody has walked off. The server owns the state; every machine swings the leaves.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AYardGate : public AYardHazard, public IInteractable
{
	GENERATED_BODY()

public:
	AYardGate();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	/** Hinged on the -Y post. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Gate")
	TObjectPtr<UStaticMeshComponent> LeafLeft;

	/** Hinged on the +Y post. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Gate")
	TObjectPtr<UStaticMeshComponent> LeafRight;

	/** Degrees per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Gate", meta = (ClampMin = "1.0"))
	float SwingSpeed = 220.0f;

	/** An open gate closes after this many seconds with nobody within AutoCloseDistance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Gate", meta = (ClampMin = "0.0"))
	float AutoCloseDelay = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Gate", meta = (ClampMin = "0.0"))
	float AutoCloseDistance = 350.0f;

	/** Seconds a carried package (or a pushed hand cart) has to lean on the closed gate before it gives way. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Gate", meta = (ClampMin = "0.0"))
	float PushTime = 0.4f;

	/** A loose package moving at the gate at least this fast (cm/s) knocks it open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Gate", meta = (ClampMin = "0.0"))
	float ThrowOpenSpeed = 200.0f;

	/** Used when there is no generator to read the gap width from (placed by hand). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Gate", meta = (ClampMin = "50.0"))
	float FallbackGateWidth = 220.0f;

	/** 0 shut, 1 swung toward the road, -1 swung into the yard. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_OpenSide, Category = "Yard Hazard|Gate")
	int32 OpenSide = 0;

	UFUNCTION(BlueprintPure, Category = "Yard Hazard|Gate")
	bool IsGateOpen() const { return OpenSide != 0; }

protected:
	virtual void BeginPlay() override;

	/** Server. */
	void SetOpenSide(int32 NewSide);
	/** The side the gate swings to when opened from this place: away from it. */
	int32 SideAwayFrom(const FVector& WorldLocation) const;

	UFUNCTION()
	void OnRep_OpenSide();

	/** Every machine, when the gate opens or shuts. */
	virtual void OnGateMoved() {}

	/** Server: may a package or cart push or knock the shut gate open right now? */
	virtual bool CanPushOpen() const { return true; }
	/** Server, while open. */
	virtual void UpdateAutoClose(float DeltaSeconds);
	virtual float GetSwingSpeed() const { return SwingSpeed; }

	/** Somebody (other than Ignored) stands where the leaves swing, or a loose package lies in the gateway. */
	bool IsGatewayOccupied(const AActor* Ignored = nullptr) const;
	bool IsAnyPlayerWithin(float Distance) const;

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Gate", meta = (DisplayName = "On Gate Moved"))
	void BP_OnGateMoved(bool bIsOpen);

	float GateWidth = 220.0f;
	/** Server: whoever holds a package or cart up to the shut gate this frame. */
	TWeakObjectPtr<AWeirdPackageCharacter> PushingCharacter;

	static constexpr float GateHeight = 150.0f;

private:
	void UpdatePush(float DeltaSeconds);
	void UpdateLeaves(float DeltaSeconds);
	void SetLeavesSolid(bool bSolid);
	/** Packages and hand carts touching a box around the shut gate, HalfDepth to each side. */
	void FindThingsAtGate(float HalfDepth, TArray<AActor*>& OutThings) const;

	float PushedFor = 0.0f;
	float AloneTime = 0.0f;
	/** Current swing in degrees, positive into the yard. */
	float Swing = 0.0f;
	bool bLeavesSolid = true;
};
