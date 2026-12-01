// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryJournalWidget.h"

#include "Components/VerticalBox.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/UI/DeliveryJournalEntryWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBoxSlot.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"
#include "WeirdPackage/Core/KeyBindings.h"

#define LOCTEXT_NAMESPACE "DeliveryJournal"

UDeliveryJournalWidget::UDeliveryJournalWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Code-built rows by default; a widget blueprint can still set its own entry class.
	JournalEntryWidgetClass = UDeliveryJournalEntryWidget::StaticClass();
}

TSharedRef<SWidget> UDeliveryJournalWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		using namespace PaperStyle;
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		UBorder* Dim = Flat(WidgetTree, FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));
		if (UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim))
		{
			DimSlot->SetHorizontalAlignment(HAlign_Fill);
			DimSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* SheetLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SheetLines->AddChildToVerticalBox(Text(WidgetTree, LOCTEXT("Title", "배송 장부"), 51, Ink, true));
		TXT_Summary = Text(WidgetTree, FText::GetEmpty(), 21, FadedInk);
		if (UVerticalBoxSlot* SummarySlot = SheetLines->AddChildToVerticalBox(TXT_Summary))
		{
			SummarySlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 10.0f));
		}
		if (UVerticalBoxSlot* DashSlot = SheetLines->AddChildToVerticalBox(Dashes(WidgetTree, Dash, 70)))
		{
			DashSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}
		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		const FText Headings[5] = {LOCTEXT("Type", "구분"), LOCTEXT("Recipient", "받는 분"), LOCTEXT("Address", "주소"),
			LOCTEXT("Label", "외부 표기"), LOCTEXT("Status", "상태")};
		for (int32 Index = 0; Index < 5; ++Index)
		{
			if (UHorizontalBoxSlot* HeadSlot = Header->AddChildToHorizontalBox(Text(WidgetTree, Headings[Index], 19, FadedInk, true)))
			{
				FSlateChildSize Share(ESlateSizeRule::Fill);
				Share.Value = UDeliveryJournalEntryWidget::ColumnFill[Index];
				HeadSlot->SetSize(Share);
				HeadSlot->SetPadding(FMargin(8.0f, 0.0f));
			}
		}
		if (UVerticalBoxSlot* HeaderSlot = SheetLines->AddChildToVerticalBox(Header))
		{
			HeaderSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 8.0f));
		}
		SheetLines->AddChildToVerticalBox(HLine(WidgetTree, Ink, 3.0f));
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		BOX_Entries = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BOX_Entries"));
		Scroll->AddChild(BOX_Entries);
		if (UVerticalBoxSlot* ScrollSlot = SheetLines->AddChildToVerticalBox(Scroll))
		{
			ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		if (UVerticalBoxSlot* HintSlot = SheetLines->AddChildToVerticalBox(Text(WidgetTree, WPKeyBindings::ReplaceKeyLabels(LOCTEXT("Hint", "[J] 닫기")), 18, FadedInk)))
		{
			HintSlot->SetHorizontalAlignment(HAlign_Right);
			HintSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		}

		UBorder* Sheet = Flat(WidgetTree, Paper, FMargin(45.0f, 33.0f, 45.0f, 24.0f));
		Sheet->SetContent(SheetLines);
		UBorder* BoardBox = Outlined(WidgetTree, Board, 21.0f, FLinearColor(0, 0, 0, 0), 0.0f);
		BoardBox->SetPadding(FMargin(30.0f, 60.0f, 30.0f, 30.0f));
		BoardBox->SetContent(Sheet);
		USizeBox* BoardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BoardSize->SetWidthOverride(1350.0f);
		BoardSize->SetHeightOverride(940.0f);
		BoardSize->SetContent(BoardBox);

		UOverlay* Clipboard = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Clipboard->AddChildToOverlay(WithShadow(WidgetTree, BoardSize, 12.0f));
		USizeBox* ClipSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ClipSize->SetWidthOverride(270.0f);
		ClipSize->SetHeightOverride(66.0f);
		ClipSize->SetContent(Outlined(WidgetTree, Metal, 12.0f, FLinearColor(0, 0, 0, 0), 0.0f));
		ClipSize->SetRenderTranslation(FVector2D(0.0f, -22.0f));
		if (UOverlaySlot* ClipSlot = Clipboard->AddChildToOverlay(ClipSize))
		{
			ClipSlot->SetHorizontalAlignment(HAlign_Center);
			ClipSlot->SetVerticalAlignment(VAlign_Top);
		}
		Clipboard->SetRenderTransformAngle(-1.0f);
		if (UOverlaySlot* BoardSlot = Root->AddChildToOverlay(Clipboard))
		{
			BoardSlot->SetHorizontalAlignment(HAlign_Center);
			BoardSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	return Super::RebuildWidget();
}

#undef LOCTEXT_NAMESPACE

void UDeliveryJournalWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetJournalOpen(false);
	BindToGameState();
	RefreshManifest();
}

void UDeliveryJournalWidget::NativeDestruct()
{
	UnbindFromGameState();
	Super::NativeDestruct();
}

void UDeliveryJournalWidget::SetDeliveryGameState(AWeirdPackageGameState* NewGameState)
{
	if (DeliveryGameState.Get() == NewGameState)
	{
		return;
	}

	UnbindFromGameState();
	DeliveryGameState = NewGameState;
	BindToGameState();
	RefreshManifest();
}

void UDeliveryJournalWidget::SetJournalOpen(bool bOpen)
{
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDeliveryJournalWidget::ToggleJournal()
{
	SetJournalOpen(!IsJournalOpen());
}

bool UDeliveryJournalWidget::IsJournalOpen() const
{
	return GetVisibility() != ESlateVisibility::Collapsed && GetVisibility() != ESlateVisibility::Hidden;
}

void UDeliveryJournalWidget::RefreshManifest()
{
	if (!BOX_Entries)
	{
		return;
	}

	BOX_Entries->ClearChildren();
	if (!JournalEntryWidgetClass || !DeliveryGameState.IsValid())
	{
		return;
	}

	if (TXT_Summary)
	{
		int32 Required = 0;
		for (const FDeliveryManifestEntry& Entry : DeliveryGameState->DeliveryManifest)
		{
			Required += Entry.bRequired ? 1 : 0;
		}
		const int32 Total = DeliveryGameState->DeliveryManifest.Num();
		TXT_Summary->SetText(FText::Format(NSLOCTEXT("DeliveryJournal", "Summary", "오늘의 주문 {0}건 · 필수 {1} · 선택 {2}"),
			Total, Required, Total - Required));
	}
	for (const FDeliveryManifestEntry& Entry : DeliveryGameState->DeliveryManifest)
	{
		UDeliveryJournalEntryWidget* EntryWidget = CreateWidget<UDeliveryJournalEntryWidget>(this, JournalEntryWidgetClass);
		if (!EntryWidget)
		{
			continue;
		}

		EntryWidget->SetManifestEntry(Entry);
		BOX_Entries->AddChild(EntryWidget);
	}
}

void UDeliveryJournalWidget::BindToGameState()
{
	if (DeliveryGameState.IsValid())
	{
		DeliveryGameState->OnDeliveryManifestChanged.AddUniqueDynamic(this, &UDeliveryJournalWidget::RefreshManifest);
	}
}

void UDeliveryJournalWidget::UnbindFromGameState()
{
	if (DeliveryGameState.IsValid())
	{
		DeliveryGameState->OnDeliveryManifestChanged.RemoveDynamic(this, &UDeliveryJournalWidget::RefreshManifest);
	}
}
