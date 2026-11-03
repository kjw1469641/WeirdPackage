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

void UPlayerHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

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
