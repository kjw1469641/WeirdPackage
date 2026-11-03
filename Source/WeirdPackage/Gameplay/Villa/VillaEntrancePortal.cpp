// Copyright Epic Games, Inc. All Rights Reserved.

#include "VillaEntrancePortal.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

#define LOCTEXT_NAMESPACE "VillaEntrancePortal"

AVillaEntrancePortal::AVillaEntrancePortal()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
	SetRootComponent(InteractionVolume);
	InteractionVolume->SetBoxExtent(FVector(25.0f, 75.0f, 110.0f));
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(InteractionVolume);
	DoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ArrivalPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ArrivalPoint"));
	ArrivalPoint->SetupAttachment(InteractionVolume);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		DoorMesh->SetStaticMesh(CubeMesh.Object);
		DoorMesh->SetRelativeScale3D(FVector(0.15f, 1.4f, 2.1f));
	}
}

void AVillaEntrancePortal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	const float Direction = bInteriorSide ? 1.0f : -1.0f;
	ArrivalPoint->SetRelativeLocation(FVector(ArrivalDistance * Direction, 0.0f, 0.0f));
}

void AVillaEntrancePortal::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (IsValid(PairedPortal))
		{
			UE_LOG(LogTemp, Display, TEXT("Villa door linked: %s <-> %s"), *GetName(), *PairedPortal->GetName());
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("Villa door %s has no paired portal."), *GetName());
		}
	}
}

bool AVillaEntrancePortal::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return IsValid(InteractingCharacter)
		&& IsValid(PairedPortal)
		&& !IsOnCooldown(InteractingCharacter)
		&& !(InteractingCharacter->HealthComponent && InteractingCharacter->HealthComponent->bIsDowned);
}

FText AVillaEntrancePortal::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return bInteriorSide
		? LOCTEXT("LeaveVillaPrompt", "빌라에서 나가기 [E]")
		: LOCTEXT("EnterVillaPrompt", "빌라 들어가기 [E]");
}

void AVillaEntrancePortal::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !CanInteract_Implementation(InteractingCharacter) || !PairedPortal->ArrivalPoint)
	{
		return;
	}

	MarkPortalPairUsed(InteractingCharacter);
	InteractingCharacter->TeleportWithHeldPackage(PairedPortal->ArrivalPoint->GetComponentTransform());
	BP_OnCharacterUsedVillaDoor(InteractingCharacter, !bInteriorSide);
}

bool AVillaEntrancePortal::IsOnCooldown(const AWeirdPackageCharacter* Character) const
{
	if (!Character || !GetWorld())
	{
		return true;
	}

	const TWeakObjectPtr<AWeirdPackageCharacter> CharacterKey(const_cast<AWeirdPackageCharacter*>(Character));
	const double* LastUseTime = LastUseTimes.Find(CharacterKey);
	return LastUseTime && GetWorld()->GetTimeSeconds() - *LastUseTime < ReuseCooldown;
}

void AVillaEntrancePortal::MarkPortalPairUsed(AWeirdPackageCharacter* Character)
{
	const double CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const TWeakObjectPtr<AWeirdPackageCharacter> CharacterKey(Character);
	LastUseTimes.FindOrAdd(CharacterKey) = CurrentTime;
	if (IsValid(PairedPortal))
	{
		PairedPortal->LastUseTimes.FindOrAdd(CharacterKey) = CurrentTime;
	}
}

void AVillaEntrancePortal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVillaEntrancePortal, PairedPortal);
	DOREPLIFETIME(AVillaEntrancePortal, bInteriorSide);
}

#undef LOCTEXT_NAMESPACE
