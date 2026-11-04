// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryDispatchTerminal.h"

#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"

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

ADeliveryTruck* ADeliveryDispatchTerminal::GetCargoTruck() const
{
	if (IsValid(CargoTruck))
	{
		return CargoTruck;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	TActorIterator<ADeliveryTruck> It(World);
	return It ? *It : nullptr;
}

int32 ADeliveryDispatchTerminal::GetMissingRequiredPackageCount() const
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const ADeliveryTruck* Truck = GetCargoTruck();
	const int32 RequiredPackageCount = DeliveryGameState ? DeliveryGameState->RequiredPackageCount : 0;
	const int32 LoadedRequiredPackageCount = Truck ? Truck->LoadedRequiredPackageCount : 0;
	return FMath::Max(RequiredPackageCount - LoadedRequiredPackageCount, 0);
}

bool ADeliveryDispatchTerminal::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	return GetCargoTruck() && DeliveryGameState && DeliveryGameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch;
}

FText ADeliveryDispatchTerminal::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	const ADeliveryTruck* Truck = GetCargoTruck();
	if (Truck && Truck->AreRequiredPackagesLoaded())
	{
		return LOCTEXT("DispatchPrompt", "출발 [E]");
	}

	return FText::Format(
		LOCTEXT("BlockedDispatchPrompt", "필수 상자 {0}개 부족"),
		FText::AsNumber(GetMissingRequiredPackageCount()));
}

void ADeliveryDispatchTerminal::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	ADeliveryTruck* Truck = GetCargoTruck();
	if (Truck && Truck->TryBeginDelivery())
	{
		MulticastDispatchStarted();
		return;
	}

	MulticastDispatchBlocked(GetMissingRequiredPackageCount());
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
