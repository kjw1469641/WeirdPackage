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
#include "Engine/Font.h"

/**
 * Pieces of the paper UI (HUD, menu, journal) for widgets built in code: colours, paper, outlined boxes, shadows,
 * rules and texts in the project fonts. Sizes are in 1080p UI units.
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
}
