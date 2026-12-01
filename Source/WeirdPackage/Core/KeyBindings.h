// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;

/**
 * Rebindable keys (진우 2026-12-01: 키 바꾸기). Keys of IMC_Player mappings (InputAction set: the mapping of that action
 * on DefaultKey gets the player's key) and keys the player controller checks itself (InputAction none).
 * The player's choices live in UWeirdPackageGameUserSettings::KeyOverrides. Esc (and P in the editor) stay the menu key.
 */
struct FWPKeyBinding
{
	FName Id;
	FText Label;
	FKey DefaultKey;
	/** IMC_Player action name, or NAME_None for a controller key. */
	FName InputAction;
};

namespace WPKeyBindings
{
	WEIRDPACKAGE_API const TArray<FWPKeyBinding>& All();
	WEIRDPACKAGE_API const FWPKeyBinding* Find(FName Id);

	/** The player's key for this binding (the default when not changed). */
	WEIRDPACKAGE_API FKey GetKey(FName Id);

	/** Short label shown in brackets: "E", "Space", "Shift", "좌클릭", "1". */
	WEIRDPACKAGE_API FText KeyLabel(const FKey& Key);

	/** Keys that cannot be bound (the menu keys). */
	WEIRDPACKAGE_API bool IsReserved(const FKey& Key);

	/**
	 * Replaces "[default key]" in a text with "[player's key]" for every binding the player changed (prompts like
	 * "출발 [E]", "[H] 회복 키트"). Unchanged text is returned as is.
	 */
	WEIRDPACKAGE_API FText ReplaceKeyLabels(const FText& Text);

	/** Puts a copy of IMC_Player with the player's keys on this local player (replacing the asset or an older copy). */
	WEIRDPACKAGE_API void ApplyToPlayer(APlayerController* PlayerController);

	/** ApplyToPlayer for every local player of the running game (after the settings were applied). */
	WEIRDPACKAGE_API void ApplyToAllLocalPlayers(UWorld* World);
}
