// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryDispatchTerminal.h"

#include "Components/BoxComponent.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/TruckCargoZone.h"

#define LOCTEXT_NAMESPACE "DeliveryDispatchTerminal"

ADeliveryDispatchTerminal::ADeliveryDispatchTerminal()
{
	bReplicates = true;

	InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
	SetRootComponent(InteractionVolume);
	InteractionVolume->SetBoxExtent(FVector(55.0f, 55.0f, 75.0f));
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool ADeliveryDispatchTerminal::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	return CargoZone && DeliveryGameState && DeliveryGameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch;
}

FText ADeliveryDispatchTerminal::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (CargoZone && CargoZone->AreRequiredPackagesLoaded())
	{
		return LOCTEXT("DispatchPrompt", "출발 [E]");
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const int32 RequiredPackageCount = DeliveryGameState ? DeliveryGameState->RequiredPackageCount : 0;
	const int32 LoadedRequiredPackageCount = CargoZone ? CargoZone->LoadedRequiredPackageCount : 0;
	const int32 MissingRequiredPackageCount = FMath::Max(RequiredPackageCount - LoadedRequiredPackageCount, 0);
	return FText::Format(
		LOCTEXT("BlockedDispatchPrompt", "필수 상자 {0}개 부족"),
		FText::AsNumber(MissingRequiredPackageCount));
}

void ADeliveryDispatchTerminal::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (CargoZone && CargoZone->TryBeginDelivery())
	{
		MulticastDispatchStarted();
		return;
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const int32 RequiredPackageCount = DeliveryGameState ? DeliveryGameState->RequiredPackageCount : 0;
	const int32 LoadedRequiredPackageCount = CargoZone ? CargoZone->LoadedRequiredPackageCount : 0;
	MulticastDispatchBlocked(FMath::Max(RequiredPackageCount - LoadedRequiredPackageCount, 0));
}

void ADeliveryDispatchTerminal::MulticastDispatchStarted_Implementation()
{
	UWorldFeedbackLibrary::PlayFeedbackCue(this, DispatchStartedFeedback, GetActorTransform());
	OnDispatchStarted();
}

void ADeliveryDispatchTerminal::MulticastDispatchBlocked_Implementation(int32 MissingRequiredPackageCount)
{
	UWorldFeedbackLibrary::PlayFeedbackCue(this, DispatchBlockedFeedback, GetActorTransform());
	OnDispatchBlocked(MissingRequiredPackageCount);
}

#undef LOCTEXT_NAMESPACE
