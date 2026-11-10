// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WeirdPackage/Gameplay/Neighborhood/YardHazard.h"
#include "GuardDog.generated.h"

class UStaticMeshComponent;
class AWeirdPackageCharacter;
class UDamageType;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGuardDogAttack);

/**
 * Simple server-authoritative house guard. A Blueprint child can provide the dog mesh and audio.
 * Placed by the neighbourhood generator it guards its yard: it only chases players inside the fence
 * and walks back to its spot when they leave. Placed by hand it chases anyone within DetectionRadius.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AGuardDog : public AYardHazard
{
	GENERATED_BODY()

public:
	AGuardDog();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dog")
	TObjectPtr<UStaticMeshComponent> DogMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Detection", meta = (ClampMin = "0.0"))
	float DetectionRadius = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Detection", meta = (ClampMin = "0.0"))
	float AttackDistance = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Movement", meta = (ClampMin = "0.0"))
	float ChaseSpeed = 280.0f;

	/** Yard dogs notice players this far outside the fence (they still cannot pass it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Yard", meta = (ClampMin = "0.0"))
	float YardDetectionMargin = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Yard", meta = (ClampMin = "0.0"))
	float ReturnSpeed = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Attack", meta = (ClampMin = "0.0"))
	float AttackDamage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Attack", meta = (ClampMin = "0.1"))
	float AttackCooldown = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Attack")
	TSubclassOf<UDamageType> DamageType;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Dog|State")
	TObjectPtr<AWeirdPackageCharacter> TargetCharacter;

	UPROPERTY(BlueprintAssignable, Category = "Dog|Events")
	FGuardDogAttack OnDogAttack;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	void FindTarget();
	void ChaseTarget(float DeltaSeconds);
	void AttackTarget();
	void ReturnHome(float DeltaSeconds);
	bool IsValidTarget(const AWeirdPackageCharacter* Candidate) const;

	float TimeUntilNextAttack = 0.0f;
	FVector HomeLocation = FVector::ZeroVector;
};
