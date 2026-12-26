// Copyright Epic Games, Inc. All Rights Reserved.

#include "FaultyGateHazard.h"

#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

void AFaultyGateHazard::ApplyHazardLevel(int32 Level)
{
	LockChance = FMath::Clamp(LockChanceByLevel.Get(Level), 0.0f, 1.0f);
	SlamChance = FMath::Clamp(SlamChanceByLevel.Get(Level), 0.0f, 1.0f);
}

void AFaultyGateHazard::Tick(float DeltaSeconds)
{
	if (HasAuthority())
	{
		UpdateGateLogic(DeltaSeconds);
	}
	Super::Tick(DeltaSeconds);
}

void AFaultyGateHazard::UpdateGateLogic(float DeltaSeconds)
{
	if (bLocked)
	{
		LockTimeLeft -= DeltaSeconds;
		if (LockTimeLeft > 0.0f)
		{
			return;
		}
		// The lock ran out: the next approach opens without another lock roll.
		bSkipLockRoll = true;
		Cooldown = 0.0f;
		SetLocked(false);
	}

	Cooldown = FMath::Max(0.0f, Cooldown - DeltaSeconds);
	const APawn* NearPlayer = FindNearPlayer();
	if (!IsGateOpen())
	{
		if (NearPlayer && Cooldown <= 0.0f)
		{
			if (!bSkipLockRoll && FMath::FRand() < LockChance)
			{
				LockTimeLeft = LockDuration;
				SetLocked(true);
			}
			else
			{
				SetOpenSide(SideAwayFrom(NearPlayer->GetActorLocation()));
			}
			bSkipLockRoll = false;
		}
		return;
	}

	IdleTime = NearPlayer ? 0.0f : IdleTime + DeltaSeconds;
	if (IdleTime >= CloseDelay)
	{
		Cooldown = ReopenDelay;
		SetOpenSide(0);
		return;
	}
	SlamTimer += DeltaSeconds;
	if (SlamTimer >= SlamCheckInterval)
	{
		SlamTimer = 0.0f;
		if (FMath::FRand() < SlamChance)
		{
			Slam();
		}
	}
}

void AFaultyGateHazard::SetLocked(bool bNewLocked)
{
	if (bLocked != bNewLocked)
	{
		bLocked = bNewLocked;
		OnRep_Locked();
		ForceNetUpdate();
	}
}

void AFaultyGateHazard::OnRep_Locked()
{
	BP_OnGateLockChanged(bLocked);
}

void AFaultyGateHazard::OnGateMoved()
{
	Super::OnGateMoved();
	if (IsGateOpen())
	{
		// However it was opened (walking up, knocking, a pushed package), the next slam and close start from here.
		bSlamming = false;
		IdleTime = 0.0f;
		SlamTimer = 0.0f;
	}
}

void AFaultyGateHazard::Slam()
{
	Cooldown = ReopenDelay;
	SetOpenSide(0);
	ShoveGatewayOccupants();
	MulticastSlam();
}

void AFaultyGateHazard::MulticastSlam_Implementation()
{
	bSlamming = true;
	BP_OnGateSlammed();
}

void AFaultyGateHazard::ShoveGatewayOccupants()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FTransform GateTransform = GetActorTransform();
	const FVector Center = GateTransform.TransformPosition(FVector(0.0f, 0.0f, GateHeight * 0.5f));
	const FVector HalfExtent(80.0f, GateWidth * 0.5f + 10.0f, GateHeight * 0.5f);
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_Pawn);
	ObjectTypes.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FaultyGateSlam), false, this);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, GateTransform.GetRotation(), ObjectTypes,
		FCollisionShape::MakeBox(HalfExtent), QueryParams);

	TSet<AActor*> Shoved;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!IsValid(Actor) || Shoved.Contains(Actor))
		{
			continue;
		}
		Shoved.Add(Actor);
		// Push to whichever side of the gate line it is on (road side is +X).
		const float Side = GateTransform.InverseTransformPosition(Actor->GetActorLocation()).X >= 0.0f ? 1.0f : -1.0f;
		const FVector Away = GateTransform.GetRotation().GetForwardVector() * Side;
		if (ADeliveryPackage* Package = Cast<ADeliveryPackage>(Actor))
		{
			if (!IsValid(Package->HoldingCharacter) && Package->PackageMesh && Package->PackageMesh->IsSimulatingPhysics())
			{
				Package->PackageMesh->AddImpulse(Away * SlamPackageSpeed + FVector::UpVector * 200.0f, NAME_None, true);
			}
		}
		else if (ACharacter* Character = Cast<ACharacter>(Actor))
		{
			Character->LaunchCharacter(Away * SlamPlayerSpeed + FVector::UpVector * 200.0f, true, true);
		}
	}
}

const APawn* AFaultyGateHazard::FindNearPlayer() const
{
	const APawn* Nearest = nullptr;
	float NearestDistance = OpenDistance + GateWidth * 0.5f;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		const float Distance = Pawn ? FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) : UE_BIG_NUMBER;
		if (Distance <= NearestDistance)
		{
			Nearest = Pawn;
			NearestDistance = Distance;
		}
	}
	return Nearest;
}

FText AFaultyGateHazard::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return bLocked
		? NSLOCTEXT("FaultyGate", "PromptLocked", "잠긴 대문 두드리기")
		: Super::GetInteractionPrompt_Implementation(InteractingCharacter);
}

void AFaultyGateHazard::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || IsGateOpen() || !IsValid(InteractingCharacter))
	{
		return;
	}
	// Knocking always gets the gate open, even through a lock or the reopen delay.
	LockTimeLeft = 0.0f;
	Cooldown = 0.0f;
	bSkipLockRoll = false;
	SetLocked(false);
	SetOpenSide(SideAwayFrom(InteractingCharacter->GetActorLocation()));
}

void AFaultyGateHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFaultyGateHazard, bLocked);
}
