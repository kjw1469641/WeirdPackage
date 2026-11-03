// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/WorldFeedbackCue.h"
#include "DeliveryDropoffZone.generated.h"

class ADeliveryPackage;
class UBoxComponent;
class UPrimitiveComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPackageAcceptedAtDropoff, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPackageRejectedAtDropoff, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPackageRemovedFromDropoff, ADeliveryPackage*, Package);

/** A reusable package acceptance area, intended for placement at a front door. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryDropoffZone : public AActor
{
	GENERATED_BODY()

public:
	ADeliveryDropoffZone();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery")
	TObjectPtr<UBoxComponent> AcceptanceVolume;

	/** Prototype address plaque. Its font, transform, material, and visibility remain editable in the BP child. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery|Address Display")
	TObjectPtr<UTextRenderComponent> AddressText;

	/** Address ID for this front-door delivery zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_DeliveryAddress, Category = "Delivery")
	FName DeliveryAddressId = TEXT("Address_A");

	/** Human-readable address shown on the world plaque. Falls back to DeliveryAddressId when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_DeliveryAddress, Category = "Delivery|Address Display", meta = (MultiLine = "true"))
	FText DisplayAddress;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Address Display")
	bool bShowAddressText = true;

	/** Configures a generated or manually managed delivery zone and refreshes its plaque. Server authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Address")
	void ConfigureDeliveryAddress(FName NewAddressId, const FText& NewDisplayAddress);

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FPackageAcceptedAtDropoff OnPackageAccepted;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FPackageRejectedAtDropoff OnPackageRejected;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FPackageRemovedFromDropoff OnPackageRemoved;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Feedback")
	FWorldFeedbackCue PackageAcceptedFeedback;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Feedback")
	FWorldFeedbackCue PackageRejectedFeedback;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Feedback")
	FWorldFeedbackCue PackageRemovedFeedback;

	/** A dropped package must remain this slow for this long before it is counted as delivered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Delivery|Acceptance", meta = (ClampMin = "0.0"))
	float RequiredSettleTime = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Delivery|Acceptance", meta = (ClampMin = "0.0"))
	float MaximumAcceptanceSpeed = 25.0f;

protected:
	UFUNCTION()
	void OnRep_DeliveryAddress();

	void RefreshAddressDisplay();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageAccepted(ADeliveryPackage* Package);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageRejected(ADeliveryPackage* Package);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageRemoved(ADeliveryPackage* Package);

	UFUNCTION(BlueprintImplementableEvent, Category = "Delivery|Feedback", meta = (DisplayName = "On Package Accepted Effect"))
	void BP_OnPackageAcceptedEffect(ADeliveryPackage* Package);

	UFUNCTION(BlueprintImplementableEvent, Category = "Delivery|Feedback", meta = (DisplayName = "On Package Rejected Effect"))
	void BP_OnPackageRejectedEffect(ADeliveryPackage* Package);

	UFUNCTION(BlueprintImplementableEvent, Category = "Delivery|Feedback", meta = (DisplayName = "On Package Removed Effect"))
	void BP_OnPackageRemovedEffect(ADeliveryPackage* Package);

	UFUNCTION()
	void HandleAcceptanceOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleAcceptanceEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex);

	void TryAcceptSettledPackages(float DeltaSeconds);
	void RemoveDeliveredPackage(ADeliveryPackage* DeliveryPackage);

	TSet<TWeakObjectPtr<ADeliveryPackage>> OverlappingPackages;
	TMap<TWeakObjectPtr<ADeliveryPackage>, float> SettleTimes;
};
