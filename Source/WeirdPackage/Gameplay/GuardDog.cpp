// Copyright Epic Games, Inc. All Rights Reserved.

#include "GuardDog.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GuardDogAnimInstance.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/Neighborhood/NeighborhoodGenerator.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	/** The model stands 95 cm at the shoulder; the game's dog 71 cm. */
	constexpr float DogScale = 0.75f;
	constexpr float DogBodyRadius = 26.0f;
	/** Centre of the collision body above the ground: its underside clears the porch step. */
	constexpr float DogBodyHeight = 46.0f;
	/** Room for the head in front of the collision body. */
	constexpr float DogFenceClearance = 70.0f;
	/** The kennel and its bowl reach about this far from the house front. */
	constexpr float DogHomeFromKennel = 170.0f;
	constexpr float DogTurnRate = 420.0f;
	constexpr float DogStrollTurnRate = 130.0f;
	constexpr float DogBiteHeight = 170.0f;
}

AGuardDogKennel::AGuardDogKennel()
{
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(AYardHazard::HazardNetCullDistance));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/Neighborhood/GuardDog/SM_DogKennel.SM_DogKennel"));
	Mesh->SetStaticMesh(Model.Object);
}

AGuardDog::AGuardDog()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	Body = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->InitCapsuleSize(DogBodyRadius, DogBodyRadius);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->CanCharacterStepUpOn = ECB_No;

	Dog = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Dog"));
	Dog->SetupAttachment(Body);
	// The model looks along +Y.
	Dog->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -DogBodyHeight), FRotator(0.0f, -90.0f, 0.0f));
	Dog->SetRelativeScale3D(FVector(DogScale));
	Dog->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dog->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Dog->SetAnimInstanceClass(UGuardDogAnimInstance::StaticClass());
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> DogModel(TEXT("/Game/Neighborhood/GuardDog/SK_GuardDog.SK_GuardDog"));
	Dog->SetSkeletalMesh(DogModel.Object);

	Collar = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Collar"));
	Collar->SetupAttachment(Dog);
	Collar->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	for (const TCHAR* Name : { TEXT("A"), TEXT("B"), TEXT("C") })
	{
		ConstructorHelpers::FObjectFinder<UMaterialInterface> CoatFinder(*FString::Printf(TEXT("/Game/Neighborhood/GuardDog/MI_Dog_%s.MI_Dog_%s"), Name, Name));
		ConstructorHelpers::FObjectFinder<USkeletalMesh> CollarFinder(*FString::Printf(TEXT("/Game/Neighborhood/GuardDog/SK_DogCollar_%s.SK_DogCollar_%s"), Name, Name));
		Coats.Add(CoatFinder.Object);
		Collars.Add(CollarFinder.Object);
	}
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
	if (HasAuthority() && HasYard())
	{
		const float Side = YardFrame.InverseTransformPosition(GetActorLocation()).Y < 0.0f ? -1.0f : 1.0f;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Kennel = GetWorld()->SpawnActor<AGuardDogKennel>(AGuardDogKennel::StaticClass(),
			YardToWorld(FVector(HouseFrontOffset + KennelPlace.X, Side * KennelPlace.Y, 0.0f)), YardFrame.GetRotation().Rotator(), SpawnParameters);
		SetActorLocationAndRotation(YardToWorld(FVector(HouseFrontOffset + KennelPlace.X + DogHomeFromKennel, Side * KennelPlace.Y, DogBodyHeight)),
			YardFrame.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Coat = static_cast<int32>(HashCombine(GetTypeHash(Generator ? Generator->GenerationSeed : 0), GetTypeHash(HouseIndex)) % FMath::Max(Coats.Num(), 1));
	}
	HomeLocation = GetActorLocation();
	MoodTimeLeft = FMath::FRandRange(StandTime.X, StandTime.Y);
	ShownLocation = GetActorLocation();
	ShownYaw = GetActorRotation().Yaw;
	OnRep_Coat();
}

void AGuardDog::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && IsValid(Kennel))
	{
		Kennel->Destroy();
	}
	Kennel = nullptr;
	Super::EndPlay(EndPlayReason);
}

void AGuardDog::OnRep_Coat()
{
	if (Coats.IsValidIndex(Coat))
	{
		Dog->SetMaterialByName(TEXT("Dog"), Coats[Coat]);
	}
	if (Collars.IsValidIndex(Coat))
	{
		Collar->SetSkeletalMesh(Collars[Coat]);
	}
	Collar->SetLeaderPoseComponent(Dog);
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

void AGuardDog::SetMood(EGuardDogMood NewMood, float Seconds)
{
	Mood = NewMood;
	MoodTimeLeft = Seconds;
}

bool AGuardDog::PickRoamPoint()
{
	const FVector Home = YardFrame.InverseTransformPosition(HomeLocation);
	const FVector Here = YardFrame.InverseTransformPosition(GetActorLocation());
	const float Edge = YardHalfSize - DogFenceClearance - 60.0f;
	for (int32 Attempt = 0; Attempt < 12; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Distance = RoamRadius * FMath::Sqrt(FMath::FRand());
		const FVector Point(Home.X + FMath::Cos(Angle) * Distance, Home.Y + FMath::Sin(Angle) * Distance, Home.Z);
		// The front lawn only, clear of the kennel.
		if (Point.X >= Home.X - 20.0f && Point.X <= Edge && FMath::Abs(Point.Y) <= Edge && FVector::Dist2D(Point, Here) > 150.0f)
		{
			RoamPoint = YardToWorld(Point);
			return true;
		}
	}
	return false;
}

void AGuardDog::Roam(float DeltaSeconds)
{
	MoodTimeLeft -= DeltaSeconds;
	if (Mood == EGuardDogMood::Chase)
	{
		SetMood(EGuardDogMood::Return, 15.0f);
	}
	if (Mood == EGuardDogMood::Return || Mood == EGuardDogMood::Sniff)
	{
		const bool bReturning = Mood == EGuardDogMood::Return;
		const FVector ToGoal = (bReturning ? HomeLocation : RoamPoint) - GetActorLocation();
		const float Distance = ToGoal.Size2D();
		if (Distance <= 30.0f || MoodTimeLeft <= 0.0f)
		{
			SetMood(EGuardDogMood::Stand, FMath::FRandRange(StandTime.X, StandTime.Y));
			return;
		}
		// It walks where it looks, so it turns in a curve instead of on the spot.
		const FVector Direction = ToGoal.GetSafeNormal2D();
		TurnToward(Direction, bReturning ? DogTurnRate * 0.6f : DogStrollTurnRate, DeltaSeconds);
		const float Ahead = GetActorForwardVector() | Direction;
		if (Ahead > 0.3f)
		{
			Step(Distance > 120.0f ? GetActorForwardVector().GetSafeNormal2D() : Direction,
				FMath::Min((bReturning ? ReturnSpeed : SniffSpeed) * DeltaSeconds, Distance), DeltaSeconds);
		}
		return;
	}
	if (MoodTimeLeft > 0.0f)
	{
		return;
	}
	if (Mood == EGuardDogMood::Stand && FMath::FRand() < 0.2f)
	{
		SetMood(EGuardDogMood::Shake, 2.4f);
	}
	else if (Mood == EGuardDogMood::Stand && PickRoamPoint())
	{
		SetMood(EGuardDogMood::Sniff, 14.0f);
	}
	else
	{
		SetMood(EGuardDogMood::Stand, FMath::FRandRange(StandTime.X, StandTime.Y));
	}
}

FVector AGuardDog::KeepInYard(const FVector& Location) const
{
	if (!HasYard())
	{
		return Location;
	}
	FVector Local = YardFrame.InverseTransformPosition(Location);
	const float Limit = YardHalfSize - DogFenceClearance;
	Local.X = FMath::Clamp(Local.X, -Limit, Limit);
	Local.Y = FMath::Clamp(Local.Y, -Limit, Limit);
	return YardFrame.TransformPosition(Local);
}

void AGuardDog::Step(const FVector& Direction, float Distance, float DeltaSeconds)
{
	if (Distance <= 0.0f)
	{
		return;
	}
	FVector Heading = Direction;
	if (DetourTime > 0.0f)
	{
		DetourTime -= DeltaSeconds;
		Heading = Direction.RotateAngleAxis(75.0f * DetourSide, FVector::UpVector);
	}
	const FVector From = GetActorLocation();
	FHitResult Hit;
	SetActorLocation(KeepInYard(From + Heading * Distance), true, &Hit);
	if (Hit.bStartPenetrating)
	{
		SetActorLocation(KeepInYard(From + Hit.Normal.GetSafeNormal2D() * FMath::Min(Hit.PenetrationDepth + 1.0f, 20.0f)), false);
	}
	else if (Hit.bBlockingHit)
	{
		const FVector Rest = Heading * Distance * (1.0f - Hit.Time);
		const FVector Along = FVector::VectorPlaneProject(Rest, Hit.Normal.GetSafeNormal2D());
		SetActorLocation(KeepInYard(GetActorLocation() + FVector(Along.X, Along.Y, 0.0f)), true);
	}
	BlockedTime = FVector::Dist2D(From, GetActorLocation()) < Distance * 0.3f ? BlockedTime + DeltaSeconds : 0.0f;
	if (BlockedTime > 0.25f && DetourTime <= 0.0f)
	{
		DetourSide = FMath::RandBool() ? 1.0f : -1.0f;
		DetourTime = 0.7f;
		BlockedTime = 0.0f;
	}
}

void AGuardDog::TurnToward(const FVector& Direction, float DegreesPerSecond, float DeltaSeconds)
{
	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0f, FMath::FixedTurn(GetActorRotation().Yaw, Direction.Rotation().Yaw, DegreesPerSecond * DeltaSeconds), 0.0f));
	}
}

void AGuardDog::StayOnGround(float DeltaSeconds)
{
	const FVector Location = GetActorLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GuardDogGround), false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Location, Location - FVector(0.0f, 0.0f, 160.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		const float Wanted = Hit.ImpactPoint.Z + DogBodyHeight;
		if (!FMath::IsNearlyEqual(Location.Z, Wanted, 0.1))
		{
			SetActorLocation(FVector(Location.X, Location.Y, FMath::FInterpTo(Location.Z, Wanted, DeltaSeconds, 14.0f)));
		}
	}
}

UGuardDogAnimInstance* AGuardDog::GetDogAnimation() const
{
	return Cast<UGuardDogAnimInstance>(Dog->GetAnimInstance());
}

void AGuardDog::UpdateLook(float DeltaSeconds)
{
	if (DeltaSeconds <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	const FVector Before = ShownLocation;
	const float YawBefore = ShownYaw;
	const FVector Location = GetActorLocation();
	const float Yaw = GetActorRotation().Yaw;
	const bool bJumped = FVector::DistSquared(ShownLocation, Location) > FMath::Square(300.0f);
	if (HasAuthority() || bJumped)
	{
		ShownLocation = Location;
		ShownYaw = Yaw;
	}
	else
	{
		// The server's steps arrive in bursts: follow them smoothly.
		ShownLocation = FMath::VInterpTo(ShownLocation, Location, DeltaSeconds, 12.0f);
		ShownYaw = FRotator::NormalizeAxis(ShownYaw + FMath::FindDeltaAngleDegrees(ShownYaw, Yaw) * FMath::Min(1.0f, DeltaSeconds * 12.0f));
	}
	if (!HasAuthority())
	{
		Dog->SetWorldLocationAndRotation(ShownLocation - FVector(0.0f, 0.0f, DogBodyHeight), FRotator(0.0f, ShownYaw - 90.0f, 0.0f));
	}
	if (!bJumped)
	{
		ShownSpeed = FMath::FInterpTo(ShownSpeed, FVector::Dist2D(Before, ShownLocation) / DeltaSeconds, DeltaSeconds, 10.0f);
		ShownTurnRate = FMath::FInterpTo(ShownTurnRate, FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, ShownYaw)) / DeltaSeconds, DeltaSeconds, 10.0f);
	}
	if (Mood != ShownMood)
	{
		ShownMood = Mood;
		if (UGuardDogAnimInstance* Animation = Mood == EGuardDogMood::Shake ? GetDogAnimation() : nullptr)
		{
			Animation->PlayAction(EGuardDogAction::Shake);
		}
	}
}

void AGuardDog::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVoice(DeltaSeconds);

	if (HasAuthority())
	{
		TimeUntilNextAttack = FMath::Max(0.0f, TimeUntilNextAttack - DeltaSeconds);
		if (!IsValidTarget(TargetCharacter))
		{
			FindTarget();
		}

		if (IsValid(TargetCharacter))
		{
			SetMood(EGuardDogMood::Chase, 0.0f);
			ChaseTarget(DeltaSeconds);
			const FVector ToTarget = TargetCharacter->GetActorLocation() - GetActorLocation();
			if (ToTarget.Size2D() <= AttackDistance && FMath::Abs(ToTarget.Z) <= DogBiteHeight)
			{
				AttackTarget();
			}
		}
		else if (HasYard())
		{
			Roam(DeltaSeconds);
		}
		else
		{
			Mood = EGuardDogMood::Stand;
		}
		StayOnGround(DeltaSeconds);
	}
	UpdateLook(DeltaSeconds);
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
	const float Distance = ToTarget.Size2D();
	const FVector Direction = ToTarget.GetSafeNormal2D();
	TurnToward(Direction, DogTurnRate, DeltaSeconds);
	// Stops a little inside its reach, so it can bite without running into the player.
	const float Stop = AttackDistance * 0.95f;
	if (Distance > Stop)
	{
		Step(Direction, FMath::Min(ChaseSpeed * DeltaSeconds, Distance - Stop), DeltaSeconds);
	}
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
	if (UGuardDogAnimInstance* Animation = GetDogAnimation())
	{
		Animation->PlayAction(EGuardDogAction::Bite, AttackCooldown);
	}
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
		UGuardDogAnimInstance* Animation = ShownSpeed < 40.0f ? GetDogAnimation() : nullptr;
		if (Animation)
		{
			Animation->PlayAction(EGuardDogAction::Bark);
		}
	}
	bWasChasing = bChasing;
}

void AGuardDog::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGuardDog, TargetCharacter);
	DOREPLIFETIME(AGuardDog, Mood);
	DOREPLIFETIME(AGuardDog, Coat);
}
