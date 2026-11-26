// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "MVVMViewModelBase.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "DeliveryHUDViewModel.generated.h"

class ADeliveryPackage;
class AWeirdPackageCharacter;
class UPlayerHealthComponent;

/**
 * Local presentation model for the in-game HUD. It receives replicated game
 * state and local-player events, while UMG widgets only bind to FieldNotify values.
 */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UDeliveryHUDViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetDataSources(AWeirdPackageGameState* InGameState, AWeirdPackageCharacter* InCharacter);
	void ClearDataSources();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	float TeamRating = 0.0f;

	/** Final localized text for the top-right team-rating HUD entry. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	FText TeamRatingText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	float PendingRatingDelta = 0.0f;

	/** Final localized text for the pending round result HUD entry. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	FText PendingRatingDeltaText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	int32 DeliveredPackageCount = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	int32 RequiredPackageCount = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Loading")
	int32 LoadedPackageCount = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Loading")
	int32 LoadedRequiredPackageCount = 0;

	/** Final localized text for delivered versus required package count. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Round")
	FText DeliveryProgressText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Player")
	float CurrentHealth = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Player")
	float MaxHealth = 0.0f;

	/** Final localized text for the top-left health HUD entry. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Player")
	FText HealthText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Player")
	bool bIsDowned = false;

	/** Result panel remains hidden until the delivery round is resolved. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Result")
	ESlateVisibility RoundResultVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Result")
	FText RoundResultText;

	/** The result alone, without the vote prompt (the paper HUD shows the vote on its own lines). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Result")
	FText RoundResultBodyText;

	/** Replicated vote count and countdown shown inside the round-result panel. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Result")
	FText WarehouseReturnVoteText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Inspection")
	bool bIsInspectingPackage = false;

	/** Direct UMG visibility value: Visible while inspecting, Collapsed otherwise. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Inspection")
	ESlateVisibility InspectionCardVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Inspection")
	FText InspectionRecipient;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Inspection")
	FText InspectionAddress;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Inspection")
	FText InspectionExteriorLabel;

	/** Localized display text for the inspection card, including its label prefix. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Inspection")
	FText InspectionExteriorLabelText;

protected:
	UFUNCTION()
	void HandleTeamRatingChanged(float NewRating, float ChangeAmount);

	UFUNCTION()
	void HandlePendingRatingChanged(float NewDelta, float ChangeAmount);

	UFUNCTION()
	void HandleDeliveryProgressChanged(int32 NewDeliveredCount, int32 NewRequiredCount);

	UFUNCTION()
	void HandleDeliverySucceeded();

	UFUNCTION()
	void HandleDeliveryFailed();

	UFUNCTION()
	void HandleWarehouseReturnVoteStateChanged();

	UFUNCTION()
	void HandleDeliveryManifestChanged();

	UFUNCTION()
	void HandleDeliveryPhaseChanged(EDeliveryRoundPhase PreviousPhase, EDeliveryRoundPhase NewPhase);

	UFUNCTION()
	void HandleHealthChanged(float NewHealth, float DamageAmount);

	UFUNCTION()
	void HandlePlayerDowned();

	UFUNCTION()
	void HandleHeldPackageInspectionChanged(ADeliveryPackage* Package, bool bIsInspecting);

	UFUNCTION()
	void HandleInspectedPackageDamaged(ADeliveryPackage* Package, float ImpactStrength);

	void SetInspectionPackage(ADeliveryPackage* Package, bool bIsInspecting);
	void RefreshInspectionDisplay();
	void RefreshRoundDisplayText();
	void RefreshLoadingCounts();
	void RefreshRoundResultText();
	void RefreshWarehouseReturnVoteText();
	void RefreshHealthDisplayText();

	UPROPERTY(Transient)
	TObjectPtr<AWeirdPackageGameState> GameStateSource;

	UPROPERTY(Transient)
	TObjectPtr<AWeirdPackageCharacter> CharacterSource;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerHealthComponent> HealthSource;

	UPROPERTY(Transient)
	TObjectPtr<ADeliveryPackage> InspectedPackageSource;
};
