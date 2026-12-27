// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryJournalEntryWidget.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"

// 구분, 받는 분, 주소, 외부 표기, 상태.
const float UDeliveryJournalEntryWidget::ColumnFill[5] = {0.11f, 0.17f, 0.24f, 0.25f, 0.23f};

void UDeliveryJournalEntryWidget::SetManifestEntry(const FDeliveryManifestEntry& Entry)
{
	CachedEntry = Entry;
	bHasEntry = true;
	ApplyEntry();
}

TSharedRef<SWidget> UDeliveryJournalEntryWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		using namespace PaperStyle;
		UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Row"));
		WidgetTree->RootWidget = Root;
		UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		TXT_OrderType = ScaledText(WidgetTree, FText::GetEmpty(), 31, DeepRed, true);
		TXT_Recipient = ScaledText(WidgetTree, FText::GetEmpty(), 31, Ink);
		TXT_Address = ScaledText(WidgetTree, FText::GetEmpty(), 31, Ink, true);
		TXT_ExteriorLabel = ScaledText(WidgetTree, FText::GetEmpty(), 28, Ink);
		TXT_ExteriorLabel->SetAutoWrapText(true);
		TXT_Status = ScaledText(WidgetTree, FText::GetEmpty(), 26, Grey, true);
		BDR_StatusStamp = Outlined(WidgetTree, FLinearColor(0, 0, 0, 0), 8.0f, Grey, 3.0f);
		BDR_StatusStamp->SetPadding(FMargin(12.0f, 2.0f));
		BDR_StatusStamp->SetContent(TXT_Status);
		BDR_StatusStamp->SetRenderTransformAngle(-3.0f);
		UWidget* Cells[5] = {TXT_OrderType, TXT_Recipient, TXT_Address, TXT_ExteriorLabel, BDR_StatusStamp};
		for (int32 Index = 0; Index < 5; ++Index)
		{
			if (UHorizontalBoxSlot* CellSlot = Columns->AddChildToHorizontalBox(Cells[Index]))
			{
				FSlateChildSize Share(ESlateSizeRule::Fill);
				Share.Value = ColumnFill[Index];
				CellSlot->SetSize(Share);
				CellSlot->SetVerticalAlignment(VAlign_Center);
				CellSlot->SetHorizontalAlignment(Index == 4 ? HAlign_Left : HAlign_Fill);
				CellSlot->SetPadding(FMargin(8.0f, 0.0f));
			}
		}
		if (UVerticalBoxSlot* ColumnsSlot = Root->AddChildToVerticalBox(Columns))
		{
			ColumnsSlot->SetPadding(FMargin(0.0f, 13.0f));
		}
		Root->AddChildToVerticalBox(HLine(WidgetTree, SheetRule, 2.0f));
	}
	TSharedRef<SWidget> Built = Super::RebuildWidget();
	ApplyEntry();
	return Built;
}

void UDeliveryJournalEntryWidget::ApplyEntry()
{
	if (!bHasEntry)
	{
		return;
	}
	const FDeliveryManifestEntry& Entry = CachedEntry;

	FText Status;
	FLinearColor StampColor = PaperStyle::Grey;
	if (Entry.bLost)
	{
		Status = FText::FromString(TEXT("분실"));
		StampColor = PaperStyle::Red;
	}
	else if (Entry.bDestroyed)
	{
		Status = FText::FromString(TEXT("파괴"));
		StampColor = PaperStyle::Red;
	}
	else if (Entry.bDelivered && Entry.bDamaged)
	{
		Status = FText::FromString(TEXT("배송 완료 (파손)"));
		StampColor = PaperStyle::Green;
	}
	else if (Entry.bDelivered)
	{
		Status = FText::FromString(TEXT("배송 완료"));
		StampColor = PaperStyle::Green;
	}
	else if (Entry.bInParcelBox)
	{
		Status = FText::FromString(Entry.bDamaged ? TEXT("택배함 보관 (파손)") : TEXT("택배함 보관"));
		StampColor = PaperStyle::Blue;
	}
	else if (Entry.bDamaged)
	{
		Status = FText::FromString(TEXT("파손"));
		StampColor = PaperStyle::Red;
	}
	else if (Entry.bInTransit)
	{
		Status = FText::FromString(TEXT("배송 중"));
		StampColor = PaperStyle::Ink;
	}
	else if (Entry.bLoadedForDispatch)
	{
		Status = FText::FromString(TEXT("적재 완료"));
		StampColor = PaperStyle::Blue;
	}
	else
	{
		Status = FText::FromString(TEXT("미적재"));
	}
	const FText OrderType = Entry.bRequired
		? NSLOCTEXT("DeliveryJournal", "RequiredOrder", "필수")
		: NSLOCTEXT("DeliveryJournal", "OptionalOrder", "선택");

	if (TXT_OrderType)
	{
		// Ledger row: type and status in their own cells, finished rows faded.
		TXT_OrderType->SetText(OrderType);
		TXT_OrderType->SetColorAndOpacity(FSlateColor(Entry.bRequired ? PaperStyle::DeepRed : PaperStyle::Blue));
		if (TXT_Status)
		{
			TXT_Status->SetText(Status);
			TXT_Status->SetColorAndOpacity(FSlateColor(StampColor));
		}
		if (BDR_StatusStamp)
		{
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.TintColor = FSlateColor(FLinearColor(0, 0, 0, 0));
			Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(8.0f, 8.0f, 8.0f, 8.0f), FSlateColor(StampColor), 3.0f);
			BDR_StatusStamp->SetBrush(Brush);
		}
		const FLinearColor RowInk = Entry.bDelivered ? PaperStyle::Grey : PaperStyle::Ink;
		for (UTextBlock* Cell : {TXT_Recipient.Get(), TXT_Address.Get(), TXT_ExteriorLabel.Get()})
		{
			if (Cell)
			{
				Cell->SetColorAndOpacity(FSlateColor(RowInk));
			}
		}
	}
	else if (TXT_Status)
	{
		TXT_Status->SetText(FText::Format(NSLOCTEXT("DeliveryJournal", "OrderTypeAndStatus", "{0} · {1}"), OrderType, Status));
	}

	if (TXT_Recipient)
	{
		TXT_Recipient->SetText(Entry.RecipientName);
	}
	if (TXT_Address)
	{
		TXT_Address->SetText(Entry.DisplayAddress);
	}
	if (TXT_ExteriorLabel)
	{
		TXT_ExteriorLabel->SetText(Entry.ExteriorLabel);
	}
	if (TXT_Reward)
	{
		// FText has no "+0.0;-0.0" pattern syntax (it logged a parse warning and showed the raw number), so the sign is added here.
		FNumberFormattingOptions OneDecimal;
		OneDecimal.MinimumFractionalDigits = 1;
		OneDecimal.MaximumFractionalDigits = 1;
		const FText Amount = FText::AsNumber(Entry.RatingReward, &OneDecimal);
		TXT_Reward->SetText(Entry.RatingReward > 0.0f
			? FText::Format(NSLOCTEXT("DeliveryJournal", "RewardPositive", "평점 +{0}"), Amount)
			: FText::Format(NSLOCTEXT("DeliveryJournal", "Reward", "평점 {0}"), Amount));
	}
}
