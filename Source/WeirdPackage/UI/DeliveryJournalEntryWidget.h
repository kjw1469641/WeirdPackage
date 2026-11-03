// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WeirdPackage/Gameplay/Data/DeliveryManifestEntry.h"
#include "DeliveryJournalEntryWidget.generated.h"

class UTextBlock;

/** One visual line in the shared delivery journal. Layout and styling live in its Widget Blueprint. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API UDeliveryJournalEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetManifestEntry(const FDeliveryManifestEntry& Entry);

protected:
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
};
