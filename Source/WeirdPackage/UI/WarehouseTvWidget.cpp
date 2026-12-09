// Copyright Epic Games, Inc. All Rights Reserved.

#include "WarehouseTvWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"

namespace TvLook
{
	const FLinearColor Cream = FLinearColor::FromSRGBColor(FColor(255, 246, 200));
	const FLinearColor Sky = FLinearColor::FromSRGBColor(FColor(159, 208, 255));
	const FLinearColor Yellow = FLinearColor::FromSRGBColor(FColor(255, 207, 58));
	const FLinearColor White = FLinearColor::FromSRGBColor(FColor(240, 244, 255));
}

TSharedRef<SWidget> UWarehouseTvWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UTextBlock* UWarehouseTvWidget::MakeText(int32 Size, const FLinearColor& Color, bool bBold, bool bPen)
{
	UTextBlock* Block = PaperStyle::Text(WidgetTree, FText::GetEmpty(), Size, Color, bBold, bPen);
	// VHS colour fringe: a magenta shadow to the right.
	Block->SetShadowOffset(FVector2D(3.0f, 0.0f));
	Block->SetShadowColorAndOpacity(FLinearColor(1.0f, 0.2f, 0.4f, 0.55f));
	return Block;
}

void UWarehouseTvWidget::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// Full-screen picture: the slide (training tape) or the plain tape background (briefing).
	SlideImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Slide"));
	SlideImage->SetColorAndOpacity(FLinearColor(0.02f, 0.03f, 0.06f, 1.0f));
	if (UOverlaySlot* SlideSlot = Root->AddChildToOverlay(SlideImage))
	{
		SlideSlot->SetHorizontalAlignment(HAlign_Fill);
		SlideSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Briefing: 상자 반장 on the left, the notes on the right (hidden on the training tape).
	BriefingPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Briefing"));
	BriefingPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* PanelSlot = Root->AddChildToOverlay(BriefingPanel))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Fill);
		PanelSlot->SetVerticalAlignment(VAlign_Fill);
		// Bottom: room for a two-line subtitle (name line + 64 px text, 2026-12-08).
		PanelSlot->SetPadding(FMargin(110.0f, 130.0f, 110.0f, 330.0f));
	}
	BriefingHeading = MakeText(68, TvLook::Cream, true);
	BriefingHeading->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* HeadingSlot = BriefingPanel->AddChildToVerticalBox(BriefingHeading))
	{
		HeadingSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 30.0f));
	}
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = BriefingPanel->AddChildToVerticalBox(Row))
	{
		RowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	USizeBox* ChiefSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ChiefSize->SetWidthOverride(420.0f);
	ChiefSize->SetHeightOverride(420.0f);
	ChiefImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Chief"));
	ChiefSize->SetContent(ChiefImage);
	if (UHorizontalBoxSlot* ChiefSlot = Row->AddChildToHorizontalBox(ChiefSize))
	{
		ChiefSlot->SetVerticalAlignment(VAlign_Top);
		ChiefSlot->SetPadding(FMargin(0.0f, 0.0f, 60.0f, 0.0f));
	}
	UBorder* NotesFrame = PaperStyle::Outlined(WidgetTree, FLinearColor(0.16f, 0.24f, 0.32f, 0.85f), 0.0f, TvLook::Cream, 8.0f);
	NotesFrame->SetPadding(FMargin(48.0f, 30.0f));
	// A long briefing (many weird packages, a long shop line) shrinks to fit instead of being cut off (2026-12-02).
	// The text wraps at the frame's inner width (1920 - 2x110 margin - 420 chief - 60 gap - 2x48 padding).
	NotesFrame->SetClipping(EWidgetClipping::ClipToBounds);
	NotesFrame->SetHorizontalAlignment(HAlign_Left);
	NotesFrame->SetVerticalAlignment(VAlign_Top);
	UScaleBox* NotesFit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	NotesFit->SetStretch(EStretch::ScaleToFit);
	NotesFit->SetStretchDirection(EStretchDirection::DownOnly);
	BriefingNotes = MakeText(36, TvLook::White, false);
	BriefingNotes->SetAutoWrapText(false);
	BriefingNotes->SetWrapTextAt(1120.0f);
	if (UScaleBoxSlot* FitSlot = Cast<UScaleBoxSlot>(NotesFit->AddChild(BriefingNotes)))
	{
		// Shrunk notes stay at the top left of the frame (not floating in its middle).
		FitSlot->SetHorizontalAlignment(HAlign_Left);
		FitSlot->SetVerticalAlignment(VAlign_Top);
	}
	NotesFrame->SetContent(NotesFit);
	if (UHorizontalBoxSlot* NotesSlot = Row->AddChildToHorizontalBox(NotesFrame))
	{
		NotesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NotesSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// On-screen display: the corners of a playing tape.
	OsdLeft = MakeText(52, TvLook::White, true);
	if (UOverlaySlot* LeftSlot = Root->AddChildToOverlay(OsdLeft))
	{
		LeftSlot->SetHorizontalAlignment(HAlign_Left);
		LeftSlot->SetVerticalAlignment(VAlign_Top);
		LeftSlot->SetPadding(FMargin(70.0f, 36.0f, 0.0f, 0.0f));
	}
	OsdRight = MakeText(46, TvLook::White, true);
	if (UOverlaySlot* RightSlot = Root->AddChildToOverlay(OsdRight))
	{
		RightSlot->SetHorizontalAlignment(HAlign_Right);
		RightSlot->SetVerticalAlignment(VAlign_Top);
		RightSlot->SetPadding(FMargin(0.0f, 40.0f, 70.0f, 0.0f));
	}

	// Subtitle: dark box with a yellow bar on the left, "상자 반장:" in yellow, then the typed line.
	SubtitleBox = PaperStyle::Flat(WidgetTree, FLinearColor(0.0f, 0.0f, 0.0f, 0.74f), FMargin(0.0f));
	UHorizontalBox* SubtitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	SubtitleBox->SetContent(SubtitleRow);
	USizeBox* Bar = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Bar->SetWidthOverride(14.0f);
	Bar->SetContent(PaperStyle::Flat(WidgetTree, TvLook::Yellow));
	if (UHorizontalBoxSlot* BarSlot = SubtitleRow->AddChildToHorizontalBox(Bar))
	{
		BarSlot->SetVerticalAlignment(VAlign_Fill);
	}
	// "상자 반장" on its own line above the subtitle, so the line gets the whole width (2026-12-08: the subtitle got
	// bigger to read from across the warehouse and wrapped into four lines beside the name).
	UVerticalBox* SubtitleColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* ColumnSlot = SubtitleRow->AddChildToHorizontalBox(SubtitleColumn))
	{
		ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ColumnSlot->SetPadding(FMargin(40.0f, 16.0f, 40.0f, 22.0f));
	}
	SubtitleSpeaker = MakeText(38, TvLook::Yellow, true);
	SubtitleColumn->AddChildToVerticalBox(SubtitleSpeaker);
	SubtitleText = MakeText(48, FLinearColor::White, false);
	SubtitleText->SetAutoWrapText(true);
	SubtitleColumn->AddChildToVerticalBox(SubtitleText);
	if (UOverlaySlot* BoxSlot = Root->AddChildToOverlay(SubtitleBox))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Fill);
		BoxSlot->SetVerticalAlignment(VAlign_Bottom);
		BoxSlot->SetPadding(FMargin(60.0f, 0.0f, 60.0f, 40.0f));
	}
	SubtitleBox->SetVisibility(ESlateVisibility::Collapsed);
}

void UWarehouseTvWidget::ShowSlide(UTexture2D* Slide)
{
	// The world widget builds its tree when first drawn; build it now so the first page is not lost.
	if (!SlideImage)
	{
		TakeWidget();
	}
	if (!SlideImage)
	{
		return;
	}
	BriefingPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (Slide)
	{
		SlideImage->SetBrushFromTexture(Slide);
		SlideImage->SetColorAndOpacity(FLinearColor::White);
	}
}

void UWarehouseTvWidget::ShowBriefing(UTexture2D* Background, UTexture2D* Chief, const FText& Heading, const FText& Notes)
{
	// The world widget builds its tree when first drawn; build it now so the first page is not lost.
	if (!SlideImage)
	{
		TakeWidget();
	}
	if (!SlideImage)
	{
		return;
	}
	if (Background)
	{
		SlideImage->SetBrushFromTexture(Background);
		SlideImage->SetColorAndOpacity(FLinearColor::White);
	}
	if (Chief)
	{
		ChiefImage->SetBrushFromTexture(Chief);
	}
	BriefingHeading->SetText(Heading);
	BriefingNotes->SetText(Notes);
	BriefingPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UWarehouseTvWidget::SetOsd(const FText& Left, const FLinearColor& LeftColor, const FText& Right)
{
	// The world widget builds its tree when first drawn; build it now so the first page is not lost.
	if (!SlideImage)
	{
		TakeWidget();
	}
	if (!OsdLeft)
	{
		return;
	}
	OsdLeft->SetText(Left);
	OsdLeft->SetColorAndOpacity(FSlateColor(LeftColor));
	OsdRight->SetText(Right);
}

void UWarehouseTvWidget::SetSubtitle(const FText& Speaker, const FText& Typed)
{
	// The world widget builds its tree when first drawn; build it now so the first page is not lost.
	if (!SlideImage)
	{
		TakeWidget();
	}
	if (!SubtitleBox)
	{
		return;
	}
	SubtitleSpeaker->SetText(Speaker);
	SubtitleText->SetText(Typed);
	SubtitleBox->SetVisibility(Typed.IsEmpty() && Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UWarehouseTvWidget::SetSubtitleSize(int32 Size)
{
	if (!SlideImage)
	{
		TakeWidget();
	}
	// The name a size smaller than the line.
	const TPair<UTextBlock*, int32> Sizes[] = { { SubtitleSpeaker.Get(), FMath::RoundToInt(Size * 0.8f) }, { SubtitleText.Get(), Size } };
	for (const TPair<UTextBlock*, int32>& Entry : Sizes)
	{
		if (Entry.Key)
		{
			FSlateFontInfo Font = Entry.Key->GetFont();
			Font.Size = Entry.Value;
			Entry.Key->SetFont(Font);
		}
	}
}
