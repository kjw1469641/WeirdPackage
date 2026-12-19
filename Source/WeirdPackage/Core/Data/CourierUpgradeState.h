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

	/** Carried tools ([G] on the held box). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 CushionCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 TapeCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 FlashlightLevel = 0;

	/** Flashlight brightness fraction (0.4 = +40%); range and cone grow with it. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float FlashlightBonus = 0.0f;

	/** Cosmetic: cap and vest colour. Survives a game over (UWeirdPackageGameInstance::ResetRun keeps it). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bHasUniformColor = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FLinearColor UniformColor = FLinearColor::White;

	/**
	 * Which courier this player is: index into AWeirdPackageCharacter::CourierLooks (0 = A1), picked at the warehouse
	 * wardrobe. Not a purchase, but it travels and replicates with the rest; a game over keeps it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 CourierLook = 0;
};
