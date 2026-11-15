// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "GardenOrnamentHazard.generated.h"

class ADeliveryPackage;
class AGardenGnome;
class USceneComponent;

/**
 * Yard hazard: garden gnomes that only move while no player is looking at them. Unwatched, a gnome drags a
 * package left on the yard floor round to a corner beside the house, or else gathers in front of the door to
 * block the dropoff spot. Kicking a gnome sends it home. The hazard is the server-side brain; the gnomes are
 * separate replicated actors.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AGardenOrnamentHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	AGardenOrnamentHazard();
	virtual void Tick(float DeltaSeconds) override;

	/** Server. Called by a gnome a player kicked: it flies away from the kicker and stands up where it lands. */
	void KickGnome(AGardenGnome* Gnome, AActor* Kicker);

	/** Gnome actor origin height above the ground (its body is a centred cylinder). */
	static constexpr float GnomeOriginHeight = 20.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament")
	TSubclassOf<AGardenGnome> GnomeClass;

	/** Starting spots on the lawn, yard-local: X from the house front wall toward the road, Y along it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament")
	TArray<FVector2D> GnomeHomes = {FVector2D(450.0f, 380.0f), FVector2D(650.0f, -420.0f), FVector2D(300.0f, 700.0f)};

	/** How many of GnomeHomes get a gnome, per hazard level (hand-placed hazards use them all). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament|Level")
	FYardHazardLevelValue GnomeCountByLevel = FYardHazardLevelValue(1.0f, 2.0f, 3.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float MoveSpeed = 120.0f;

	/** MoveSpeed per hazard level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament|Level")
	FYardHazardLevelValue MoveSpeedByLevel = FYardHazardLevelValue(90.0f, 120.0f, 160.0f);

	/** Gnomes spawned this round (set from GnomeCountByLevel). */
	int32 GnomeCount = MAX_int32;

	/** Players this close can freeze a gnome by looking at it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float WatchDistance = 2500.0f;

	/**
	 * A gnome counts as seen when any part of it (feet, middle, hat) is inside a player's camera frustum and no wall
	 * is in between. The frustum uses the camera manager's horizontal FOV and this aspect ratio, grown by the margin.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "1.0"))
	float AssumedAspectRatio = 16.0f / 9.0f;

	/** Used when the camera manager reports no FOV. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "10.0", ClampMax = "170.0"))
	float FallbackHorizontalFOV = 90.0f;

	/** Extra degrees around the screen edges, so a gnome at the very edge of the screen also freezes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float ViewMarginDegrees = 6.0f;

	/** The gnomes stay put until a player first comes this close to the gate (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float ActivationDistance = 1500.0f;

	/** Kick launch: speed away from the kicker and upward speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float KickSpeed = 750.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float KickUpSpeed = 450.0f;

	/** A kicked gnome stands up once it has rested this long, or after KickMaxAirTime regardless. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float KickRestTime = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.5"))
	float KickMaxAirTime = 5.0f;

	/** True once a player has come near; the gnomes only act after this. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament")
	bool bActivated = false;

	/** A package slower than this (cm/s) on the yard floor is fair game. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament", meta = (ClampMin = "0.0"))
	float RestingSpeed = 50.0f;

	/** Where dragged packages end up, yard-local from the house front wall (negative X is beside the house). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament")
	FVector2D StashPoint = FVector2D(-400.0f, 880.0f);

	/** Where idle gnomes gather to block the door, yard-local from the house front wall. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Garden Ornament")
	FVector2D BlockPoint = FVector2D(130.0f, 0.0f);

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FGnomeState
	{
		TWeakObjectPtr<AGardenGnome> Gnome;
		FVector Home = FVector::ZeroVector;
		TWeakObjectPtr<ADeliveryPackage> TargetPackage;
		bool bDragging = false;
		float KnockedTime = 0.0f;
		float KnockedRestTime = 0.0f;
	};

	void UpdateActivation();
	/** Server: stands a kicked gnome back up once it has settled; true while it is still knocked. */
	bool UpdateKnocked(FGnomeState& State, float DeltaSeconds);

	void UpdateGnome(FGnomeState& State, int32 GnomeIndex, float DeltaSeconds);
	ADeliveryPackage* FindLoosePackage(const AGardenGnome* Gnome) const;
	bool IsWatched(const AGardenGnome* Gnome) const;
	/** Moves the gnome toward Target on the ground; true once it is there. */
	bool StepToward(AGardenGnome* Gnome, const FVector& Target, float DeltaSeconds) const;
	/** Next point on the way to Target, going round the house front corner when the straight line would cross it. */
	FVector RouteTo(const FVector& From, const FVector& Target) const;
	FVector YardPoint(const FVector2D& FromHouseFront) const;
	bool IsNearStash(const FVector& WorldLocation) const;
	void DragPackage(AGardenGnome* Gnome, ADeliveryPackage* Package) const;

	TArray<FGnomeState> Gnomes;
};
