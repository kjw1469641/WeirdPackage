// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "VillaEntrancePortal.generated.h"

class AWeirdPackageCharacter;
class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;

/** One logical villa door represented by a paired exterior and interior actor in the same world. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AVillaEntrancePortal : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AVillaEntrancePortal();
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Door")
	TObjectPtr<UBoxComponent> InteractionVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Door")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Door")
	TObjectPtr<USceneComponent> ArrivalPoint;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Replicated, Category = "Villa Door")
	TObjectPtr<AVillaEntrancePortal> PairedPortal;

	/** True for the representation inside the generated villa; false for the fixed exterior facade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Villa Door")
	bool bInteriorSide = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa Door", meta = (ClampMin = "0.0"))
	float ReuseCooldown = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa Door", meta = (ClampMin = "50.0"))
	float ArrivalDistance = 180.0f;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;
	/** Packages travel through the door with their carrier (AWeirdPackageCharacter::TeleportWithHeldPackage). */
	virtual bool CanInteractWhileCarrying_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override { return true; }

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa Door", meta = (DisplayName = "On Character Used Villa Door"))
	void BP_OnCharacterUsedVillaDoor(AWeirdPackageCharacter* Character, bool bEnteredInterior);

private:
	bool IsOnCooldown(const AWeirdPackageCharacter* Character) const;
	void MarkPortalPairUsed(AWeirdPackageCharacter* Character);

	TMap<TWeakObjectPtr<AWeirdPackageCharacter>, double> LastUseTimes;
};
