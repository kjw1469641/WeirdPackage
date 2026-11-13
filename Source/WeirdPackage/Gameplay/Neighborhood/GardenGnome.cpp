// Copyright Epic Games, Inc. All Rights Reserved.

#include "GardenGnome.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GardenOrnamentHazard.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AGardenGnome::AGardenGnome()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetCullDistanceSquared(FMath::Square(AYardHazard::HazardNetCullDistance));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	// Body 36 cm wide and 40 cm tall, head 26 cm, hat 34 cm: about 90 cm overall. The actor origin is the body
	// centre (the engine cylinder is centred), so the hazard keeps it AGardenOrnamentHazard::GnomeOriginHeight up.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);
	if (CylinderMesh.Succeeded())
	{
		Body->SetStaticMesh(CylinderMesh.Object);
	}
	Body->SetRelativeScale3D(FVector(0.36f, 0.36f, 0.4f));

	// Children of the scaled body: locations are in cylinder-mesh units (height 100, centred), scales relative.
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Body);
	Head->SetCollisionProfileName(TEXT("BlockAll"));
	Head->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f + 13.0f / 0.4f));
	Head->SetRelativeScale3D(FVector(0.26f / 0.36f, 0.26f / 0.36f, 0.26f / 0.4f));
	if (SphereMesh.Succeeded())
	{
		Head->SetStaticMesh(SphereMesh.Object);
	}

	Hat = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hat"));
	Hat->SetupAttachment(Body);
	Hat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hat->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f + (22.0f + 17.0f) / 0.4f));
	Hat->SetRelativeScale3D(FVector(0.3f / 0.36f, 0.3f / 0.36f, 0.34f / 0.4f));
	if (ConeMesh.Succeeded())
	{
		Hat->SetStaticMesh(ConeMesh.Object);
	}
}

void AGardenGnome::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		auto Paint = [this, BaseMaterial](UStaticMeshComponent* Mesh, const FLinearColor& Color)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Mesh->SetMaterial(0, Material);
		};
		Paint(Body, FLinearColor(0.05f, 0.18f, 0.45f));
		Paint(Head, FLinearColor(0.85f, 0.62f, 0.48f));
		Paint(Hat, FLinearColor(0.75f, 0.05f, 0.04f));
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
