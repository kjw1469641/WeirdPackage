// Copyright Epic Games, Inc. All Rights Reserved.

#include "PackageEnvironmentVolume.h"

#include "Components/BoxComponent.h"
#include "DeliveryPackage.h"

APackageEnvironmentVolume::APackageEnvironmentVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	EnvironmentVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("EnvironmentVolume"));
	SetRootComponent(EnvironmentVolume);
	EnvironmentVolume->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	EnvironmentVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EnvironmentVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	EnvironmentVolume->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	EnvironmentVolume->OnComponentBeginOverlap.AddDynamic(this, &APackageEnvironmentVolume::HandleEnvironmentBeginOverlap);
	EnvironmentVolume->OnComponentEndOverlap.AddDynamic(this, &APackageEnvironmentVolume::HandleEnvironmentEndOverlap);
}

void APackageEnvironmentVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		for (const TWeakObjectPtr<ADeliveryPackage>& WeakPackage : OverlappingPackages)
		{
			if (ADeliveryPackage* Package = WeakPackage.Get())
			{
				Package->SetEnvironmentVolumePresence(this, false);
			}
		}
		OverlappingPackages.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void APackageEnvironmentVolume::HandleEnvironmentBeginOverlap(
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
		OverlappingPackages.Add(Package);
		Package->SetEnvironmentVolumePresence(this, true);
	}
}

void APackageEnvironmentVolume::HandleEnvironmentEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	if (ADeliveryPackage* Package = Cast<ADeliveryPackage>(OtherActor))
	{
		OverlappingPackages.Remove(Package);
		Package->SetEnvironmentVolumePresence(this, false);
	}
}
