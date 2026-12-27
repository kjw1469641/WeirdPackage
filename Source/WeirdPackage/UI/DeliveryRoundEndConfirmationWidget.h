// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeliveryRoundEndConfirmationWidget.generated.h"

class UButton;

/**
 * Modal local UI shown when a player enters the return point at the end of a delivery schedule. Used without a widget
 * blueprint it builds a paper slip in the clipboard look ("오늘 배송 마감할까요?", 마감 / 아직).
 */
UCLASS()
class WEIRDPACKAGE_API UDeliveryRoundEndConfirmationWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void OpenConfirmation();
	void CloseConfirmation();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BTN_Confirm;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BTN_Cancel;

	UFUNCTION()
	void HandleConfirmClicked();

	UFUNCTION()
	void HandleCancelClicked();

private:
	void BuildTree(class UOverlay* Root);
	void BindButtons();

	/** Root of the code-built slip; null when a widget blueprint is used. */
	UPROPERTY(Transient)
	TObjectPtr<class UOverlay> CodeRoot;
	/** Text scale the slip was built with. */
	float BuiltTextScale = 1.0f;
};
