// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeliveryRoundEndConfirmationWidget.generated.h"

class UButton;

/** Modal local UI shown when a player enters the return point at the end of a delivery schedule. */
UCLASS(Abstract)
class WEIRDPACKAGE_API UDeliveryRoundEndConfirmationWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void OpenConfirmation();
	void CloseConfirmation();

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BTN_Confirm;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BTN_Cancel;

	UFUNCTION()
	void HandleConfirmClicked();

	UFUNCTION()
	void HandleCancelClicked();
};
