// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryRoundEndConfirmationWidget.h"

#include "Components/Button.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"

void UDeliveryRoundEndConfirmationWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (BTN_Confirm)
	{
		BTN_Confirm->OnClicked.AddDynamic(this, &UDeliveryRoundEndConfirmationWidget::HandleConfirmClicked);
	}
	if (BTN_Cancel)
	{
		BTN_Cancel->OnClicked.AddDynamic(this, &UDeliveryRoundEndConfirmationWidget::HandleCancelClicked);
	}
}

void UDeliveryRoundEndConfirmationWidget::OpenConfirmation()
{
	SetVisibility(ESlateVisibility::Visible);
}

void UDeliveryRoundEndConfirmationWidget::CloseConfirmation()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDeliveryRoundEndConfirmationWidget::HandleConfirmClicked()
{
	if (AWeirdPackagePlayerController* DeliveryController = GetOwningPlayer<AWeirdPackagePlayerController>())
	{
		DeliveryController->ConfirmRoundEnd();
	}
}

void UDeliveryRoundEndConfirmationWidget::HandleCancelClicked()
{
	if (AWeirdPackagePlayerController* DeliveryController = GetOwningPlayer<AWeirdPackagePlayerController>())
	{
		DeliveryController->CancelRoundEndConfirmation();
	}
}
