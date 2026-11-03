// Copyright Epic Games, Inc. All Rights Reserved.

#include "InteractionPromptWidget.h"

#include "Components/TextBlock.h"

void UInteractionPromptWidget::SetPromptText(const FText& NewPromptText)
{
	if (TXT_PromptText)
	{
		TXT_PromptText->SetText(NewPromptText);
	}
}
