// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeirdPackage/Core/Data/CourierUpgradeState.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "CourierStatsComponent.generated.h"

class ADeliveryPackage;
class AWeirdPackageCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCourierStatsChanged);

/**
 * Stamina (sprint and jump) and the courier's shop purchases: upgrades, heal kits, tools (cushioning, tape) and the
 * uniform colour. The server owns every value. Stamina is sent to the owning player only; the purchases to everybody
 * (speed, flashlight and colour show on other machines).
 */
UCLASS(ClassGroup = (Delivery), BlueprintType, meta = (BlueprintSpawnableComponent))
class WEIRDPACKAGE_API UCourierStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCourierStatsComponent();

	/** Maximum stamina before upgrades. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "1.0"))
	float BaseMaxStamina = 100.0f;

	/** Spent per second while sprinting and actually moving. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float SprintStaminaPerSecond = 20.0f;

	/** Spent by one jump; a jump needs this much. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float JumpStaminaCost = 15.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float StaminaRegenPerSecond = 18.0f;

	/** Seconds of rest (no sprinting, no jump) before stamina comes back. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float StaminaRegenDelay = 1.0f;

	/** Sprinting cannot start below this (it stops at 0). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float MinStaminaToSprint = 10.0f;

	/** Sprint drains only above this ground speed (cm/s), so holding the key while standing costs nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
	float SprintDrainMinSpeed = 50.0f;

	/** Health restored by one heal kit (an opened kit box sets it from its item). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.0"))
	float HealKitHealAmount = 50.0f;

	/** Impact multiplier cushioning gives a box (an opened cushioning box sets it from its item). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CushionImpactScale = 0.5f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Stamina")
	float Stamina = 100.0f;

	/** WPStamina cheat (server): stamina stays full. */
	bool bCheatInfiniteStamina = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Upgrades, Category = "Shop")
	FCourierUpgradeState Upgrades;

	/** Fires on every machine when upgrades, kits or tools change (HUD, movement speed). */
	UPROPERTY(BlueprintAssignable, Category = "Shop")
	FCourierStatsChanged OnUpgradesChanged;

	UFUNCTION(BlueprintPure, Category = "Stamina")
	float GetMaxStamina() const { return BaseMaxStamina + Upgrades.StaminaBonus; }

	UFUNCTION(BlueprintPure, Category = "Shop")
	float GetSpeedMultiplier() const { return 1.0f + Upgrades.SpeedBonus; }

	bool HasStaminaToSprint() const { return Stamina >= MinStaminaToSprint; }
	bool HasStaminaToJump() const { return Stamina >= JumpStaminaCost; }

	/** Server: a jump happened. */
	void ConsumeJumpStamina();

	/**
	 * What opening a box of this item would do. False with a reason (already at the top level, carrying the most)
	 * when it would do nothing. Also used on clients for the box prompt.
	 */
	bool CanApplyShopItem(const UShopItemDefinition* Item, FText& OutReason) const;

	/** Server: applies the item to this courier and remembers it for the run. ColorIndex picks a cosmetic colour. */
	bool ApplyShopItem(const UShopItemDefinition* Item, int32 ColorIndex = INDEX_NONE);

	/** Owning client input ([H]): asks the server to use a heal kit. */
	void RequestUseHealKit();

	/** Tool bar order: [1] cushioning, [2] tape. */
	static const TArray<EShopItemEffect>& GetToolOrder();
	int32 GetToolCount(EShopItemEffect Tool) const;

	/** Owning client: the tool the [G] key uses (local only). */
	int32 SelectedToolSlot = 0;

	/** Owning client input ([G]): uses the selected tool on the held box. */
	void RequestUseSelectedTool();

	/** Server: uses a tool on this package (the held one, or one the auto test picks). Returns the message for the player. */
	bool UseToolOnPackage(EShopItemEffect Tool, ADeliveryPackage* Package, FText& OutMessage);

	/** Last tool result for the HUD (owning client): message and the world time it arrived. */
	FText LastToolMessage;
	bool bLastToolMessageGood = true;
	double LastToolMessageTime = -100.0;

	/** Server: takes this player's purchases from the GameInstance (after possession, also after map travel). */
	void LoadRunState();

	/** Server: this player becomes courier LookIndex (AWeirdPackageCharacter::CourierLooks); kept like the purchases. */
	void SetCourierLook(int32 LookIndex);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void ServerUseHealKit();

	UFUNCTION(Server, Reliable)
	void ServerUseTool(EShopItemEffect Tool);

	UFUNCTION(Client, Reliable)
	void ClientToolResult(bool bUsed, const FText& Message);

	UFUNCTION()
	void OnRep_Upgrades();

	/** Courier look, max health, stamina cap, movement speed, flashlight and uniform colour from Upgrades. */
	void ApplyUpgradeEffects();
	/** Server: writes Upgrades to the GameInstance under this player's key. */
	void SaveRunState() const;
	FString GetRunKey() const;
	AWeirdPackageCharacter* GetCourier() const;

	/** Blueprint maximum health, taken before the first upgrade is applied. */
	float BaseMaxHealth = -1.0f;
	/** Server: seconds since stamina was last spent. */
	float TimeSinceStaminaUse = 100.0f;
};
