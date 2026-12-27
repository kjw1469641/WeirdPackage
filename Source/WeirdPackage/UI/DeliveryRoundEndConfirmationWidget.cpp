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
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		// The controller focuses this widget in UI-only mode while it is open.
		SetIsFocusable(true);
		BuildTree(Root);
	}
	return Super::RebuildWidget();
}

void UDeliveryRoundEndConfirmationWidget::BuildTree(UOverlay* Root)
{
	{
		using namespace PaperStyle;
		CodeRoot = Root;
		BuiltTextScale = TextScale();
		Root->ClearChildren();
		if (UOverlaySlot* DimSlot = Root->AddChildToOverlay(Flat(WidgetTree, FLinearColor(0.0f, 0.0f, 0.0f, 0.45f))))
		{
			DimSlot->SetHorizontalAlignment(HAlign_Fill);
			DimSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Lines->AddChildToVerticalBox(ScaledText(WidgetTree, LOCTEXT("Title", "오늘 배송 마감할까요?"), 44, Ink, true));
		if (UVerticalBoxSlot* NoteSlot = Lines->AddChildToVerticalBox(ScaledText(WidgetTree,
			LOCTEXT("Note", "못 다 한 필수 택배는 개당 평점 -2입니다."), 28, SoftInk)))
		{
			NoteSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 26.0f));
		}
		UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder* ConfirmFace = Flat(WidgetTree, DeepRed, FMargin(38.0f, 10.0f, 38.0f, 13.0f));
		ConfirmFace->SetContent(ScaledText(WidgetTree, LOCTEXT("Confirm", "마감"), 30, FLinearColor::White, true));
		BTN_Confirm = PlainButton(WidgetTree, ConfirmFace);
		UBorder* CancelFace = Flat(WidgetTree, SheetRule, FMargin(38.0f, 10.0f, 38.0f, 13.0f));
		CancelFace->SetContent(ScaledText(WidgetTree, LOCTEXT("Cancel", "아직"), 30, Ink, true));
		BTN_Cancel = PlainButton(WidgetTree, CancelFace);
		if (UHorizontalBoxSlot* ConfirmSlot = Buttons->AddChildToHorizontalBox(BTN_Confirm))
		{
			ConfirmSlot->SetPadding(FMargin(0.0f, 0.0f, 20.0f, 0.0f));
		}
		Buttons->AddChildToHorizontalBox(BTN_Cancel);
		Lines->AddChildToVerticalBox(Buttons);

		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(720.0f * BuiltTextScale);
		Width->SetContent(Lines);

		// Red "마감" stamp over the slip's top right corner.
		UOverlay* SlipOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		SlipOverlay->AddChildToOverlay(Sheet(WidgetTree, Width, FMargin(50.0f, 34.0f, 50.0f, 42.0f)));
		UTextBlock* StampText = ScaledText(WidgetTree, LOCTEXT("Stamp", "마감"), 54, DeepRed, false, true);
		if (UOverlaySlot* StampSlot = SlipOverlay->AddChildToOverlay(Stamp(WidgetTree, StampText, 144.0f * BuiltTextScale, 12.0f)))
		{
			StampSlot->SetHorizontalAlignment(HAlign_Right);
			StampSlot->SetVerticalAlignment(VAlign_Top);
			StampSlot->SetPadding(FMargin(0.0f, 34.0f, 60.0f, 0.0f));
		}
		SlipOverlay->SetRenderTransformAngle(-1.0f);
		if (UOverlaySlot* SlipSlot = Root->AddChildToOverlay(SlipOverlay))
		{
			SlipSlot->SetHorizontalAlignment(HAlign_Center);
			SlipSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

#undef LOCTEXT_NAMESPACE

void UDeliveryRoundEndConfirmationWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindButtons();
}

void UDeliveryRoundEndConfirmationWidget::BindButtons()
{
	if (BTN_Confirm)
	{
		BTN_Confirm->OnClicked.AddUniqueDynamic(this, &UDeliveryRoundEndConfirmationWidget::HandleConfirmClicked);
	}
	if (BTN_Cancel)
	{
		BTN_Cancel->OnClicked.AddUniqueDynamic(this, &UDeliveryRoundEndConfirmationWidget::HandleCancelClicked);
	}
}

void UDeliveryRoundEndConfirmationWidget::OpenConfirmation()
{
	if (CodeRoot && !FMath::IsNearlyEqual(BuiltTextScale, PaperStyle::TextScale()))
	{
		// 글씨 크기 was changed in the settings.
		BuildTree(CodeRoot);
		BindButtons();
	}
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
