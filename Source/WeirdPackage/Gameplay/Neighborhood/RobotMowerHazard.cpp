// Copyright Epic Games, Inc. All Rights Reserved.

#include "RobotMowerHazard.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Mower blockout in cm: length (X), width (Y), height (Z). */
	const FVector RobotMowerSize(90.0f, 65.0f, 28.0f);
}

ARobotMowerHazard::ARobotMowerHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(30.0f);

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(HazardRoot);
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, RobotMowerSize.Z * 0.5f + 6.0f));
	Body->SetRelativeScale3D(RobotMowerSize / 100.0f);
	// Players are hit by the distance check, not blocked: a blocking body would just shove them around.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Blade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blade"));
	Blade->SetupAttachment(HazardRoot);
	Blade->SetRelativeLocation(FVector(RobotMowerSize.X * 0.25f, 0.0f, 3.0f));
	Blade->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.02f));
	Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WarningLight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarningLight"));
	WarningLight->SetupAttachment(HazardRoot);
	WarningLight->SetRelativeLocation(FVector(-RobotMowerSize.X * 0.25f, 0.0f, RobotMowerSize.Z + 12.0f));
	WarningLight->SetRelativeScale3D(FVector(0.1f, 0.1f, 0.08f));
	WarningLight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarningLight->SetCastShadow(false);

	if (CubeMesh.Succeeded())
	{
		Body->SetStaticMesh(CubeMesh.Object);
	}
	if (CylinderMesh.Succeeded())
	{
		Blade->SetStaticMesh(CylinderMesh.Object);
		WarningLight->SetStaticMesh(CylinderMesh.Object);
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

	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		auto Paint = [this, BaseMaterial](UStaticMeshComponent* Mesh, const FLinearColor& Color)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Mesh->SetMaterial(0, Material);
		};
		Paint(Body, BodyColor);
		Paint(Blade, FLinearColor(0.7f, 0.7f, 0.72f));
		Paint(WarningLight, FLinearColor(1.0f, 0.1f, 0.02f));
	}
	if (UAudioComponent* Motor = UGameSoundSet::MakeLoop(this, &UGameSoundSet::MowerLoop, HazardRoot, FVector(0.0f, 0.0f, 20.0f)))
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

	BladeAngle = FMath::Fmod(BladeAngle + DeltaSeconds * 1440.0f, 360.0f);
	Blade->SetRelativeRotation(FRotator(0.0f, BladeAngle, 0.0f));
	LightTime += DeltaSeconds;
	WarningLight->SetVisibility(FMath::Fmod(LightTime, 0.8f) < 0.4f);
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
	const float MinX = HouseFrontOffset + EdgeMargin;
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
