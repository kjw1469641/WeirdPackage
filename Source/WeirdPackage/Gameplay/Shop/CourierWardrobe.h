// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "CourierWardrobe.generated.h"

class UBoxComponent;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * Warehouse wardrobe: [E] changes which courier the player is (A1 -> B -> C -> D -> A1, the character's CourierLooks
 * order). Server-authoritative through UCourierStatsComponent::SetCourierLook, so the choice replicates, survives map
 * travel and a game over. A locker with a mirror on its front (+X), built from engine shapes.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ACourierWardrobe : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ACourierWardrobe();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wardrobe")
	TObjectPtr<UBoxComponent> InteractionVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wardrobe")
	TObjectPtr<UStaticMeshComponent> Cabinet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wardrobe")
	TObjectPtr<UStaticMeshComponent> Mirror;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wardrobe")
	FLinearColor CabinetColor = FLinearColor(0.28f, 0.16f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wardrobe")
	FLinearColor MirrorColor = FLinearColor(0.55f, 0.62f, 0.66f);

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	/** The look after the character's current one, wrapping around. */
	static int32 NextLook(const AWeirdPackageCharacter* Character);
};
