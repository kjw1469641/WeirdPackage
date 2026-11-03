// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "RecipientNameSpeaker.generated.h"

class AWeirdPackageCharacter;
class AWeirdPackageGameState;
class UBoxComponent;

/**
 * A reusable server-authoritative source of a spoken recipient name. Use it as
 * an intercom or dialogue trigger now; microphone transcription can call the
 * same GameState API later.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ARecipientNameSpeaker : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ARecipientNameSpeaker();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Recipient Name Speaker")
	TObjectPtr<UBoxComponent> InteractionVolume;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recipient Name Speaker")
	FText SpokenRecipientName;

	/** If set, the active manifest recipient for this order is used instead of the manual name above. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recipient Name Speaker")
	FName DeliveryOrderId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recipient Name Speaker", meta = (ClampMin = "0.0"))
	float BroadcastRadius = 1200.0f;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

protected:
	UFUNCTION(NetMulticast, Reliable)
	void MulticastNameSpoken(const FText& ResolvedRecipientName);

	UFUNCTION(BlueprintImplementableEvent, Category = "Recipient Name Speaker", meta = (DisplayName = "On Name Spoken Effect"))
	void BP_OnNameSpokenEffect(const FText& ResolvedRecipientName);

	FText ResolveRecipientName(const AWeirdPackageGameState* DeliveryGameState) const;
};
