// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "ShopCatalogWidget.generated.h"

class AShopCatalogTerminal;
class UFont;
class UShopItemDefinition;

/**
 * Paper order catalog of the warehouse shop (prototype look): the team money, one row per item with what it does,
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

	UPROPERTY(EditDefaultsOnly, Category = "Shop")
	TSoftObjectPtr<UFont> BodyFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR")));

	UPROPERTY(EditDefaultsOnly, Category = "Shop")
	TSoftObjectPtr<UFont> PenFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NanumPenScript.F_NanumPenScript")));

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	FSlateFontInfo MakeFont(UFont* FontObject, int32 Size, bool bBold) const;
	TSharedRef<SWidget> MakeItemRow(UShopItemDefinition* Item);
	int32 GetTeamMoney() const;
	/** "내 단계 1/4" or "보유 2/3" for the local courier. */
	FText GetOwnedText(const UShopItemDefinition* Item) const;
	/** Tab of an item: 0 upgrades, 1 tools and supplies, 2 cosmetics. */
	int32 TabOf(const UShopItemDefinition* Item) const;
	/** Puts the rows of the current tab (or every row without tabs) into RowsBox. */
	void FillRows();
	TSharedRef<SWidget> MakeTabBar();

	UPROPERTY(Transient) TObjectPtr<UFont> LoadedBodyFont;
	UPROPERTY(Transient) TObjectPtr<UFont> LoadedPenFont;

	FText StatusText;
	/** Picked colour per cosmetic item (ItemId). */
	TMap<FName, int32> PickedColors;
	bool bStatusGood = true;

	FSlateBrush DimBrush;
	FSlateBrush PaperBrush;
	FSlateBrush ClipBrush;
	FSlateBrush BoardBrush;
	FSlateBrush ShadowBrush;
	FSlateBrush RuleBrush;
	FButtonStyle OrderButton;
	FButtonStyle CloseButton;
	TSharedPtr<SWidget> PanelRoot;
	TSharedPtr<class SVerticalBox> RowsBox;
	FButtonStyle TabButton;
	/** Tabs (진우 picked B, 2026-12-09); one scrolling list with "-WPCatalogStyle=A". New items fall in tab 1 unless TabOf says otherwise. */
	bool bUseTabs = true;
	int32 CurrentTab = 0;
};
