// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Font.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"

/**
 * Pieces of the paper UI (HUD, menu, journal) for widgets built in code: colours, paper, outlined boxes, shadows,
 * rules and texts in the project fonts. Sizes are in 1080p UI units.
 *
 * Look since 2026-12-27 (진우 picked B "큰 제목만"): menus have no board, only a big cream title and rows on a dark
 * fade; the row in use lies on a paper strip. Lists and forms lie on one paper sheet. The pictures (paper, soft shadow,
 * fade, stamp ring) are in /Game/UI/Paper. Text made with ScaledText / ScaledFont follows the 글씨 크기 setting.
 */
namespace PaperStyle
{
	inline const FLinearColor Board = FLinearColor::FromSRGBColor(FColor(138, 106, 69));
	inline const FLinearColor Metal = FLinearColor::FromSRGBColor(FColor(176, 182, 187));
	inline const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	inline const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(43, 38, 32));
	inline const FLinearColor FadedInk = FLinearColor::FromSRGBColor(FColor(107, 97, 83));
	inline const FLinearColor Dash = FLinearColor::FromSRGBColor(FColor(138, 127, 108));
	inline const FLinearColor Rule = FLinearColor::FromSRGBColor(FColor(216, 204, 176));
	inline const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(200, 53, 44));
	inline const FLinearColor Blue = FLinearColor::FromSRGBColor(FColor(47, 90, 168));
	inline const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(61, 122, 58));
	inline const FLinearColor Grey = FLinearColor::FromSRGBColor(FColor(138, 127, 108));
	inline const FLinearColor Shadow = FLinearColor(0.0f, 0.0f, 0.0f, 0.32f);

	inline UFont* BodyFont()
	{
		return LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR"));
	}

	inline UFont* PenFont()
	{
		return LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_NanumPenScript.F_NanumPenScript"));
	}

	inline UTextBlock* Text(UWidgetTree* Tree, const FText& Value, int32 Size, const FLinearColor& Color, bool bBold = false, bool bPen = false)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = Block->GetFont();
		if (UFont* FontObject = bPen ? PenFont() : BodyFont())
		{
			Font = FSlateFontInfo(FontObject, Size, bBold && !bPen ? TEXT("Bold") : TEXT("Regular"));
		}
		else
		{
			Font.Size = Size;
		}
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetText(Value);
		return Block;
	}

	inline UBorder* Flat(UWidgetTree* Tree, const FLinearColor& Fill, const FMargin& Inner = FMargin(0.0f))
	{
		UBorder* Box = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Box->SetBrushColor(Fill);
		Box->SetPadding(Inner);
		return Box;
	}

	/** Rounded (or square, Radius 0) box with an optional outline. BrushColor tints it all. */
	inline UBorder* Outlined(UWidgetTree* Tree, const FLinearColor& Fill, float Radius, const FLinearColor& Outline, float OutlineWidth)
	{
		UBorder* Box = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), OutlineWidth);
		Box->SetBrush(Brush);
		return Box;
	}

	inline UWidget* WithShadow(UWidgetTree* Tree, UWidget* Content, float Offset)
	{
		UBorder* ShadowBox = Flat(Tree, Shadow, FMargin(0.0f, 0.0f, Offset, Offset * 1.2f));
		ShadowBox->SetContent(Content);
		return ShadowBox;
	}

	inline UWidget* HLine(UWidgetTree* Tree, const FLinearColor& Color, float Thickness)
	{
		USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Size->SetHeightOverride(Thickness);
		Size->SetContent(Flat(Tree, Color));
		return Size;
	}

	inline UWidget* Dashes(UWidgetTree* Tree, const FLinearColor& Color, int32 Count)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 Index = 0; Index < Count; ++Index)
		{
			USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Size->SetWidthOverride(10.0f);
			Size->SetHeightOverride(3.0f);
			Size->SetContent(Flat(Tree, Color));
			if (UHorizontalBoxSlot* DashSlot = Row->AddChildToHorizontalBox(Size))
			{
				DashSlot->SetPadding(FMargin(0.0f, 0.0f, 7.0f, 0.0f));
			}
		}
		return Row;
	}

	/** A button that draws nothing itself; the content (a coloured box with text) is the face. */
	inline UButton* PlainButton(UWidgetTree* Tree, UWidget* Content, FName Name = NAME_None)
	{
		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		FButtonStyle Style;
		FSlateBrush NoDraw;
		NoDraw.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.SetNormal(NoDraw);
		Style.SetHovered(NoDraw);
		Style.SetPressed(NoDraw);
		Style.SetDisabled(NoDraw);
		Style.SetNormalPadding(FMargin(0.0f));
		Style.SetPressedPadding(FMargin(0.0f));
		Button->SetStyle(Style);
		if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Button->SetContent(Content)))
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Fill);
			ContentSlot->SetVerticalAlignment(VAlign_Fill);
			ContentSlot->SetPadding(FMargin(0.0f));
		}
		return Button;
	}

	// ---- B look (2026-12-27); the functions are in PaperWidgetStyle.cpp ----

	inline const FLinearColor Cream = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	inline const FLinearColor SoftInk = FLinearColor::FromSRGBColor(FColor(92, 83, 70));
	inline const FLinearColor DeepRed = FLinearColor::FromSRGBColor(FColor(185, 47, 38));
	inline const FLinearColor BarBlue = FLinearColor::FromSRGBColor(FColor(56, 97, 140));
	inline const FLinearColor SheetRule = FLinearColor::FromSRGBColor(FColor(211, 196, 157));

	/** 글씨 크기 choices: 0 보통, 1 크게, 2 아주 크게. */
	inline constexpr float TextSizeScales[] = {1.0f, 1.2f, 1.4f};
	/** Scale of the saved 글씨 크기 setting ("-WPTextSize=N" overrides it for pictures). */
	float TextScale();
	/** Smallest text on any of these screens, in 1080p pixels before the text scale (진우: "작은 글씨 키우기"). */
	inline constexpr int32 SmallestText = 24;
	inline int32 FontSize(int32 Size) { return FMath::RoundToInt32(FMath::Max(Size, SmallestText) * TextScale()); }
	/** Project font this many 1080p pixels high (Slate itself counts in points: 1 pt = 1.33 px). No text scale. */
	FSlateFontInfo RawFont(int32 Size, bool bBold = false, bool bPen = false);
	/** Project font in the player's text size. */
	inline FSlateFontInfo ScaledFont(int32 Size, bool bBold = false, bool bPen = false) { return RawFont(FontSize(Size), bBold, bPen); }

	const FSlateBrush* PaperBrush();
	const FSlateBrush* ShadowBrush();
	/** Darkness from the left edge, gone at about two thirds of the width. */
	const FSlateBrush* FadeBrush();
	/** Even darkness behind settings, journal and shop. */
	const FSlateBrush* NightBrush();
	const FSlateBrush* StampRingBrush();
	/** Room the soft shadow takes round a sheet: subtract it when placing a sheet at an exact spot. */
	inline FMargin ShadowPadding() { return FMargin(14.0f, 10.0f, 26.0f, 34.0f); }

	// UMG pieces
	UTextBlock* ScaledText(UWidgetTree* Tree, const FText& Value, int32 Size, const FLinearColor& Color, bool bBold = false, bool bPen = false);
	UBorder* BrushBox(UWidgetTree* Tree, const FSlateBrush* Brush, const FMargin& Inner = FMargin(0.0f));
	/** Content on paper with a soft shadow. */
	UWidget* Sheet(UWidgetTree* Tree, UWidget* Content, const FMargin& Inner);
	/** Red ink ring with handwriting in it (the text block is made by the caller, so it can change). */
	UWidget* Stamp(UWidgetTree* Tree, UTextBlock* Writing, float Size, float Angle);
	/** One menu row: cream text, or red text on a paper strip once marked (MarkRow). */
	UButton* MenuRow(UWidgetTree* Tree, const FText& Label, int32 Size, TObjectPtr<UTextBlock>& OutText, TObjectPtr<UWidget>& OutStrip);
	void MarkRow(UButton* Button, UTextBlock* RowText, UWidget* Strip, bool bMarked, bool bHovered);

	// Slate pieces
	const FButtonStyle& BareButton();
	/** Outlined paper button that reddens under the mouse. */
	const FButtonStyle& InkButton();
	const FSliderStyle& InkSlider();
	FEditableTextBoxStyle InkTextBox(int32 Size);
	TSharedRef<SWidget> SlateSheet(TSharedRef<SWidget> Content, const FMargin& Inner);
	/** Same row as MenuRow. IsMarked gets whether the mouse is on the row. */
	TSharedRef<SWidget> SlateMenuRow(const FText& Label, int32 Size, TFunction<bool(bool)> IsMarked, TFunction<void()> OnClick, const FText& Note = FText::GetEmpty());
	/** 0 red (the main action), 1 paper, 2 outline only (on the dark). */
	TSharedRef<SWidget> SlateFaceButton(const FText& Label, int32 Face, TFunction<void()> OnClick);
	/** Full-screen page: dark background, big title and rows on the left, Page on a paper sheet on the right, Footer under it. */
	TSharedRef<SWidget> SlateScreen(const FText& Title, TAttribute<FText> Sub, TSharedRef<SWidget> Rows, TSharedRef<SWidget> Page, TSharedRef<SWidget> Footer, float SheetHeight);
}
