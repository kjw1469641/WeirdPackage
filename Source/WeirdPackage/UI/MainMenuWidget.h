// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

/**
 * Main menu, built in code (진우 picked B "큰 제목만" on 2026-12-27; it was a clipboard before): the warehouse behind, a
 * smooth darkness on the left, the big title and four rows (방 만들기 / 참가하기 / 설정 / 나가기); the row in use lies on a
 * paper strip. Joining opens a paper slip with the host address, settings opens the shared settings screen.
 * Hosting opens the warehouse as a listen server (the warehouse is the lobby); joining travels to ADDRESS[:port].
 */
UCLASS()
class WEIRDPACKAGE_API UMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void HostGame();
	/** What the join slip says now (the reason, after a lost connection). For the autotest. */
	FText GetJoinStatusText() const;
	void ShowJoinPanel();
	void JoinGame(const FString& Address);
	/** Opens the shared settings panel (USettingsPanelWidget) over the menu. */
	void OpenSettings();
	void QuitGame();

	/** Map opened as a listen server by "방 만들기". */
	UPROPERTY(EditDefaultsOnly, Category = "Main Menu")
	FString HostMap = TEXT("/Game/Maps/DeliveryTestMap");

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandleHostClicked();
	UFUNCTION() void HandleJoinClicked();
	UFUNCTION() void HandleSettingsClicked();
	UFUNCTION() void HandleQuitClicked();
	UFUNCTION() void HandleConnectClicked();
	UFUNCTION() void HandleAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	void BuildTree();
	UWidget* BuildRows();
	UWidget* BuildJoinSlip();
	void ShowSlip(UWidget* SlipToShow);
	FText GetLocalAddressText() const;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> RowButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> RowTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> RowStrips;
	UPROPERTY(Transient) TObjectPtr<UWidget> JoinSlip;
	UPROPERTY(Transient) TObjectPtr<class USettingsPanelWidget> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> AddressBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JoinStatus;

	/** Row that stays marked (the open slip), or INDEX_NONE. */
	int32 SelectedRow = INDEX_NONE;
	int32 LastHoveredRow = 0;
	/** Text scale the tree was built with. */
	float BuiltTextScale = 1.0f;
};
