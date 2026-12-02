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

	UDeliveryJournalWidget(const FObjectInitializer& ObjectInitializer);

	/**
	 * Tabs of the code-built clipboard (STORY.md section 6, 2026-12-01): 0 배송 장부, 1 업무 수첩 (rules, shop and the
	 * player's keys), 2 특산 택배 도감 (the five weird packages: "???" until this player sees one act up, then its name and what
	 * they saw). Clicked with the mouse.
	 */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Journal")
	void SelectTab(int32 TabIndex);

protected:
	/** Used without a widget blueprint: builds the clipboard ledger (진우 picked "A 클립보드 장부", 2026-11-26). */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	/** Optional summary line ("오늘의 주문 5건 · 필수 3 · 선택 2"). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UTextBlock> TXT_Summary;
	virtual void NativeDestruct() override;

	UFUNCTION()
	void RefreshManifest();

	/** Vertical Box in WBP_DeliveryJournal. Each replicated package creates one row here. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> BOX_Entries;

	/** Set this to WBP_DeliveryJournalEntry in the journal Widget Blueprint details. */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery|Journal")
	TSubclassOf<UDeliveryJournalEntryWidget> JournalEntryWidgetClass;

	UFUNCTION()
	void HandleLedgerTab() { SelectTab(0); }

	UFUNCTION()
	void HandleHandbookTab() { SelectTab(1); }

	UFUNCTION()
	void HandleGuideTab() { SelectTab(2); }

private:
	void BindToGameState();
	void UnbindFromGameState();
	/** Rebuilds the 업무 수첩 page (keys as the player set them). */
	void RefreshHandbook();
	void BuildGuide();

	UPROPERTY(Transient) TObjectPtr<class UWidgetSwitcher> Pages;
	UPROPERTY(Transient) TArray<TObjectPtr<class UTextBlock>> TabTexts;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> HandbookBox;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> GuideBox;
	int32 CurrentTab = 0;

	TWeakObjectPtr<AWeirdPackageGameState> DeliveryGameState;
};
