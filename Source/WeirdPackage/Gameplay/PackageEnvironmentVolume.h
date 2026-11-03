// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PackageEnvironmentVolume.generated.h"

class ADeliveryPackage;
class UBoxComponent;
class UPrimitiveComponent;

/**
 * Designer-authored environmental information for package rules. The volume
 * describes the space; individual packages decide how those conditions affect them.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API APackageEnvironmentVolume : public AActor
{
	GENERATED_BODY()

public:
	APackageEnvironmentVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package Environment")
	TObjectPtr<UBoxComponent> EnvironmentVolume;

	/** The space does not provide enough light for light-sensitive cargo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Package Environment|Conditions")
	bool bDark = true;

	/** The space lacks the ventilation required by sensitive cargo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Package Environment|Conditions")
	bool bEnclosed = true;

	/** Reserved for the future Vintage Mirror package rule. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Package Environment|Conditions")
	bool bReflective = false;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleEnvironmentBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEnvironmentEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex);

	TSet<TWeakObjectPtr<ADeliveryPackage>> OverlappingPackages;
};
