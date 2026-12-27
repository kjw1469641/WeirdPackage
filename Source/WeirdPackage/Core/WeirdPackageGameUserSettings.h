// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "WeirdPackageGameUserSettings.generated.h"

/**
 * Player settings saved in GameUserSettings.ini (진우 2026-11-26: settings like the co-op games we looked at -
 * R.E.P.O., Lethal Company). The engine part (window mode, resolution, quality, frame limit, vsync) comes from
 * UGameUserSettings; this adds brightness, field of view, master volume, mouse sensitivity, invert Y and the name.
 * Registered in DefaultEngine.ini (GameUserSettingsClassName).
 */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class WEIRDPACKAGE_API UWeirdPackageGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UWeirdPackageGameUserSettings* Get();

	virtual void SetToDefaults() override;
	virtual void ApplySettings(bool bCheckForCommandLineOverrides) override;

	/** Brightness, volume and the local view (field of view). Safe to call on every map start. */
	void ApplyCustomSettings(UWorld* World) const;

	/** The name for ?Name= when hosting or joining, without characters that would break the URL. */
	FString GetUrlSafePlayerName() const;

	/** 0.6 - 1.4, 1 = the engine's display gamma 2.2. */
	UPROPERTY(Config) float Brightness = 1.0f;

	/** Horizontal field of view in degrees (70 - 110). */
	UPROPERTY(Config) float FieldOfView = 90.0f;

	/** 0 - 1. */
	UPROPERTY(Config) float MasterVolume = 1.0f;

	/** Multiplies the look input (0.2 - 3). */
	UPROPERTY(Config) float MouseSensitivity = 1.0f;

	UPROPERTY(Config) bool bInvertMouseY = false;

	/** 글씨 크기 of every UI screen: 0 보통, 1 크게, 2 아주 크게 (PaperStyle::TextSizeScales). */
	UPROPERTY(Config) int32 TextSize = 0;

	/** Shown to the other players; empty = the computer name. */
	UPROPERTY(Config) FString PlayerName;

	/** Keys the player changed, by binding id (WPKeyBindings::All); missing = the default key. */
	UPROPERTY(Config) TMap<FName, FKey> KeyOverrides;
};
