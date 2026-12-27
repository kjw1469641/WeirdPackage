// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InteractionPromptWidget.generated.h"

class UFont;
class UTextBlock;

/**
 * Base class for the one local world-space prompt displayed above an interactable target.
 * Used as is (no widget blueprint), it builds a strip of yellow tape with the prompt on it (paper HUD, 2026-11-26).
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API UInteractionPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetPromptText(const FText& NewPromptText);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Optional named TextBlock in the widget Blueprint. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_PromptText;

private:
	FText PendingPromptText;
	bool bCodeBuilt = false;
};
