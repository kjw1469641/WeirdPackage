// Copyright Epic Games, Inc. All Rights Reserved.

#include "RecipientNameSpeaker.h"

#include "Components/BoxComponent.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"

#define LOCTEXT_NAMESPACE "RecipientNameSpeaker"

ARecipientNameSpeaker::ARecipientNameSpeaker()
{
	bReplicates = true;

	InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
	SetRootComponent(InteractionVolume);
	InteractionVolume->SetBoxExtent(FVector(45.0f, 45.0f, 65.0f));
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool ARecipientNameSpeaker::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld()
		? GetWorld()->GetGameState<AWeirdPackageGameState>()
		: nullptr;
	return DeliveryGameState
		&& DeliveryGameState->IsDeliveryPhaseActive()
		&& !ResolveRecipientName(DeliveryGameState).IsEmptyOrWhitespace()
		&& BroadcastRadius > 0.0f;
}

FText ARecipientNameSpeaker::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return LOCTEXT("CheckIntercomPrompt", "인터폰 확인 [E]");
}

void ARecipientNameSpeaker::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !CanInteract_Implementation(InteractingCharacter))
	{
		return;
	}

	if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		const FText ResolvedRecipientName = ResolveRecipientName(DeliveryGameState);
		DeliveryGameState->ReportSpokenRecipientName(ResolvedRecipientName, GetActorLocation(), BroadcastRadius);
		MulticastNameSpoken(ResolvedRecipientName);
	}
}

void ARecipientNameSpeaker::MulticastNameSpoken_Implementation(const FText& ResolvedRecipientName)
{
	BP_OnNameSpokenEffect(ResolvedRecipientName);
}

FText ARecipientNameSpeaker::ResolveRecipientName(const AWeirdPackageGameState* DeliveryGameState) const
{
	if (DeliveryGameState && !DeliveryOrderId.IsNone())
	{
		for (const FDeliveryManifestEntry& Entry : DeliveryGameState->DeliveryManifest)
		{
			if (Entry.OrderId == DeliveryOrderId)
			{
				return Entry.RecipientName;
			}
		}
	}

	return SpokenRecipientName;
}

#undef LOCTEXT_NAMESPACE
