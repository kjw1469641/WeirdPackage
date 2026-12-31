// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/WorldFeedbackCue.h"
#include "DeliveryDropoffZone.generated.h"

class ADeliveryPackage;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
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

	/**
	 * Text on the door plate ("207"). Falls back to DisplayAddress when empty. Generated doors use numbers only,
	 * because TextRender fonts have no Hangul; the full address ("12번지 207호") lives on the package label.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DeliveryAddress, Category = "Delivery|Address Display")
	FText PlateLabel;

	/** Off for zones whose address is shown elsewhere (house numbers sit on the gate plate). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_DeliveryAddress, Category = "Delivery|Address Display")
	bool bShowAddressPlate = true;

	/** Door plate behind the text: a dark face inside a thin gold frame. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery|Address Display")
	TObjectPtr<UStaticMeshComponent> PlateFrame;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery|Address Display")
	TObjectPtr<UStaticMeshComponent> PlateFace;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Address Display")
	FLinearColor PlateFaceColor = FLinearColor(0.012f, 0.012f, 0.014f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Address Display")
	FLinearColor PlateFrameColor = FLinearColor(0.75f, 0.52f, 0.16f);

	/** Space between the text and the plate edge (X sideways, Y up/down), in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Address Display")
	FVector2D PlatePadding = FVector2D(6.0f, 4.0f);

	/** Width of the gold frame around the plate face, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery|Address Display", meta = (ClampMin = "0.0"))
	float PlateFrameWidth = 1.5f;

	/** Configures a generated or manually managed delivery zone and refreshes its plaque. Server authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Address")
	void ConfigureDeliveryAddress(FName NewAddressId, const FText& NewDisplayAddress, const FText& NewPlateLabel);

	/** Shows or hides the door plate. Server authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Address")
	void SetAddressPlateVisible(bool bVisible);

	/**
	 * Moves the text and plate this far back from their default spot (against the way the text faces), e.g. from
	 * the zone centre onto the door it belongs to. Server authoritative.
	 */
	UFUNCTION(BlueprintCallable, Category = "Delivery|Address")
	void SetPlateSurfaceOffset(float NewOffset);

	/** Depth of the plate behind its text (frame back face), so callers can put the plate flush on a surface. */
	static constexpr float PlateDepth = 2.6f;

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

	/** A dropped package must stay in place for this long before it is counted as delivered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Delivery|Acceptance", meta = (ClampMin = "0.0"))
	float RequiredSettleTime = 0.3f;

	/**
	 * How far it may move in that time and still count as in place, in cm. Not a speed: a box a player stands on or
	 * leans against shakes at 10-30 cm/s without going anywhere. A thrown box passes 3 cm even at the top of its arc.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Delivery|Acceptance", meta = (ClampMin = "0.0"))
	float MaximumSettleDrift = 3.0f;

protected:
	UFUNCTION()
	void OnRep_DeliveryAddress();

	void RefreshAddressDisplay();
	void ApplyPlateColors();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlateFaceMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlateFrameMaterial;

	UPROPERTY(ReplicatedUsing = OnRep_DeliveryAddress)
	float PlateSurfaceOffset = 0.0f;

	/** AddressText's own relative location before any surface offset. */
	FVector AddressTextBaseLocation = FVector::ZeroVector;
	bool bHasAddressTextBaseLocation = false;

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

	/** Where a package was when it last moved, and how long it has stayed there. */
	struct FSettleState
	{
		FVector Place = FVector::ZeroVector;
		float Time = 0.0f;
	};
	TMap<TWeakObjectPtr<ADeliveryPackage>, FSettleState> SettleStates;
};
