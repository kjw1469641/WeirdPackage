// Copyright Epic Games, Inc. All Rights Reserved.

#include "PlayerHealthComponent.h"

#include "Net/UnrealNetwork.h"

UPlayerHealthComponent::UPlayerHealthComponent()
{
	SetIsReplicatedByDefault(true);
}

void UPlayerHealthComponent::BeginPlay()
{
	Super::BeginPlay();
	CurrentHealth = MaxHealth;
}

float UPlayerHealthComponent::ApplyDamage(float DamageAmount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDowned || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float PreviousHealth = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth - DamageAmount, 0.0f, MaxHealth);
	const float ActualDamage = PreviousHealth - CurrentHealth;
	OnHealthChanged.Broadcast(CurrentHealth, ActualDamage);

	if (CurrentHealth <= 0.0f)
	{
		bIsDowned = true;
		OnDowned.Broadcast();
	}

	return ActualDamage;
}

void UPlayerHealthComponent::ResetHealth()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	CurrentHealth = MaxHealth;
	bIsDowned = false;
	OnHealthChanged.Broadcast(CurrentHealth, 0.0f);
}

float UPlayerHealthComponent::Heal(float Amount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || bIsDowned || Amount <= 0.0f)
	{
		return 0.0f;
	}
	const float PreviousHealth = CurrentHealth;
	CurrentHealth = FMath::Min(CurrentHealth + Amount, MaxHealth);
	const float Healed = CurrentHealth - PreviousHealth;
	if (Healed > 0.0f)
	{
		OnHealthChanged.Broadcast(CurrentHealth, -Healed);
	}
	return Healed;
}

void UPlayerHealthComponent::SetMaxHealth(float NewMaxHealth)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	NewMaxHealth = FMath::Max(1.0f, NewMaxHealth);
	const float Gained = NewMaxHealth - MaxHealth;
	MaxHealth = NewMaxHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth + FMath::Max(0.0f, Gained), 0.0f, MaxHealth);
	OnHealthChanged.Broadcast(CurrentHealth, 0.0f);
}

void UPlayerHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPlayerHealthComponent, MaxHealth);
	DOREPLIFETIME(UPlayerHealthComponent, CurrentHealth);
	DOREPLIFETIME(UPlayerHealthComponent, bIsDowned);
}

void UPlayerHealthComponent::OnRep_CurrentHealth(float PreviousHealth)
{
	OnHealthChanged.Broadcast(CurrentHealth, PreviousHealth - CurrentHealth);
}

void UPlayerHealthComponent::OnRep_Downed()
{
	OnDowned.Broadcast();
}
