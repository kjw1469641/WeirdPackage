// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Core/Data/DeliveryWorldBand.h"
#include "VillaCorridorHazards.generated.h"

class ADeliveryPackage;
class APackageEnvironmentVolume;
class AVillaLayoutGenerator;
class AVillaModule;
class AWeirdPackageCharacter;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPostProcessComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** One hazard in a corridor. Stretches run along the module's X axis (entry at 0). */
USTRUCT(BlueprintType)
struct FVillaHazardEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Villa Hazard")
	EVillaHazardType Type = EVillaHazardType::Blackout;

	/** Start of the stretch along the corridor (module-local X). Unused by Blackout. */
	UPROPERTY(BlueprintReadOnly, Category = "Villa Hazard")
	float StartX = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Villa Hazard")
	float Length = 0.0f;

	/** CollapsedFloor: centre of the plank across the hole (module-local Y) and its width. */
	UPROPERTY(BlueprintReadOnly, Category = "Villa Hazard")
	float PlankY = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Villa Hazard")
	float PlankWidth = 30.0f;

	/** FloorTrap: the cracked floor has given way. */
	UPROPERTY(BlueprintReadOnly, Category = "Villa Hazard")
	bool bCollapsed = false;

	bool HasOpenHole() const
	{
		return Type == EVillaHazardType::CollapsedFloor || (Type == EVillaHazardType::FloorTrap && bCollapsed);
	}
};

/**
 * Every hazard stacked in one villa corridor: blackout, slippery floor, floor trap (cracked stretch that collapses
 * into a jumpable hole) and collapsed floor (hole too wide to jump, one plank across). The server spawns one per
 * corridor; each machine reshapes its own local copy of the module (lights, floor pieces) once that module exists.
 * Falling through a hole drops the player (and their package) onto a random spot one floor down with heavy damage;
 * from the ground floor the fall is fatal and the package is lost.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AVillaCorridorHazards : public AActor
{
	GENERATED_BODY()

public:
	AVillaCorridorHazards();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, before FinishSpawning. */
	void Configure(AVillaLayoutGenerator* InGenerator, int32 InPlacementIndex, int32 InLevelIndex, int32 InHazardLevel,
		const TArray<FVillaHazardEntry>& InEntries);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Villa Hazard")
	TObjectPtr<AVillaLayoutGenerator> Generator;

	/** Index into the generator's GeneratedLayout. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Villa Hazard")
	int32 PlacementIndex = INDEX_NONE;

	/** Height of the corridor in half floors (FVillaModulePlacement::LevelIndex). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Villa Hazard")
	int32 LevelIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Villa Hazard")
	int32 HazardLevel = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Entries, Category = "Villa Hazard")
	TArray<FVillaHazardEntry> Entries;

	/** Players sliding out of control after slipping. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Stunned, Category = "Villa Hazard")
	TArray<TObjectPtr<AWeirdPackageCharacter>> StunnedCharacters;

	// --- Tuning (per hazard level where it says so) ---

	/**
	 * Slippery: horizontal speed that makes a player slip (walk 300, sprint 500): from level 1 sprinting slips, at
	 * level 3 walking does too. Was 680/600/480, above the sprint speed, so only jump landings slipped (진우, 2026-11-19).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor|Level")
	FYardHazardLevelValue SlipSpeedByLevel = FYardHazardLevelValue(430.0f, 380.0f, 270.0f);

	/** Seconds of sliding out of control after a slip (barely any steering, almost no friction). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor|Level")
	FYardHazardLevelValue SlipStunByLevel = FYardHazardLevelValue(1.0f, 1.4f, 1.8f);

	/** A slip throws the player on in the direction they were going at this multiple of their speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor", meta = (ClampMin = "0.0"))
	float SlipSlideBoost = 1.15f;

	/** While sliding: ground friction and acceleration (how much the player can still steer). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor", meta = (ClampMin = "0.0"))
	float SlideGroundFriction = 0.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor", meta = (ClampMin = "0.0"))
	float SlideAcceleration = 120.0f;

	/** Old lighting only (-WPVillaLightsOld): exposure bias inside the dead corridor. Now its lamps simply go out. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Blackout")
	float BlackoutExposureBias = -1.5f;

	/**
	 * Blackout: the corridor is filled with darkness (진우 2026-12-23: from outside a black mouth whose far end cannot be
	 * seen, inside nothing but a short flashlight beam). What the player sees through this much darkness (cm) is still
	 * clear; from BlackoutDarkDistance on it is pitch black. "-WPDarkClear= -WPDarkFar=" override both for tests.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Blackout", meta = (ClampMin = "0.0"))
	float BlackoutClearDistance = 120.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Blackout", meta = (ClampMin = "50.0"))
	float BlackoutDarkDistance = 450.0f;

	/**
	 * Next door's lamps shine in and die away over the first metres, so there is no line where the darkness begins
	 * (진우 2026-12-23). Bounced light is stopped this far (cm) in from each end, past the lamps' own reach; at most
	 * the middle of the corridor. 0 = not stopped. "-WPDarkCurtain=" overrides it for tests.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Blackout", meta = (ClampMin = "0.0"))
	float BlackoutBounceStopDepth = 300.0f;

	/** M_VillaDarkness (configure_villa_darkness_material.py), on a cube stretched over the corridor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Blackout")
	TObjectPtr<UMaterialInterface> BlackoutDarknessMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor|Level")
	FYardHazardLevelValue SlipDamageByLevel = FYardHazardLevelValue(5.0f, 8.0f, 10.0f);

	/** Falling through to the floor below: arrive this high above it (less under a low ceiling), already limp. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Collapsed Floor", meta = (ClampMin = "100.0"))
	float VillaFallArrivalHeight = 230.0f;

	/** Downward speed (cm/s) of the limp body when it appears in the room below. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Collapsed Floor", meta = (ClampMin = "0.0"))
	float VillaFallRagdollSpeed = 450.0f;

	/** Landing from a fall faster than this (cm/s, downward) on the wet stretch also slips. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor", meta = (ClampMin = "0.0"))
	float SlipLandingSpeed = 250.0f;

	/** Floor trap: seconds someone must stand on the cracks before they give way. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Floor Trap|Level")
	FYardHazardLevelValue CollapseDelayByLevel = FYardHazardLevelValue(1.2f, 0.8f, 0.5f);

	/** Floor trap: how far the broken slab leans in under the carpet (1 = 30 cm at the crack) and how worn the carpet is there. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Floor Trap|Level")
	FYardHazardLevelValue CrackDepthByLevel = FYardHazardLevelValue(1.0f, 0.82f, 0.62f);

	/** Floor trap: how wide the carpet has torn over the crack, 1 = about 15 cm, 0 = not torn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Floor Trap|Level")
	FYardHazardLevelValue CrackOpenByLevel = FYardHazardLevelValue(1.0f, 0.55f, 0.0f);

	/** Slippery: how plain the wet carpet and its puddles are, 1 = obvious. The stain on the ceiling is there at every level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Slippery Floor|Level")
	FYardHazardLevelValue WetShownByLevel = FYardHazardLevelValue(1.0f, 0.65f, 0.35f);

	/** Damage for falling one floor through a hole. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Fall|Level")
	FYardHazardLevelValue FallDamageByLevel = FYardHazardLevelValue(40.0f, 50.0f, 60.0f);

	/** A package that falls through lands with a random downward speed in this range (it may or may not break). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Fall")
	FVector2D PackageFallSpeedRange = FVector2D(200.0f, 900.0f);

	// Looks (진우 picked them 2026-12-27; SourceArt/hazard_props/build_villa_floors.py, configure_villa_floor_assets.py).
	// Every mesh is made for a 600 cm wide corridor and starts at X = 0.

	/** Carpet over a broken slab, 340 cm long. Players walk on its own triangles. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> FloorCrackMesh;

	/** Seen through the torn carpet: the same mesh a little lower. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UMaterialInterface> CrackSlabMaterial;

	/** Broken end of the floor at a hole (hole toward +X), with its own last 36 cm of floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> HoleEdgeMesh;

	/** Strip of floor left on the wall along a hole, 900 cm long, wall at Y = 0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> HoleLedgeMesh;

	/** Sides and bottom of a hole, sinking into black, 900 cm long. Nothing collides with it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> HolePitMesh;

	/** Three lapped boards, 900 x 34 cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> HoleBridgeMesh;

	/** Soaked carpet with puddles, 300 cm long plus 24 cm of ragged edge at both ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> FloorWetMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> CeilingStainMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UStaticMesh> WetFloorSignMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Villa Hazard|Look")
	TObjectPtr<UMaterialInterface> DropMaterial;

	bool HasOpenHoleAt(float LocalX) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_Entries();

	UFUNCTION()
	void OnRep_Stunned();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastCreak(int32 EntryIndex);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastFloorCollapsed(int32 EntryIndex);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSlip(FVector Location);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFall(FVector FromLocation, FVector ToLocation);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa Hazard", meta = (DisplayName = "On Floor Creak"))
	void BP_OnFloorCreak(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa Hazard", meta = (DisplayName = "On Floor Collapsed"))
	void BP_OnFloorCollapsed(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa Hazard", meta = (DisplayName = "On Slip"))
	void BP_OnSlip(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa Hazard", meta = (DisplayName = "On Fall"))
	void BP_OnFall(FVector FromLocation, FVector ToLocation);

private:
	/** Every machine: (re)shape the local module once it exists or was rebuilt. */
	void ApplyToModule();
	void BuildFloor(AVillaModule* Module);
	void ClearPieces();
	UStaticMeshComponent* AddPiece(const FVector& Center, const FVector& Size, const FLinearColor* Color, UMaterialInterface* Material,
		bool bCollide, const FRotator& Rotation = FRotator::ZeroRotator);
	UStaticMeshComponent* AddMesh(UStaticMesh* Mesh, const FVector& Location, float Yaw, const FVector& Scale, bool bCollide);
	/** One copy of a 600 cm wide mesh per 600 cm of corridor, every other one mirrored so that their sides meet. */
	TArray<UStaticMeshComponent*> AddAcross(UStaticMesh* Mesh, const FVector& Location, float Yaw, float LengthScale, float HeightScale, bool bCollide);
	void BuildCrackedFloor(const AVillaModule* Module, int32 EntryIndex);
	void BuildHole(const FVillaHazardEntry& Entry, UMaterialInterface* FloorMaterial);
	void AddPit(const FVillaHazardEntry& Entry);
	void BuildWetFloor(const AVillaModule* Module, const FVillaHazardEntry& Entry);
	void UpdateLeaks(float DeltaSeconds);
	/** Between the walls' inner faces. */
	float GetInnerWidth() const { return ModuleWidth - FloorThickness * 2.0f; }
	void ApplyStunMovement();

	void UpdateFloorTraps(float DeltaSeconds);
	void UpdateSlippery();
	void UpdateFalls();
	void UpdateStuns();
	void Slip(AWeirdPackageCharacter* Character);
	void FallThrough(AWeirdPackageCharacter* Character);
	void FallThrough(ADeliveryPackage* Package);
	/** Where something one floor down lands; false on the ground floor. */
	bool FindLandingPoint(FVector& OutLocation) const;

	bool IsInStretch(const FVillaHazardEntry& Entry, const FVector& LocalLocation) const;
	FVector ToLocal(const FVector& WorldLocation) const { return GetActorTransform().InverseTransformPosition(WorldLocation); }

	TWeakObjectPtr<AVillaModule> AppliedModule;
	float ModuleLength = 600.0f;
	float ModuleWidth = 600.0f;
	float FloorThickness = 20.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;

	/** Per FloorTrap entry: the cracked floor (anything else that trembles with it is attached). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TrapSlabs;

	UPROPERTY(Transient)
	TObjectPtr<APackageEnvironmentVolume> DarkVolume;

	/** Local: the darkness cube, and unseen black sheets inside it that stop bounced light from next door. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DarknessPieces;

	void BuildDarkness(const AVillaModule* Module);

	/** Local: the dark corridor's hum, and the odd far-off noise while this machine's player is inside. */
	void StartDarkSounds();
	void UpdateDarkSounds(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> DarkAmbience;
	float DistantSoundIn = -1.0f;
	float ModuleHeight = 300.0f;

	/** Local: bounds and post process that keep the blackout dark (neighbouring lights cast no shadows). */
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> DarkBounds;

	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> DarkPostProcess;

	// Server state.
	TMap<int32, float> TrapStandTimes;
	TSet<int32> CreakedTraps;
	TMap<TWeakObjectPtr<AWeirdPackageCharacter>, float> StunEndTimes;
	TSet<TWeakObjectPtr<AWeirdPackageCharacter>> AirborneOverWet;
	TMap<TWeakObjectPtr<AWeirdPackageCharacter>, float> SlipImmuneUntil;

	/** Movement settings of sliding players, restored when the slide ends (every machine). */
	struct FSavedMovement
	{
		float GroundFriction = 8.0f;
		float BrakingDecelerationWalking = 2048.0f;
		float BrakingFrictionFactor = 2.0f;
		float MaxAcceleration = 2048.0f;
	};
	TMap<TWeakObjectPtr<AWeirdPackageCharacter>, FSavedMovement> SlidingCharacters;

	// Local look.
	TMap<int32, float> ShakeTimeLeft;

	/** Water dripping from a ceiling stain into the puddle below it. */
	struct FLeak
	{
		TWeakObjectPtr<UStaticMeshComponent> Drop;
		TWeakObjectPtr<UMaterialInstanceDynamic> Puddle;
		FName RingParameter;
		/** Where it lands, in the puddle mesh's own cm. */
		FVector2D MeshPoint = FVector2D::ZeroVector;
		FVector From = FVector::ZeroVector;
		float FallTime = 0.0f;
		float Wait = 1.0f;
		/** Seconds since the last drop landed. */
		float RingAge = 9.0f;
		bool bFalling = false;
	};
	TArray<FLeak> Leaks;
};
