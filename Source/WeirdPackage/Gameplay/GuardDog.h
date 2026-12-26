// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WeirdPackage/Gameplay/Neighborhood/YardHazard.h"
#include "GuardDog.generated.h"

class UCapsuleComponent;
class UMaterialInterface;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class AWeirdPackageCharacter;
class UDamageType;

UENUM(BlueprintType)
enum class EGuardDogMood : uint8
{
	Stand,
	/** Walking about with the nose down. */
	Sniff,
	Shake,
	Chase,
	/** Trotting back to the kennel after losing someone. */
	Return
};

/** The dog's house: tells players from outside that this yard has a dog. Placed by the dog (server). */
UCLASS(NotPlaceable)
class WEIRDPACKAGE_API AGuardDogKennel : public AActor
{
	GENERATED_BODY()

public:
	AGuardDogKennel();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kennel")
	TObjectPtr<UStaticMeshComponent> Mesh;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGuardDogAttack);

/**
 * Server-authoritative house guard. Placed by the neighbourhood generator it has a kennel by the house wall and sniffs
 * about the front lawn; it chases players inside the fence at once and trots back when they leave. Placed by hand it
 * stands where it is and chases anyone within DetectionRadius.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AGuardDog : public AYardHazard
{
	GENERATED_BODY()

public:
	AGuardDog();

	/** What bumps into things. Its underside is a little above the ground, so steps do not stop the dog. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dog")
	TObjectPtr<UCapsuleComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dog")
	TObjectPtr<USkeletalMeshComponent> Dog;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dog")
	TObjectPtr<USkeletalMeshComponent> Collar;

	/** Coats and the collar that goes with each: yellow / red collar, black / broken chain, muddy / rope. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dog|Look")
	TArray<TObjectPtr<UMaterialInterface>> Coats;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dog|Look")
	TArray<TObjectPtr<USkeletalMesh>> Collars;

	/** Index into Coats. Yard dogs get theirs from the house, so it stays the same all round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Coat, Category = "Dog|Look")
	int32 Coat = 1;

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
	float ReturnSpeed = 200.0f;

	/** Sniffing about while nobody is in the yard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Yard", meta = (ClampMin = "0.0"))
	float SniffSpeed = 76.0f;

	/** It stays this close to its spot in front of the kennel while sniffing about. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Yard", meta = (ClampMin = "0.0"))
	float RoamRadius = 420.0f;

	/** Seconds it stands between walks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Yard")
	FVector2D StandTime = FVector2D(1.5f, 4.0f);

	/** Kennel: from the house front toward the road, and to the side of the door. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dog|Yard")
	FVector2D KennelPlace = FVector2D(75.0f, 390.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Attack", meta = (ClampMin = "0.0"))
	float AttackDamage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Attack", meta = (ClampMin = "0.1"))
	float AttackCooldown = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dog|Attack")
	TSubclassOf<UDamageType> DamageType;

	/** Yard dogs per hazard level (hand-placed dogs keep ChaseSpeed / AttackDamage / AttackCooldown). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dog|Level")
	FYardHazardLevelValue ChaseSpeedByLevel = FYardHazardLevelValue(220.0f, 280.0f, 340.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dog|Level")
	FYardHazardLevelValue AttackDamageByLevel = FYardHazardLevelValue(15.0f, 20.0f, 30.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dog|Level")
	FYardHazardLevelValue AttackCooldownByLevel = FYardHazardLevelValue(2.0f, 1.5f, 1.0f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Dog|State")
	TObjectPtr<AWeirdPackageCharacter> TargetCharacter;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Dog|State")
	EGuardDogMood Mood = EGuardDogMood::Stand;

	/** Every machine: how fast the dog is seen to move (cm/s) and turn (deg/s). Drives the clips. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Dog|State")
	float ShownSpeed = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Dog|State")
	float ShownTurnRate = 0.0f;

	UPROPERTY(BlueprintAssignable, Category = "Dog|Events")
	FGuardDogAttack OnDogAttack;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_Coat();

	void FindTarget();
	void ChaseTarget(float DeltaSeconds);
	void AttackTarget();

	/** Server: what it does while nobody is in the yard. */
	void Roam(float DeltaSeconds);
	void SetMood(EGuardDogMood NewMood, float Seconds);
	bool PickRoamPoint();

	/** Server: one step along Direction (flat), sliding along walls and going round what it cannot slide past. */
	void Step(const FVector& Direction, float Distance, float DeltaSeconds);
	void TurnToward(const FVector& Direction, float DegreesPerSecond, float DeltaSeconds);
	FVector KeepInYard(const FVector& Location) const;
	void StayOnGround(float DeltaSeconds);

	/** Every machine: smooths replicated movement and tells the clips how the dog moves. */
	void UpdateLook(float DeltaSeconds);
	class UGuardDogAnimInstance* GetDogAnimation() const;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBite();

	/** Every machine: barks and growls while TargetCharacter (replicated) is set. */
	void UpdateVoice(float DeltaSeconds);
	bool IsValidTarget(const AWeirdPackageCharacter* Candidate) const;

	float TimeUntilNextAttack = 0.0f;
	FVector HomeLocation = FVector::ZeroVector;
	FVector RoamPoint = FVector::ZeroVector;
	float MoodTimeLeft = 0.0f;
	float BlockedTime = 0.0f;
	float DetourTime = 0.0f;
	float DetourSide = 1.0f;

	UPROPERTY(Transient)
	TObjectPtr<AGuardDogKennel> Kennel;

	// Local looks.
	FVector ShownLocation = FVector::ZeroVector;
	float ShownYaw = 0.0f;
	EGuardDogMood ShownMood = EGuardDogMood::Stand;

	// Local sound.
	bool bWasChasing = false;
	float SinceVoice = 100.0f;
	float NextVoiceGap = 0.0f;
};
