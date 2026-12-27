// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "RobotMowerHazard.generated.h"

class AWeirdPackageCharacter;
class ADeliveryPackage;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Yard hazard: a robot lawn mower gone wild in the front yard. It drives straight and turns away at the yard edge;
 * from level 2 it veers toward players it notices. Touching it hurts, makes the player drop their package and
 * throws them back; packages on the lawn are knocked flying (and can break on landing). It stops briefly and
 * backs off after each hit. The server drives it; its position replicates.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ARobotMowerHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	ARobotMowerHazard();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	/** Carries everything that is seen. On clients it glides between the server's position updates. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower")
	TObjectPtr<USceneComponent> LookRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Spinning blade disc under the front of the body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower")
	TObjectPtr<UStaticMeshComponent> Blade;

	/** Blinking warning light on top. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower")
	TObjectPtr<UStaticMeshComponent> WarningLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower|Level")
	FYardHazardLevelValue SpeedByLevel = FYardHazardLevelValue(400.0f, 540.0f, 660.0f);

	/** It steers toward a player inside the yard within this distance (0 = never chases). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower|Level")
	FYardHazardLevelValue ChaseDistanceByLevel = FYardHazardLevelValue(0.0f, 300.0f, 600.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower|Level")
	FYardHazardLevelValue DamageByLevel = FYardHazardLevelValue(10.0f, 15.0f, 20.0f);

	/** Degrees per second it can turn while chasing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "0.0"))
	float ChaseTurnRate = 90.0f;

	/** Horizontal distance from its centre that counts as a hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "10.0"))
	float HitRadius = 75.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "0.0"))
	float PlayerKnockbackSpeed = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "0.0"))
	float PackageKnockSpeed = 550.0f;

	/** Seconds before the same player or package can be hit again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "0.0"))
	float HitCooldown = 1.5f;

	/** Seconds it stands still after a hit before driving off the other way. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "0.0"))
	float PauseAfterHit = 0.8f;

	/** Kept between the mower and the fence or the house wall. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Robot Mower", meta = (ClampMin = "0.0"))
	float EdgeMargin = 70.0f;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastMowerHit(FVector Location, bool bHitPlayer);

	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Robot Mower", meta = (DisplayName = "On Mower Hit"))
	void BP_OnMowerHit(FVector Location, bool bHitPlayer);

private:
	void Drive(float DeltaSeconds);
	/** Clients: the actor moves in steps (one per network update), the look must not. */
	void UpdateLook(float DeltaSeconds);
	void HitThingsInReach();
	bool FindChaseTarget(FVector2D& OutYardTarget) const;
	FVector2D ToYard(const FVector& WorldLocation) const;

	float Speed = 200.0f;
	float ChaseDistance = 300.0f;
	float Damage = 15.0f;

	// Server driving state, in yard space (X toward the road).
	FVector2D YardPosition = FVector2D::ZeroVector;
	float HeadingDegrees = 0.0f;
	float PauseTimeLeft = 0.0f;
	TMap<TWeakObjectPtr<AActor>, float> RecentHits;

	// Local looks.
	FVector ShownLocation = FVector::ZeroVector;
	float ShownYaw = 0.0f;
	/** Where the last update from the server put it, and how long ago that was. */
	FVector ReceivedLocation = FVector::ZeroVector;
	float SinceReceived = 1.0f;
	float BladeAngle = 0.0f;
	float LightTime = 0.0f;
};
