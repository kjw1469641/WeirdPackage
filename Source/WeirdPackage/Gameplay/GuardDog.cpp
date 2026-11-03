// Copyright Epic Games, Inc. All Rights Reserved.

#include "GuardDog.h"

#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "Kismet/GameplayStatics.h"

AGuardDog::AGuardDog()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	DogMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DogMesh"));
	SetRootComponent(DogMesh);
	DogMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

void AGuardDog::BeginPlay()
{
	Super::BeginPlay();
	TimeUntilNextAttack = 0.0f;
}

void AGuardDog::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority())
	{
		return;
	}

	TimeUntilNextAttack = FMath::Max(0.0f, TimeUntilNextAttack - DeltaSeconds);
	if (!IsValid(TargetCharacter) || !TargetCharacter->HealthComponent || TargetCharacter->HealthComponent->bIsDowned
		|| FVector::DistSquared(GetActorLocation(), TargetCharacter->GetActorLocation()) > FMath::Square(DetectionRadius))
	{
		FindTarget();
	}

	if (IsValid(TargetCharacter))
	{
		ChaseTarget(DeltaSeconds);
		if (FVector::DistSquared(GetActorLocation(), TargetCharacter->GetActorLocation()) <= FMath::Square(AttackDistance))
		{
			AttackTarget();
		}
	}
}

void AGuardDog::FindTarget()
{
	TargetCharacter = nullptr;
	float ClosestDistanceSquared = FMath::Square(DetectionRadius);

	for (TActorIterator<AWeirdPackageCharacter> It(GetWorld()); It; ++It)
	{
		AWeirdPackageCharacter* Candidate = *It;
		if (!IsValid(Candidate) || !Candidate->HealthComponent || Candidate->HealthComponent->bIsDowned)
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
		if (DistanceSquared <= ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			TargetCharacter = Candidate;
		}
	}
}

void AGuardDog::ChaseTarget(float DeltaSeconds)
{
	const FVector ToTarget = TargetCharacter->GetActorLocation() - GetActorLocation();
	const float Distance = ToTarget.Size();
	if (Distance <= AttackDistance || Distance <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const FVector Direction = ToTarget / Distance;
	SetActorLocation(GetActorLocation() + Direction * ChaseSpeed * DeltaSeconds, true);
	SetActorRotation(Direction.Rotation());
}

void AGuardDog::AttackTarget()
{
	if (TimeUntilNextAttack > 0.0f || !IsValid(TargetCharacter))
	{
		return;
	}

	TSubclassOf<UDamageType> AppliedDamageType = DamageType;
	if (!AppliedDamageType)
	{
		AppliedDamageType = UDamageType::StaticClass();
	}
	UGameplayStatics::ApplyDamage(TargetCharacter, AttackDamage, nullptr, this, AppliedDamageType);
	TimeUntilNextAttack = AttackCooldown;
	OnDogAttack.Broadcast();
}

void AGuardDog::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGuardDog, TargetCharacter);
}
