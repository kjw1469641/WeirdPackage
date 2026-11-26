// Copyright Epic Games, Inc. All Rights Reserved.

#include "InteractionPromptWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"

void UInteractionPromptWidget::SetPromptText(const FText& NewPromptText)
{
	PendingPromptText = NewPromptText;
	if (TXT_PromptText)
	{
		TXT_PromptText->SetText(NewPromptText);
	}
}

TSharedRef<SWidget> UInteractionPromptWidget::RebuildWidget()
{
	// No widget blueprint tree: build the yellow tape of the paper HUD.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Tape = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Tape"));
		Tape->SetBrushColor(FLinearColor::FromSRGBColor(FColor(255, 214, 90, 235)));
		Tape->SetPadding(FMargin(22.0f, 7.0f));
		Tape->SetRenderTransformAngle(-1.0f);
		WidgetTree->RootWidget = Tape;

		TXT_PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TXT_PromptText"));
		FSlateFontInfo Font = TXT_PromptText->GetFont();
		if (UFont* LoadedFont = TapeFont.LoadSynchronous())
		{
			Font = FSlateFontInfo(LoadedFont, 22, TEXT("Bold"));
		}
		else
		{
			Font.Size = 22;
			Font.TypefaceFontName = TEXT("Bold");
		}
		TXT_PromptText->SetFont(Font);
		TXT_PromptText->SetColorAndOpacity(FSlateColor(FLinearColor::FromSRGBColor(FColor(43, 38, 32))));
		TXT_PromptText->SetText(PendingPromptText);
		Tape->SetContent(TXT_PromptText);
	}
	return Super::RebuildWidget();
}
