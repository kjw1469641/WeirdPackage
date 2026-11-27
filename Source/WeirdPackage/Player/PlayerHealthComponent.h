// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerHealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPlayerHealthChanged, float, CurrentHealth, float, DamageAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPlayerDowned);

/** Reusable health state for a delivery player. */
UCLASS(ClassGroup = (Delivery), BlueprintType, meta = (BlueprintSpawnableComponent))
class WEIRDPACKAGE_API UPlayerHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerHealthComponent();

	/** Base value in the blueprint; the courier's health upgrades raise it at runtime (replicated for the HUD). */
	UPROPERTY(EditDefaultsOnly, Replicated, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentHealth, Category = "Health")
	float CurrentHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Downed, Category = "Health")
	bool bIsDowned = false;

	UPROPERTY(BlueprintAssignable, Category = "Health|Events")
	FPlayerHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Health|Events")
	FPlayerDowned OnDowned;

	/** Applies positive damage and returns the actual damage taken. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	float ApplyDamage(float DamageAmount);

	UFUNCTION(BlueprintCallable, Category = "Health")
	void ResetHealth();

	/** Server: restores health (not while downed) and returns the amount actually healed. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	float Heal(float Amount);

	/** Server: changes the maximum; the gained amount is also added to current health. */
	void SetMaxHealth(float NewMaxHealth);

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_CurrentHealth(float PreviousHealth);

	UFUNCTION()
	void OnRep_Downed();
};
