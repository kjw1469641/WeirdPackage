// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeliveryPaperHUDWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UHorizontalBox;
class UHorizontalBoxSlot;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UDeliveryHUDViewModel;
class ADeliveryPackage;

/** One tool slip of the HUD (cushioning, tape, heal kits). */
USTRUCT()
struct FPaperToolSlip
{
	GENERATED_BODY()

	UPROPERTY(Transient) TObjectPtr<UWidget> Root;
	/** Red frame of the chosen tool. */
	UPROPERTY(Transient) TObjectPtr<UBorder> Mark;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Key;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Name;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Count;
	bool bMarked = false;
};

/**
 * In-game HUD in the "waybill paper" look, built in code (no widget blueprint). Shapes picked by 진우 on 2026-12-27:
 * - top left: a paper slip with today's orders (required / optional, checked once all are loaded or delivered), the team
 *   money, the waiting rating change and the red rating stamp;
 * - bottom left: a paper strip with a health and a stamina bar, "기절!" when downed;
 * - bottom right: one small slip per tool carried (key, name, count; the chosen one framed red) and a note above them
 *   with the last tool result;
 * - centre: the shipping label of the held package while the player looks down at it (recipient, address, barcode,
 *   a red sticker with the exterior label or the order type);
 * - centre: a receipt with the round result and the return vote once the round is resolved.
 * Reads the game state, the local character and the HUD view model every tick and only touches widgets on change.
 * Follows the 글씨 크기 setting (rebuilt when it changes) and hides under full-screen menus.
 */
UCLASS()
class WEIRDPACKAGE_API UDeliveryPaperHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Result and vote texts come from the existing view model (it already formats them). */
	void SetViewModel(UDeliveryHUDViewModel* InViewModel);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void BuildParts(UCanvasPanel* Root);
	void BuildSlip(UCanvasPanel* Root);
	void BuildHealth(UCanvasPanel* Root);
	void BuildTools(UCanvasPanel* Root);
	void AddPaper(UCanvasPanel* Root, UWidget* Paper, const FVector2D& Corner, const FVector2D& Margin, float Angle);
	UWidget* MakeBar(const FLinearColor& Color, float Height, TObjectPtr<UHorizontalBoxSlot>& OutFill, TObjectPtr<UHorizontalBoxSlot>& OutRest);
	static void SetBar(UHorizontalBoxSlot* Fill, UHorizontalBoxSlot* Rest, float Share);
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
	static FSlateBrush OutlineBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius);
	UWidget* MakeLine(const FLinearColor& Color, float Thickness);
	static void SetTextIfChanged(UTextBlock* Block, const FText& Text);

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryHUDViewModel> ViewModel;

	// Slip
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlipTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RequiredCheck;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RequiredText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OptionalCheck;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OptionalText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PendingText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StampText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MoneyText;

	// Health
	UPROPERTY(Transient) TObjectPtr<UHorizontalBoxSlot> HealthFill;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBoxSlot> HealthRest;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBoxSlot> StaminaFill;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBoxSlot> StaminaRest;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DownedText;

	// Tools
	UPROPERTY(Transient) TArray<FPaperToolSlip> Tools;
	UPROPERTY(Transient) TObjectPtr<UWidget> ToolNoticeRoot;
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
	/** Text scale the parts were built with. */
	float BuiltTextScale = 1.0f;
};
