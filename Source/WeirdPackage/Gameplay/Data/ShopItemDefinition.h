// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ShopItemDefinition.generated.h"

/** What opening a shop order box does to the courier who opens it. */
UENUM(BlueprintType)
enum class EShopItemEffect : uint8
{
	HealthUpgrade,
	StaminaUpgrade,
	SpeedUpgrade,
	HealKit,
	/** Tool (carried, [G] on the held box): impacts on that box count at EffectAmount. */
	Cushion,
	/** Tool (carried, [G] on the held box): repairs a damaged box. */
	Tape,
	/** Upgrade: flashlight brighter by EffectAmount (0.4 = +40%), farther and wider. */
	FlashlightUpgrade,
	/** Cosmetic: cap and vest colour, picked from ColorChoices when ordering. Kept after a game over. */
	UniformColor,
	/** Team tool: opening the box rolls out a hand cart (ADeliveryHandCart). The team may own MaxCount of them. */
	HandCart
};

/** One catalog entry of the warehouse shop (assets in /Game/Shop/). All numbers are meant to be tuned here. */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UShopItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FName ItemId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (MultiLine = "true"))
	FText Description;

	/** Catalog section label, e.g. "업그레이드", "소모품". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FText CategoryName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0"))
	int32 Price = 100;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	EShopItemEffect Effect = EShopItemEffect::HealKit;

	/**
	 * Health upgrade: max health added. Stamina upgrade: max stamina added. Speed upgrade: speed fraction (0.07 = +7%).
	 * Heal kit: health restored when used.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	float EffectAmount = 25.0f;

	/** Upgrades: highest level one courier can reach. Heal kits: most a courier can carry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "1"))
	int32 MaxCount = 4;

	/** Box tint so the order box shows what is inside. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FLinearColor BoxColor = FLinearColor(0.55f, 0.42f, 0.28f);

	/** Cosmetics: the colours offered in the catalog (the order box takes the picked one). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	TArray<FLinearColor> ColorChoices;

	bool IsTool() const { return Effect == EShopItemEffect::Cushion || Effect == EShopItemEffect::Tape; }
	bool UsesColorChoice() const { return Effect == EShopItemEffect::UniformColor && ColorChoices.Num() > 0; }
};
