// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainMenuPlayerController.h"

#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "WeirdPackage/UI/MainMenuWidget.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"

const FName AMainMenuPlayerController::MenuCameraTag(TEXT("MenuCamera"));

void AMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(MenuCameraTag))
		{
			SetViewTarget(*It);
			break;
		}
	}

	MenuWidget = CreateWidget<UMainMenuWidget>(this, UMainMenuWidget::StaticClass());
	if (MenuWidget)
	{
		MenuWidget->SetIsFocusable(true);
		MenuWidget->AddToViewport();
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(MenuWidget->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
	}
	SetShowMouseCursor(true);
	if (const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
	{
		Settings->ApplyCustomSettings(GetWorld());
	}

	FString TestAction;
	if (FParse::Param(FCommandLine::Get(), TEXT("WPMenuShot")) || FParse::Value(FCommandLine::Get(), TEXT("WPMenuAction="), TestAction))
	{
		GetWorldTimerManager().SetTimer(TestTimerHandle, this, &AMainMenuPlayerController::RunTestStep, 2.5f, true);
	}
}

void AMainMenuPlayerController::TakeShot(const TCHAR* Name) const
{
	const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogTemp, Display, TEXT("[MenuTest] SHOT %s"), *Path);
}

void AMainMenuPlayerController::RunTestStep()
{
	if (!MenuWidget)
	{
		return;
	}
	FString Action;
	if (FParse::Value(FCommandLine::Get(), TEXT("WPMenuAction="), Action))
	{
		GetWorldTimerManager().ClearTimer(TestTimerHandle);
		UE_LOG(LogTemp, Display, TEXT("[MenuTest] action %s"), *Action);
		if (Action == TEXT("host"))
		{
			MenuWidget->HostGame();
		}
		else if (Action == TEXT("quit"))
		{
			MenuWidget->QuitGame();
		}
		else if (Action.StartsWith(TEXT("join:")))
		{
			MenuWidget->JoinGame(Action.RightChop(5));
		}
		return;
	}

	// -WPMenuShot: the menu, the join panel, the settings panel, then quit.
	switch (TestStep++)
	{
	case 0:
		TakeShot(TEXT("menu_main"));
		break;
	case 1:
		MenuWidget->ShowJoinPanel();
		break;
	case 2:
		TakeShot(TEXT("menu_join"));
		break;
	case 3:
		MenuWidget->OpenSettings();
		break;
	case 4:
		TakeShot(TEXT("menu_settings"));
		break;
	default:
		GetWorldTimerManager().ClearTimer(TestTimerHandle);
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
		break;
	}
}
