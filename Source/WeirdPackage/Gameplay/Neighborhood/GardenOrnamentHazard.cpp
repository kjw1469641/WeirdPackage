// Copyright Epic Games, Inc. All Rights Reserved.

#include "GardenOrnamentHazard.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GardenGnome.h"
#include "NeighborhoodGenerator.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	constexpr float GnomeArriveDistance = 12.0f;
	constexpr float GnomeGrabDistance = 75.0f;
	/** Dragged packages trail this far behind the gnome. */
	constexpr float DragTrailDistance = 50.0f;
	constexpr float StashRadius = 180.0f;
	/** Clearance kept from the house walls when routing round its front corner. */
	constexpr float HouseClearance = 90.0f;
}

AGardenOrnamentHazard::AGardenOrnamentHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);
	GnomeClass = AGardenGnome::StaticClass();
}

void AGardenOrnamentHazard::ApplyHazardLevel(int32 Level)
{
	GnomeCount = FMath::Max(1, FMath::RoundToInt(GnomeCountByLevel.Get(Level)));
	MoveSpeed = FMath::Max(0.0f, MoveSpeedByLevel.Get(Level));
}

void AGardenOrnamentHazard::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	if (!HasAuthority() || !HasYard() || !World || !GnomeClass)
	{
		return;
	}
	const FRotator FacingRoad = YardFrame.GetRotation().Rotator();
	for (const FVector2D& HomeSpot : GnomeHomes)
	{
		if (Gnomes.Num() >= GnomeCount)
		{
			break;
		}
		const FVector Home = YardPoint(HomeSpot);
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AGardenGnome* Gnome = World->SpawnActor<AGardenGnome>(GnomeClass, Home, FacingRoad, SpawnParameters))
		{
			Gnome->OwnerHazard = this;
			FGnomeState& State = Gnomes.AddDefaulted_GetRef();
			State.Gnome = Gnome;
			State.Home = Home;
		}
	}
}

void AGardenOrnamentHazard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		for (const FGnomeState& State : Gnomes)
		{
			if (AGardenGnome* Gnome = State.Gnome.Get())
			{
				Gnome->Destroy();
			}
		}
	}
	Gnomes.Reset();
	Super::EndPlay(EndPlayReason);
}

FVector AGardenOrnamentHazard::YardPoint(const FVector2D& FromHouseFront) const
{
	return YardToWorld(FVector(HouseFrontOffset + FromHouseFront.X, FromHouseFront.Y, GnomeOriginHeight));
}

void AGardenOrnamentHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	if (!bActivated)
	{
		UpdateActivation();
	}
	for (int32 Index = 0; Index < Gnomes.Num(); ++Index)
	{
		// Kicked gnomes recover even before activation (a player kicked them, so someone is here anyway).
		if (!UpdateKnocked(Gnomes[Index], DeltaSeconds) && bActivated)
		{
			UpdateGnome(Gnomes[Index], Index, DeltaSeconds);
		}
	}
}

void AGardenOrnamentHazard::UpdateActivation()
{
	const FVector Gate = YardToWorld(FVector(YardHalfSize, 0.0f, 0.0f));
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
		if (Pawn && FVector::Dist2D(Pawn->GetActorLocation(), Gate) <= ActivationDistance)
		{
			bActivated = true;
			return;
		}
	}
}

bool AGardenOrnamentHazard::UpdateKnocked(FGnomeState& State, float DeltaSeconds)
{
	AGardenGnome* Gnome = State.Gnome.Get();
	if (!Gnome || !Gnome->IsKnocked())
	{
		return false;
	}
	State.KnockedTime += DeltaSeconds;
	const bool bResting = Gnome->Body->GetPhysicsLinearVelocity().Size() < 20.0f;
	State.KnockedRestTime = bResting ? State.KnockedRestTime + DeltaSeconds : 0.0f;
	if ((State.KnockedTime > 0.3f && State.KnockedRestTime >= KickRestTime) || State.KnockedTime >= KickMaxAirTime)
	{
		// Stand up on whatever ground it landed on.
		FVector StandLocation = Gnome->GetActorLocation();
		FHitResult Hit;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GardenGnomeLand), false, Gnome);
		if (GetWorld()->LineTraceSingleByChannel(Hit, StandLocation + FVector(0.0f, 0.0f, 100.0f), StandLocation - FVector(0.0f, 0.0f, 400.0f),
			ECC_Visibility, QueryParams))
		{
			StandLocation.Z = Hit.ImpactPoint.Z + GnomeOriginHeight;
		}
		Gnome->Recover(StandLocation, Gnome->GetActorRotation().Yaw);
		return false;
	}
	return true;
}

void AGardenOrnamentHazard::UpdateGnome(FGnomeState& State, int32 GnomeIndex, float DeltaSeconds)
{
	AGardenGnome* Gnome = State.Gnome.Get();
	if (!Gnome)
	{
		return;
	}

	// Drop a package that a player picked up or that left play.
	ADeliveryPackage* Package = State.TargetPackage.Get();
	if (Package && (IsValid(Package->HoldingCharacter) || Package->IsSwallowed() || Package->bIsLost || Package->bIsDelivered
		|| Package->IsStoredInCargo()))
	{
		State.TargetPackage = nullptr;
		State.bDragging = false;
		Package = nullptr;
	}

	if (IsWatched(Gnome))
	{
		Gnome->SetMoving(false);
		if (State.bDragging && Package && Package->PackageMesh && Package->PackageMesh->IsSimulatingPhysics())
		{
			const FVector Velocity = Package->PackageMesh->GetPhysicsLinearVelocity();
			Package->PackageMesh->SetPhysicsLinearVelocity(FVector(0.0f, 0.0f, Velocity.Z));
		}
		return;
	}

	bool bMoved = false;
	if (State.bDragging && Package)
	{
		const FVector Stash = YardPoint(StashPoint);
		bMoved = !StepToward(Gnome, RouteTo(Gnome->GetActorLocation(), Stash), DeltaSeconds);
		DragPackage(Gnome, Package);
		if (IsNearStash(Package->GetActorLocation()) && IsNearStash(Gnome->GetActorLocation()))
		{
			State.TargetPackage = nullptr;
			State.bDragging = false;
		}
	}
	else
	{
		if (!Package)
		{
			Package = FindLoosePackage(Gnome);
			State.TargetPackage = Package;
			State.bDragging = false;
		}
		if (Package)
		{
			const FVector PackageGround(Package->GetActorLocation().X, Package->GetActorLocation().Y, Gnome->GetActorLocation().Z);
			bMoved = !StepToward(Gnome, RouteTo(Gnome->GetActorLocation(), PackageGround), DeltaSeconds);
			if (FVector::Dist2D(Gnome->GetActorLocation(), Package->GetActorLocation()) <= GnomeGrabDistance)
			{
				State.bDragging = true;
			}
		}
		else
		{
			// Nothing to steal: crowd the door, side by side.
			const float Spread = (GnomeIndex - (Gnomes.Num() - 1) * 0.5f) * 60.0f;
			const FVector Block = YardPoint(BlockPoint + FVector2D(0.0f, Spread));
			bMoved = !StepToward(Gnome, RouteTo(Gnome->GetActorLocation(), Block), DeltaSeconds);
		}
	}
	Gnome->SetMoving(bMoved);
}

ADeliveryPackage* AGardenOrnamentHazard::FindLoosePackage(const AGardenGnome* Gnome) const
{
	ADeliveryPackage* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		ADeliveryPackage* Package = *It;
		if (!IsValid(Package) || IsValid(Package->HoldingCharacter) || Package->IsSwallowed() || Package->bIsLost
			|| Package->bIsDelivered || Package->IsStoredInCargo() || !IsInsideYard(Package->GetActorLocation())
			|| Package->GetVelocity().Size() > RestingSpeed || IsNearStash(Package->GetActorLocation()))
		{
			continue;
		}
		bool bTakenByOther = false;
		for (const FGnomeState& Other : Gnomes)
		{
			bTakenByOther |= Other.Gnome.Get() != Gnome && Other.TargetPackage.Get() == Package;
		}
		const float Distance = FVector::Dist2D(Package->GetActorLocation(), Gnome->GetActorLocation());
		if (!bTakenByOther && Distance < BestDistance)
		{
			Best = Package;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool AGardenOrnamentHazard::IsWatched(const AGardenGnome* Gnome) const
{
	UWorld* World = GetWorld();
	const FVector Origin = Gnome->GetActorLocation();
	// Feet, middle and hat tip: any of them on screen counts.
	const FVector Points[] = {Origin - FVector(0.0f, 0.0f, 18.0f), Origin + FVector(0.0f, 0.0f, 25.0f), Origin + FVector(0.0f, 0.0f, 70.0f)};
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		FVector ViewLocation;
		FRotator ViewRotation;
		float HorizontalFOV = FallbackHorizontalFOV;
		if (!GetPlayerView(PlayerController, FallbackHorizontalFOV, ViewLocation, ViewRotation, HorizontalFOV))
		{
			continue;
		}
		const APawn* Pawn = PlayerController->GetPawn();
		const float HalfHorizontal = HorizontalFOV * 0.5f + ViewMarginDegrees;
		const float HalfVertical = FMath::RadiansToDegrees(FMath::Atan(
			FMath::Tan(FMath::DegreesToRadians(HorizontalFOV * 0.5f)) / FMath::Max(AssumedAspectRatio, 0.1f))) + ViewMarginDegrees;

		const FRotationMatrix ViewAxes(ViewRotation);
		const FVector Forward = ViewAxes.GetScaledAxis(EAxis::X);
		const FVector Right = ViewAxes.GetScaledAxis(EAxis::Y);
		const FVector Up = ViewAxes.GetScaledAxis(EAxis::Z);
		for (const FVector& Point : Points)
		{
			const FVector ToPoint = Point - ViewLocation;
			const float Depth = FVector::DotProduct(ToPoint, Forward);
			if (Depth <= 0.0f || ToPoint.Size() > WatchDistance)
			{
				continue;
			}
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(ToPoint, Right), Depth));
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(ToPoint, Up), Depth));
			if (FMath::Abs(Yaw) > HalfHorizontal || FMath::Abs(Pitch) > HalfVertical)
			{
				continue;
			}
			// A wall or the house in between hides that part.
			FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GardenGnomeLook), false, Pawn);
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, ViewLocation, Point, ECC_Visibility, QueryParams) || Hit.GetActor() == Gnome)
			{
				return true;
			}
		}
	}
	return false;
}

bool AGardenOrnamentHazard::StepToward(AGardenGnome* Gnome, const FVector& Target, float DeltaSeconds) const
{
	const FVector Location = Gnome->GetActorLocation();
	FVector ToTarget = Target - Location;
	ToTarget.Z = 0.0f;
	const float Distance = ToTarget.Size();
	if (Distance <= GnomeArriveDistance)
	{
		return true;
	}
	const FVector Direction = ToTarget / Distance;
	const float Step = FMath::Min(Distance, MoveSpeed * DeltaSeconds);
	Gnome->SetActorLocationAndRotation(Location + Direction * Step, Direction.Rotation());
	return false;
}

FVector AGardenOrnamentHazard::RouteTo(const FVector& From, const FVector& Target) const
{
	// The house in yard-local space: front wall at HouseFrontOffset, extending back by its depth.
	FVector2D HouseSize(1000.0f, 900.0f);
	if (IsValid(Generator))
	{
		HouseSize = FVector2D(Generator->HouseSize.X, Generator->HouseSize.Y);
	}
	const FVector LocalFrom = YardFrame.InverseTransformPosition(From);
	const FVector LocalTarget = YardFrame.InverseTransformPosition(Target);
	const FBox HouseBox(
		FVector(HouseFrontOffset - HouseSize.Y - HouseClearance, -HouseSize.X * 0.5f - HouseClearance, -1000.0f),
		FVector(HouseFrontOffset + HouseClearance * 0.5f, HouseSize.X * 0.5f + HouseClearance, 1000.0f));
	const FVector FlatFrom(LocalFrom.X, LocalFrom.Y, 0.0f);
	const FVector FlatTarget(LocalTarget.X, LocalTarget.Y, 0.0f);
	if (HouseBox.IsInside(FlatFrom) || !FMath::LineBoxIntersection(HouseBox, FlatFrom, FlatTarget, FlatTarget - FlatFrom))
	{
		return Target;
	}
	// Go round the front corner on the target's side first.
	const float Side = LocalTarget.Y >= 0.0f ? 1.0f : -1.0f;
	const FVector Corner(HouseFrontOffset + HouseClearance, Side * (HouseSize.X * 0.5f + HouseClearance), LocalFrom.Z);
	return YardFrame.TransformPosition(Corner);
}

bool AGardenOrnamentHazard::IsNearStash(const FVector& WorldLocation) const
{
	return FVector::Dist2D(WorldLocation, YardPoint(StashPoint)) <= StashRadius;
}

void AGardenOrnamentHazard::DragPackage(AGardenGnome* Gnome, ADeliveryPackage* Package) const
{
	UStaticMeshComponent* Mesh = Package->PackageMesh;
	if (!Mesh || !Mesh->IsSimulatingPhysics())
	{
		return;
	}
	// Pull the package along the ground to a spot just behind the gnome.
	const FVector Behind = Gnome->GetActorLocation() - Gnome->GetActorForwardVector() * DragTrailDistance;
	FVector Pull = Behind - Package->GetActorLocation();
	Pull.Z = 0.0f;
	FVector Velocity2D = Pull * 4.0f;
	Velocity2D = Velocity2D.GetClampedToMaxSize(MoveSpeed * 1.5f);
	const float VerticalVelocity = Mesh->GetPhysicsLinearVelocity().Z;
	Mesh->SetPhysicsLinearVelocity(FVector(Velocity2D.X, Velocity2D.Y, VerticalVelocity));
}

void AGardenOrnamentHazard::KickGnome(AGardenGnome* Gnome, AActor* Kicker)
{
	if (!HasAuthority() || !IsValid(Gnome) || Gnome->IsKnocked())
	{
		return;
	}
	for (FGnomeState& State : Gnomes)
	{
		if (State.Gnome.Get() == Gnome)
		{
			State.TargetPackage = nullptr;
			State.bDragging = false;
			State.KnockedTime = 0.0f;
			State.KnockedRestTime = 0.0f;
			FVector Away = IsValid(Kicker) ? Gnome->GetActorLocation() - Kicker->GetActorLocation() : Gnome->GetActorForwardVector();
			Away.Z = 0.0f;
			Away = Away.GetSafeNormal(UE_SMALL_NUMBER, Gnome->GetActorForwardVector());
			Gnome->Knock(Kicker, Away * KickSpeed + FVector::UpVector * KickUpSpeed);
			return;
		}
	}
}
