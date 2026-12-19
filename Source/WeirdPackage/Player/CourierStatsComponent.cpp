// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierStatsComponent.h"

#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "PlayerHealthComponent.h"
#include "WeirdPackageCharacter.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"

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
	if (bCheatInfiniteStamina)
	{
		Stamina = MaxStamina;
	}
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

const TArray<EShopItemEffect>& UCourierStatsComponent::GetToolOrder()
{
	static const TArray<EShopItemEffect> Order = { EShopItemEffect::Cushion, EShopItemEffect::Tape };
	return Order;
}

int32 UCourierStatsComponent::GetToolCount(EShopItemEffect Tool) const
{
	switch (Tool)
	{
	case EShopItemEffect::Cushion: return Upgrades.CushionCount;
	case EShopItemEffect::Tape: return Upgrades.TapeCount;
	default: return 0;
	}
}

bool UCourierStatsComponent::CanApplyShopItem(const UShopItemDefinition* Item, FText& OutReason) const
{
	if (!Item)
	{
		return false;
	}
	int32 Current = 0;
	bool bCarried = false;
	switch (Item->Effect)
	{
	case EShopItemEffect::HealthUpgrade: Current = Upgrades.HealthLevel; break;
	case EShopItemEffect::StaminaUpgrade: Current = Upgrades.StaminaLevel; break;
	case EShopItemEffect::SpeedUpgrade: Current = Upgrades.SpeedLevel; break;
	case EShopItemEffect::FlashlightUpgrade: Current = Upgrades.FlashlightLevel; break;
	case EShopItemEffect::HealKit: Current = Upgrades.HealKits; bCarried = true; break;
	case EShopItemEffect::Cushion: Current = Upgrades.CushionCount; bCarried = true; break;
	case EShopItemEffect::Tape: Current = Upgrades.TapeCount; bCarried = true; break;
	case EShopItemEffect::UniformColor: return true;
	// A team tool: the box rolls out a cart (AShopItemBox); the team limit is checked when ordering.
	case EShopItemEffect::HandCart: return true;
	}
	if (Current >= Item->MaxCount)
	{
		OutReason = bCarried
			? FText::Format(LOCTEXT("CarryFull", "{0}개까지 들 수 있습니다"), Item->MaxCount)
			: LOCTEXT("MaxLevel", "이미 최고 단계입니다");
		return false;
	}
	return true;
}

bool UCourierStatsComponent::ApplyShopItem(const UShopItemDefinition* Item, int32 ColorIndex)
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
	case EShopItemEffect::FlashlightUpgrade:
		++Upgrades.FlashlightLevel;
		Upgrades.FlashlightBonus += Item->EffectAmount;
		break;
	case EShopItemEffect::HealKit:
		++Upgrades.HealKits;
		HealKitHealAmount = Item->EffectAmount;
		break;
	case EShopItemEffect::Cushion:
		++Upgrades.CushionCount;
		CushionImpactScale = FMath::Clamp(Item->EffectAmount, 0.0f, 1.0f);
		break;
	case EShopItemEffect::Tape:
		++Upgrades.TapeCount;
		break;
	case EShopItemEffect::UniformColor:
		Upgrades.bHasUniformColor = true;
		Upgrades.UniformColor = Item->ColorChoices.IsValidIndex(ColorIndex) ? Item->ColorChoices[ColorIndex]
			: (Item->ColorChoices.Num() > 0 ? Item->ColorChoices[0] : Item->BoxColor);
		break;
	case EShopItemEffect::HandCart:
		// Not a courier upgrade (AShopItemBox spawns the cart).
		return false;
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

void UCourierStatsComponent::RequestUseSelectedTool()
{
	const TArray<EShopItemEffect>& Order = GetToolOrder();
	if (!Order.IsValidIndex(SelectedToolSlot))
	{
		return;
	}
	const EShopItemEffect Tool = Order[SelectedToolSlot];
	if (GetToolCount(Tool) <= 0)
	{
		LastToolMessage = LOCTEXT("NoTool", "그 도구가 없습니다");
		bLastToolMessageGood = false;
		LastToolMessageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		return;
	}
	ServerUseTool(Tool);
}

void UCourierStatsComponent::ServerUseTool_Implementation(EShopItemEffect Tool)
{
	AWeirdPackageCharacter* Courier = GetCourier();
	FText Message;
	const bool bUsed = UseToolOnPackage(Tool, Courier ? Courier->GetHeldPackage() : nullptr, Message);
	ClientToolResult(bUsed, Message);
}

bool UCourierStatsComponent::UseToolOnPackage(EShopItemEffect Tool, ADeliveryPackage* Package, FText& OutMessage)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	if (GetToolCount(Tool) <= 0)
	{
		OutMessage = LOCTEXT("NoToolServer", "그 도구가 없습니다");
		return false;
	}
	if (!IsValid(Package))
	{
		OutMessage = LOCTEXT("NoBox", "상자를 들고 써야 합니다");
		return false;
	}

	bool bUsed = false;
	if (Tool == EShopItemEffect::Cushion)
	{
		bUsed = Package->ApplyCushion(CushionImpactScale);
		OutMessage = bUsed ? LOCTEXT("Cushioned", "완충재를 감았습니다") : LOCTEXT("CushionFail", "이미 완충재가 있거나 감을 수 없는 상자입니다");
		if (bUsed)
		{
			--Upgrades.CushionCount;
		}
	}
	else if (Tool == EShopItemEffect::Tape)
	{
		bUsed = Package->RepairDamage();
		OutMessage = bUsed ? LOCTEXT("Taped", "테이프로 고쳤습니다") : LOCTEXT("TapeFail", "고칠 데가 없는 상자입니다");
		if (bUsed)
		{
			--Upgrades.TapeCount;
		}
	}
	if (bUsed)
	{
		UE_LOG(LogTemp, Display, TEXT("[Shop] tool %d used on %s"), static_cast<int32>(Tool), *Package->GetName());
		SaveRunState();
		OnUpgradesChanged.Broadcast();
		GetOwner()->ForceNetUpdate();
	}
	return bUsed;
}

void UCourierStatsComponent::ClientToolResult_Implementation(bool bUsed, const FText& Message)
{
	LastToolMessage = Message;
	bLastToolMessageGood = bUsed;
	LastToolMessageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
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
	// The body first: changing the mesh drops the uniform tint, which ApplyShopLook then puts back.
	Courier->ApplyCourierLook(Upgrades.CourierLook);
	Courier->ApplyShopLook(Upgrades.FlashlightBonus, Upgrades.bHasUniformColor, Upgrades.UniformColor);
}

void UCourierStatsComponent::SetCourierLook(int32 LookIndex)
{
	AWeirdPackageCharacter* Courier = GetCourier();
	if (!Courier || !Courier->HasAuthority() || Courier->GetCourierLookCount() <= 0)
	{
		return;
	}
	const int32 NewLook = FMath::Clamp(LookIndex, 0, Courier->GetCourierLookCount() - 1);
	if (NewLook == Upgrades.CourierLook)
	{
		return;
	}
	Upgrades.CourierLook = NewLook;
	SaveRunState();
	ApplyUpgradeEffects();
	OnUpgradesChanged.Broadcast();
	GetOwner()->ForceNetUpdate();
}

void UCourierStatsComponent::OnRep_Upgrades()
{
	if (AWeirdPackageCharacter* Courier = GetCourier())
	{
		Courier->ApplyMovementSpeed();
		Courier->ApplyCourierLook(Upgrades.CourierLook);
		Courier->ApplyShopLook(Upgrades.FlashlightBonus, Upgrades.bHasUniformColor, Upgrades.UniformColor);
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
	// Auto tests: -WPCourierLook=N makes every courier look N once its state is loaded (B/C/D checks, 2026-12-15).
	ON_SCOPE_EXIT
	{
		int32 TestLook = INDEX_NONE;
		if (FParse::Value(FCommandLine::Get(), TEXT("WPCourierLook="), TestLook) && TestLook >= 0)
		{
			SetCourierLook(TestLook);
		}
	};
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
