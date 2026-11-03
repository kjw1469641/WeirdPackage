// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TruckCargoZone.generated.h"

class ADeliveryPackage;
class UBoxComponent;
class UPrimitiveComponent;
struct FDispatchPackageSnapshot;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTruckCargoLoadChanged, int32, LoadedPackageCount, int32, LoadedRequiredPackageCount);

/**
 * The physical truck-bed volume used during the warehouse loading phase.
 * A package only counts after it is released and settles inside this volume.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ATruckCargoZone : public AActor
{
	GENERATED_BODY()

public:
	ATruckCargoZone();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dispatch")
	TObjectPtr<UBoxComponent> CargoVolume;

	/** Total packages that have settled inside the cargo area. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CargoCounts, Category = "Dispatch")
	int32 LoadedPackageCount = 0;

	/** Number of required packages that have settled inside the cargo area. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CargoCounts, Category = "Dispatch")
	int32 LoadedRequiredPackageCount = 0;

	/** A dropped package must remain this slow for this long to count as loaded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dispatch|Loading", meta = (ClampMin = "0.0"))
	float RequiredSettleTime = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dispatch|Loading", meta = (ClampMin = "0.0"))
	float MaximumLoadingSpeed = 35.0f;

	UPROPERTY(BlueprintAssignable, Category = "Dispatch|Events")
	FTruckCargoLoadChanged OnCargoLoadChanged;

	/** True when every required package for this schedule is physically loaded in this cargo area. */
	UFUNCTION(BlueprintPure, Category = "Dispatch")
	bool AreRequiredPackagesLoaded() const;

	/** Server-only dispatch attempt. A future truck control or confirmation UI calls this. */
	UFUNCTION(BlueprintCallable, Category = "Dispatch")
	bool TryBeginDelivery();

	/** Captures only settled, loaded packages in truck-local space for a map transition. Server-only. */
	void BuildLoadedPackageSnapshots(TArray<FDispatchPackageSnapshot>& OutSnapshots) const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void HandleCargoBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleCargoEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex);

	UFUNCTION()
	void OnRep_CargoCounts();

	void UpdateSettlingPackages(float DeltaSeconds);
	void RemoveLoadedPackage(ADeliveryPackage* Package);
	void RefreshCargoCounts();

	TSet<TWeakObjectPtr<ADeliveryPackage>> OverlappingPackages;
	TSet<TWeakObjectPtr<ADeliveryPackage>> LoadedPackages;
	TMap<TWeakObjectPtr<ADeliveryPackage>, float> SettleTimes;
};
