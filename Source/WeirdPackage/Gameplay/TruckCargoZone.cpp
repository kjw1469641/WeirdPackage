// Copyright Epic Games, Inc. All Rights Reserved.

#include "TruckCargoZone.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Core/Data/DispatchPackageSnapshot.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"

ATruckCargoZone::ATruckCargoZone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	CargoVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("CargoVolume"));
	SetRootComponent(CargoVolume);
	CargoVolume->SetBoxExtent(FVector(180.0f, 120.0f, 100.0f));
	CargoVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CargoVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	CargoVolume->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	CargoVolume->OnComponentBeginOverlap.AddDynamic(this, &ATruckCargoZone::HandleCargoBeginOverlap);
	CargoVolume->OnComponentEndOverlap.AddDynamic(this, &ATruckCargoZone::HandleCargoEndOverlap);
}

void ATruckCargoZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		UpdateSettlingPackages(DeltaSeconds);
	}
}

bool ATruckCargoZone::AreRequiredPackagesLoaded() const
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	return DeliveryGameState
		&& DeliveryGameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch
		&& LoadedRequiredPackageCount >= DeliveryGameState->RequiredPackageCount;
}

bool ATruckCargoZone::TryBeginDelivery()
{
	if (!HasAuthority() || !AreRequiredPackagesLoaded())
	{
		return false;
	}

	if (AWeirdPackageGameMode* DeliveryGameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>())
	{
		return DeliveryGameMode->BeginDispatchFromCargo(this);
	}

	return false;
}

void ATruckCargoZone::BuildLoadedPackageSnapshots(TArray<FDispatchPackageSnapshot>& OutSnapshots) const
{
	OutSnapshots.Reset();
	if (!HasAuthority())
	{
		return;
	}

	// Cargo zones are commonly scaled in a level to fit a truck. Their scale must not
	// become part of the package's saved transform, or boxes restore tiny/huge on a
	// normal-scale arrival anchor.
	const FTransform UnscaledTruckTransform(GetActorQuat(), GetActorLocation(), FVector::OneVector);
	for (const TWeakObjectPtr<ADeliveryPackage>& WeakPackage : LoadedPackages)
	{
		const ADeliveryPackage* Package = WeakPackage.Get();
		if (!IsValid(Package) || Package->bIsLost)
		{
			continue;
		}

		FDispatchPackageSnapshot& Snapshot = OutSnapshots.AddDefaulted_GetRef();
		Snapshot.PackageClass = Package->GetClass();
		Snapshot.PackageDefinition = Package->PackageDefinition;
		Snapshot.RelativeToTruck = Package->GetActorTransform().GetRelativeTransform(UnscaledTruckTransform);
		// Position and rotation are truck-relative. Mesh scale is captured separately below.
		Snapshot.RelativeToTruck.SetScale3D(FVector::OneVector);
		Snapshot.PackageMeshWorldScale = Package->PackageMesh ? Package->PackageMesh->GetComponentScale() : FVector::OneVector;
		Snapshot.DeliveryAddressId = Package->DeliveryAddressId;
		Snapshot.DeliveryOrderId = Package->DeliveryOrderId;
		Snapshot.RecipientName = Package->RecipientName;
		Snapshot.DisplayAddress = Package->DisplayAddress;
		Snapshot.bRequiredForRound = Package->bRequiredForRound;
		Snapshot.DeliveryRatingReward = Package->DeliveryRatingReward;
	}
}

void ATruckCargoZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATruckCargoZone, LoadedPackageCount);
	DOREPLIFETIME(ATruckCargoZone, LoadedRequiredPackageCount);
}

void ATruckCargoZone::HandleCargoBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!HasAuthority() || !DeliveryGameState || DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
	{
		return;
	}

	if (ADeliveryPackage* Package = Cast<ADeliveryPackage>(OtherActor))
	{
		if (Package->bIsLost)
		{
			return;
		}
		OverlappingPackages.Add(Package);
		SettleTimes.FindOrAdd(Package) = 0.0f;
	}
}

void ATruckCargoZone::HandleCargoEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex)
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!HasAuthority() || !DeliveryGameState || DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
	{
		return;
	}

	if (ADeliveryPackage* Package = Cast<ADeliveryPackage>(OtherActor))
	{
		OverlappingPackages.Remove(Package);
		SettleTimes.Remove(Package);
		RemoveLoadedPackage(Package);
	}
}

void ATruckCargoZone::UpdateSettlingPackages(float DeltaSeconds)
{
	const AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!DeliveryGameState || DeliveryGameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
	{
		return;
	}

	for (auto It = OverlappingPackages.CreateIterator(); It; ++It)
	{
		ADeliveryPackage* Package = It->Get();
		if (!IsValid(Package) || Package->bIsLost)
		{
			SettleTimes.Remove(*It);
			It.RemoveCurrent();
			continue;
		}

		const bool bCanSettle = !Package->HoldingCharacter
			&& Package->PackageMesh
			&& Package->PackageMesh->GetPhysicsLinearVelocity().Size() <= MaximumLoadingSpeed;
		float& SettleTime = SettleTimes.FindOrAdd(Package);
		SettleTime = bCanSettle ? SettleTime + DeltaSeconds : 0.0f;
		if (SettleTime >= RequiredSettleTime && !LoadedPackages.Contains(Package))
		{
			LoadedPackages.Add(Package);
			Package->SetLoadedForDispatch(true);
			if (AWeirdPackageGameState* MutableDeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
			{
				MutableDeliveryGameState->SetPackageLoadedForManifest(Package, true);
			}
			RefreshCargoCounts();
		}
	}
}

void ATruckCargoZone::RemoveLoadedPackage(ADeliveryPackage* Package)
{
	if (!LoadedPackages.Remove(Package))
	{
		return;
	}

	Package->SetLoadedForDispatch(false);
	if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		DeliveryGameState->SetPackageLoadedForManifest(Package, false);
	}
	RefreshCargoCounts();
}

void ATruckCargoZone::RefreshCargoCounts()
{
	LoadedPackageCount = LoadedPackages.Num();
	LoadedRequiredPackageCount = 0;
	for (const TWeakObjectPtr<ADeliveryPackage>& LoadedPackage : LoadedPackages)
	{
		if (LoadedPackage.IsValid() && LoadedPackage->bRequiredForRound)
		{
			++LoadedRequiredPackageCount;
		}
	}

	OnCargoLoadChanged.Broadcast(LoadedPackageCount, LoadedRequiredPackageCount);
}

void ATruckCargoZone::OnRep_CargoCounts()
{
	OnCargoLoadChanged.Broadcast(LoadedPackageCount, LoadedRequiredPackageCount);
}
