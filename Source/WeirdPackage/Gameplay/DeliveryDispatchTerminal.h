// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/WorldFeedbackCue.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "DeliveryDispatchTerminal.generated.h"

class ADeliveryTruck;
class AWeirdPackageCharacter;
class UBoxComponent;

/** A truck cab lever/control that starts the delivery phase only after all required cargo is loaded. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryDispatchTerminal : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ADeliveryDispatchTerminal();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispatch")
	TObjectPtr<UBoxComponent> InteractionVolume;

	/** Truck whose cargo slots gate this terminal. Left empty, the first truck in the level is used. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Dispatch")
	TObjectPtr<ADeliveryTruck> CargoTruck;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dispatch|Feedback")
	FWorldFeedbackCue DispatchStartedFeedback;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dispatch|Feedback")
	FWorldFeedbackCue DispatchBlockedFeedback;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

	/** Temporary hook for BP feedback. Later this begins a travel/loading sequence. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dispatch")
	void OnDispatchStarted();

	/** Temporary hook for a blocked departure message or sound. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dispatch")
	void OnDispatchBlocked(int32 MissingRequiredPackageCount);

protected:
	/** Presents successful departure feedback to every connected player. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastDispatchStarted();

	/** Presents the current missing-required-package count to every connected player. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastDispatchBlocked(int32 MissingRequiredPackageCount);

	ADeliveryTruck* GetCargoTruck() const;
	int32 GetMissingRequiredPackageCount() const;
};
