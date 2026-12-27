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
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"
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
	const FLinearColor Clear = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
	const FLinearColor SoftNotice = FLinearColor::FromSRGBColor(FColor(92, 83, 70));
}

void UDeliveryPaperHUDWidget::SetViewModel(UDeliveryHUDViewModel* InViewModel)
{
	ViewModel = InViewModel;
}

TSharedRef<SWidget> UDeliveryPaperHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UTextBlock* UDeliveryPaperHUDWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold, bool bPen)
{
	return PaperStyle::ScaledText(WidgetTree, Text, Size, Color, bBold, bPen);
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
	Box->SetBrush(OutlineBrush(Fill, Outline, Width, Radius));
	return Box;
}

FSlateBrush UDeliveryPaperHUDWidget::OutlineBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius)
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Fill);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), Width);
	Brush.OutlineSettings.RoundingType = Radius > 0.0f ? ESlateBrushRoundingType::HalfHeightRadius : ESlateBrushRoundingType::FixedRadius;
	return Brush;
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
	BuildParts(Root);
}

void UDeliveryPaperHUDWidget::BuildParts(UCanvasPanel* Root)
{
	BuiltTextScale = PaperStyle::TextScale();
	Tools.Reset();
	LabelPackage.Reset();
	BuildSlip(Root);
	BuildHealth(Root);
	BuildTools(Root);
	BuildLabel(Root);
	BuildReceipt(Root);
}

void UDeliveryPaperHUDWidget::BuildSlip(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	const float S = BuiltTextScale;
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	SlipTitle = MakeText(LOCTEXT("SlipTitle", "오늘의 배송"), 24, Ink, true);
	Lines->AddChildToVerticalBox(SlipTitle);
	if (UVerticalBoxSlot* DashSlot = Lines->AddChildToVerticalBox(MakeDashed(WidgetTree, Dash, FMath::FloorToInt32(340.0f * S / 15.0f))))
	{
		DashSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 6.0f));
	}

	const auto AddCheckRow = [this, Lines, S](TObjectPtr<UTextBlock>& OutCheck, TObjectPtr<UTextBlock>& OutText)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		// The handwritten check is bigger than its box, so it lies over it instead of in it.
		UOverlay* BoxOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		USizeBox* BoxSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BoxSize->SetWidthOverride(26.0f * S);
		BoxSize->SetHeightOverride(26.0f * S);
		BoxSize->SetContent(MakeOutlineBox(PaperHUD::Clear, PaperHUD::Ink, 3.0f, 0.0f));
		BoxOverlay->AddChildToOverlay(BoxSize);
		OutCheck = MakeText(LOCTEXT("Check", "V"), 84, PaperStyle::DeepRed, false, true);
		OutCheck->SetVisibility(ESlateVisibility::Collapsed);
		if (UOverlaySlot* CheckSlot = BoxOverlay->AddChildToOverlay(OutCheck))
		{
			CheckSlot->SetPadding(FMargin(-1.0f * S, -47.0f * S, -60.0f * S, -60.0f * S));
		}
		if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(BoxOverlay))
		{
			BoxSlot->SetVerticalAlignment(VAlign_Center);
			BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 14.0f, 0.0f));
		}
		OutText = MakeText(FText::GetEmpty(), 28, PaperHUD::Ink, true);
		if (UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(OutText))
		{
			TextSlot->SetVerticalAlignment(VAlign_Center);
		}
		Lines->AddChildToVerticalBox(Row);
	};
	AddCheckRow(RequiredCheck, RequiredText);
	AddCheckRow(OptionalCheck, OptionalText);
	MoneyText = MakeText(FText::GetEmpty(), 24, Ink, true);
	if (UVerticalBoxSlot* MoneySlot = Lines->AddChildToVerticalBox(MoneyText))
	{
		MoneySlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	}
	// Only there while a rating change waits for the end of the round.
	PendingText = MakeText(FText::GetEmpty(), 22, PaperStyle::DeepRed, true);
	Lines->AddChildToVerticalBox(PendingText);

	// Rating stamp on the slip's right side.
	UOverlay* Face = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	if (UOverlaySlot* LinesSlot = Face->AddChildToOverlay(Lines))
	{
		LinesSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	StampText = MakeText(FText::GetEmpty(), 50, PaperStyle::DeepRed, false, true);
	if (UOverlaySlot* StampSlot = Face->AddChildToOverlay(PaperStyle::Stamp(WidgetTree, StampText, 132.0f * S, 12.0f)))
	{
		StampSlot->SetHorizontalAlignment(HAlign_Right);
		StampSlot->SetVerticalAlignment(VAlign_Top);
		StampSlot->SetPadding(FMargin(0.0f, 46.0f * S, -8.0f, -20.0f));
	}
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(340.0f * S);
	Width->SetContent(Face);
	AddPaper(Root, PaperStyle::Sheet(WidgetTree, Width, FMargin(30.0f, 16.0f, 30.0f, 20.0f)), FVector2D(0.0, 0.0), FVector2D(52.0, 44.0), -1.5f);
}

void UDeliveryPaperHUDWidget::AddPaper(UCanvasPanel* Root, UWidget* Paper, const FVector2D& Corner, const FVector2D& Margin, float Angle)
{
	// Corner: 0/1 per axis (left/right, top/bottom). The margin is to the paper itself, not to its shadow.
	const FMargin Room = PaperStyle::ShadowPadding();
	Paper->SetRenderTransformAngle(Angle);
	if (UCanvasPanelSlot* PaperSlot = Root->AddChildToCanvas(Paper))
	{
		PaperSlot->SetAutoSize(true);
		PaperSlot->SetAnchors(FAnchors(Corner.X, Corner.Y));
		PaperSlot->SetAlignment(Corner);
		PaperSlot->SetPosition(FVector2D(Corner.X > 0.5 ? Room.Right - Margin.X : Margin.X - Room.Left,
			Corner.Y > 0.5 ? Room.Bottom - Margin.Y : Margin.Y - Room.Top));
	}
}

UWidget* UDeliveryPaperHUDWidget::MakeBar(const FLinearColor& Color, float Height, TObjectPtr<UHorizontalBoxSlot>& OutFill, TObjectPtr<UHorizontalBoxSlot>& OutRest)
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetHeightOverride(Height);
	UBorder* Frame = MakeOutlineBox(FLinearColor(0.0f, 0.0f, 0.0f, 0.08f), PaperHUD::Ink, 2.0f, 0.0f);
	Frame->SetPadding(FMargin(2.0f));
	UHorizontalBox* Parts = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	OutFill = Parts->AddChildToHorizontalBox(MakePaper(Color, FMargin(0.0f)));
	OutRest = Parts->AddChildToHorizontalBox(MakePaper(PaperHUD::Clear, FMargin(0.0f)));
	Frame->SetContent(Parts);
	Size->SetContent(Frame);
	SetBar(OutFill, OutRest, 1.0f);
	return Size;
}

void UDeliveryPaperHUDWidget::SetBar(UHorizontalBoxSlot* Fill, UHorizontalBoxSlot* Rest, float Share)
{
	// A new slot is sized to its content (SizeRule Automatic), which would leave the bar empty.
	if (Fill && Rest && (Fill->GetSize().SizeRule != ESlateSizeRule::Fill || !FMath::IsNearlyEqual(Fill->GetSize().Value, Share, 0.002f)))
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Share;
		Fill->SetSize(Size);
		Size.Value = 1.0f - Share;
		Rest->SetSize(Size);
	}
}

void UDeliveryPaperHUDWidget::BuildHealth(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	const float S = BuiltTextScale;
	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	const auto AddBarRow = [this, Rows, S](const FText& Label, UWidget* Bar, float Top)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		USizeBox* LabelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		LabelSize->SetWidthOverride(104.0f * S);
		LabelSize->SetContent(MakeText(Label, 23, PaperHUD::Ink, true));
		Row->AddChildToHorizontalBox(LabelSize);
		if (UHorizontalBoxSlot* BarSlot = Row->AddChildToHorizontalBox(Bar))
		{
			BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			BarSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (UVerticalBoxSlot* RowSlot = Rows->AddChildToVerticalBox(Row))
		{
			RowSlot->SetPadding(FMargin(0.0f, Top, 0.0f, 0.0f));
		}
	};
	UOverlay* HealthBar = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	if (UOverlaySlot* BarSlot = HealthBar->AddChildToOverlay(MakeBar(PaperStyle::DeepRed, 22.0f * S, HealthFill, HealthRest)))
	{
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
		BarSlot->SetVerticalAlignment(VAlign_Center);
	}
	DownedText = MakeText(LOCTEXT("Downed", "기절!"), 24, PaperStyle::DeepRed, true);
	DownedText->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* DownedSlot = HealthBar->AddChildToOverlay(DownedText))
	{
		DownedSlot->SetHorizontalAlignment(HAlign_Center);
		DownedSlot->SetVerticalAlignment(VAlign_Center);
		DownedSlot->SetPadding(FMargin(0.0f, -10.0f));
	}
	AddBarRow(LOCTEXT("Health", "체력"), HealthBar, 0.0f);
	AddBarRow(LOCTEXT("Stamina", "스태미나"), MakeBar(PaperStyle::BarBlue, 16.0f * S, StaminaFill, StaminaRest), 2.0f);
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(348.0f * S);
	Width->SetContent(Rows);
	AddPaper(Root, PaperStyle::Sheet(WidgetTree, Width, FMargin(26.0f, 10.0f, 26.0f, 14.0f)), FVector2D(0.0, 1.0), FVector2D(52.0, 44.0), 1.0f);
}

void UDeliveryPaperHUDWidget::BuildTools(UCanvasPanel* Root)
{
	using namespace PaperHUD;
	const float S = BuiltTextScale;
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	// The last tool result, or what [G] does while a package is held.
	ToolNotice = MakeText(FText::GetEmpty(), 22, SoftNotice, true);
	ToolNoticeRoot = PaperStyle::Sheet(WidgetTree, ToolNotice, FMargin(20.0f, 4.0f, 20.0f, 7.0f));
	ToolNoticeRoot->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* NoticeSlot = Column->AddChildToVerticalBox(ToolNoticeRoot))
	{
		NoticeSlot->SetHorizontalAlignment(HAlign_Right);
		NoticeSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, -16.0f));
	}
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Right);
	}
	// One slip per tool slot, the last one for the heal kits. A slip shows once the courier carries that thing.
	const float Angles[] = {-3.0f, 2.0f, -1.0f};
	const int32 SlipCount = UCourierStatsComponent::GetToolOrder().Num() + 1;
	for (int32 Index = 0; Index < SlipCount; ++Index)
	{
		FPaperToolSlip& Slip = Tools.AddDefaulted_GetRef();
		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Slip.Key = MakeText(FText::GetEmpty(), 20, PaperStyle::SoftInk);
		Slip.Name = MakeText(FText::GetEmpty(), 26, Ink, true);
		Slip.Count = MakeText(FText::GetEmpty(), 21, Ink);
		for (UTextBlock* Line : {Slip.Key.Get(), Slip.Name.Get(), Slip.Count.Get()})
		{
			Line->SetLineHeightPercentage(0.88f);
			if (UVerticalBoxSlot* LineSlot = Lines->AddChildToVerticalBox(Line))
			{
				LineSlot->SetHorizontalAlignment(HAlign_Center);
			}
		}
		Slip.Mark = MakeOutlineBox(Clear, Clear, 5.0f, 0.0f);
		Slip.Mark->SetHorizontalAlignment(HAlign_Center);
		Slip.Mark->SetVerticalAlignment(VAlign_Center);
		Slip.Mark->SetContent(Lines);
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Size->SetWidthOverride(124.0f * S);
		Size->SetHeightOverride(108.0f * S);
		Size->SetContent(Slip.Mark);
		Slip.Root = PaperStyle::Sheet(WidgetTree, Size, FMargin(0.0f));
		Slip.Root->SetRenderTransformAngle(Angles[Index % UE_ARRAY_COUNT(Angles)]);
		Slip.Root->SetVisibility(ESlateVisibility::Collapsed);
		if (UHorizontalBoxSlot* SlipSlot = Row->AddChildToHorizontalBox(Slip.Root))
		{
			// The shadows overlap, so the papers end up 14 apart.
			SlipSlot->SetPadding(FMargin(Index == 0 ? 0.0f : -26.0f, 0.0f, 0.0f, 0.0f));
		}
	}
	AddPaper(Root, Column, FVector2D(1.0, 1.0), FVector2D(48.0, 44.0), 0.0f);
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
	if (UHorizontalBoxSlot* BrandSlot = Header->AddChildToHorizontalBox(MakeText(LOCTEXT("LabelBrand", "이상한 택배 · 새벽 배송"), 19, FadedInk)))
	{
		BrandSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	LabelNumber = MakeText(FText::GetEmpty(), 19, FadedInk);
	Header->AddChildToHorizontalBox(LabelNumber);
	Lines->AddChildToVerticalBox(Header);
	if (UVerticalBoxSlot* RuleSlot = Lines->AddChildToVerticalBox(MakeLine(Black, 3.0f)))
	{
		RuleSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 8.0f));
	}
	LabelRecipient = MakeText(FText::GetEmpty(), 48, Black, true);
	Lines->AddChildToVerticalBox(LabelRecipient);
	LabelAddress = MakeText(FText::GetEmpty(), 38, Black, true);
	Lines->AddChildToVerticalBox(LabelAddress);
	LabelStatus = MakeText(FText::GetEmpty(), 21, FadedInk);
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
	UBorder* LabelShadow = PaperStyle::BrushBox(WidgetTree, PaperStyle::ShadowBrush(), PaperStyle::ShadowPadding());
	LabelShadow->SetContent(Width);
	LabelOverlay->AddChildToOverlay(LabelShadow);
	Sticker = MakeOutlineBox(StickerRed, FLinearColor::White, 3.0f, 0.0f);
	Sticker->SetPadding(FMargin(16.0f, 10.0f));
	StickerText = MakeText(FText::GetEmpty(), 27, FLinearColor::White, true);
	Sticker->SetContent(StickerText);
	Sticker->SetRenderTransformAngle(-8.0f);
	Sticker->SetRenderTranslation(FVector2D(10.0f, -54.0f));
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
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(560.0f * BuiltTextScale);
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Width->SetContent(Lines);
	UTextBlock* Title = MakeText(LOCTEXT("ReceiptTitle", "배송 영수증"), 36, Ink, true);
	Title->SetJustification(ETextJustify::Center);
	Lines->AddChildToVerticalBox(Title);
	if (UVerticalBoxSlot* DashSlot = Lines->AddChildToVerticalBox(MakeDashed(WidgetTree, Dash, FMath::FloorToInt32(560.0f * BuiltTextScale / 15.0f))))
	{
		DashSlot->SetPadding(FMargin(0.0f, 10.0f));
	}
	ReceiptVerdict = MakeText(FText::GetEmpty(), 42, Ink, true);
	ReceiptVerdict->SetJustification(ETextJustify::Center);
	ReceiptVerdict->SetAutoWrapText(true);
	if (UVerticalBoxSlot* VerdictSlot = Lines->AddChildToVerticalBox(ReceiptVerdict))
	{
		VerdictSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}
	ReceiptResult = MakeText(FText::GetEmpty(), 27, Ink);
	ReceiptResult->SetAutoWrapText(true);
	Lines->AddChildToVerticalBox(ReceiptResult);
	if (UVerticalBoxSlot* DashSlot = Lines->AddChildToVerticalBox(MakeDashed(WidgetTree, Dash, FMath::FloorToInt32(560.0f * BuiltTextScale / 15.0f))))
	{
		DashSlot->SetPadding(FMargin(0.0f, 10.0f));
	}
	ReceiptVote = MakeText(FText::GetEmpty(), 21, FadedInk);
	ReceiptVote->SetAutoWrapText(true);
	Lines->AddChildToVerticalBox(ReceiptVote);
	ReceiptEnter = MakeText(LOCTEXT("ReceiptEnter", "[Enter] 창고 복귀 찬성"), 27, Ink, true);
	if (UVerticalBoxSlot* EnterSlot = Lines->AddChildToVerticalBox(ReceiptEnter))
	{
		EnterSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}

	UWidget* ReceiptWithShadow = PaperStyle::Sheet(WidgetTree, Width, FMargin(44.0f, 26.0f, 44.0f, 32.0f));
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
	if (UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget))
	{
		if (!FMath::IsNearlyEqual(BuiltTextScale, PaperStyle::TextScale()))
		{
			// 글씨 크기 was changed in the settings.
			Root->ClearChildren();
			BuildParts(Root);
		}
		// Settings, pause, journal and shop fill the screen with their own title: the slips would lie under it.
		const AWeirdPackagePlayerController* Controller = GetOwningPlayer<AWeirdPackagePlayerController>();
		// (Hidden, not see-through: box outlines ignore the render opacity.)
		const ESlateVisibility Wanted = Controller && Controller->IsFullScreenMenuOpen() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible;
		if (Root->GetVisibility() != Wanted)
		{
			Root->SetVisibility(Wanted);
		}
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
	const auto SetCheck = [](UTextBlock* Check, bool bDone)
	{
		const ESlateVisibility Wanted = bDone ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (Check->GetVisibility() != Wanted)
		{
			Check->SetVisibility(Wanted);
		}
	};
	SetCheck(RequiredCheck, RequiredTotal > 0 && RequiredDone >= RequiredTotal);
	SetCheck(OptionalCheck, OptionalTotal > 0 && OptionalDone >= OptionalTotal);

	FNumberFormattingOptions OneDecimal;
	OneDecimal.SetMinimumFractionalDigits(1);
	OneDecimal.SetMaximumFractionalDigits(1);
	const float Delta = GameState->RoundRatingDelta;
	const FText DeltaNumber = FText::AsNumber(FMath::Abs(Delta), &OneDecimal);
	SetTextIfChanged(PendingText, Delta > 0.0f
		? FText::Format(LOCTEXT("PendingPlus", "대기 평점 +{0}"), DeltaNumber)
		: Delta < 0.0f
			? FText::Format(LOCTEXT("PendingMinus", "대기 평점 -{0}"), DeltaNumber)
			: FText::GetEmpty());
	PendingText->SetVisibility(FMath::IsNearlyZero(Delta) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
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
	SetBar(HealthFill, HealthRest, Health->bIsDowned ? 0.0f : Share);
	const ESlateVisibility DownedVisibility = Health->bIsDowned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (DownedText->GetVisibility() != DownedVisibility)
	{
		DownedText->SetVisibility(DownedVisibility);
	}

	if (const UCourierStatsComponent* Stats = Courier->StatsComponent.Get())
	{
		const float MaxStamina = Stats->GetMaxStamina();
		const float StaminaShare = MaxStamina > 0.0f ? FMath::Clamp(Stats->Stamina / MaxStamina, 0.0f, 1.0f) : 0.0f;
		SetBar(StaminaFill, StaminaRest, StaminaShare);

		const TArray<EShopItemEffect>& Order = UCourierStatsComponent::GetToolOrder();
		bool bAnyTool = false;
		for (int32 Index = 0; Index < Tools.Num(); ++Index)
		{
			const bool bKit = Index >= Order.Num();
			const int32 Count = bKit ? Stats->Upgrades.HealKits : Stats->GetToolCount(Order[Index]);
			const bool bSelected = !bKit && Stats->SelectedToolSlot == Index;
			bAnyTool |= !bKit && Count > 0;
			FPaperToolSlip& Slip = Tools[Index];
			const ESlateVisibility Wanted = Count > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
			if (Slip.Root->GetVisibility() != Wanted)
			{
				Slip.Root->SetVisibility(Wanted);
			}
			const FName KeyId = bKit ? FName(TEXT("HealKit")) : Index == 0 ? FName(TEXT("ToolSlot1")) : FName(TEXT("ToolSlot2"));
			// Already the player's own key, so it must not go through the key label replacement again.
			const FText KeyText = FText::Format(LOCTEXT("ToolKey", "[{0}]"), WPKeyBindings::KeyLabel(WPKeyBindings::GetKey(KeyId)));
			if (!Slip.Key->GetText().EqualTo(KeyText))
			{
				Slip.Key->SetText(KeyText);
			}
			SetTextIfChanged(Slip.Name, bKit ? LOCTEXT("ToolKit", "회복")
				: Order[Index] == EShopItemEffect::Cushion ? LOCTEXT("ToolCushion", "완충재") : LOCTEXT("ToolTape", "테이프"));
			SetTextIfChanged(Slip.Count, FText::Format(LOCTEXT("ToolCount", "× {0}"), Count));
			// The chosen tool: red frame and name, pulled up a little.
			// (The brush colour does not tint an outline, so the brush itself is swapped.)
			if (Slip.bMarked != bSelected)
			{
				Slip.bMarked = bSelected;
				Slip.Mark->SetBrush(OutlineBrush(PaperHUD::Clear, bSelected ? PaperStyle::DeepRed : PaperHUD::Clear, 5.0f, 0.0f));
			}
			Slip.Name->SetColorAndOpacity(FSlateColor(bSelected ? PaperStyle::DeepRed : PaperHUD::Ink));
			Slip.Root->SetRenderTranslation(FVector2D(0.0, bSelected ? -8.0 : 0.0));
		}
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const bool bShowMessage = Now - Stats->LastToolMessageTime < 2.5 && !Stats->LastToolMessage.IsEmpty();
		const bool bShowHint = bAnyTool && Courier->GetHeldPackage() != nullptr;
		if (bShowMessage || bShowHint)
		{
			SetTextIfChanged(ToolNotice, bShowMessage ? Stats->LastToolMessage : LOCTEXT("ToolHint", "[G] 들고 있는 상자에 쓰기"));
			ToolNotice->SetColorAndOpacity(FSlateColor(bShowMessage && !Stats->bLastToolMessageGood ? PaperStyle::DeepRed : PaperHUD::SoftNotice));
		}
		const ESlateVisibility NoticeWanted = bShowMessage || bShowHint ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (ToolNoticeRoot->GetVisibility() != NoticeWanted)
		{
			ToolNoticeRoot->SetVisibility(NoticeWanted);
		}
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
