// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeliveryPaperHUDWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UFont;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UDeliveryHUDViewModel;
class ADeliveryPackage;

/**
 * In-game HUD in the "waybill paper" look (진우 picked B, 2026-11-26), built in code (no widget blueprint):
 * - top left: a paper slip with today's orders (required / optional, loaded or delivered) and the pending rating,
 *   with a red rating stamp on its corner;
 * - bottom left: a small paper strip with health (five red blocks), "기절" when downed;
 * - centre: the shipping label of the held package while the player looks down at it (recipient, address, barcode,
 *   a red sticker with the exterior label or the order type);
 * - centre: a receipt with the round result and the return vote once the round is resolved.
 * Reads the game state, the local character and the HUD view model every tick and only touches widgets on change.
 */
UCLASS()
class WEIRDPACKAGE_API UDeliveryPaperHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Result and vote texts come from the existing view model (it already formats them). */
	void SetViewModel(UDeliveryHUDViewModel* InViewModel);

	/** Body text (Regular / Bold typefaces). Falls back to the engine font when missing. */
	UPROPERTY(EditDefaultsOnly, Category = "Paper HUD")
	TSoftObjectPtr<UFont> BodyFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR")));

	/** Handwriting for the rating stamp. */
	UPROPERTY(EditDefaultsOnly, Category = "Paper HUD")
	TSoftObjectPtr<UFont> PenFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NanumPenScript.F_NanumPenScript")));

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void BuildSlip(UCanvasPanel* Root);
	void BuildHealth(UCanvasPanel* Root);
	void BuildLabel(UCanvasPanel* Root);
	void BuildReceipt(UCanvasPanel* Root);
	void RefreshSlip();
	void RefreshHealth();
	void RefreshLabel();
	void RefreshReceipt();
	void RebuildBarcode(uint32 Seed);

	UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold = false, bool bPen = false);
	UBorder* MakePaper(const FLinearColor& Color, const FMargin& PaperPadding);
	UBorder* MakeOutlineBox(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius);
	UWidget* MakeLine(const FLinearColor& Color, float Thickness);
	static void SetTextIfChanged(UTextBlock* Block, const FText& Text);

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryHUDViewModel> ViewModel;

	UPROPERTY(Transient)
	TObjectPtr<UFont> LoadedBodyFont;

	UPROPERTY(Transient)
	TObjectPtr<UFont> LoadedPenFont;

	// Slip
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipTitle;
	UPROPERTY(Transient) TObjectPtr<UBorder> RequiredBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RequiredText;
	UPROPERTY(Transient) TObjectPtr<UBorder> OptionalBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OptionalText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PendingText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StampText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MoneyText;

	// Health
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> HealthBlocks;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DownedText;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> StaminaBlocks;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KitText;
	/** Tool bar ([1] cushioning, [2] tape) and the last tool result. */
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ToolTexts;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ToolNotice;

	// Label
	UPROPERTY(Transient) TObjectPtr<UWidget> LabelRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelNumber;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelRecipient;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelAddress;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LabelStatus;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Barcode;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StickerText;
	UPROPERTY(Transient) TObjectPtr<UBorder> Sticker;

	// Receipt
	UPROPERTY(Transient) TObjectPtr<UWidget> ReceiptRoot;
	/** "배달 성공" / "배달 실패 ..." big on the receipt (the first line of the view model's result text). */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ReceiptVerdict;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ReceiptResult;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ReceiptVote;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ReceiptEnter;

	TWeakObjectPtr<ADeliveryPackage> LabelPackage;
	int32 LastHealthBlocks = -1;
	int32 LastStaminaBlocks = -1;
};
