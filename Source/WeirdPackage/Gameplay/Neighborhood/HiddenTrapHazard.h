// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "HiddenTrapHazard.generated.h"

class UStaticMesh;
class AHiddenTrapHazard;
class AWeirdPackageCharacter;
class UBoxComponent;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

/** One trap in the lawn. */
USTRUCT(BlueprintType)
struct FHiddenTrap
{
	GENERATED_BODY()

	/** Yard-local position (X toward the road). */
	UPROPERTY(BlueprintReadOnly, Category = "Hidden Trap")
	FVector YardLocation = FVector::ZeroVector;

	/** 0 armed, 1 holding a player, 2 sprung (harmless). */
	UPROPERTY(BlueprintReadOnly, Category = "Hidden Trap")
	uint8 State = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Hidden Trap")
	TObjectPtr<AWeirdPackageCharacter> Victim;

	/** 0..1 toward freeing the victim. */
	UPROPERTY(BlueprintReadOnly, Category = "Hidden Trap")
	float Progress = 0.0f;
};

/**
 * Yard hazard: a few leg traps hidden in the front lawn. Stepping on one hurts, drops the carried package and holds
 * the player in place. The player can struggle free alone by pressing interact many times; a teammate prying the
 * trap open needs far fewer presses. A sprung trap stays shut. Higher levels hide more traps, deeper in the grass.
 * Each trap gets a small replicated handle actor (AHiddenTrapHandle) that players aim at to struggle or pry.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AHiddenTrapHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	AHiddenTrapHazard();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Handle side of the interaction: the victim struggles, a teammate close by pries the trap open. */
	bool CanWorkOnTrap(int32 TrapIndex, const AWeirdPackageCharacter* Character) const;
	FText GetTrapPrompt(int32 TrapIndex, const AWeirdPackageCharacter* Character) const;
	/** Server only. */
	void WorkOnTrap(int32 TrapIndex, AWeirdPackageCharacter* Character);
	/** Every machine: handles announce themselves so they follow the trap state. */
	void RegisterHandle(AHiddenTrapHandle* Handle);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	/** Traps per yard, per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap|Level")
	FYardHazardLevelValue TrapCountByLevel = FYardHazardLevelValue(2.0f, 3.0f, 4.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap|Level")
	FYardHazardLevelValue DamageByLevel = FYardHazardLevelValue(10.0f, 15.0f, 20.0f);

	/** Interact presses a trapped player needs to get out alone, per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap|Level")
	FYardHazardLevelValue SelfEscapePressesByLevel = FYardHazardLevelValue(6.0f, 9.0f, 12.0f);

	/** How far below the grass the trap sits, per level (deeper = harder to see). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap|Level")
	FYardHazardLevelValue BuryDepthByLevel = FYardHazardLevelValue(0.0f, 2.0f, 3.5f);

	/** How grass-stained the trap is per level, from bare rusty steel (0) to grass green (1, GrassColor). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap|Level")
	FYardHazardLevelValue CamouflageByLevel = FYardHazardLevelValue(0.0f, 0.6f, 0.9f);

	/** Presses a teammate needs to pry the trap open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap", meta = (ClampMin = "1"))
	int32 HelperPresses = 2;

	/** Horizontal distance from the trap centre that springs it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap", meta = (ClampMin = "5.0"))
	float TriggerRadius = 35.0f;

	/** A teammate must stand this close to pry a trap open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap", meta = (ClampMin = "50.0"))
	float HelpDistance = 250.0f;

	/** Traps keep this far apart. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap", meta = (ClampMin = "0.0"))
	float MinTrapSpacing = 130.0f;

	/** Share of traps placed near the gate-to-door path. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PathTrapShare = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap")
	TObjectPtr<UStaticMesh> BaseMesh;

	/** One jaw lying open toward +Y, its pivot on the hinge line. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap")
	TObjectPtr<UStaticMesh> JawMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hidden Trap")
	FLinearColor GrassColor = FLinearColor(0.09f, 0.16f, 0.05f);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Traps, Category = "Yard Hazard|Hidden Trap")
	TArray<FHiddenTrap> Traps;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_Traps();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastTrapSprung(int32 TrapIndex, AWeirdPackageCharacter* Victim);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStruggle(int32 TrapIndex, float Progress);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastTrapReleased(int32 TrapIndex);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Hidden Trap", meta = (DisplayName = "On Trap Sprung"))
	void BP_OnTrapSprung(FVector Location, AWeirdPackageCharacter* Victim);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Hidden Trap", meta = (DisplayName = "On Trap Struggle"))
	void BP_OnTrapStruggle(FVector Location, float Progress);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Hidden Trap", meta = (DisplayName = "On Trap Released"))
	void BP_OnTrapReleased(FVector Location);

private:
	void PlaceTraps();
	void CheckTriggers();
	void SpringTrap(int32 TrapIndex, AWeirdPackageCharacter* Victim);
	void ReleaseTrap(int32 TrapIndex);
	int32 FindTrapFor(const AWeirdPackageCharacter* Character) const;
	void RebuildVisuals();
	void UpdateVisuals();
	/** Puts one trap's base and jaws where its state wants them. Every tick while it holds someone. */
	void PlaceTrapParts(int32 Index);
	/** Every machine: holds trapped players in place and lets released ones walk again. */
	void ApplyVictimMovement();

	int32 TrapCount = 3;
	float Damage = 15.0f;
	int32 SelfEscapePresses = 9;
	float BuryDepth = 2.0f;
	float Camouflage = 0.6f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TrapBases;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TrapJawsLeft;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TrapJawsRight;

	/** Interaction handles, one per trap (spawned by the server, registered on every machine). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AHiddenTrapHandle>> Handles;

	/** Players this machine currently holds in place. */
	TSet<TWeakObjectPtr<AWeirdPackageCharacter>> RootedCharacters;
};

/**
 * The part of a hidden trap that players interact with. It sits on the trap itself, so the interaction distance and
 * the prompt (with the escape progress) are measured at the trap instead of at the yard centre, and it shows a
 * progress bar above the trapped player that everybody can see. Collision exists only while it holds someone.
 */
UCLASS(NotBlueprintable)
class WEIRDPACKAGE_API AHiddenTrapHandle : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AHiddenTrapHandle();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	/** Follows the trap: collision while it holds someone, progress bar fill. */
	void Refresh();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hidden Trap")
	TObjectPtr<USceneComponent> HandleRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hidden Trap")
	TObjectPtr<UBoxComponent> AimBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hidden Trap")
	TObjectPtr<UStaticMeshComponent> BarBack;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hidden Trap")
	TObjectPtr<UStaticMeshComponent> BarFill;

	UPROPERTY(ReplicatedUsing = OnRep_Hazard)
	TObjectPtr<AHiddenTrapHazard> Hazard;

	UPROPERTY(Replicated)
	int32 TrapIndex = INDEX_NONE;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_Hazard();
};
