// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierMovementComponent.h"

#include "WeirdPackageCharacter.h"

bool UCourierMovementComponent::GetBlockedDirection(FVector& OutDirection) const
{
	const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(CharacterOwner);
	return Courier && Courier->IsHeldPackageBlockingWalk(OutDirection);
}

FVector UCourierMovementComponent::ConstrainInputAcceleration(const FVector& InputAcceleration) const
{
	FVector Result = Super::ConstrainInputAcceleration(InputAcceleration);
	FVector Blocked;
	if (GetBlockedDirection(Blocked))
	{
		const float Into = Result | Blocked;
		if (Into > 0.0f)
		{
			// Pushing mostly into the box stops outright. Taking away only the part toward it left a small sideways push
			// (the box sits a little off the walking line) that built up to a 2 m/s slide along the wall, dragging the box
			// to the side of the body.
			if (Into >= Result.Size() * BlockedFullStopCos)
			{
				return FVector::ZeroVector;
			}
			Result -= Blocked * Into;
		}
	}
	return Result;
}

void UCourierMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
	// Input alone would still let the remaining walking speed carry the body on into the box.
	FVector Blocked;
	if (GetBlockedDirection(Blocked))
	{
		const float Into = Velocity | Blocked;
		if (Into > 0.0f)
		{
			Velocity -= Blocked * Into;
		}
	}
}
