// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryJournalEntryWidget.h"

#include "Components/TextBlock.h"

void UDeliveryJournalEntryWidget::SetManifestEntry(const FDeliveryManifestEntry& Entry)
{
	FText Status;
	if (Entry.bLost)
	{
		Status = FText::FromString(TEXT("분실"));
	}
	else if (Entry.bDestroyed)
	{
		Status = FText::FromString(TEXT("파괴"));
	}
	else if (Entry.bDelivered && Entry.bDamaged)
	{
		Status = FText::FromString(TEXT("배송 완료 (파손)"));
	}
	else if (Entry.bDelivered)
	{
		Status = FText::FromString(TEXT("배송 완료"));
	}
	else if (Entry.bInParcelBox)
	{
		Status = FText::FromString(Entry.bDamaged ? TEXT("택배함 보관 (파손)") : TEXT("택배함 보관"));
	}
	else if (Entry.bDamaged)
	{
		Status = FText::FromString(TEXT("파손"));
	}
	else if (Entry.bInTransit)
	{
		Status = FText::FromString(TEXT("배송 중"));
	}
	else if (Entry.bLoadedForDispatch)
	{
		Status = FText::FromString(TEXT("적재 완료"));
	}
	else
	{
		Status = FText::FromString(TEXT("미적재"));
	}
	const FText OrderType = Entry.bRequired
		? NSLOCTEXT("DeliveryJournal", "RequiredOrder", "필수")
		: NSLOCTEXT("DeliveryJournal", "OptionalOrder", "선택");
	Status = FText::Format(
		NSLOCTEXT("DeliveryJournal", "OrderTypeAndStatus", "{0} · {1}"),
		OrderType,
		Status);

	if (TXT_Status)
	{
		TXT_Status->SetText(Status);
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
