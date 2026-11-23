// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CourierMovementComponent.generated.h"

/**
 * Character movement for AWeirdPackageCharacter. The carried box does not collide with its own carrier
 * (AWeirdPackageCharacter::UpdateHeldPackageBodyIgnore), so a wall in front used to push it back into the body while
 * the carrier kept walking. Once the box is held against something and has come back to the body front, walking
 * toward it stops (input and velocity); sliding sideways and stepping back still work. Runs the same on the owning
 * client (prediction) and the server.
 */
UCLASS()
class WEIRDPACKAGE_API UCourierMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual FVector ConstrainInputAcceleration(const FVector& InputAcceleration) const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

	/** Walking input within this angle of the blocked direction (cos, 0.7 = 45 degrees) stops entirely instead of sliding. */
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockedFullStopCos = 0.7f;

private:
	/** Horizontal direction toward the carried box while it is pushed back against the body (no motion allowed that way). */
	bool GetBlockedDirection(FVector& OutDirection) const;
};
