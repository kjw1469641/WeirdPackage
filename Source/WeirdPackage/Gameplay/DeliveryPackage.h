// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "DeliveryPackage.generated.h"

class UPrimitiveComponent;
class USceneComponent;
class URadialForceComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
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

	/** With automatic grips enabled these transforms are mesh-local offsets from each side of the mesh bounds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Carry")
	TObjectPtr<USceneComponent> LeftHandGrip;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Carry")
	TObjectPtr<USceneComponent> RightHandGrip;

	/** Uses local -Y/+Y bounds for left/right. Disable to use the grip components as absolute mesh-local markers. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry")
	bool bAutoHandGripsFromBounds = true;

	/** Added to the character's normal hold distance (cm). Author in the package BP, not per-instance at runtime. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "-50.0", ClampMax = "150.0"))
	float CarryDistanceOffset = 0.0f;

	/** Added to the character's normal downward carry offset (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "-50.0", ClampMax = "100.0"))
	float CarryDownOffset = 0.0f;

	/**
	 * Medium and large boxes are hugged low, the way people carry a big parcel: each hand on a side face near the
	 * bottom, toward the far end, elbows out. Small boxes keep the side grips at mid height.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry")
	bool bLowSideGripForLargerSizes = true;

	/** Low side grip: how far back from the near face the wrists sit, as a fraction of the box depth, capped in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowGripDepthFraction = 0.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "0.0"))
	float LowGripMaxDepth = 12.0f;

	/**
	 * Low side grip: wrist height above the bottom face (cm), capped at this fraction of the box height. 9 cm put the
	 * hands at the bottom corner, arms hanging down to it in front of the belly (진우: "팔이 이상하다"); about a third up
	 * the side brings them near shoulder height.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "0.0"))
	float LowGripHeight = 28.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowGripMaxHeightFraction = 0.35f;

	/** Low side grip: wrists this far outside the side faces (cm), so the palms rest on them instead of sinking in. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry")
	float LowGripOutset = 3.0f;

	/**
	 * A thrown box that hits another player at ThrownHitMinSpeed or faster (within ThrownHitWindow seconds of the throw)
	 * knocks them over: damage by size and a ragdoll launched along the box's path. Once per throw.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Throw Hit", meta = (ClampMin = "0.0"))
	float ThrownHitWindow = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Throw Hit", meta = (ClampMin = "0.0"))
	float ThrownHitMinSpeed = 300.0f;

	/** Damage for a small, medium and large box (X, Y, Z). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Throw Hit")
	FVector ThrownHitDamage = FVector(8.0f, 14.0f, 20.0f);

	/**
	 * Ragdoll launch (cm/s) in the direction the box was thrown, plus this much up. 350/150 barely moved the victim
	 * (진우: "거의 날아가지도 않는다").
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Throw Hit", meta = (ClampMin = "0.0"))
	float ThrownHitKnockback = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Throw Hit", meta = (ClampMin = "0.0"))
	float ThrownHitLift = 220.0f;

	/** A box hugged low comes this much closer to the body (cm) so the short arms reach its sides. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "0.0"))
	float LowHoldPullIn = 18.0f;

	/** Box size (small, medium, large). Set before FinishSpawning on the server, or per instance in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_PackageSize, Category = "Package|Size")
	EPackageSize PackageSize = EPackageSize::Small;

	/** Mesh world scale at small size. Captured on the server at BeginPlay unless a dispatch snapshot already set it. */
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Package|Size")
	FVector BaseMeshScale = FVector::ZeroVector;

	/**
	 * The mesh's relative scale on the server right now (growing out of a shelf slot, mirror copies). It used to come with
	 * the replicated mesh component, whose position came along and threw every loose box on a client back to the server's
	 * last place, whatever OnRep_ReplicatedMovement left out (2026-12-27).
	 */
	UPROPERTY(ReplicatedUsing = OnRep_ServerMeshScale)
	FVector ServerMeshScale = FVector::ZeroVector;

	/** Uniform scale of a medium / large box relative to the small one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "1.0"))
	float MediumSizeScale = 1.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "1.0"))
	float LargeSizeScale = 1.9f;

	/** A carried medium / large box rides this much higher (cm), so the large one covers the middle of the view. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "0.0"))
	float MediumCarryLift = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "0.0"))
	float LargeCarryLift = 38.0f;

	/** Throw speed multiplier for a medium / large box (bigger boxes fly shorter). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MediumThrowScale = 0.7f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LargeThrowScale = 0.45f;

	/** Seconds for the slide into a truck shelf slot (bigger boxes shrink meanwhile) and for growing back when taken out. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Size", meta = (ClampMin = "0.05"))
	float CargoAnimationDuration = 0.3f;

	UFUNCTION(BlueprintPure, Category = "Package|Size")
	float GetSizeScaleFactor() const;

	/** Multiplier on the player's throw speed for this box's size. */
	UFUNCTION(BlueprintPure, Category = "Package|Size")
	float GetThrowScale() const;

	/** Small-size mesh scale; a seated package is shown at this scale. */
	UFUNCTION(BlueprintPure, Category = "Package|Size")
	FVector GetBaseMeshScale() const;

	UFUNCTION(BlueprintPure, Category = "Package|Size")
	FVector GetFullSizeMeshScale() const;

	/** CarryDistanceOffset/CarryDownOffset plus what this box's size needs (clear of the camera, raised into view). */
	float GetEffectiveCarryDistanceOffset() const;
	float GetEffectiveCarryDownOffset() const;

	/** Server: slide (and shrink) to TargetRelative, relative to the attach parent the package was just attached to. */
	void StartCargoInsertAnimation(const FTransform& TargetRelative);

	/** Server: grow back from the seated scale to full size after leaving a cargo slot. */
	void StartCargoExitAnimation();

	/**
	 * Current, visible package pose; hand IK must follow this instead of an unreplicated target anchor.
	 * bForceLowSideGrip uses the low side grips on a small box too (held overhead).
	 * PullBack moves both grips this far (cm) toward the carrier along the box, for short arms (courier looks).
	 */
	UFUNCTION(BlueprintPure, Category = "Package|Carry")
	bool GetHandGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip, bool bForceLowSideGrip = false, float PullBack = 0.0f) const;

	/**
	 * Side grips for the owner's first-person arms, where a camera behind and above the box can see them: TopInset cm
	 * below the top face (but no higher than MaxWorldZ, for boxes reaching above the eyes) and NearInset cm back from
	 * the near face (at most halfway), so on a box wider than the shoulders the hands wrap its near corners.
	 */
	bool GetTopSideGripWorldTransforms(float TopInset, float NearInset, double MaxWorldZ, FTransform& LeftGrip, FTransform& RightGrip) const;
	/** Server: a player just threw this box; for ThrownHitWindow seconds it knocks over anyone else it hits. */
	void MarkThrownBy(AWeirdPackageCharacter* Thrower, const FVector& Direction);

	/**
	 * Carrier's own client: while it carries this box it moves its copy itself (gravity off, driven to its hold
	 * point exactly like the server does) and ignores the server's position updates unless they differ by more than
	 * LocalCarryMaxError. The server stays authoritative; this only removes the stutter of network-rate updates (and
	 * the sag of a client copy that still had gravity on) on the carrier's screen.
	 */
	void BeginLocalCarryPrediction();
	void EndLocalCarryPrediction();
	bool IsLocalCarryPredicted() const { return bLocalCarryPrediction; }

	/** Client pushing a hand cart: this box rides on its own copy of the cart, so the late server positions are left out. */
	void SetLocalCartRide(bool bRiding);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "1.0"))
	float LocalCarryMaxError = 50.0f;

	/** Same for a box on a pushed cart: larger, the cart runs ahead of the server by the whole round trip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Carry", meta = (ClampMin = "1.0"))
	float LocalCartRideMaxError = 160.0f;

	/** True when this box (medium / large) is hugged low with the hands on its sides near the bottom. */
	UFUNCTION(BlueprintPure, Category = "Package|Carry")
	bool UsesLowSideGrip() const;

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
	 * The blow that breaks a package of each grade (EPackageFragility), in cm/s: impulse divided by the package's mass,
	 * so a big box breaks as easily as a small one. Measured 2026-12-30: letting go of a box lands at up to about 600,
	 * a plain throw at 540-610, slamming it down or throwing it high at 700-850.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Damage", meta = (ClampMin = "1.0"))
	float NormalBreakSpeed = 800.0f;

	/** Must stay above what letting go of a box does, or a fragile one could not be delivered at all. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Damage", meta = (ClampMin = "1.0"))
	float FragileBreakSpeed = 650.0f;

	/**
	 * Fragile packages just thrown by a player break at this instead, unless cushioned. Low, so that every throw does it:
	 * a box that lands on an edge and rolls takes no single blow above 190-270. Resting contact stays under 20.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Damage", meta = (ClampMin = "1.0"))
	float FragileThrownBreakSpeed = 150.0f;

	/** How long after the throw FragileThrownBreakSpeed counts, unless someone picks the package up before. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Package|Damage", meta = (ClampMin = "0.0"))
	float FragileThrownWindow = 3.0f;

	/** The blow in cm/s that breaks this package when put down, dropped or bumped (not thrown). */
	UFUNCTION(BlueprintPure, Category = "Package|Damage")
	float GetBreakSpeed() const;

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
	bool bShowImpactDebug = false;

	// DEBUG: Duration of each collision message on screen.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Package", meta = (ClampMin = "0.1"))
	float ImpactDebugDisplayDuration = 1.5f;

	/** Temporary on-screen messages for package-rule state transitions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug|Package")
	bool bShowRuleStateDebug = false;

	/**
	 * Seeing a weird package act up (2026-12-02): the player on this machine learns its kind (TV briefing, journal)
	 * when they hold it, or it is this close, in front of them and not behind a wall. Checked when it happens and
	 * again every half second for WitnessLingerSeconds (someone who turns round to look still sees it).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Witness", meta = (ClampMin = "0.0"))
	float WitnessDistance = 1500.0f;

	/** Half of the view cone, in degrees. */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Witness", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float WitnessViewAngle = 60.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Package|Witness", meta = (ClampMin = "0.0"))
	float WitnessLingerSeconds = 8.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Damage")
	float LastImpactStrength = 0.0f;

	/** Last mass-normalized collision severity, in cm/s. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Damage")
	float LastImpactSpeed = 0.0f;

	/** True after DamageArmingDelay has elapsed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Package|Damage")
	bool bIsDamageArmed = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Damaged, Category = "Package|Damage")
	bool bIsDamaged = false;

	/** Which side of the box was up when it broke (0..5: +X -X +Y -Y +Z -Z). The torn lid of the broken look goes there. */
	UPROPERTY(ReplicatedUsing = OnRep_Damaged)
	uint8 BrokenTopSide = 4;

	/**
	 * Look of a damaged box (2026-12-31, 진우: burst lid, crumpled, tattered, nothing inside). Shown in place of PackageMesh,
	 * which keeps colliding as the whole box. Same size and pivot as the package's own mesh, open side +Z.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Damage")
	TObjectPtr<UStaticMesh> BrokenBoxMesh;

	/** The broken look while it sits in a truck shelf slot: flaps bent back in. The open ones came out through the truck's side. */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Damage")
	TObjectPtr<UStaticMesh> PressedBoxMesh;

	/** Wrapped in shop cushioning: impacts count at CushionImpactScale (damage and carbonated pressure). Kept across dispatch. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Cushioned, Category = "Package|Damage")
	bool bCushioned = false;

	/**
	 * Look of a cushioned box (2026-12-03, 진우 picked mockup B): foam guards on the eight corners and a strap round
	 * the middle, all made from one rounded pad mesh fitted to the box's bounds. Local presentation only.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion")
	TObjectPtr<UStaticMesh> CushionPadMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion")
	TObjectPtr<UMaterialInterface> CushionCornerMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion")
	TObjectPtr<UMaterialInterface> CushionStrapMaterial;

	/** Corner guard edge as a fraction of the box's shortest side (about 15 cm on a 51.2 cm box). */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion", meta = (ClampMin = "0.05", ClampMax = "0.5"))
	float CushionCornerFraction = 0.29f;

	/** How far the corner guards stand out past the box faces, cm at full size. */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion", meta = (ClampMin = "0.0"))
	float CushionCornerOutset = 1.4f;

	/** Strap height and thickness, cm (the pads grow and shrink with the box after they are made). */
	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion", meta = (ClampMin = "0.1"))
	float CushionStrapWidth = 5.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Package|Cushion", meta = (ClampMin = "0.1"))
	float CushionStrapThickness = 1.2f;

	/** Impact multiplier while cushioned (set from the cushioning item). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Package|Damage")
	float CushionImpactScale = 0.5f;

	/** Server: wraps the package (shop cushioning). False when it already is or cannot be. */
	bool ApplyCushion(float ImpactScale);

	/** True when shop tape can fix it: damaged, not exploded, lost or delivered. */
	UFUNCTION(BlueprintPure, Category = "Package|Damage")
	bool CanBeRepaired() const;

	/** Server: shop tape. Clears the damage, gives the damage rating penalty back and resets the timed rules. */
	bool RepairDamage();

	/** Auto test only (-WPShopShot): damages the package as a hard impact would. */
	void DebugForceDamage() { DamagePackage(0.0f); }

	/** Presentation hook on every machine after cushioning or tape. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Package|Damage", meta = (DisplayName = "On Shop Tool Applied"))
	void BP_OnShopToolApplied(bool bRepaired);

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
	UPROPERTY(ReplicatedUsing = OnRep_HoldingCharacter, VisibleAnywhere, BlueprintReadOnly, Category = "Package|Interaction")
	TObjectPtr<AWeirdPackageCharacter> HoldingCharacter;

	/** Clients mirror the carried physics state (no gravity, no stepping up) so the replicated box does not sag. */
	UFUNCTION()
	void OnRep_HoldingCharacter();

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

private:
	/** Server: who threw this box and when (-1: not in flight from a throw). */
	bool bLocalCarryPrediction = false;
	bool bLocalCarryHadGravity = true;
	bool bLocalCartRide = false;
	TWeakObjectPtr<AWeirdPackageCharacter> ThrownBy;
	float ThrownTime = -1.0f;
	/** When it was last thrown, for FragileThrownWindow. Unlike ThrownTime, hitting a player does not end it. */
	float FragileThrownTime = -1.0f;
	/** Horizontal throw direction: the victim flies this way (the box's own velocity at the hit has already bounced). */
	FVector ThrownDirection = FVector::ZeroVector;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnRep_ReplicatedMovement() override;
	virtual void OnRep_AttachmentReplication() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override;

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
	void NotifyCarbonatedPressureStateChanged(ECarbonatedPressureState PreviousState);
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
	void OnRep_Cushioned();

	/** Makes the corner guards and strap once bCushioned is set (not on a dedicated server). */
	void RefreshCushionVisual();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> CushionPads;

	/** The broken look, made the first time it is needed. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BrokenBox;

	UFUNCTION()
	void OnRep_SwallowedBy();

	UFUNCTION()
	void OnRep_StoredInTruck();

	UFUNCTION()
	void OnRep_PackageSize();

	UFUNCTION()
	void OnRep_ServerMeshScale();

	UFUNCTION()
	void OnRep_Damaged();

	/** Shows the whole or the broken box, whichever bIsDamaged says. Local presentation, safe to call at any time. */
	void RefreshDamageVisual();

	void StepCargoAnimation();
	FTimerHandle CargoAnimationTimerHandle;
	bool bCargoInsertAnimation = false;
	float CargoAnimationStartTime = 0.0f;
	FTransform CargoAnimationStart;
	FTransform CargoAnimationTarget;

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
	void OnRep_CarbonatedPressureState(ECarbonatedPressureState PreviousState);

	UFUNCTION()
	void OnRep_GlassFloorExposureProgress();

	/** Hardness: 0 set down, 1 dropped, 2 near or past the blow that damages it. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastImpactSound(uint8 Hardness, float VolumeScale);

	/** Larger boxes sound deeper. */
	float GetSoundPitch() const;
	float LastImpactSoundTime = -1.0f;
	uint8 LastImpactHardness = 0;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastCarbonatedDetonated();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPackageDamaged(float DamageSourceStrength);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastShopToolApplied(bool bRepaired);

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

	/** This machine's player may have seen the package act up (EPackageWitness bits). Every machine checks its own. */
	void NoteWitnessed(uint8 EventBits);
	void RecheckWitness();
	bool IsSeenByLocalPlayer(const AActor* Target) const;
	FTimerHandle WitnessTimerHandle;
	uint8 PendingWitnessBits = 0;
	int32 WitnessChecksLeft = 0;
};
