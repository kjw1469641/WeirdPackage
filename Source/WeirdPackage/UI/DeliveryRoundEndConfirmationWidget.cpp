// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryRoundEndConfirmationWidget.h"

#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"

#define LOCTEXT_NAMESPACE "RoundEndConfirmation"

TSharedRef<SWidget> UDeliveryRoundEndConfirmationWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		using namespace PaperStyle;
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		// The controller focuses this widget in UI-only mode while it is open.
		SetIsFocusable(true);
		if (UOverlaySlot* DimSlot = Root->AddChildToOverlay(Flat(WidgetTree, FLinearColor(0.0f, 0.0f, 0.0f, 0.35f))))
		{
			DimSlot->SetHorizontalAlignment(HAlign_Fill);
			DimSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Lines->AddChildToVerticalBox(Text(WidgetTree, LOCTEXT("Title", "오늘 배송 마감할까요?"), 42, Ink, true));
		if (UVerticalBoxSlot* NoteSlot = Lines->AddChildToVerticalBox(Text(WidgetTree,
			LOCTEXT("Note", "못 다 한 필수 택배는 개당 평점 -2입니다."), 22, FadedInk)))
		{
			NoteSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 26.0f));
		}
		UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder* ConfirmFace = Flat(WidgetTree, Red, FMargin(34.0f, 12.0f));
		ConfirmFace->SetContent(Text(WidgetTree, LOCTEXT("Confirm", "마감"), 28, FLinearColor::White, true));
		BTN_Confirm = PlainButton(WidgetTree, ConfirmFace, TEXT("BTN_Confirm"));
		UBorder* CancelFace = Flat(WidgetTree, Rule, FMargin(34.0f, 12.0f));
		CancelFace->SetContent(Text(WidgetTree, LOCTEXT("Cancel", "아직"), 28, Ink, true));
		BTN_Cancel = PlainButton(WidgetTree, CancelFace, TEXT("BTN_Cancel"));
		if (UHorizontalBoxSlot* ConfirmSlot = Buttons->AddChildToHorizontalBox(BTN_Confirm))
		{
			ConfirmSlot->SetPadding(FMargin(0.0f, 0.0f, 20.0f, 0.0f));
		}
		Buttons->AddChildToHorizontalBox(BTN_Cancel);
		Lines->AddChildToVerticalBox(Buttons);

		UBorder* Slip = Flat(WidgetTree, Paper, FMargin(51.0f, 42.0f, 51.0f, 42.0f));
		Slip->SetContent(Lines);
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(780.0f);
		Width->SetContent(Slip);

		// Red "마감" stamp over the slip's top right corner.
		UOverlay* SlipOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		SlipOverlay->AddChildToOverlay(WithShadow(WidgetTree, Width, 12.0f));
		USizeBox* StampSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		StampSize->SetWidthOverride(144.0f);
		StampSize->SetHeightOverride(144.0f);
		UBorder* Stamp = Outlined(WidgetTree, FLinearColor(0, 0, 0, 0), 72.0f, Red, 5.0f);
		Stamp->SetHorizontalAlignment(HAlign_Center);
		Stamp->SetVerticalAlignment(VAlign_Center);
		Stamp->SetContent(Text(WidgetTree, LOCTEXT("Stamp", "마감"), 52, Red, false, true));
		StampSize->SetContent(Stamp);
		StampSize->SetRenderTransformAngle(12.0f);
		StampSize->SetRenderOpacity(0.85f);
		StampSize->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UOverlaySlot* StampSlot = SlipOverlay->AddChildToOverlay(StampSize))
		{
			StampSlot->SetHorizontalAlignment(HAlign_Right);
			StampSlot->SetVerticalAlignment(VAlign_Top);
			StampSlot->SetPadding(FMargin(0.0f, 24.0f, 36.0f, 0.0f));
		}
		SlipOverlay->SetRenderTransformAngle(-1.0f);
		if (UOverlaySlot* SlipSlot = Root->AddChildToOverlay(SlipOverlay))
		{
			SlipSlot->SetHorizontalAlignment(HAlign_Center);
			SlipSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	return Super::RebuildWidget();
}

#undef LOCTEXT_NAMESPACE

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
