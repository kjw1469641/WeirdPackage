// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "MimicParcelBoxHazard.generated.h"

class ADeliveryPackage;
class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Yard hazard: a parcel box beside the front door that looks like the real drop point. A package left resting on
 * it is swallowed after a moment; a player who hits the box soon enough makes it spit the package back out,
 * otherwise the package is lost. The lid rattles while a player is near.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AMimicParcelBoxHazard : public AYardHazard, public IInteractable
{
	GENERATED_BODY()

public:
	AMimicParcelBoxHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	TObjectPtr<UStaticMeshComponent> BoxBody;

	/** Pivot at the back top edge; the lid opens by pitching up around it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	TObjectPtr<USceneComponent> LidHinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	TObjectPtr<UStaticMeshComponent> Lid;

	/** Blue house number plate on the front, so the box looks like it belongs to the house. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	TObjectPtr<UStaticMeshComponent> NumberPlate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	TObjectPtr<UTextRenderComponent> NumberText;

	/** Space on top of the box; a package resting here gets swallowed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	TObjectPtr<UBoxComponent> SwallowZone;

	/** Seconds a package must rest on the box before it is swallowed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box", meta = (ClampMin = "0.0"))
	float SwallowDelay = 1.5f;

	/** A package moving faster than this (cm/s) does not count as resting. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box", meta = (ClampMin = "0.0"))
	float RestingSpeed = 30.0f;

	/** Seconds after swallowing during which hitting the box gets the package back. After that it is lost. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box", meta = (ClampMin = "0.0"))
	float RecoverWindow = 5.0f;

	/** The lid rattles while a player is within this distance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box", meta = (ClampMin = "0.0"))
	float ReactDistance = 350.0f;

	/** Where the box sits: yard-local X in front of the house wall, Y to the side of the porch. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	FVector2D PlacementFromHouseFront = FVector2D(60.0f, 215.0f);

	/** Launch velocity (box-local: X forward, Z up) of a spat-out package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	FVector SpitVelocity = FVector(250.0f, 0.0f, 200.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	FLinearColor BoxColor = FLinearColor(0.55f, 0.36f, 0.16f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Mimic Box")
	FLinearColor PlateColor = FLinearColor(0.01f, 0.08f, 0.32f);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_PlayerNearby, Category = "Yard Hazard|Mimic Box")
	bool bPlayerNearby = false;

	UFUNCTION(BlueprintPure, Category = "Yard Hazard|Mimic Box")
	bool HasSwallowedPackages() const { return SwallowedPackageCount > 0; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_PlayerNearby();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastChomp();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageSwallowed(ADeliveryPackage* Package);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackagesSpat();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageDigested(ADeliveryPackage* Package);

	/** Lid starts or stops rattling (a player came near or left). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Mimic Box", meta = (DisplayName = "On Player Nearby Changed"))
	void BP_OnPlayerNearbyChanged(bool bNearby);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Mimic Box", meta = (DisplayName = "On Package Swallowed"))
	void BP_OnPackageSwallowed(ADeliveryPackage* Package);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Mimic Box", meta = (DisplayName = "On Packages Spat Out"))
	void BP_OnPackagesSpat();

	/** The recover window ran out and the package is lost for good. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Mimic Box", meta = (DisplayName = "On Package Digested"))
	void BP_OnPackageDigested(ADeliveryPackage* Package);

	/** Someone hit the box while it held nothing. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Mimic Box", meta = (DisplayName = "On Hit Empty"))
	void BP_OnHitEmpty();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitEmpty();

private:
	void UpdatePlayerNearby();
	void UpdateRestingPackages(float DeltaSeconds);
	void UpdateSwallowedPackages(float DeltaSeconds);
	void UpdateLid(float DeltaSeconds);
	void SpitOutPackages();
	void ApplyColors();

	/** Server: resting time per package on the box. */
	TMap<TWeakObjectPtr<ADeliveryPackage>, float> RestingTimes;

	/** Server: swallowed package -> seconds since swallowed. */
	TMap<TWeakObjectPtr<ADeliveryPackage>, float> SwallowedTimes;

	UPROPERTY(Replicated)
	int32 SwallowedPackageCount = 0;

	/** Local lid animation. */
	float ChompTimeLeft = 0.0f;
	float RattleTime = 0.0f;
};
