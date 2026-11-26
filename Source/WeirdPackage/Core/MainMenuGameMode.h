// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MainMenuGameMode.generated.h"

/**
 * Game mode of the main menu map (L_MainMenu, a copy of the warehouse used as a backdrop): no pawns, no rounds.
 * The menu player controller shows the clipboard menu over a fixed camera.
 */
UCLASS()
class WEIRDPACKAGE_API AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuGameMode();

	/** No pawn: the player only looks through the menu camera. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
};
