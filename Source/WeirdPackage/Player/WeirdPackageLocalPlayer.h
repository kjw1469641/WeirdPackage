// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "WeirdPackageLocalPlayer.generated.h"

/**
 * Local player that logs in with the name from the settings (닉네임). The engine puts GetNickname() into the join
 * URL and it wins over a ?Name= option, so without this a client always joined as the computer ID.
 * Registered in DefaultEngine.ini (LocalPlayerClassName).
 */
UCLASS()
class WEIRDPACKAGE_API UWeirdPackageLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetNickname() const override;

	/** IMC_Player copy with the player's keys (WPKeyBindings::ApplyToPlayer); held here so it stays alive. */
	UPROPERTY(Transient)
	TObjectPtr<class UInputMappingContext> RemappedInputContext;
};
