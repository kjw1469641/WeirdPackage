// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "ShopCatalogWidget.generated.h"

class AShopCatalogTerminal;
class UShopItemDefinition;

/**
 * Order catalog of the warehouse shop, on the shared full-screen page (PaperStyle::SlateScreen): the team money, three tabs, one row per item with what it does,
 * this player's level or kits, the price and an order button. The owning player controller opens and closes it.
 */
UCLASS()
class WEIRDPACKAGE_API UShopCatalogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<AShopCatalogTerminal> Terminal;
	/** Item and the picked colour (cosmetics, else INDEX_NONE). */
	TFunction<void(UShopItemDefinition*, int32)> OnOrder;
	TFunction<void()> OnClose;

	/** Result of the last order, shown at the bottom. */
	void SetStatus(const FText& Message, bool bGood);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedRef<SWidget> MakeItemRow(UShopItemDefinition* Item);
	int32 GetTeamMoney() const;
	/** "내 단계 1/4" or "보유 2/3" for the local courier. */
	FText GetOwnedText(const UShopItemDefinition* Item) const;
	/** Tab of an item: 0 upgrades, 1 tools and supplies, 2 cosmetics. */
	int32 TabOf(const UShopItemDefinition* Item) const;
	/** Puts the rows of the current tab into RowsBox. */
	void FillRows();

	FText StatusText;
	/** Picked colour per cosmetic item (ItemId). */
	TMap<FName, int32> PickedColors;
	bool bStatusGood = true;

	FSlateBrush RuleBrush;
	TSharedPtr<class SVerticalBox> RowsBox;
	/** Tabs (진우 picked B, 2026-12-09). New items fall in tab 1 unless TabOf says otherwise. */
	int32 CurrentTab = 0;
};
