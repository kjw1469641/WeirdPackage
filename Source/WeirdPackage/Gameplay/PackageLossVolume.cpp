// Copyright Epic Games, Inc. All Rights Reserved.

#include "PackageLossVolume.h"

#include "Components/BoxComponent.h"
#include "DeliveryPackage.h"

APackageLossVolume::APackageLossVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	LossVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("LossVolume"));
	SetRootComponent(LossVolume);
	LossVolume->SetBoxExtent(FVector(500.0f, 500.0f, 100.0f));
	LossVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	LossVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	LossVolume->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	LossVolume->OnComponentBeginOverlap.AddDynamic(this, &APackageLossVolume::HandleBeginOverlap);
}

void APackageLossVolume::HandleBeginOverlap(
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

	if (ADeliveryPackage* Package = Cast<ADeliveryPackage>(OtherActor))
	{
		if (Package->MarkLost())
		{
			MulticastPackageEnteredLossVolume(Package);
		}
	}
}

void APackageLossVolume::MulticastPackageEnteredLossVolume_Implementation(ADeliveryPackage* LostPackage)
{
	BP_OnPackageEnteredLossVolume(LostPackage);
}
