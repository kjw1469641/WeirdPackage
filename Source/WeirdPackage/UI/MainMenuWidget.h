// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UEditableTextBox;
class UFont;
class UTextBlock;
class UVerticalBox;
class UWidget;

/**
 * Main menu in the "clipboard work order" look (진우 picked A, 2026-11-26), built in code: a clipboard on the left
 * with the title and four rows (방 만들기 / 참가하기 / 설정 / 나가기); the hovered row turns red with a handwritten
 * check. Joining opens a paper slip with the host address; settings opens a "coming soon" slip.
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

	UPROPERTY(EditDefaultsOnly, Category = "Main Menu")
	TSoftObjectPtr<UFont> BodyFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR")));

	UPROPERTY(EditDefaultsOnly, Category = "Main Menu")
	TSoftObjectPtr<UFont> PenFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NanumPenScript.F_NanumPenScript")));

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
	UWidget* BuildClipboard();
	UWidget* BuildJoinSlip();
	UButton* MakeRow(const FText& Label);
	UButton* MakePlainButton(UWidget* Content);
	UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold = false, bool bPen = false);
	void ShowSlip(UWidget* SlipToShow);
	FText GetLocalAddressText() const;

	UPROPERTY(Transient) TObjectPtr<UFont> LoadedBodyFont;
	UPROPERTY(Transient) TObjectPtr<UFont> LoadedPenFont;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> RowButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> RowTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> RowChecks;
	UPROPERTY(Transient) TObjectPtr<UWidget> JoinSlip;
	UPROPERTY(Transient) TObjectPtr<class USettingsPanelWidget> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> AddressBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JoinStatus;

	/** Row that stays checked (the open slip), or INDEX_NONE. */
	int32 SelectedRow = INDEX_NONE;
};
