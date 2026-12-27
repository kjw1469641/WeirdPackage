// Copyright Epic Games, Inc. All Rights Reserved.

#include "RobotMowerHazard.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "NeighborhoodGenerator.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Clients: seconds between two position updates (SetNetUpdateFrequency below), and without one until it counts as standing. */
	constexpr float MowerUpdateGap = 1.0f / 30.0f;
	constexpr float MowerStoppedAfter = 0.1f;
	/** How quickly the look closes in on the real place (share of the gap per second). */
	constexpr float MowerCatchUpSpeed = 12.0f;
}

ARobotMowerHazard::ARobotMowerHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(30.0f);

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);
	LookRoot = CreateDefaultSubobject<USceneComponent>(TEXT("LookRoot"));
	LookRoot->SetupAttachment(HazardRoot);

	// Rusty mower (진우 2026-12-26), SourceArt/hazard_props: 0 = the ground under it, X = forward.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/Neighborhood/HazardProps/SM_RobotMower_Body.SM_RobotMower_Body"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BladeMesh(TEXT("/Game/Neighborhood/HazardProps/SM_RobotMower_Blade.SM_RobotMower_Blade"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LampMesh(TEXT("/Game/Neighborhood/HazardProps/SM_RobotMower_Lamp.SM_RobotMower_Lamp"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(LookRoot);
	// Players are hit by the distance check, not blocked: a blocking body would just shove them around.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Blade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blade"));
	Blade->SetupAttachment(LookRoot);
	Blade->SetRelativeLocation(FVector(22.5f, 0.0f, 3.0f));
	Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WarningLight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarningLight"));
	WarningLight->SetupAttachment(LookRoot);
	WarningLight->SetRelativeLocation(FVector(-22.5f, 0.0f, 29.2f));
	WarningLight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarningLight->SetCastShadow(false);

	if (BodyMesh.Succeeded() && BladeMesh.Succeeded() && LampMesh.Succeeded())
	{
		Body->SetStaticMesh(BodyMesh.Object);
		Blade->SetStaticMesh(BladeMesh.Object);
		WarningLight->SetStaticMesh(LampMesh.Object);
	}
}

void ARobotMowerHazard::ApplyHazardLevel(int32 Level)
{
	Speed = FMath::Max(10.0f, SpeedByLevel.Get(Level));
	ChaseDistance = FMath::Max(0.0f, ChaseDistanceByLevel.Get(Level));
	Damage = FMath::Max(0.0f, DamageByLevel.Get(Level));
}

void ARobotMowerHazard::BeginPlay()
{
	if (HasAuthority() && HasYard())
	{
		// Start in the middle of the front lawn, heading somewhere random.
		YardPosition = FVector2D((HouseFrontOffset + YardHalfSize) * 0.5f, FMath::FRandRange(-0.5f, 0.5f) * YardHalfSize);
		HeadingDegrees = FMath::FRandRange(0.0f, 360.0f);
		SetActorLocationAndRotation(YardToWorld(FVector(YardPosition, 0.0f)),
			YardFrame.GetRotation() * FRotator(0.0f, HeadingDegrees, 0.0f).Quaternion());
	}
	Super::BeginPlay();
	ShownLocation = ReceivedLocation = GetActorLocation();
	ShownYaw = GetActorRotation().Yaw;

	if (UAudioComponent* Motor = UGameSoundSet::MakeLoop(this, &UGameSoundSet::MowerLoop, LookRoot, FVector(0.0f, 0.0f, 20.0f)))
	{
		Motor->Play();
	}
}

void ARobotMowerHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && HasYard())
	{
		Drive(DeltaSeconds);
		HitThingsInReach();
	}
	UpdateLook(DeltaSeconds);

	BladeAngle = FMath::Fmod(BladeAngle + DeltaSeconds * 1440.0f, 360.0f);
	Blade->SetRelativeRotation(FRotator(0.0f, BladeAngle, 0.0f));
	LightTime += DeltaSeconds;
	WarningLight->SetVisibility(FMath::Fmod(LightTime, 0.8f) < 0.4f);
}

void ARobotMowerHazard::UpdateLook(float DeltaSeconds)
{
	if (HasAuthority())
	{
		return;
	}
	// At full speed one network update is a jump of 13 to 22 cm. It drives straight ahead at a known speed, so keep
	// it going between updates and only ease the leftover error away: smooth, and not lagging behind the real one.
	const FVector Location = GetActorLocation();
	const float Yaw = GetActorRotation().Yaw;
	if (Location.Equals(ReceivedLocation, 0.1f))
	{
		SinceReceived += DeltaSeconds;
	}
	else
	{
		ReceivedLocation = Location;
		SinceReceived = 0.0f;
	}
	const FVector Velocity = SinceReceived < MowerStoppedAfter ? GetActorForwardVector() * Speed : FVector::ZeroVector;
	const FVector Target = Location + Velocity * FMath::Min(SinceReceived, MowerUpdateGap);
	if (FVector::DistSquared(ShownLocation, Target) > FMath::Square(300.0f))
	{
		ShownLocation = Target;
		ShownYaw = Yaw;
	}
	else
	{
		ShownLocation = FMath::VInterpTo(ShownLocation + Velocity * DeltaSeconds, Target, DeltaSeconds, MowerCatchUpSpeed);
		ShownYaw = FRotator::NormalizeAxis(ShownYaw + FMath::FindDeltaAngleDegrees(ShownYaw, Yaw) * FMath::Min(1.0f, DeltaSeconds * MowerCatchUpSpeed));
	}
	LookRoot->SetWorldLocationAndRotation(ShownLocation, FRotator(0.0f, ShownYaw, 0.0f));
}

FVector2D ARobotMowerHazard::ToYard(const FVector& WorldLocation) const
{
	const FVector Local = YardFrame.InverseTransformPosition(WorldLocation);
	return FVector2D(Local.X, Local.Y);
}

bool ARobotMowerHazard::FindChaseTarget(FVector2D& OutYardTarget) const
{
	if (ChaseDistance <= 0.0f)
	{
		return false;
	}
	float Best = ChaseDistance;
	bool bFound = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!IsValid(Character) || !IsInsideYard(Character->GetActorLocation())
			|| (Character->HealthComponent && Character->HealthComponent->bIsDowned))
		{
			continue;
		}
		const FVector2D Target = ToYard(Character->GetActorLocation());
		const float Distance = FVector2D::Distance(Target, YardPosition);
		if (Distance < Best)
		{
			Best = Distance;
			OutYardTarget = Target;
			bFound = true;
		}
	}
	return bFound;
}

void ARobotMowerHazard::Drive(float DeltaSeconds)
{
	if (PauseTimeLeft > 0.0f)
	{
		PauseTimeLeft -= DeltaSeconds;
		return;
	}

	FVector2D Target;
	if (FindChaseTarget(Target))
	{
		const float Wanted = FMath::RadiansToDegrees(FMath::Atan2(Target.Y - YardPosition.Y, Target.X - YardPosition.X));
		const float Delta = FMath::FindDeltaAngleDegrees(HeadingDegrees, Wanted);
		HeadingDegrees += FMath::Clamp(Delta, -ChaseTurnRate * DeltaSeconds, ChaseTurnRate * DeltaSeconds);
	}

	// Front lawn only: between the house wall and the front fence, inside the side fences.
	// A guard dog's kennel stands against the house wall.
	const bool bKennel = Generator && Generator->Houses.IsValidIndex(HouseIndex) && Generator->Houses[HouseIndex].Hazards.Contains(EYardHazardType::GuardDog);
	const float MinX = HouseFrontOffset + EdgeMargin + (bKennel ? 140.0f : 0.0f);
	const float MaxX = FMath::Max(MinX + 1.0f, YardHalfSize - EdgeMargin);
	const float MaxY = FMath::Max(1.0f, YardHalfSize - EdgeMargin);
	const FVector2D Direction(FMath::Cos(FMath::DegreesToRadians(HeadingDegrees)), FMath::Sin(FMath::DegreesToRadians(HeadingDegrees)));
	FVector2D Next = YardPosition + Direction * Speed * DeltaSeconds;
	if (Next.X < MinX || Next.X > MaxX || Next.Y < -MaxY || Next.Y > MaxY)
	{
		// Bounce: point back into the lawn, turned a random amount so it does not mow the same line forever.
		const FVector2D Centre((MinX + MaxX) * 0.5f, 0.0f);
		const float Inward = FMath::RadiansToDegrees(FMath::Atan2(Centre.Y - YardPosition.Y, Centre.X - YardPosition.X));
		HeadingDegrees = Inward + FMath::FRandRange(-60.0f, 60.0f);
		Next = FVector2D(FMath::Clamp(Next.X, MinX, MaxX), FMath::Clamp(Next.Y, -MaxY, MaxY));
	}
	YardPosition = Next;
	HeadingDegrees = FMath::UnwindDegrees(HeadingDegrees);
	SetActorLocationAndRotation(YardToWorld(FVector(YardPosition, 0.0f)),
		YardFrame.GetRotation() * FRotator(0.0f, HeadingDegrees, 0.0f).Quaternion());
}

void ARobotMowerHazard::HitThingsInReach()
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (auto It = RecentHits.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid() || Now - It->Value > HitCooldown)
		{
			It.RemoveCurrent();
		}
	}

	const FVector Centre = GetActorLocation();
	bool bHitSomething = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!IsValid(Character) || RecentHits.Contains(Character)
			|| FVector::Dist2D(Character->GetActorLocation(), Centre) > HitRadius
			|| FMath::Abs(Character->GetActorLocation().Z - Centre.Z) > 200.0f)
		{
			continue;
		}
		const FVector Away = (Character->GetActorLocation() - Centre).GetSafeNormal2D();
		HitPlayer(Character, Damage, Away * PlayerKnockbackSpeed + FVector::UpVector * 220.0f);
		RecentHits.Add(Character, Now);
		MulticastMowerHit(Character->GetActorLocation(), true);
		bHitSomething = true;
	}

	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		ADeliveryPackage* Package = *It;
		if (!IsValid(Package) || RecentHits.Contains(Package) || IsValid(Package->HoldingCharacter) || Package->bIsDelivered
			|| Package->bIsLost || Package->IsSwallowed() || Package->IsStoredInCargo() || !Package->PackageMesh
			|| !Package->PackageMesh->IsSimulatingPhysics()
			|| FVector::Dist2D(Package->GetActorLocation(), Centre) > HitRadius
			|| FMath::Abs(Package->GetActorLocation().Z - Centre.Z) > 120.0f)
		{
			continue;
		}
		const FVector Away = (Package->GetActorLocation() - Centre).GetSafeNormal2D();
		Package->PackageMesh->SetPhysicsLinearVelocity(Away * PackageKnockSpeed + FVector::UpVector * 300.0f);
		RecentHits.Add(Package, Now);
		MulticastMowerHit(Package->GetActorLocation(), false);
		bHitSomething = true;
	}

	if (bHitSomething)
	{
		PauseTimeLeft = PauseAfterHit;
		HeadingDegrees += 180.0f;
	}
}

void ARobotMowerHazard::MulticastMowerHit_Implementation(FVector Location, bool bHitPlayer)
{
	UGameSoundSet::Play(this, &UGameSoundSet::MowerHit, Location);
	BP_OnMowerHit(Location, bHitPlayer);
}
