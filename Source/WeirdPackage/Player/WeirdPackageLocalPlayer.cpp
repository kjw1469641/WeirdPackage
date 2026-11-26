// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageLocalPlayer.h"

#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"

FString UWeirdPackageLocalPlayer::GetNickname() const
{
	if (const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
	{
		const FString Name = Settings->GetUrlSafePlayerName();
		if (!Name.IsEmpty())
		{
			return Name;
		}
	}
	return Super::GetNickname();
}
