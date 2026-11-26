// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WeirdPackage/Gameplay/Data/DeliveryManifestEntry.h"
#include "DeliveryJournalEntryWidget.generated.h"

class UBorder;
class UTextBlock;

/**
 * One visual line in the shared delivery journal. A widget blueprint can lay it out (named TextBlocks); used
 * without one it builds a row of the clipboard ledger (진우 picked "A 클립보드 장부", 2026-11-26): order type in
 * red / blue, recipient, address, exterior label and the status as a coloured stamp.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API UDeliveryJournalEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetManifestEntry(const FDeliveryManifestEntry& Entry);

	/** Column shares of the ledger, shared with the journal's header row. */
	static const float ColumnFill[5];

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_Status;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_Recipient;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_Address;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_ExteriorLabel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_Reward;

	/** Optional: order type on its own (필수 / 선택). When present TXT_Status shows the status alone. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_OrderType;

	/** Optional: outline round TXT_Status, tinted by the status (stamp). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> BDR_StatusStamp;

private:
	void ApplyEntry();

	FDeliveryManifestEntry CachedEntry;
	bool bHasEntry = false;
};
