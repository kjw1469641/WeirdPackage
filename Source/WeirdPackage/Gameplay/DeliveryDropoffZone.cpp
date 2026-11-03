// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryDropoffZone.h"

#include "DeliveryPackage.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"


ADeliveryDropoffZone::ADeliveryDropoffZone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	AcceptanceVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("AcceptanceVolume"));
	SetRootComponent(AcceptanceVolume);
	AcceptanceVolume->SetBoxExtent(FVector(100.0f, 100.0f, 75.0f));
	AcceptanceVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AcceptanceVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	AcceptanceVolume->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	AcceptanceVolume->OnComponentBeginOverlap.AddDynamic(this, &ADeliveryDropoffZone::HandleAcceptanceOverlap);
	AcceptanceVolume->OnComponentEndOverlap.AddDynamic(this, &ADeliveryDropoffZone::HandleAcceptanceEndOverlap);

	AddressText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("AddressText"));
	AddressText->SetupAttachment(AcceptanceVolume);
	AddressText->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));
	AddressText->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
	AddressText->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	AddressText->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
	AddressText->SetWorldSize(28.0f);
	AddressText->SetTextRenderColor(FColor::White);
	AddressText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADeliveryDropoffZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshAddressDisplay();
}

void ADeliveryDropoffZone::ConfigureDeliveryAddress(FName NewAddressId, const FText& NewDisplayAddress)
{
	if (!HasAuthority())
	{
		return;
	}

	DeliveryAddressId = NewAddressId;
	DisplayAddress = NewDisplayAddress;
	RefreshAddressDisplay();
	ForceNetUpdate();
}

void ADeliveryDropoffZone::OnRep_DeliveryAddress()
{
	RefreshAddressDisplay();
}

void ADeliveryDropoffZone::RefreshAddressDisplay()
{
	if (!AddressText)
	{
		return;
	}

	const FText ResolvedAddress = DisplayAddress.IsEmptyOrWhitespace()
		? FText::FromName(DeliveryAddressId)
		: DisplayAddress;
	AddressText->SetText(ResolvedAddress);
	AddressText->SetVisibility(bShowAddressText && !ResolvedAddress.IsEmptyOrWhitespace(), true);
}

void ADeliveryDropoffZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		TryAcceptSettledPackages(DeltaSeconds);
	}
}

void ADeliveryDropoffZone::HandleAcceptanceOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority())
	{
		return;
	}

	ADeliveryPackage* DeliveryPackage = Cast<ADeliveryPackage>(OtherActor);
	if (!DeliveryPackage || DeliveryPackage->bIsLost)
	{
		return;
	}

	if (DeliveryPackage->bIsMirrorDecoy
		|| DeliveryPackage->bIsDetonated
		|| DeliveryPackage->DeliveryAddressId != DeliveryAddressId)
	{
		MulticastPackageRejected(DeliveryPackage);
		return;
	}

	OverlappingPackages.Add(DeliveryPackage);
	SettleTimes.FindOrAdd(DeliveryPackage) = 0.0f;
}

void ADeliveryDropoffZone::HandleAcceptanceEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	ADeliveryPackage* DeliveryPackage = Cast<ADeliveryPackage>(OtherActor);
	if (!DeliveryPackage || DeliveryPackage->DeliveryAddressId != DeliveryAddressId)
	{
		return;
	}

	OverlappingPackages.Remove(DeliveryPackage);
	SettleTimes.Remove(DeliveryPackage);
	RemoveDeliveredPackage(DeliveryPackage);
}

void ADeliveryDropoffZone::TryAcceptSettledPackages(float DeltaSeconds)
{
	for (auto It = OverlappingPackages.CreateIterator(); It; ++It)
	{
		ADeliveryPackage* DeliveryPackage = It->Get();
		if (!IsValid(DeliveryPackage) || DeliveryPackage->bIsLost)
		{
			SettleTimes.Remove(*It);
			It.RemoveCurrent();
			continue;
		}

		const bool bCanSettle = !DeliveryPackage->HoldingCharacter
			&& DeliveryPackage->PackageMesh
			&& DeliveryPackage->PackageMesh->GetPhysicsLinearVelocity().Size() <= MaximumAcceptanceSpeed;
		float& SettleTime = SettleTimes.FindOrAdd(DeliveryPackage);
		SettleTime = bCanSettle ? SettleTime + DeltaSeconds : 0.0f;
		if (SettleTime < RequiredSettleTime || !DeliveryPackage->SetDeliveryZonePresence(this, true))
		{
			continue;
		}

		if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
		{
			DeliveryGameState->AddRoundRatingDelta(DeliveryPackage->DeliveryRatingReward);
			DeliveryGameState->RegisterDeliveredPackage(DeliveryPackage);
			DeliveryGameState->SetPackageDeliveredForManifest(DeliveryPackage, true);
		}

		MulticastPackageAccepted(DeliveryPackage);
	}
}

void ADeliveryDropoffZone::RemoveDeliveredPackage(ADeliveryPackage* DeliveryPackage)
{
	if (!DeliveryPackage->SetDeliveryZonePresence(this, false))
	{
		return;
	}

	if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		DeliveryGameState->AddRoundRatingDelta(-DeliveryPackage->DeliveryRatingReward);
		DeliveryGameState->UnregisterDeliveredPackage(DeliveryPackage);
		DeliveryGameState->SetPackageDeliveredForManifest(DeliveryPackage, false);
	}

	MulticastPackageRemoved(DeliveryPackage);
}

void ADeliveryDropoffZone::MulticastPackageAccepted_Implementation(ADeliveryPackage* Package)
{
	OnPackageAccepted.Broadcast(Package);
	UWorldFeedbackLibrary::PlayFeedbackCue(this, PackageAcceptedFeedback, GetActorTransform());
	BP_OnPackageAcceptedEffect(Package);
}

void ADeliveryDropoffZone::MulticastPackageRejected_Implementation(ADeliveryPackage* Package)
{
	OnPackageRejected.Broadcast(Package);
	UWorldFeedbackLibrary::PlayFeedbackCue(this, PackageRejectedFeedback, GetActorTransform());
	BP_OnPackageRejectedEffect(Package);
}

void ADeliveryDropoffZone::MulticastPackageRemoved_Implementation(ADeliveryPackage* Package)
{
	OnPackageRemoved.Broadcast(Package);
	UWorldFeedbackLibrary::PlayFeedbackCue(this, PackageRemovedFeedback, GetActorTransform());
	BP_OnPackageRemovedEffect(Package);
}

void ADeliveryDropoffZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADeliveryDropoffZone, DeliveryAddressId);
	DOREPLIFETIME(ADeliveryDropoffZone, DisplayAddress);
}
