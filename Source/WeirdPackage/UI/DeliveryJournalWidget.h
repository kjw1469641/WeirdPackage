// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeliveryJournalWidget.generated.h"

class AWeirdPackageGameState;
class UDeliveryJournalEntryWidget;
class UVerticalBox;

/** Local presentation of the replicated order book. It can be reused in the warehouse and during delivery. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API UDeliveryJournalWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetDeliveryGameState(AWeirdPackageGameState* NewGameState);

	UFUNCTION(BlueprintCallable, Category = "Delivery|Journal")
	void SetJournalOpen(bool bOpen);

	UFUNCTION(BlueprintCallable, Category = "Delivery|Journal")
	void ToggleJournal();

	UFUNCTION(BlueprintPure, Category = "Delivery|Journal")
	bool IsJournalOpen() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION()
	void RefreshManifest();

	/** Vertical Box in WBP_DeliveryJournal. Each replicated package creates one row here. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> BOX_Entries;

	/** Set this to WBP_DeliveryJournalEntry in the journal Widget Blueprint details. */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery|Journal")
	TSubclassOf<UDeliveryJournalEntryWidget> JournalEntryWidgetClass;

private:
	void BindToGameState();
	void UnbindFromGameState();

	TWeakObjectPtr<AWeirdPackageGameState> DeliveryGameState;
};
