// Copyright Epic Games, Inc. All Rights Reserved.

#include "GuardDog.h"

#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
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

void AGuardDog::ApplyHazardLevel(int32 Level)
{
	ChaseSpeed = FMath::Max(0.0f, ChaseSpeedByLevel.Get(Level));
	AttackDamage = FMath::Max(0.0f, AttackDamageByLevel.Get(Level));
	AttackCooldown = FMath::Max(0.1f, AttackCooldownByLevel.Get(Level));
}

void AGuardDog::BeginPlay()
{
	Super::BeginPlay();
	TimeUntilNextAttack = 0.0f;
	HomeLocation = GetActorLocation();
}

bool AGuardDog::IsValidTarget(const AWeirdPackageCharacter* Candidate) const
{
	if (!IsValid(Candidate) || !Candidate->HealthComponent || Candidate->HealthComponent->bIsDowned)
	{
		return false;
	}
	return HasYard()
		? IsInsideYard(Candidate->GetActorLocation(), YardDetectionMargin)
		: FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation()) <= FMath::Square(DetectionRadius);
}

void AGuardDog::ReturnHome(float DeltaSeconds)
{
	const FVector ToHome = HomeLocation - GetActorLocation();
	const float Distance = ToHome.Size2D();
	if (Distance <= 20.0f)
	{
		return;
	}
	const FVector Direction = FVector(ToHome.X, ToHome.Y, 0.0f) / Distance;
	SetActorLocation(GetActorLocation() + Direction * FMath::Min(ReturnSpeed * DeltaSeconds, Distance), true);
	SetActorRotation(Direction.Rotation());
}

void AGuardDog::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVoice(DeltaSeconds);

	if (!HasAuthority())
	{
		return;
	}

	TimeUntilNextAttack = FMath::Max(0.0f, TimeUntilNextAttack - DeltaSeconds);
	if (!IsValidTarget(TargetCharacter))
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
	else if (HasYard())
	{
		ReturnHome(DeltaSeconds);
	}
}

void AGuardDog::FindTarget()
{
	TargetCharacter = nullptr;
	// Yard dogs take the closest player inside the fence, however far that is.
	float ClosestDistanceSquared = HasYard() ? TNumericLimits<float>::Max() : FMath::Square(DetectionRadius);

	for (TActorIterator<AWeirdPackageCharacter> It(GetWorld()); It; ++It)
	{
		AWeirdPackageCharacter* Candidate = *It;
		if (!IsValidTarget(Candidate))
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
	MulticastBite();
}

void AGuardDog::MulticastBite_Implementation()
{
	UGameSoundSet::Play(this, &UGameSoundSet::DogBite, GetActorLocation());
	SinceVoice = 0.0f;
}

void AGuardDog::UpdateVoice(float DeltaSeconds)
{
	SinceVoice += DeltaSeconds;
	const bool bChasing = IsValid(TargetCharacter);
	// At once when it notices someone, unless it has only just barked (a player hopping in and out of the yard).
	if (bChasing && SinceVoice >= (bWasChasing ? NextVoiceGap : 1.5f))
	{
		if (const UGameSoundSet* Sounds = UGameSoundSet::Get(this))
		{
			NextVoiceGap = FMath::FRandRange(Sounds->DogVoiceGap.X, Sounds->DogVoiceGap.Y);
		}
		SinceVoice = 0.0f;
		UGameSoundSet::Play(this, &UGameSoundSet::DogVoice, GetActorLocation());
	}
	bWasChasing = bChasing;
}

void AGuardDog::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGuardDog, TargetCharacter);
}
