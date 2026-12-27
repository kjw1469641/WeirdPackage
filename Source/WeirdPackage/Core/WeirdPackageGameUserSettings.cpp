// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameUserSettings.h"

#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "KeyBindings.h"

UWeirdPackageGameUserSettings* UWeirdPackageGameUserSettings::Get()
{
	return Cast<UWeirdPackageGameUserSettings>(UGameUserSettings::GetGameUserSettings());
}

void UWeirdPackageGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	Brightness = 1.0f;
	FieldOfView = 90.0f;
	MasterVolume = 1.0f;
	MouseSensitivity = 1.0f;
	bInvertMouseY = false;
	TextSize = 0;
	KeyOverrides.Reset();
}

void UWeirdPackageGameUserSettings::ApplySettings(bool bCheckForCommandLineOverrides)
{
	Super::ApplySettings(bCheckForCommandLineOverrides);
	UWorld* World = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr;
	ApplyCustomSettings(World);
	// Changed keys take effect at once (a new copy of the player's input mapping).
	WPKeyBindings::ApplyToAllLocalPlayers(World);
}

void UWeirdPackageGameUserSettings::ApplyCustomSettings(UWorld* World) const
{
	if (!GEngine)
	{
		return;
	}
	GEngine->DisplayGamma = 2.2f * FMath::Clamp(Brightness, 0.6f, 1.4f);
	// Every audio device, not only the main one: in PIE each play world has its own device, so the main device's
	// volume did not reach the world's sounds (진우 PIE 12-02: "설정의 소리 조절이 [TV]한테는 안 먹히더라").
	const float Volume = FMath::Clamp(MasterVolume, 0.0f, 1.0f);
	if (FAudioDeviceManager* DeviceManager = GEngine->GetAudioDeviceManager())
	{
		DeviceManager->IterateOverAllDevices([Volume](Audio::FDeviceId, FAudioDevice* Device)
		{
			if (Device)
			{
				Device->SetTransientPrimaryVolume(Volume);
			}
		});
	}
	else if (FAudioDeviceHandle AudioDevice = GEngine->GetMainAudioDevice())
	{
		AudioDevice->SetTransientPrimaryVolume(Volume);
	}
	if (!World)
	{
		return;
	}
	// Field of view of the local players' pawn cameras (the courier's first-person camera).
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		const APawn* Pawn = Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		TArray<UCameraComponent*> Cameras;
		Pawn->GetComponents(Cameras);
		for (UCameraComponent* Camera : Cameras)
		{
			Camera->SetFieldOfView(FMath::Clamp(FieldOfView, 70.0f, 110.0f));
		}
	}
}

FString UWeirdPackageGameUserSettings::GetUrlSafePlayerName() const
{
	FString Safe;
	for (const TCHAR Character : PlayerName.TrimStartAndEnd())
	{
		if (Character != TEXT('?') && Character != TEXT('=') && Character != TEXT('#') && Character != TEXT('/')
			&& Character != TEXT(':') && Character != TEXT(' ') && Character != TEXT('"'))
		{
			Safe.AppendChar(Character);
		}
	}
	return Safe.Left(16);
}
