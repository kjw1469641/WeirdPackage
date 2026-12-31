// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WorldFeedbackCue.h"
#include "PackageDefinition.generated.h"

/** The hidden handling rule behind the package's ordinary exterior label. */
UENUM(BlueprintType)
enum class EPackageHandlingRule : uint8
{
	Standard UMETA(DisplayName = "Standard"),
	Carbonated UMETA(DisplayName = "Carbonated"),
	FragileGlass UMETA(DisplayName = "Fragile Glass"),
	VentilationSensitiveFlowers UMETA(DisplayName = "Ventilation Sensitive Flowers"),
	VintageMirror UMETA(DisplayName = "Vintage Mirror"),
	RecipientNameToy UMETA(DisplayName = "Recipient Name Toy"),
};

/** What the package is made of, independent of its handling rule. Decides how weather and similar hazards hurt it. */
UENUM(BlueprintType)
enum class EPackageMaterial : uint8
{
	/** Ordinary sealed box: rain does nothing. */
	Standard UMETA(DisplayName = "Standard"),
	/** Documents, books: soak through and turn to mush in the rain. */
	Paper UMETA(DisplayName = "Paper"),
	/** Gadgets, talking toys: short out in the rain. */
	Electronics UMETA(DisplayName = "Electronics"),
};

/**
 * How a package takes a blow. Every kind picks one of these; the speeds behind them are on ADeliveryPackage
 * (Package|Damage), so all kinds of one grade break alike.
 */
UENUM(BlueprintType)
enum class EPackageFragility : uint8
{
	/** Survives being put down, dropped and tossed; breaks when slammed or thrown high: documents, flowers, toys. */
	Normal UMETA(DisplayName = "Normal"),
	/** Survives only being put down. A throw or a fall from higher than the hands breaks it: glass, mirrors, soda. */
	Fragile UMETA(DisplayName = "Fragile"),
};

/**
 * Box size, independent of rule and material. Set per order (more medium and large boxes in later rounds).
 * Bigger boxes are scaled up copies: heavier, harder to see past, and shrink to fit a truck shelf slot.
 */
UENUM(BlueprintType)
enum class EPackageSize : uint8
{
	Small UMETA(DisplayName = "Small"),
	Medium UMETA(DisplayName = "Medium"),
	Large UMETA(DisplayName = "Large"),
};

/**
 * Reusable data for a package type. Individual package actors still own their
 * delivery address; this asset describes what the package is and how it reacts.
 */
UCLASS(BlueprintType)
class WEIRDPACKAGE_API UPackageDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Ordinary wording printed on the outside of the package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Label")
	FText ExteriorLabel;

	/** Hidden gameplay behavior inferred from the exterior label. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Rule")
	EPackageHandlingRule HandlingRule = EPackageHandlingRule::Standard;

	/** Material of the package. Paper and Electronics are hurt by rain (downpour yard hazard). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Material")
	EPackageMaterial Material = EPackageMaterial::Standard;

	/** Seconds in open rain before a water-sensitive package starts warning. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Material", meta = (ClampMin = "0.0"))
	float WetWarningTime = 3.0f;

	/** Total seconds in open rain before a water-sensitive package is ruined (damaged). It never dries. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Material", meta = (ClampMin = "0.1"))
	float WetDamageTime = 6.0f;

	/** How easily blows break this package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Damage")
	EPackageFragility Fragility = EPackageFragility::Normal;

	/** Team-rating change applied when this package is damaged. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Damage")
	float DamageRatingPenalty = -0.5f;

	/** Pending team-rating change when an in-transit package becomes unrecoverably lost. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Loss")
	float LossRatingPenalty = -0.5f;

	/** Physics radius used by the Carbonated rule when the package ruptures. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0"))
	float ExplosionRadius = 450.0f;

	/** Physics impulse applied by the Carbonated rule when the package ruptures. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0"))
	float ExplosionImpulse = 120000.0f;

	/** Damage applied to players inside the Carbonated package's rupture radius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0"))
	float ExplosionPlayerDamage = 30.0f;

	/** Ignore harmless solver noise below this fraction of the package's damage threshold. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarbonatedMinimumImpactFraction = 0.2f;

	/** Pressure added by a near-threshold impact. Pressure is presentation-only and never detonates the package by itself. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarbonatedPressurePerImpact = 0.45f;

	/** Pressure lost per second while the package is not being struck. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0"))
	float CarbonatedPressureDecayRate = 0.08f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarbonatedWarningThreshold = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carbonated", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CarbonatedCriticalThreshold = 0.7f;

	/** Continuous floor-contact time before the Fragile Glass warning begins. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Fragile Glass", meta = (ClampMin = "0.0"))
	float GlassFloorWarningTime = 5.0f;

	/** Total accumulated floor-contact time before the Fragile Glass package breaks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Fragile Glass", meta = (ClampMin = "0.0"))
	float GlassFloorBreakTime = 10.0f;

	/** Distance below the package bounds used to recognize a supporting surface. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Fragile Glass", meta = (ClampMin = "0.0"))
	float GlassGroundCheckDistance = 12.0f;

	/** Dark and enclosed exposure time before the flower package begins warning players. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Flowers", meta = (ClampMin = "0.0"))
	float FlowerWarningTime = 8.0f;

	/** Total accumulated dark and enclosed exposure before vines overgrow the package. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Flowers", meta = (ClampMin = "0.0"))
	float FlowerOvergrowthTime = 15.0f;

	/** Local-space offset used when a Vintage Mirror package creates its decoy. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Vintage Mirror")
	FVector MirrorDecoyOffset = FVector(0.0f, 100.0f, 20.0f);

	/** Maximum distance at which the toy can hear its recipient's spoken name. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Recipient Name Toy", meta = (ClampMin = "0.0"))
	float ToyHearingRange = 1000.0f;

	/** First noticeable warning, such as rattling, cracking, or leaves beginning to move. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Feedback")
	FWorldFeedbackCue WarningFeedback;

	/** Strong pre-outcome warning. Currently used by the Carbonated package's critical pressure state. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Feedback")
	FWorldFeedbackCue CriticalFeedback;

	/** Final rule result: explosion, break, overgrowth, duplication, or awakening. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Feedback")
	FWorldFeedbackCue OutcomeFeedback;

	/** Generic physical-damage feedback. Leave empty when Outcome Feedback already represents the damage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Feedback")
	FWorldFeedbackCue DamageFeedback;

	/** Feedback played immediately before an unrecoverably lost package is hidden. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Feedback")
	FWorldFeedbackCue LossFeedback;
};
