// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "PauseMenuWidget.generated.h"

class UFont;

/**
 * In-game menu (Esc, or P in the editor where Esc stops PIE): 계속하기 / 설정 / 메뉴로 나가기 / 게임 종료, on a paper
 * slip. The game keeps running (multiplayer). Leaving as the host closes the room; the clients go back to their menu
 * with a "connection lost" note. The owning player controller opens and closes it (TogglePauseMenu).
 */
UCLASS()
class WEIRDPACKAGE_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnResume;
	TFunction<void()> OnOpenSettings;

	/** Main menu map opened by 메뉴로 나가기. */
	UPROPERTY(EditDefaultsOnly, Category = "Pause")
	FString MainMenuMap = TEXT("/Game/Maps/L_MainMenu");

	UPROPERTY(EditDefaultsOnly, Category = "Pause")
	TSoftObjectPtr<UFont> BodyFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR")));

	UPROPERTY(EditDefaultsOnly, Category = "Pause")
	TSoftObjectPtr<UFont> PenFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NanumPenScript.F_NanumPenScript")));

	void LeaveToMainMenu();
	void QuitGame();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	FSlateFontInfo MakeFont(UFont* FontObject, int32 Size, bool bBold) const;
	TSharedRef<SWidget> MakeRow(const FText& Label, const FText& Note, TFunction<void()> OnClick);

	UPROPERTY(Transient) TObjectPtr<UFont> LoadedBodyFont;
	UPROPERTY(Transient) TObjectPtr<UFont> LoadedPenFont;

	FSlateBrush DimBrush;
	FSlateBrush PaperBrush;
	FSlateBrush ShadowBrush;
	FSlateBrush RuleBrush;
	FButtonStyle RowButton;
	TSharedPtr<SWidget> PanelRoot;
};
