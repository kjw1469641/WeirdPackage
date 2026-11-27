// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CourierUpgradeState.generated.h"

/**
 * One courier's shop purchases (upgrades and carried heal kits). Kept by the server on the character
 * (UCourierStatsComponent) and in the GameInstance across map travel; a failed run clears it.
 */
USTRUCT(BlueprintType)
struct FCourierUpgradeState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 HealthLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 StaminaLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 SpeedLevel = 0;

	/** Added to the blueprint's maximum health. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float HealthBonus = 0.0f;

	/** Added to the base maximum stamina. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float StaminaBonus = 0.0f;

	/** Walk and sprint speed fraction (0.07 = +7%). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float SpeedBonus = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 HealKits = 0;
};
