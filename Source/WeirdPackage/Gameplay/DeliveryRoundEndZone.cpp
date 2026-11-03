// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryRoundEndZone.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"

ADeliveryRoundEndZone::ADeliveryRoundEndZone()
{
	bReplicates = true;

	EndVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("EndVolume"));
	SetRootComponent(EndVolume);
	EndVolume->SetBoxExtent(FVector(150.0f, 150.0f, 100.0f));
	EndVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EndVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	EndVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EndVolume->OnComponentBeginOverlap.AddDynamic(this, &ADeliveryRoundEndZone::HandleEndVolumeOverlap);
	EndVolume->OnComponentEndOverlap.AddDynamic(this, &ADeliveryRoundEndZone::HandleEndVolumeEndOverlap);
}

void ADeliveryRoundEndZone::PlayConfirmationOpenedFeedback()
{
	UWorldFeedbackLibrary::PlayFeedbackCue(this, ConfirmationOpenedFeedback, GetActorTransform());
}

void ADeliveryRoundEndZone::HandleEndVolumeOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	AWeirdPackageCharacter* DeliveryCharacter = Cast<AWeirdPackageCharacter>(OtherActor);
	if (!HasAuthority() || !DeliveryCharacter)
	{
		return;
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!DeliveryGameState || !DeliveryGameState->IsDeliveryPhaseActive())
	{
		return;
	}

	if (AWeirdPackagePlayerController* DeliveryController = Cast<AWeirdPackagePlayerController>(DeliveryCharacter->GetController()))
	{
		DeliveryController->ClientShowRoundEndConfirmation(this);
	}
}

void ADeliveryRoundEndZone::HandleEndVolumeEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex)
{
	AWeirdPackageCharacter* DeliveryCharacter = Cast<AWeirdPackageCharacter>(OtherActor);
	if (!HasAuthority() || !DeliveryCharacter)
	{
		return;
	}

	if (AWeirdPackagePlayerController* DeliveryController = Cast<AWeirdPackagePlayerController>(DeliveryCharacter->GetController()))
	{
		DeliveryController->ClientHideRoundEndConfirmation(this);
	}
}

bool ADeliveryRoundEndZone::TryConfirmRoundEnd(AWeirdPackageCharacter* RequestingCharacter)
{
	if (!HasAuthority() || !IsValid(RequestingCharacter) || !EndVolume->IsOverlappingActor(RequestingCharacter))
	{
		return false;
	}

	if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		if (DeliveryGameState->IsDeliveryPhaseActive() && DeliveryGameState->TryEndDeliveryRound())
		{
			MulticastRoundEndConfirmed();
			return true;
		}
	}

	return false;
}

void ADeliveryRoundEndZone::MulticastRoundEndConfirmed_Implementation()
{
	OnRoundEndRequested.Broadcast();
	UWorldFeedbackLibrary::PlayFeedbackCue(this, RoundEndConfirmedFeedback, GetActorTransform());
	BP_OnRoundEndConfirmedEffect();
}
