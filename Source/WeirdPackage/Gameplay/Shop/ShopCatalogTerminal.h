// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "ShopCatalogTerminal.generated.h"

class AShopItemBox;
class AWeirdPackageCharacter;
class AWeirdPackagePlayerController;
class UBoxComponent;
class UShopItemDefinition;
class UStaticMeshComponent;

/**
 * Warehouse shop: [E] opens the paper catalog for that player. An order is paid from the team money and, after a
 * short delay, comes out as an order box (AShopItemBox) at DeliveryPoint. Only while loading in the warehouse.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AShopCatalogTerminal : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AShopCatalogTerminal();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UBoxComponent> InteractionVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Where ordered boxes come out (move it in the level). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<USceneComponent> DeliveryPoint;

	/** Catalog entries, in order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TArray<TObjectPtr<UShopItemDefinition>> CatalogItems;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	TSubclassOf<AShopItemBox> ItemBoxClass;

	/** Seconds from the order to the box coming out. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.0"))
	float DeliveryDelay = 3.0f;

	/** Seconds between boxes when several orders wait. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.1"))
	float DeliverySpacing = 0.8f;

	/** Orders are refused from a player farther than this (cm) from the terminal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "100.0"))
	float MaxOrderDistance = 600.0f;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

	/** True while the shop sells: the warehouse loading phase. */
	bool IsShopOpen() const;

	/** Server: pays for the item and queues its box. OutMessage is shown on the buyer's catalog. */
	bool TryPurchase(AWeirdPackagePlayerController* Buyer, UShopItemDefinition* Item, int32 ColorIndex, FText& OutMessage);

	/** Orders paid for whose boxes have not come out yet. */
	int32 GetPendingDeliveryCount() const { return PendingItems.Num(); }

	/** Server: adds the orders paid for whose boxes have not come out yet, oldest first (before leaving the warehouse). */
	void AppendPendingOrders(TArray<TObjectPtr<UShopItemDefinition>>& OutItems, TArray<int32>& OutColorIndices) const;

	/** Server: queues orders that were already paid for on an earlier visit. */
	void QueuePaidOrders(const TArray<TObjectPtr<UShopItemDefinition>>& Items, const TArray<int32>& ColorIndices);

	/** Presentation hook: an order box came out. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
	void BP_OnBoxDelivered(AShopItemBox* Box);

protected:
	void DeliverNext();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UShopItemDefinition>> PendingItems;

	/** Picked colour of each pending order (cosmetics), parallel to PendingItems. */
	TArray<int32> PendingColors;

	FTimerHandle DeliveryTimerHandle;
	int32 DeliveredCount = 0;
};
