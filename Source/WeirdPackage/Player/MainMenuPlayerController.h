// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuPlayerController.generated.h"

class UMainMenuWidget;

/**
 * Main menu controller: looks through the camera tagged "MenuCamera", shows the clipboard menu with the mouse.
 * Test hooks (command line): -WPMenuShot takes the menu, the join panel and the settings panel as pictures and quits;
 * -WPMenuAction=host / join:ADDRESS / quit presses the button by itself after 2.5 seconds.
 */
UCLASS()
class WEIRDPACKAGE_API AMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Tag of the camera actor the menu looks through. */
	static const FName MenuCameraTag;

protected:
	virtual void BeginPlay() override;

private:
	void RunTestStep();
	void TakeShot(const TCHAR* Name) const;

	UPROPERTY(Transient)
	TObjectPtr<UMainMenuWidget> MenuWidget;

	FTimerHandle TestTimerHandle;
	int32 TestStep = 0;
};
