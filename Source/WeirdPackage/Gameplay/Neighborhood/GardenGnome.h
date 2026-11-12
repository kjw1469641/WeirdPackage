// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "GardenGnome.generated.h"

class AGardenOrnamentHazard;
class UStaticMeshComponent;

/**
 * One garden gnome of an AGardenOrnamentHazard. A dumb replicated body: the hazard moves it on the server.
 * Players can kick it (interact) to send it back to its starting spot.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AGardenGnome : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AGardenGnome();

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Garden Gnome")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Garden Gnome")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Garden Gnome")
	TObjectPtr<UStaticMeshComponent> Hat;

	/** Server: the hazard that drives this gnome. */
	UPROPERTY(Transient)
	TObjectPtr<AGardenOrnamentHazard> OwnerHazard;

	/** Runs on every machine when the gnome starts or stops moving (scraping sound while nobody looks). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Garden Gnome", meta = (DisplayName = "On Moving Changed"))
	void BP_OnMovingChanged(bool bNowMoving);

	/** A player kicked the gnome; it is flying. Hook a kick sound here (and a kick montage on the kicker later). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Garden Gnome", meta = (DisplayName = "On Kicked"))
	void BP_OnKicked(AActor* Kicker);

	/** Server. */
	void SetMoving(bool bNewMoving);

	/** Server: send the gnome flying (physics on) with this velocity. */
	void Knock(AActor* Kicker, const FVector& Velocity);

	/** Server: stand the gnome back up at StandLocation (physics off). */
	void Recover(const FVector& StandLocation, float Yaw);

	bool IsKnocked() const { return bKnocked; }

	UFUNCTION(NetMulticast, Reliable)
	void MulticastKicked(AActor* Kicker);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(ReplicatedUsing = OnRep_Moving)
	bool bMoving = false;

	/** Tumbling after a kick: physics on, the hazard leaves it alone. */
	UPROPERTY(ReplicatedUsing = OnRep_Knocked)
	bool bKnocked = false;

	UFUNCTION()
	void OnRep_Moving();

	UFUNCTION()
	void OnRep_Knocked();

	void ApplyKnockedState();
};
