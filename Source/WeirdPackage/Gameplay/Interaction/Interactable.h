// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

class AWeirdPackageCharacter;

/** Common interaction contract for truck controls, journal panels, doors, and future world devices. */
UINTERFACE(BlueprintType)
class WEIRDPACKAGE_API UInteractable : public UInterface
{
	GENERATED_BODY()
};

class WEIRDPACKAGE_API IInteractable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool CanInteract(AWeirdPackageCharacter* InteractingCharacter) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionPrompt(AWeirdPackageCharacter* InteractingCharacter) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(AWeirdPackageCharacter* InteractingCharacter);

	/** Whether a character carrying a package may use this (a door can; most controls cannot). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool CanInteractWhileCarrying(AWeirdPackageCharacter* InteractingCharacter) const;
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const { return false; }
};
