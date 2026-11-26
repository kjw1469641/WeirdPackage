// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainMenuGameMode.h"

#include "WeirdPackage/Player/MainMenuPlayerController.h"

AMainMenuGameMode::AMainMenuGameMode()
{
	PlayerControllerClass = AMainMenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

void AMainMenuGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Deliberately no RestartPlayer: there is nothing to spawn in the menu.
}
