// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "PauseMenuWidget.generated.h"

/**
 * In-game menu (Esc, or P in the editor where Esc stops PIE): 계속하기 / 설정 / 메뉴로 나가기 / 게임 종료 under a big title,
 * like the main menu. The game keeps running (multiplayer). Leaving as the host closes the room; the clients go back to their menu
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

	void LeaveToMainMenu();
	void QuitGame();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	/** Row on the paper strip. */
	int32 MarkedRow = 0;
};
