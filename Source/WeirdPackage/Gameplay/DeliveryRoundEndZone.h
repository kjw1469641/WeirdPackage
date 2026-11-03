// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/WorldFeedbackCue.h"
#include "DeliveryRoundEndZone.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class AWeirdPackageCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDeliveryRoundEndRequested);

/** A return point that resolves the delivery schedule, applying penalties for required packages left behind. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryRoundEndZone : public AActor
{
	GENERATED_BODY()

public:
	ADeliveryRoundEndZone();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery")
	TObjectPtr<UBoxComponent> EndVolume;

	UPROPERTY(BlueprintAssignable, Category = "Delivery|Events")
	FDeliveryRoundEndRequested OnRoundEndRequested;

	/** Local feedback played only for the player whose confirmation panel opens. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Feedback")
	FWorldFeedbackCue ConfirmationOpenedFeedback;

	/** Shared feedback played for every player when the schedule is resolved. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Feedback")
	FWorldFeedbackCue RoundEndConfirmedFeedback;

	/** Called locally by the owning player controller when this zone opens its modal. */
	void PlayConfirmationOpenedFeedback();

	/** Server-side validation and resolution called only after a player confirms ending the schedule. */
	bool TryConfirmRoundEnd(AWeirdPackageCharacter* RequestingCharacter);

protected:
	UFUNCTION(NetMulticast, Reliable)
	void MulticastRoundEndConfirmed();

	UFUNCTION(BlueprintImplementableEvent, Category = "Delivery|Feedback", meta = (DisplayName = "On Round End Confirmed Effect"))
	void BP_OnRoundEndConfirmedEffect();

	UFUNCTION()
	void HandleEndVolumeOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndVolumeEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex);
};
