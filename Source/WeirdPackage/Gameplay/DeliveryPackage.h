// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "DeliveryPackage.generated.h"

class UPrimitiveComponent;
class URadialForceComponent;
class UStaticMeshComponent;
class UPackageDefinition;
class AWeirdPackageCharacter;
class ADeliveryDropoffZone;
class ADeliveryTruck;
class APackageEnvironmentVolume;
struct FWorldFeedbackCue;

UENUM(BlueprintType)
enum class ECarbonatedPressureState : uint8
{
	Stable UMETA(DisplayName = "Stable"),
	Warning UMETA(DisplayName = "Warning"),
	Critical UMETA(DisplayName = "Critical"),
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageImpact, ADeliveryPackage*, Package, float, ImpactStrength);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageDamaged, ADeliveryPackage*, Package, float, ImpactStrength);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageDelivered, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageDetonated, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageCarbonatedPressureChanged, ADeliveryPackage*, Package, float, NormalizedPressure);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageCarbonatedStateChanged, ADeliveryPackage*, Package, ECarbonatedPressureState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageGlassWarning, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageGlassBroken, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageGlassExposureChanged, ADeliveryPackage*, Package, float, NormalizedExposure);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageFlowerWarning, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageFlowerOvergrown, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageFlowerExposureChanged, ADeliveryPackage*, Package, float, NormalizedExposure);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageMirrorDuplicated, ADeliveryPackage*, OriginalPackage, ADeliveryPackage*, DecoyPackage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageToyAwakened, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDeliveryPackageLost, ADeliveryPackage*, Package);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDeliveryPackageWetnessChanged, ADeliveryPackage*, Package, float, NormalizedWetness);

/** A physics-driven delivery box. */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryPackage : public AActor
{
	GENERATED_BODY()

public:
	ADeliveryPackage();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package")
	TObjectPtr<UStaticMeshComponent> PackageMesh;

	/** Optional reusable data asset that configures this package's hidden rule. Replicated: restored packages set it at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Definition")
	TObjectPtr<UPackageDefinition> PackageDefinition;

	/** Physics-only explosion source used by the Carbonated handling rule. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Components")
	TObjectPtr<URadialForceComponent> ExplosionForce;

	/** Address ID printed on the shipping label. It must match a delivery zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Package|Delivery")
	FName DeliveryAddressId = TEXT("Address_A");

	/** Stable order ID for UI, round reporting, and future optional-package selection. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Inspection")
	FName DeliveryOrderId;

	/** Recipient shown only while the player inspects this held package. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Inspection")
	FText RecipientName;

	/** Human-readable destination shown only while the player inspects this held package. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Inspection")
	FText DisplayAddress;

	/** Required packages count toward finishing the current delivery round. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Package|Delivery")
	bool bRequiredForRound = true;

	/** Rating awarded when this package reaches its correct address. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Package|Delivery")
	float DeliveryRatingReward = 0.5f;

	/**
	 * Mass-normalized collision severity in cm/s. This is calculated as physical
	 * impulse divided by the package mass, so packages tune more consistently.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Package|Damage", meta = (ClampMin = "0.0", FormerlySerializedAs = "DamageImpulseThreshold"))
	float DamageImpactSpeedThreshold = 500.0f;

	/** Ignore damage only while physics settles after the package enters the level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Package|Damage", meta = (ClampMin = "0.0"))
	float DamageArmingDelay = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Package|Damage")
	float DamageRatingPenalty = -0.5f;

	/** Pending team-rating penalty applied when this in-transit package becomes unrecoverably lost. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Package|Loss")
	float LossRatingPenalty = -0.5f;

	// DEBUG: Draw the measured impact and this package's damage threshold for each physical hit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Package")
	bool bShowImpactDebug = true;

	// DEBUG: Duration of each collision message on screen.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Package", meta = (ClampMin = "0.1"))
	float ImpactDebugDisplayDuration = 1.5f;

	/** Temporary on-screen messages for package-rule state transitions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Package")
	bool bShowRuleStateDebug = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Damage")
	float LastImpactStrength = 0.0f;

	/** Last mass-normalized collision severity, in cm/s. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Damage")
	float LastImpactSpeed = 0.0f;

	/** True after DamageArmingDelay has elapsed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Damage")
	bool bIsDamageArmed = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Damage")
	bool bIsDamaged = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Delivery")
	bool bIsDelivered = false;

	/** True after a Carbonated package ruptures. It can no longer be delivered. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|State")
	bool bIsDetonated = false;

	/** Presentation pressure from repeated safe impacts. It does not change the existing detonation rule. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CarbonatedPressure, Category = "Package|Carbonated")
	float CarbonatedPressure = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CarbonatedPressureState, Category = "Package|Carbonated")
	ECarbonatedPressureState CarbonatedPressureState = ECarbonatedPressureState::Stable;

	/** True after the package enters an unrecoverable loss volume. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_IsLost, Category = "Package|State")
	bool bIsLost = false;

	/** Accumulated supported-surface exposure for the Fragile Glass rule. Server authoritative. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Fragile Glass")
	float GlassFloorExposureTime = 0.0f;

	/** Normalized continuous floor-contact progress. Returns to zero when the package is lifted. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_GlassFloorExposureProgress, Category = "Package|Fragile Glass")
	float GlassFloorExposureProgress = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Fragile Glass")
	bool bGlassWarningTriggered = false;

	/** Accumulated time spent in a space that is both dark and enclosed. Server authoritative. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Flowers")
	float FlowerDangerExposureTime = 0.0f;

	/** Normalized accumulated dangerous-environment exposure used by presentation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_FlowerDangerExposureProgress, Category = "Package|Flowers")
	float FlowerDangerExposureProgress = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_FlowerWarningTriggered, Category = "Package|Flowers")
	bool bFlowerWarningTriggered = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_FlowerOvergrown, Category = "Package|Flowers")
	bool bFlowerOvergrown = false;

	/** A decoy can be carried and inspected, but never counts as an order or a delivery. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Vintage Mirror")
	bool bIsMirrorDecoy = false;

	/** Prevents a mirror package from creating more than one decoy. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Vintage Mirror")
	bool bMirrorDecoyCreated = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_MirrorDecoyPackage, Category = "Package|Vintage Mirror")
	TObjectPtr<ADeliveryPackage> MirrorDecoyPackage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ToyAwakened, Category = "Package|Recipient Name Toy")
	bool bToyAwakened = false;

	/** The one player currently allowed to move this package. Set only by the server. */
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Package|Interaction")
	TObjectPtr<AWeirdPackageCharacter> HoldingCharacter;

	/** True after the package has been physically placed in the truck cargo area during loading. */
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Package|Dispatch")
	bool bIsLoadedForDispatch = false;

	/**
	 * Truck whose cargo shelf holds this package. Handling rules and impact damage pause while set.
	 * An attached package gets no replicated movement, so clients apply the kinematic shelf state in the OnRep.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_StoredInTruck, VisibleAnywhere, BlueprintReadOnly, Category = "Package|Cargo")
	TObjectPtr<ADeliveryTruck> StoredInTruck;

	UFUNCTION(BlueprintPure, Category = "Package|Cargo")
	bool IsStoredInCargo() const { return StoredInTruck != nullptr; }

	/** Server-only. Set by ADeliveryTruck when the package enters (truck) or leaves (nullptr) a cargo slot. */
	void SetStoredInTruck(ADeliveryTruck* Truck);

	/**
	 * Actor that has swallowed this package (mimic parcel box). While set the package is hidden, has no collision
	 * or physics, and its handling rules pause. The swallower later releases it or marks it lost.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_SwallowedBy, VisibleAnywhere, BlueprintReadOnly, Category = "Package|State")
	TObjectPtr<AActor> SwallowedBy;

	UFUNCTION(BlueprintPure, Category = "Package|State")
	bool IsSwallowed() const { return SwallowedBy != nullptr; }

	/** Server-only. Hides the package inside Swallower. Fails while held, stored, delivered, lost or detonated. */
	bool Swallow(AActor* Swallower);

	/** Server-only. Puts a swallowed package back into the world at Location, moving at Velocity. */
	bool ReleaseFromSwallow(const FVector& Location, const FVector& Velocity);

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageImpact OnPackageImpact;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageDamaged OnPackageDamaged;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageDelivered OnPackageDelivered;

	/** Fires when a Carbonated package ruptures. Future player damage and VFX attach here. */
	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageDetonated OnPackageDetonated;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageCarbonatedPressureChanged OnCarbonatedPressureChanged;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageCarbonatedStateChanged OnCarbonatedPressureStateChanged;

	/** One-shot warning for sound, light, or animation shortly before Fragile Glass breaks. */
	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageGlassWarning OnGlassWarning;

	/** Fires on every relevant machine when Fragile Glass breaks from floor exposure. */
	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageGlassBroken OnGlassBroken;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageGlassExposureChanged OnGlassFloorExposureChanged;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageFlowerWarning OnFlowerWarning;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageFlowerOvergrown OnFlowerOvergrown;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageFlowerExposureChanged OnFlowerDangerExposureChanged;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageMirrorDuplicated OnMirrorDuplicated;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageToyAwakened OnToyAwakened;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageLost OnPackageLost;

	UFUNCTION(BlueprintCallable, Category = "Package|Damage")
	void ResetDamageState();

	UFUNCTION(BlueprintCallable, Category = "Package|Delivery")
	bool MarkDelivered();

	/** Permanently removes this package from play and records it in the manifest. Server-only. */
	UFUNCTION(BlueprintCallable, Category = "Package|Loss", BlueprintAuthorityOnly)
	bool MarkLost();

	/** Server-only claim used to prevent two players from grabbing the same package. */
	bool TryClaim(AWeirdPackageCharacter* ClaimingCharacter);

	/** Server-only release. A different player cannot release another player's claim. */
	void ReleaseClaim(AWeirdPackageCharacter* ReleasingCharacter);

	/** Truck cargo zones use this server-only state for dispatch validation and the future order journal. */
	void SetLoadedForDispatch(bool bNewLoadedForDispatch);

	/** Updates whether this package is resting in a correct delivery zone. Server-only. */
	bool SetDeliveryZonePresence(ADeliveryDropoffZone* DeliveryZone, bool bPresent);

	/** Environment volumes report package entry and exit through this server-only function. */
	void SetEnvironmentVolumePresence(APackageEnvironmentVolume* EnvironmentVolume, bool bPresent);

	/** Server-only spoken-name stimulus. Returns true only when this call awakens the toy. */
	bool HearSpokenRecipientName(const FText& SpokenName, const FVector& SourceLocation, float SourceBroadcastRadius);

	/** True when the package definition's material is hurt by rain (Paper, Electronics). */
	UFUNCTION(BlueprintPure, Category = "Package|Wetness")
	bool IsWaterSensitive() const;

	/**
	 * Server-only. A rain source reports DeltaSeconds of open-sky rain on this package. Water-sensitive packages
	 * soak it up (wetness never dries), warn at WetWarningTime and are damaged at WetDamageTime.
	 */
	void AddRainExposure(float DeltaSeconds);

	/** Seconds this package has spent in open rain. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Wetness")
	float RainExposureTime = 0.0f;

	/** RainExposureTime / WetDamageTime, 0..1. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Wetness, Category = "Package|Wetness")
	float Wetness = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_WetWarningTriggered, Category = "Package|Wetness")
	bool bWetWarningTriggered = false;

	/** True once rain ruined the package (it is also damaged). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Soaked, Category = "Package|Wetness")
	bool bSoaked = false;

	UPROPERTY(BlueprintAssignable, Category = "Package|Events")
	FDeliveryPackageWetnessChanged OnWetnessChanged;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void HandlePackageHit(
		UPrimitiveComponent* HitComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse,
		const FHitResult& Hit);

	void ArmDamage();
	void ApplyPackageDefinition();
	void PlayConfiguredFeedback(const FWorldFeedbackCue& Cue, ADeliveryPackage* VisualTarget = nullptr);
	void DamagePackage(float DamageSourceStrength);
	void Detonate();
	void AddCarbonatedPressure(float ImpactSpeed);
	void UpdateCarbonatedPressure(float DeltaSeconds);
	void SetCarbonatedPressure(float NewPressure);
	ECarbonatedPressureState CalculateCarbonatedPressureState(float Pressure) const;
	void NotifyCarbonatedPressureChanged();
	void NotifyCarbonatedPressureStateChanged();
	void UpdateFragileGlass(float DeltaSeconds);
	void ResetFragileGlassExposure();
	void SetGlassFloorExposureProgress(float NewProgress);
	void NotifyGlassFloorExposureProgressChanged();
	void UpdateVentilationSensitiveFlowers(float DeltaSeconds);
	void SetFlowerDangerExposureProgress(float NewProgress);
	void NotifyFlowerDangerExposureProgressChanged();
	void UpdateVintageMirror();
	void SpawnMirrorDecoy();
	bool IsRestingOnSupportingSurface() const;
	bool IsInDarkEnclosedEnvironment() const;
	bool IsInReflectiveEnvironment() const;
	bool UsesTimedPackageRule() const;
	void NotifyFlowerWarning();
	void NotifyFlowerOvergrown();

	UFUNCTION()
	void OnRep_FlowerWarningTriggered();

	UFUNCTION()
	void OnRep_FlowerOvergrown();

	UFUNCTION()
	void OnRep_FlowerDangerExposureProgress();

	UFUNCTION()
	void OnRep_MirrorDecoyPackage();

	UFUNCTION()
	void OnRep_ToyAwakened();

	UFUNCTION()
	void OnRep_IsLost();

	UFUNCTION()
	void OnRep_SwallowedBy();

	UFUNCTION()
	void OnRep_StoredInTruck();

	UFUNCTION()
	void OnRep_Wetness();

	UFUNCTION()
	void OnRep_WetWarningTriggered();

	UFUNCTION()
	void OnRep_Soaked();

	void SetWetness(float NewWetness);
	void NotifyWetWarning();
	void NotifySoaked();

	/** Drive darkening, dripping or sparking from a normalized 0..1 wetness. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Wetness", meta = (DisplayName = "On Wetness Changed"))
	void BP_OnWetnessChanged(float NormalizedWetness);

	/** One-shot warning: paper goes limp, electronics crackle. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Wetness", meta = (DisplayName = "On Wet Warning Effect"))
	void BP_OnWetWarningEffect(EPackageMaterial PackageMaterial);

	/** Rain ruined the package: paper turns to mush, electronics short out. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Wetness", meta = (DisplayName = "On Soaked Effect"))
	void BP_OnSoakedEffect(EPackageMaterial PackageMaterial);

	void ApplySwallowedState();

	UFUNCTION()
	void OnRep_CarbonatedPressure();

	UFUNCTION()
	void OnRep_CarbonatedPressureState();

	UFUNCTION()
	void OnRep_GlassFloorExposureProgress();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastCarbonatedDetonated();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageDamaged(float DamageSourceStrength);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastGlassWarning();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastGlassBroken();

	/** Implement in a package Blueprint to play the pre-break warning presentation. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Fragile Glass", meta = (DisplayName = "On Glass Warning Effect"))
	void BP_OnGlassWarningEffect();

	/** Drive creaking volume, crack intensity, or a countdown indicator from a normalized 0..1 value. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Fragile Glass", meta = (DisplayName = "On Glass Floor Exposure Changed"))
	void BP_OnGlassFloorExposureChanged(float NormalizedExposure);

	/** Drive rattle volume, light pulse, or box bulge from a normalized 0..1 value. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Carbonated", meta = (DisplayName = "On Carbonated Pressure Changed"))
	void BP_OnCarbonatedPressureChanged(float NormalizedPressure);

	/** Play one-shot warning/critical feedback when the pressure band changes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Carbonated", meta = (DisplayName = "On Carbonated Pressure State Changed"))
	void BP_OnCarbonatedPressureStateChanged(ECarbonatedPressureState NewState);

	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Carbonated", meta = (DisplayName = "On Carbonated Detonated Effect"))
	void BP_OnCarbonatedDetonatedEffect();

	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Damage", meta = (DisplayName = "On Package Damaged Effect"))
	void BP_OnPackageDamagedEffect(float DamageSourceStrength);

	/** Implement in a package Blueprint to play the broken-glass presentation. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Fragile Glass", meta = (DisplayName = "On Glass Broken Effect"))
	void BP_OnGlassBrokenEffect();

	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Flowers", meta = (DisplayName = "On Flower Warning Effect"))
	void BP_OnFlowerWarningEffect();

	/** Drive leaf motion, rustling volume, or vine growth from a normalized 0..1 value. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Flowers", meta = (DisplayName = "On Flower Danger Exposure Changed"))
	void BP_OnFlowerDangerExposureChanged(float NormalizedExposure);

	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Flowers", meta = (DisplayName = "On Flower Overgrown Effect"))
	void BP_OnFlowerOvergrownEffect();

	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Vintage Mirror", meta = (DisplayName = "On Mirror Duplicated Effect"))
	void BP_OnMirrorDuplicatedEffect(ADeliveryPackage* DecoyPackage);

	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Recipient Name Toy", meta = (DisplayName = "On Toy Awakened Effect"))
	void BP_OnToyAwakenedEffect();

	/** Implement in package Blueprints for a fall, splash, or disappearance effect. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Loss", meta = (DisplayName = "On Package Lost Effect"))
	void BP_OnPackageLostEffect();

	float GlassFloorWarningTime = 5.0f;
	float GlassFloorBreakTime = 10.0f;
	float GlassGroundCheckDistance = 12.0f;
	float FlowerWarningTime = 8.0f;
	float FlowerOvergrowthTime = 15.0f;
	FVector MirrorDecoyOffset = FVector(0.0f, 100.0f, 20.0f);
	float ToyHearingRange = 1000.0f;
	float WetWarningTime = 3.0f;
	float WetDamageTime = 6.0f;
	float CarbonatedMinimumImpactFraction = 0.2f;
	float CarbonatedPressurePerImpact = 0.45f;
	float CarbonatedPressureDecayRate = 0.08f;
	float CarbonatedWarningThreshold = 0.35f;
	float CarbonatedCriticalThreshold = 0.7f;

	FTimerHandle DamageArmingTimerHandle;
	TSet<TWeakObjectPtr<ADeliveryDropoffZone>> ActiveDeliveryZones;
	TSet<TWeakObjectPtr<APackageEnvironmentVolume>> ActiveEnvironmentVolumes;
	bool bLostPresentationApplied = false;

	void ApplyLostState();
};
