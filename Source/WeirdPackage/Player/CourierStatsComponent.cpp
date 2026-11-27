// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierStatsComponent.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "PlayerHealthComponent.h"
#include "WeirdPackageCharacter.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"

#define LOCTEXT_NAMESPACE "CourierStats"

UCourierStatsComponent::UCourierStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UCourierStatsComponent::BeginPlay()
{
	Super::BeginPlay();
	Stamina = GetMaxStamina();
	// Only the server simulates stamina; clients just show the replicated value.
	SetComponentTickEnabled(GetOwner() && GetOwner()->HasAuthority());
}

AWeirdPackageCharacter* UCourierStatsComponent::GetCourier() const
{
	return Cast<AWeirdPackageCharacter>(GetOwner());
}

void UCourierStatsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AWeirdPackageCharacter* Courier = GetCourier();
	if (!Courier || !Courier->HasAuthority())
	{
		return;
	}

	const float MaxStamina = GetMaxStamina();
	const UCharacterMovementComponent* Movement = Courier->GetCharacterMovement();
	const bool bMovingFast = Movement && Movement->IsMovingOnGround() && Courier->GetVelocity().Size2D() > SprintDrainMinSpeed;

	if (Courier->bIsSprinting && bMovingFast)
	{
		Stamina = FMath::Max(0.0f, Stamina - SprintStaminaPerSecond * DeltaTime);
		TimeSinceStaminaUse = 0.0f;
		if (Stamina <= 0.0f)
		{
			Courier->StopSprintingFromServer();
		}
	}
	else
	{
		TimeSinceStaminaUse += DeltaTime;
		if (TimeSinceStaminaUse >= StaminaRegenDelay)
		{
			Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenPerSecond * DeltaTime);
		}
	}
	Stamina = FMath::Min(Stamina, MaxStamina);
}

void UCourierStatsComponent::ConsumeJumpStamina()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Stamina = FMath::Max(0.0f, Stamina - JumpStaminaCost);
	TimeSinceStaminaUse = 0.0f;
}

bool UCourierStatsComponent::CanApplyShopItem(const UShopItemDefinition* Item, FText& OutReason) const
{
	if (!Item)
	{
		return false;
	}
	int32 Current = 0;
	switch (Item->Effect)
	{
	case EShopItemEffect::HealthUpgrade: Current = Upgrades.HealthLevel; break;
	case EShopItemEffect::StaminaUpgrade: Current = Upgrades.StaminaLevel; break;
	case EShopItemEffect::SpeedUpgrade: Current = Upgrades.SpeedLevel; break;
	case EShopItemEffect::HealKit:
		if (Upgrades.HealKits >= Item->MaxCount)
		{
			OutReason = FText::Format(LOCTEXT("KitsFull", "회복 키트는 {0}개까지 들 수 있습니다"), Item->MaxCount);
			return false;
		}
		return true;
	}
	if (Current >= Item->MaxCount)
	{
		OutReason = LOCTEXT("MaxLevel", "이미 최고 단계입니다");
		return false;
	}
	return true;
}

bool UCourierStatsComponent::ApplyShopItem(const UShopItemDefinition* Item)
{
	FText Reason;
	if (!GetOwner() || !GetOwner()->HasAuthority() || !CanApplyShopItem(Item, Reason))
	{
		return false;
	}

	switch (Item->Effect)
	{
	case EShopItemEffect::HealthUpgrade:
		++Upgrades.HealthLevel;
		Upgrades.HealthBonus += Item->EffectAmount;
		break;
	case EShopItemEffect::StaminaUpgrade:
		++Upgrades.StaminaLevel;
		Upgrades.StaminaBonus += Item->EffectAmount;
		Stamina += Item->EffectAmount;
		break;
	case EShopItemEffect::SpeedUpgrade:
		++Upgrades.SpeedLevel;
		Upgrades.SpeedBonus += Item->EffectAmount;
		break;
	case EShopItemEffect::HealKit:
		++Upgrades.HealKits;
		HealKitHealAmount = Item->EffectAmount;
		MaxHealKits = Item->MaxCount;
		break;
	}

	ApplyUpgradeEffects();
	SaveRunState();
	OnUpgradesChanged.Broadcast();
	GetOwner()->ForceNetUpdate();
	return true;
}

void UCourierStatsComponent::RequestUseHealKit()
{
	if (Upgrades.HealKits <= 0)
	{
		return;
	}
	ServerUseHealKit();
}

void UCourierStatsComponent::ServerUseHealKit_Implementation()
{
	AWeirdPackageCharacter* Courier = GetCourier();
	UPlayerHealthComponent* Health = Courier ? Courier->HealthComponent.Get() : nullptr;
	if (!Health || Upgrades.HealKits <= 0 || Health->bIsDowned || Health->CurrentHealth >= Health->MaxHealth)
	{
		return;
	}
	if (Health->Heal(HealKitHealAmount) > 0.0f)
	{
		--Upgrades.HealKits;
		SaveRunState();
		OnUpgradesChanged.Broadcast();
		Courier->ForceNetUpdate();
	}
}

void UCourierStatsComponent::ApplyUpgradeEffects()
{
	AWeirdPackageCharacter* Courier = GetCourier();
	if (!Courier)
	{
		return;
	}
	if (Courier->HasAuthority() && Courier->HealthComponent)
	{
		if (BaseMaxHealth < 0.0f)
		{
			BaseMaxHealth = Courier->HealthComponent->MaxHealth;
		}
		const float NewMax = BaseMaxHealth + Upgrades.HealthBonus;
		if (!FMath::IsNearlyEqual(NewMax, Courier->HealthComponent->MaxHealth))
		{
			Courier->HealthComponent->SetMaxHealth(NewMax);
		}
	}
	Stamina = FMath::Min(Stamina, GetMaxStamina());
	Courier->ApplyMovementSpeed();
}

void UCourierStatsComponent::OnRep_Upgrades()
{
	if (AWeirdPackageCharacter* Courier = GetCourier())
	{
		Courier->ApplyMovementSpeed();
	}
	OnUpgradesChanged.Broadcast();
}

FString UCourierStatsComponent::GetRunKey() const
{
	const AWeirdPackageCharacter* Courier = GetCourier();
	const APlayerState* PlayerState = Courier ? Courier->GetPlayerState() : nullptr;
	if (!PlayerState)
	{
		return FString();
	}
	// The online id (V1, the null/Steam subsystems) survives map travel; the name is the fallback.
	// (FUniqueNetIdRepl::ToString lives in CoreOnline, which this module does not link.)
	const FUniqueNetIdRepl& UniqueId = PlayerState->GetUniqueId();
	const FUniqueNetIdPtr NetId = UniqueId.IsV1() ? UniqueId.GetUniqueNetId() : nullptr;
	return NetId.IsValid() ? NetId->ToString() : PlayerState->GetPlayerName();
}

void UCourierStatsComponent::SaveRunState() const
{
	const FString Key = GetRunKey();
	UWeirdPackageGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance<UWeirdPackageGameInstance>() : nullptr;
	if (GameInstance && !Key.IsEmpty())
	{
		GameInstance->StoreCourierUpgrades(Key, Upgrades);
	}
}

void UCourierStatsComponent::LoadRunState()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	const FString Key = GetRunKey();
	const UWeirdPackageGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance<UWeirdPackageGameInstance>() : nullptr;
	if (!GameInstance || Key.IsEmpty())
	{
		return;
	}
	if (const FCourierUpgradeState* Saved = GameInstance->FindCourierUpgrades(Key))
	{
		Upgrades = *Saved;
		ApplyUpgradeEffects();
		Stamina = GetMaxStamina();
		if (AWeirdPackageCharacter* Courier = GetCourier(); Courier && Courier->HealthComponent)
		{
			Courier->HealthComponent->ResetHealth();
		}
		OnUpgradesChanged.Broadcast();
		GetOwner()->ForceNetUpdate();
	}
}

void UCourierStatsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UCourierStatsComponent, Stamina, COND_OwnerOnly);
	DOREPLIFETIME(UCourierStatsComponent, Upgrades);
}

#undef LOCTEXT_NAMESPACE
