// Copyright Epic Games, Inc. All Rights Reserved.

#include "GardenGnome.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GardenOrnamentHazard.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AGardenGnome::AGardenGnome()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetCullDistanceSquared(FMath::Square(AYardHazard::HazardNetCullDistance));

	// A 90 cm garden gnome with a lantern (진우 2026-12-26; model: Poly Haven, CC0). The mesh pivot is
	// AGardenOrnamentHazard::GnomeOriginHeight above its feet, where the hazard keeps the actor.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GnomeMesh(TEXT("/Game/Neighborhood/HazardProps/SM_GardenGnome.SM_GardenGnome"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);
	if (GnomeMesh.Succeeded())
	{
		Body->SetStaticMesh(GnomeMesh.Object);
	}
}

FText AGardenGnome::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return NSLOCTEXT("GardenGnome", "PromptKick", "난쟁이 인형 차기");
}

void AGardenGnome::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (HasAuthority() && IsValid(OwnerHazard))
	{
		OwnerHazard->KickGnome(this, InteractingCharacter);
	}
}

void AGardenGnome::SetMoving(bool bNewMoving)
{
	if (HasAuthority() && bMoving != bNewMoving)
	{
		bMoving = bNewMoving;
		OnRep_Moving();
	}
}

void AGardenGnome::OnRep_Moving()
{
	BP_OnMovingChanged(bMoving);
}

void AGardenGnome::Knock(AActor* Kicker, const FVector& Velocity)
{
	if (!HasAuthority())
	{
		return;
	}
	SetMoving(false);
	bKnocked = true;
	ApplyKnockedState();
	Body->SetPhysicsLinearVelocity(Velocity);
	Body->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-360.0f, 360.0f), FMath::FRandRange(-360.0f, 360.0f), 0.0f));
	ForceNetUpdate();
	MulticastKicked(Kicker);
}

void AGardenGnome::Recover(const FVector& StandLocation, float Yaw)
{
	if (!HasAuthority())
	{
		return;
	}
	bKnocked = false;
	ApplyKnockedState();
	SetActorLocationAndRotation(StandLocation, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	ForceNetUpdate();
}

void AGardenGnome::OnRep_Knocked()
{
	ApplyKnockedState();
}

void AGardenGnome::ApplyKnockedState()
{
	// Simulating needs a physics profile; standing it is a static blocker the hazard moves by hand.
	Body->SetCollisionProfileName(bKnocked ? TEXT("PhysicsActor") : TEXT("BlockAll"));
	Body->SetSimulatePhysics(bKnocked);
}

void AGardenGnome::MulticastKicked_Implementation(AActor* Kicker)
{
	BP_OnKicked(Kicker);
}

void AGardenGnome::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGardenGnome, bMoving);
	DOREPLIFETIME(AGardenGnome, bKnocked);
}
