// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PackageLossVolume.generated.h"

class ADeliveryPackage;
class UBoxComponent;
class UPrimitiveComponent;

/**
 * Server-authoritative unrecoverable area for packages, such as the space
 * below a map, deep water, or a sealed hazard. Place broad instances beneath
 * delivery locations instead of relying on Kill Z destruction.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API APackageLossVolume : public AActor
{
	GENERATED_BODY()

public:
	APackageLossVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package Loss")
	TObjectPtr<UBoxComponent> LossVolume;

protected:
	UFUNCTION()
	void HandleBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageEnteredLossVolume(ADeliveryPackage* LostPackage);

	/** Map-specific presentation hook for a splash, abyss sound, or warning beacon. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package Loss", meta = (DisplayName = "On Package Entered Loss Volume"))
	void BP_OnPackageEnteredLossVolume(ADeliveryPackage* LostPackage);
};
