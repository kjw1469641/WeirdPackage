// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameUserSettings.h"

#include "AudioDevice.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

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
}

void UWeirdPackageGameUserSettings::ApplySettings(bool bCheckForCommandLineOverrides)
{
	Super::ApplySettings(bCheckForCommandLineOverrides);
	ApplyCustomSettings(GEngine ? GEngine->GetCurrentPlayWorld() : nullptr);
}

void UWeirdPackageGameUserSettings::ApplyCustomSettings(UWorld* World) const
{
	if (!GEngine)
	{
		return;
	}
	GEngine->DisplayGamma = 2.2f * FMath::Clamp(Brightness, 0.6f, 1.4f);
	if (FAudioDeviceHandle AudioDevice = GEngine->GetMainAudioDevice())
	{
		AudioDevice->SetTransientPrimaryVolume(FMath::Clamp(MasterVolume, 0.0f, 1.0f));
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
