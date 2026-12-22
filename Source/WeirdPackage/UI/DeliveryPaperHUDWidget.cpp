// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryPaperHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/UI/ViewModels/DeliveryHUDViewModel.h"

#define LOCTEXT_NAMESPACE "DeliveryPaperHUD"

namespace PaperHUD
{
	// Colours from the B mock-up (Saved/CarryShots/hud_look/B_송장종이.png). Sizes are in 1080p UI units.
	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	const FLinearColor LabelPaper = FLinearColor::FromSRGBColor(FColor(251, 250, 246));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(43, 38, 32));
	const FLinearColor FadedInk = FLinearColor::FromSRGBColor(FColor(107, 97, 83));
	const FLinearColor Dash = FLinearColor::FromSRGBColor(FColor(138, 127, 108));
	const FLinearColor StampRed = FLinearColor::FromSRGBColor(FColor(200, 53, 44));
	const FLinearColor StickerRed = FLinearColor::FromSRGBColor(FColor(226, 64, 47));
	const FLinearColor Black = FLinearColor::FromSRGBColor(FColor(17, 17, 17));
	const FLinearColor Shadow = FLinearColor(0.0f, 0.0f, 0.0f, 0.28f);
	const FLinearColor Clear = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
	constexpr int32 HealthBlockCount = 5;
	constexpr int32 StaminaBlockCount = 10;
}

void UDeliveryPaperHUDWidget::SetViewModel(UDeliveryHUDViewModel* InViewModel)
{
	ViewModel = InViewModel;
}

TSharedRef<SWidget> UDeliveryPaperHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		LoadedBodyFont = BodyFont.LoadSynchronous();
		LoadedPenFont = PenFont.LoadSynchronous();
		BuildTree();
	}
	return Super::RebuildWidget();
}

UTextBlock* UDeliveryPaperHUDWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold, bool bPen)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = Block->GetFont();
	if (bPen && LoadedPenFont)
	{
		Font = FSlateFontInfo(LoadedPenFont, Size, TEXT("Regular"));
	}
	else if (LoadedBodyFont)
	{
		Font = FSlateFontInfo(LoadedBodyFont, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}
	else
	{
		Font.Size = Size;
		Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
	}
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetText(Text);
	return Block;
}

UBorder* UDeliveryPaperHUDWidget::MakePaper(const FLinearColor& Color, const FMargin& PaperPadding)
{
	UBorder* PaperBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	PaperBorder->SetBrushColor(Color);
	PaperBorder->SetPadding(PaperPadding);
	return PaperBorder;
}

UBorder* UDeliveryPaperHUDWidget::MakeOutlineBox(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Fill);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), Width);
	Brush.OutlineSettings.RoundingType = Radius > 0.0f ? ESlateBrushRoundingType::HalfHeightRadius : ESlateBrushRoundingType::FixedRadius;
	Box->SetBrush(Brush);
	return Box;
}

UWidget* UDeliveryPaperHUDWidget::MakeLine(const FLinearColor& Color, float Thickness)
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetHeightOverride(Thickness);
	UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Line->SetBrushColor(Color);
	Size->SetContent(Line);
	return Size;
}

/** Wraps a paper widget in a flat drop shadow (down right), like a slip lying on the screen. */
static UWidget* WithShadow(UWidgetTree* Tree, UWidget* Content)
{
	UBorder* ShadowBorder = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ShadowBorder->SetBrushColor(PaperHUD::Shadow);
	ShadowBorder->SetPadding(FMargin(0.0f, 0.0f, 5.0f, 6.0f));
	ShadowBorder->SetContent(Content);
	return ShadowBorder;
}

/** A dashed rule made of short blocks. */
static UWidget* MakeDashed(UWidgetTree* Tree, const FLinearColor& Color, int32 Count)
{
	UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Size->SetWidthOverride(9.0f);
		Size->SetHeightOverride(3.0f);
		UBorder* Dash = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Dash->SetBrushColor(Color);
		Size->SetContent(Dash);
		if (UHorizontalBoxSlot* DashSlot = Row->AddChildToHorizontalBox(Size))
		{
			DashSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
		}
	}
	return Row;
}

void UDeliveryPaperHUDWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;
	BuildSlip(Root);
	BuildHealth(Root);
	BuildLabel(Root);
	BuildReceipt(Root);
}

void UDeliveryPaperHUDWidget::BuildSlip(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	UBorder* Slip = MakePaper(Paper, FMargin(22.0f, 18.0f, 30.0f, 22.0f));
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(380.0f);
	Width->SetContent(Slip);

	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Slip->SetContent(Lines);
	SlipTitle = MakeText(LOCTEXT("SlipTitle", "오늘의 배송"), 17, FadedInk, true);
	Lines->AddChildToVerticalBox(SlipTitle);
	if (UVerticalBoxSlot* DashSlot = Lines->AddChildToVerticalBox(MakeDashed(WidgetTree, Dash, 18)))
	{
		DashSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 10.0f));
	}

	const auto AddCheckRow = [this, Lines](TObjectPtr<UBorder>& OutBox, TObjectPtr<UTextBlock>& OutText)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		USizeBox* BoxSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BoxSize->SetWidthOverride(22.0f);
		BoxSize->SetHeightOverride(22.0f);
		OutBox = MakeOutlineBox(FLinearColor::White, PaperHUD::Ink, 3.0f, 0.0f);
		BoxSize->SetContent(OutBox);
		if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(BoxSize))
		{
			BoxSlot->SetVerticalAlignment(VAlign_Center);
			BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
		}
		OutText = MakeText(FText::GetEmpty(), 20, PaperHUD::Ink);
		if (UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(OutText))
		{
			TextSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (UVerticalBoxSlot* RowSlot = Lines->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.0f, 2.0f));
		}
	};
	AddCheckRow(RequiredBox, RequiredText);
	AddCheckRow(OptionalBox, OptionalText);
	PendingText = MakeText(FText::GetEmpty(), 18, FadedInk);
	if (UVerticalBoxSlot* PendingSlot = Lines->AddChildToVerticalBox(PendingText))
	{
		PendingSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}
	MoneyText = MakeText(FText::GetEmpty(), 18, Ink, true);
	if (UVerticalBoxSlot* MoneySlot = Lines->AddChildToVerticalBox(MoneyText))
	{
		MoneySlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	}

	UWidget* SlipWithShadow = WithShadow(WidgetTree, Width);
	SlipWithShadow->SetRenderTransformAngle(-1.5f);
	if (UCanvasPanelSlot* SlipSlot = Root->AddChildToCanvas(SlipWithShadow))
	{
		SlipSlot->SetAutoSize(true);
		SlipSlot->SetPosition(FVector2D(50.0f, 45.0f));
	}

	// Rating stamp over the slip's right edge.
	USizeBox* StampSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	StampSize->SetWidthOverride(140.0f);
	StampSize->SetHeightOverride(140.0f);
	UBorder* Stamp = MakeOutlineBox(FLinearColor(Paper.R, Paper.G, Paper.B, 0.55f), StampRed, 5.0f, 70.0f);
	Stamp->SetHorizontalAlignment(HAlign_Center);
	Stamp->SetVerticalAlignment(VAlign_Center);
	StampSize->SetContent(Stamp);
	StampText = MakeText(FText::GetEmpty(), 46, StampRed, false, true);
	StampText->SetJustification(ETextJustify::Center);
	StampText->SetLineHeightPercentage(0.85f);
	Stamp->SetContent(StampText);
	StampSize->SetRenderTransformAngle(14.0f);
	StampSize->SetRenderOpacity(0.9f);
	if (UCanvasPanelSlot* StampSlot = Root->AddChildToCanvas(StampSize))
	{
		StampSlot->SetAutoSize(true);
		StampSlot->SetPosition(FVector2D(355.0f, 30.0f));
	}
}

void UDeliveryPaperHUDWidget::BuildHealth(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	UBorder* Strip = MakePaper(Paper, FMargin(18.0f, 10.0f, 20.0f, 10.0f));
	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Strip->SetContent(Rows);
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Rows->AddChildToVerticalBox(Row);

	// Stamina: small ink blocks under the health blocks, and the heal kits carried.
	UHorizontalBox* StaminaRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* StaminaRowSlot = Rows->AddChildToVerticalBox(StaminaRow))
	{
		StaminaRowSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}
	if (UHorizontalBoxSlot* StaminaLabelSlot = StaminaRow->AddChildToHorizontalBox(MakeText(LOCTEXT("Stamina", "스태미나"), 18, Ink)))
	{
		StaminaLabelSlot->SetVerticalAlignment(VAlign_Center);
		StaminaLabelSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
	}
	for (int32 Index = 0; Index < StaminaBlockCount; ++Index)
	{
		USizeBox* BlockSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BlockSize->SetWidthOverride(11.0f);
		BlockSize->SetHeightOverride(12.0f);
		UBorder* Block = MakePaper(Ink, FMargin(0.0f));
		BlockSize->SetContent(Block);
		StaminaBlocks.Add(Block);
		if (UHorizontalBoxSlot* BlockSlot = StaminaRow->AddChildToHorizontalBox(BlockSize))
		{
			BlockSlot->SetVerticalAlignment(VAlign_Center);
			BlockSlot->SetPadding(FMargin(0.0f, 0.0f, 3.0f, 0.0f));
		}
	}
	KitText = MakeText(FText::GetEmpty(), 18, FadedInk);
	if (UHorizontalBoxSlot* KitSlot = StaminaRow->AddChildToHorizontalBox(KitText))
	{
		KitSlot->SetVerticalAlignment(VAlign_Center);
		KitSlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
	}

	// Tool bar: one text per slot (the selected one in ink, the others faded) and the last [G] result.
	UHorizontalBox* ToolRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* ToolRowSlot = Rows->AddChildToVerticalBox(ToolRow))
	{
		ToolRowSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}
	for (int32 Index = 0; Index < UCourierStatsComponent::GetToolOrder().Num(); ++Index)
	{
		UTextBlock* ToolText = MakeText(FText::GetEmpty(), 17, FadedInk);
		ToolTexts.Add(ToolText);
		if (UHorizontalBoxSlot* ToolSlot = ToolRow->AddChildToHorizontalBox(ToolText))
		{
			ToolSlot->SetVerticalAlignment(VAlign_Center);
			ToolSlot->SetPadding(FMargin(0.0f, 0.0f, 14.0f, 0.0f));
		}
	}
	ToolNotice = MakeText(FText::GetEmpty(), 17, StampRed, true);
	if (UHorizontalBoxSlot* NoticeSlot = ToolRow->AddChildToHorizontalBox(ToolNotice))
	{
		NoticeSlot->SetVerticalAlignment(VAlign_Center);
	}
	if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(MakeText(LOCTEXT("Health", "체력"), 18, Ink)))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		LabelSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
	}
	for (int32 Index = 0; Index < HealthBlockCount; ++Index)
	{
		USizeBox* BlockSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BlockSize->SetWidthOverride(27.0f);
		BlockSize->SetHeightOverride(18.0f);
		UBorder* Block = MakePaper(StickerRed, FMargin(0.0f));
		BlockSize->SetContent(Block);
		HealthBlocks.Add(Block);
		if (UHorizontalBoxSlot* BlockSlot = Row->AddChildToHorizontalBox(BlockSize))
		{
			BlockSlot->SetVerticalAlignment(VAlign_Center);
			BlockSlot->SetPadding(FMargin(0.0f, 0.0f, 5.0f, 0.0f));
		}
	}
	DownedText = MakeText(LOCTEXT("Downed", "기절!"), 20, StampRed, true);
	DownedText->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* DownedSlot = Row->AddChildToHorizontalBox(DownedText))
	{
		DownedSlot->SetVerticalAlignment(VAlign_Center);
		DownedSlot->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
	}

	UWidget* StripWithShadow = WithShadow(WidgetTree, Strip);
	StripWithShadow->SetRenderTransformAngle(1.0f);
	if (UCanvasPanelSlot* StripSlot = Root->AddChildToCanvas(StripWithShadow))
	{
		StripSlot->SetAutoSize(true);
		StripSlot->SetAnchors(FAnchors(0.0f, 1.0f));
		StripSlot->SetAlignment(FVector2D(0.0f, 1.0f));
		StripSlot->SetPosition(FVector2D(50.0f, -50.0f));
	}
}

void UDeliveryPaperHUDWidget::BuildLabel(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	UBorder* Label = MakeOutlineBox(LabelPaper, Black, 4.0f, 0.0f);
	Label->SetPadding(FMargin(27.0f, 21.0f, 27.0f, 24.0f));
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(705.0f);
	Width->SetContent(Label);

	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Label->SetContent(Lines);
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UHorizontalBoxSlot* BrandSlot = Header->AddChildToHorizontalBox(MakeText(LOCTEXT("LabelBrand", "이상한 택배 · 새벽 배송"), 15, FadedInk)))
	{
		BrandSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	LabelNumber = MakeText(FText::GetEmpty(), 15, FadedInk);
	Header->AddChildToHorizontalBox(LabelNumber);
	Lines->AddChildToVerticalBox(Header);
	if (UVerticalBoxSlot* RuleSlot = Lines->AddChildToVerticalBox(MakeLine(Black, 3.0f)))
	{
		RuleSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 8.0f));
	}
	LabelRecipient = MakeText(FText::GetEmpty(), 36, Black, true);
	Lines->AddChildToVerticalBox(LabelRecipient);
	LabelAddress = MakeText(FText::GetEmpty(), 27, Black, true);
	Lines->AddChildToVerticalBox(LabelAddress);
	LabelStatus = MakeText(FText::GetEmpty(), 16, FadedInk);
	if (UVerticalBoxSlot* StatusSlot = Lines->AddChildToVerticalBox(LabelStatus))
	{
		StatusSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	}
	USizeBox* BarcodeSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BarcodeSize->SetHeightOverride(66.0f);
	Barcode = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BarcodeSize->SetContent(Barcode);
	if (UVerticalBoxSlot* BarcodeSlot = Lines->AddChildToVerticalBox(BarcodeSize))
	{
		BarcodeSlot->SetPadding(FMargin(0.0f, 12.0f, 120.0f, 0.0f));
	}

	// Red sticker over the bottom right corner.
	UOverlay* LabelOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	LabelOverlay->AddChildToOverlay(WithShadow(WidgetTree, Width));
	Sticker = MakeOutlineBox(StickerRed, FLinearColor::White, 3.0f, 0.0f);
	Sticker->SetPadding(FMargin(16.0f, 10.0f));
	StickerText = MakeText(FText::GetEmpty(), 20, FLinearColor::White, true);
	Sticker->SetContent(StickerText);
	Sticker->SetRenderTransformAngle(-8.0f);
	Sticker->SetRenderTranslation(FVector2D(36.0f, -20.0f));
	if (UOverlaySlot* StickerSlot = LabelOverlay->AddChildToOverlay(Sticker))
	{
		StickerSlot->SetHorizontalAlignment(HAlign_Right);
		StickerSlot->SetVerticalAlignment(VAlign_Bottom);
	}
	LabelOverlay->SetRenderTransformAngle(1.0f);
	LabelOverlay->SetVisibility(ESlateVisibility::Collapsed);
	LabelRoot = LabelOverlay;
	if (UCanvasPanelSlot* LabelSlot = Root->AddChildToCanvas(LabelOverlay))
	{
		LabelSlot->SetAutoSize(true);
		LabelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		LabelSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		LabelSlot->SetPosition(FVector2D(0.0f, 45.0f));
	}
}

void UDeliveryPaperHUDWidget::BuildReceipt(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	UBorder* Receipt = MakePaper(LabelPaper, FMargin(34.0f, 28.0f));
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(560.0f);
	Width->SetContent(Receipt);
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Receipt->SetContent(Lines);
	UTextBlock* Title = MakeText(LOCTEXT("ReceiptTitle", "배송 영수증"), 28, Ink, true);
	Title->SetJustification(ETextJustify::Center);
	Lines->AddChildToVerticalBox(Title);
	if (UVerticalBoxSlot* DashSlot = Lines->AddChildToVerticalBox(MakeDashed(WidgetTree, Dash, 33)))
	{
		DashSlot->SetPadding(FMargin(0.0f, 10.0f));
	}
	ReceiptVerdict = MakeText(FText::GetEmpty(), 30, Ink, true);
	ReceiptVerdict->SetJustification(ETextJustify::Center);
	ReceiptVerdict->SetAutoWrapText(true);
	if (UVerticalBoxSlot* VerdictSlot = Lines->AddChildToVerticalBox(ReceiptVerdict))
	{
		VerdictSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}
	ReceiptResult = MakeText(FText::GetEmpty(), 20, Ink);
	ReceiptResult->SetAutoWrapText(true);
	Lines->AddChildToVerticalBox(ReceiptResult);
	if (UVerticalBoxSlot* DashSlot = Lines->AddChildToVerticalBox(MakeDashed(WidgetTree, Dash, 33)))
	{
		DashSlot->SetPadding(FMargin(0.0f, 10.0f));
	}
	ReceiptVote = MakeText(FText::GetEmpty(), 18, FadedInk);
	ReceiptVote->SetAutoWrapText(true);
	Lines->AddChildToVerticalBox(ReceiptVote);
	ReceiptEnter = MakeText(LOCTEXT("ReceiptEnter", "[Enter] 창고 복귀 찬성"), 20, Ink, true);
	if (UVerticalBoxSlot* EnterSlot = Lines->AddChildToVerticalBox(ReceiptEnter))
	{
		EnterSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}

	UWidget* ReceiptWithShadow = WithShadow(WidgetTree, Width);
	ReceiptWithShadow->SetRenderTransformAngle(-0.8f);
	ReceiptWithShadow->SetVisibility(ESlateVisibility::Collapsed);
	ReceiptRoot = ReceiptWithShadow;
	if (UCanvasPanelSlot* ReceiptSlot = Root->AddChildToCanvas(ReceiptWithShadow))
	{
		ReceiptSlot->SetAutoSize(true);
		ReceiptSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		ReceiptSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ReceiptSlot->SetPosition(FVector2D(0.0f, -40.0f));
	}
}

void UDeliveryPaperHUDWidget::SetTextIfChanged(UTextBlock* Block, const FText& InText)
{
	// "[H]", "[Enter]" ... show the player's own keys when they were changed in the settings.
	const FText Text = WPKeyBindings::ReplaceKeyLabels(InText);
	if (Block && !Block->GetText().EqualTo(Text))
	{
		Block->SetText(Text);
	}
}

void UDeliveryPaperHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		return;
	}
	RefreshSlip();
	RefreshHealth();
	RefreshLabel();
	RefreshReceipt();
}

void UDeliveryPaperHUDWidget::RefreshSlip()
{
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!GameState)
	{
		return;
	}
	const bool bLoading = GameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch;
	int32 RequiredTotal = 0, RequiredDone = 0, OptionalTotal = 0, OptionalDone = 0;
	for (const FDeliveryManifestEntry& Entry : GameState->DeliveryManifest)
	{
		if (!bLoading && !Entry.bInTransit)
		{
			continue;
		}
		const bool bDone = bLoading ? Entry.bLoadedForDispatch : Entry.bDelivered;
		(Entry.bRequired ? RequiredTotal : OptionalTotal) += 1;
		(Entry.bRequired ? RequiredDone : OptionalDone) += bDone ? 1 : 0;
	}

	SetTextIfChanged(SlipTitle, bLoading ? LOCTEXT("SlipLoading", "오늘의 배송 · 싣기") : LOCTEXT("SlipDelivering", "오늘의 배송 · 배달"));
	SetTextIfChanged(RequiredText, FText::Format(LOCTEXT("SlipRequired", "필수 {0} / {1}"), RequiredDone, RequiredTotal));
	SetTextIfChanged(OptionalText, FText::Format(LOCTEXT("SlipOptional", "선택 {0} / {1}"), OptionalDone, OptionalTotal));
	const FLinearColor Checked = PaperHUD::Ink;
	// BrushColor tints the white box: paper when open, ink when the whole group is done.
	RequiredBox->SetBrushColor(RequiredTotal > 0 && RequiredDone >= RequiredTotal ? Checked : PaperHUD::Paper);
	OptionalBox->SetBrushColor(OptionalTotal > 0 && OptionalDone >= OptionalTotal ? Checked : PaperHUD::Paper);

	FNumberFormattingOptions OneDecimal;
	OneDecimal.SetMinimumFractionalDigits(1);
	OneDecimal.SetMaximumFractionalDigits(1);
	const float Delta = GameState->RoundRatingDelta;
	const FText DeltaNumber = FText::AsNumber(FMath::Abs(Delta), &OneDecimal);
	SetTextIfChanged(PendingText, Delta > 0.0f
		? FText::Format(LOCTEXT("PendingPlus", "대기 평점 +{0}"), DeltaNumber)
		: Delta < 0.0f
			? FText::Format(LOCTEXT("PendingMinus", "대기 평점 -{0}"), DeltaNumber)
			: FText::Format(LOCTEXT("PendingZero", "대기 평점 {0}"), DeltaNumber));
	SetTextIfChanged(StampText, FText::Format(LOCTEXT("Stamp", "평점\n{0}"), FText::AsNumber(GameState->TeamRating, &OneDecimal)));
	SetTextIfChanged(MoneyText, FText::Format(LOCTEXT("SlipMoney", "팀 지갑 {0}"), FText::AsNumber(GameState->TeamMoney)));
}

void UDeliveryPaperHUDWidget::RefreshHealth()
{
	const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetOwningPlayerPawn());
	const UPlayerHealthComponent* Health = Courier ? Courier->HealthComponent.Get() : nullptr;
	if (!Health)
	{
		return;
	}
	const float Share = Health->MaxHealth > 0.0f ? FMath::Clamp(Health->CurrentHealth / Health->MaxHealth, 0.0f, 1.0f) : 0.0f;
	const int32 Filled = Health->bIsDowned ? 0 : FMath::CeilToInt(Share * PaperHUD::HealthBlockCount);
	if (Filled != LastHealthBlocks)
	{
		LastHealthBlocks = Filled;
		for (int32 Index = 0; Index < HealthBlocks.Num(); ++Index)
		{
			HealthBlocks[Index]->SetRenderOpacity(Index < Filled ? 1.0f : 0.25f);
		}
	}
	const ESlateVisibility DownedVisibility = Health->bIsDowned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (DownedText->GetVisibility() != DownedVisibility)
	{
		DownedText->SetVisibility(DownedVisibility);
	}

	if (const UCourierStatsComponent* Stats = Courier->StatsComponent.Get())
	{
		const float MaxStamina = Stats->GetMaxStamina();
		const float StaminaShare = MaxStamina > 0.0f ? FMath::Clamp(Stats->Stamina / MaxStamina, 0.0f, 1.0f) : 0.0f;
		const int32 StaminaFilled = FMath::CeilToInt(StaminaShare * PaperHUD::StaminaBlockCount);
		if (StaminaFilled != LastStaminaBlocks)
		{
			LastStaminaBlocks = StaminaFilled;
			for (int32 Index = 0; Index < StaminaBlocks.Num(); ++Index)
			{
				StaminaBlocks[Index]->SetRenderOpacity(Index < StaminaFilled ? 1.0f : 0.2f);
			}
		}
		SetTextIfChanged(KitText, Stats->Upgrades.HealKits > 0
			? FText::Format(LOCTEXT("HealKits", "[H] 회복 키트 {0}"), Stats->Upgrades.HealKits)
			: FText::GetEmpty());

		const TArray<EShopItemEffect>& Tools = UCourierStatsComponent::GetToolOrder();
		bool bAnyTool = false;
		for (int32 Index = 0; Index < Tools.Num(); ++Index)
		{
			bAnyTool |= Stats->GetToolCount(Tools[Index]) > 0;
		}
		for (int32 Index = 0; Index < ToolTexts.Num() && Index < Tools.Num(); ++Index)
		{
			const FText Name = Tools[Index] == EShopItemEffect::Cushion ? LOCTEXT("ToolCushion", "완충재") : LOCTEXT("ToolTape", "테이프");
			// Shown once the courier has any tool; the selected slot is marked and in ink.
			const bool bSelected = Stats->SelectedToolSlot == Index;
			SetTextIfChanged(ToolTexts[Index], bAnyTool
				? FText::Format(bSelected ? LOCTEXT("ToolSelected", "> [{0}] {1} {2}") : LOCTEXT("ToolSlot", "[{0}] {1} {2}"),
					WPKeyBindings::KeyLabel(WPKeyBindings::GetKey(Index == 0 ? FName(TEXT("ToolSlot1")) : FName(TEXT("ToolSlot2")))),
					Name, Stats->GetToolCount(Tools[Index]))
				: FText::GetEmpty());
			ToolTexts[Index]->SetColorAndOpacity(FSlateColor(bSelected ? PaperHUD::Ink : PaperHUD::FadedInk));
		}
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const bool bShowNotice = Now - Stats->LastToolMessageTime < 2.5;
		SetTextIfChanged(ToolNotice, bShowNotice ? Stats->LastToolMessage
			: (bAnyTool ? LOCTEXT("ToolHint", "[G] 들고 있는 상자에") : FText::GetEmpty()));
		ToolNotice->SetColorAndOpacity(FSlateColor(bShowNotice && !Stats->bLastToolMessageGood ? PaperHUD::StampRed : PaperHUD::FadedInk));
	}
}

void UDeliveryPaperHUDWidget::RebuildBarcode(uint32 Seed)
{
	Barcode->ClearChildren();
	FRandomStream Stream(static_cast<int32>(Seed));
	for (int32 Index = 0; Index < 46; ++Index)
	{
		USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarSize->SetWidthOverride(static_cast<float>(Stream.RandRange(2, 6)));
		UBorder* Bar = MakePaper(PaperHUD::Black, FMargin(0.0f));
		BarSize->SetContent(Bar);
		if (UHorizontalBoxSlot* BarSlot = Barcode->AddChildToHorizontalBox(BarSize))
		{
			BarSlot->SetPadding(FMargin(0.0f, 0.0f, static_cast<float>(Stream.RandRange(2, 5)), 0.0f));
		}
	}
}

void UDeliveryPaperHUDWidget::RefreshLabel()
{
	const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetOwningPlayerPawn());
	ADeliveryPackage* Package = Courier && Courier->IsInspectingHeldPackage() ? Courier->InspectedPackage.Get() : nullptr;
	const ESlateVisibility Wanted = Package ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (LabelRoot->GetVisibility() != Wanted)
	{
		LabelRoot->SetVisibility(Wanted);
	}
	if (!Package)
	{
		LabelPackage.Reset();
		return;
	}

	const uint32 OrderHash = GetTypeHash(Package->DeliveryOrderId.ToString());
	if (LabelPackage.Get() != Package)
	{
		LabelPackage = Package;
		RebuildBarcode(OrderHash);
		SetTextIfChanged(LabelNumber, FText::Format(LOCTEXT("LabelNumber", "No. {0}"),
			FText::FromString(FString::Printf(TEXT("%04u"), OrderHash % 10000u))));
	}
	SetTextIfChanged(LabelRecipient, Package->RecipientName.IsEmpty()
		? LOCTEXT("NoRecipient", "받는 분 없음")
		: FText::Format(LOCTEXT("Recipient", "{0} 귀하"), Package->RecipientName));
	SetTextIfChanged(LabelAddress, Package->DisplayAddress.IsEmpty() ? LOCTEXT("NoAddress", "주소 없음") : Package->DisplayAddress);
	const FText OrderType = Package->bRequiredForRound ? LOCTEXT("Required", "필수 배송") : LOCTEXT("Optional", "선택 배송");
	SetTextIfChanged(LabelStatus, FText::Format(LOCTEXT("Status", "{0} · 상태 {1}"), OrderType,
		Package->bIsDamaged ? LOCTEXT("Damaged", "파손") : LOCTEXT("Normal", "정상")));
	const FText Exterior = Package->PackageDefinition ? Package->PackageDefinition->ExteriorLabel : FText::GetEmpty();
	// The exterior label is the plain item name ("유리 공예품"), shown on the sticker; no handling hint (2026-12-02).
	SetTextIfChanged(StickerText, Exterior.IsEmpty() ? OrderType : Exterior);
}

void UDeliveryPaperHUDWidget::RefreshReceipt()
{
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const bool bResolved = GameState && (GameState->bDeliverySucceeded || GameState->bDeliveryFailed);
	const ESlateVisibility Wanted = bResolved ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (ReceiptRoot->GetVisibility() != Wanted)
	{
		ReceiptRoot->SetVisibility(Wanted);
	}
	if (bResolved && ViewModel)
	{
		// The verdict line on its own, big; red when the run is over.
		FString Verdict, Rest;
		if (!ViewModel->RoundResultBodyText.ToString().Split(TEXT("\n"), &Verdict, &Rest))
		{
			Verdict = ViewModel->RoundResultBodyText.ToString();
		}
		SetTextIfChanged(ReceiptVerdict, FText::FromString(Verdict));
		ReceiptVerdict->SetColorAndOpacity(FSlateColor(GameState->bDeliveryFailed ? PaperHUD::StampRed : PaperHUD::Ink));
		SetTextIfChanged(ReceiptResult, FText::FromString(Rest));
		SetTextIfChanged(ReceiptEnter, GameState->bDeliveryFailed
			? LOCTEXT("ReceiptRestart", "[Enter] 1라운드부터 다시 시작 찬성")
			: LOCTEXT("ReceiptEnter", "[Enter] 창고 복귀 찬성"));
		SetTextIfChanged(ReceiptVote, ViewModel->WarehouseReturnVoteText);
	}
}

#undef LOCTEXT_NAMESPACE
