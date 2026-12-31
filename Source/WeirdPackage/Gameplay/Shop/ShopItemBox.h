// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "ShopItemBox.generated.h"

class AWeirdPackageCharacter;
class UShopItemDefinition;
class UStaticMeshComponent;

/** An ordered shop item. [E] opens it: the item goes to the courier who opens it, then the box is gone. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AShopItemBox : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AShopItemBox();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Server: what is inside (set once, right after spawning). ColorIndex: the colour picked for a cosmetic. */
	void SetItem(UShopItemDefinition* NewItem, int32 NewColorIndex = INDEX_NONE);

	UFUNCTION(BlueprintPure, Category = "Shop")
	UShopItemDefinition* GetItem() const { return Item; }
	int32 GetColorIndex() const { return ColorIndex; }
	bool IsOpened() const { return bOpened; }

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

	/** Presentation hook on every machine just before the box disappears. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
	void BP_OnOpened(AWeirdPackageCharacter* Opener);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_Item();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastOpened(AWeirdPackageCharacter* Opener);

	/** Tints the box with the item's colour. */
	void ApplyLook();

	UPROPERTY(ReplicatedUsing = OnRep_Item)
	TObjectPtr<UShopItemDefinition> Item;

	UPROPERTY(ReplicatedUsing = OnRep_Item)
	int32 ColorIndex = INDEX_NONE;

	bool bOpened = false;
};
