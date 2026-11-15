// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/Core/Data/DeliveryWorldBand.h"
#include "YardHazard.generated.h"

class ANeighborhoodGenerator;
class APlayerController;
class AWeirdPackageCharacter;

/**
 * Base for hazards the neighbourhood generator places in a house's yard (guard dog, mimic parcel box, ...).
 * The generator spawns it deferred, calls ConfigureForYard, then finishes spawning, so BeginPlay already
 * knows its yard. A hazard placed by hand in a map has no yard (HasYard() false) and keeps its own behaviour.
 */
UCLASS(Abstract, Blueprintable)
class WEIRDPACKAGE_API AYardHazard : public AActor
{
	GENERATED_BODY()

public:
	AYardHazard();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server, before FinishSpawning. YardFrame: world frame at the lot centre, X toward the road. */
	void ConfigureForYard(ANeighborhoodGenerator* InGenerator, EYardHazardType InHazardType, int32 InHouseIndex,
		const FTransform& InYardFrame, float InYardHalfSize, float InHouseFrontOffset, int32 InHouseNumber, FName InDeliveryAddressId,
		int32 InHazardLevel);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	TObjectPtr<ANeighborhoodGenerator> Generator;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	EYardHazardType HazardType = EYardHazardType::GuardDog;

	/** Index into ANeighborhoodGenerator::Houses, or INDEX_NONE when placed by hand. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	int32 HouseIndex = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	FTransform YardFrame;

	/** Half size of the fenced yard square. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	float YardHalfSize = 0.0f;

	/** Front wall of the house, measured from the lot centre toward the road. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	float HouseFrontOffset = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	int32 HouseNumber = 0;

	/** None for a decoy house. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	FName DeliveryAddressId;

	/** Strength 1-3 from the round's world band. Hand-placed hazards (no yard) keep their own values. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Yard Hazard")
	int32 HazardLevel = 1;

	UFUNCTION(BlueprintPure, Category = "Yard Hazard")
	bool HasYard() const { return HouseIndex != INDEX_NONE; }

	/** True when the location is inside this hazard's fenced yard (grown by Margin). False without a yard. */
	UFUNCTION(BlueprintPure, Category = "Yard Hazard")
	bool IsInsideYard(const FVector& WorldLocation, float Margin = 0.0f) const;

	/** Yard-local point (X toward the road, Y along it, Z up from the ground) to world space. */
	UFUNCTION(BlueprintPure, Category = "Yard Hazard")
	FVector YardToWorld(const FVector& YardLocation) const;

	/**
	 * Server: where a player is looking from. The local player uses its real camera; for a remote player the server's
	 * camera manager is not kept up to date, so this uses the pawn's eyes and control rotation, and FallbackFOV.
	 * Returns false without a pawn.
	 */
	static bool GetPlayerView(const APlayerController* PlayerController, float FallbackFOV,
		FVector& OutLocation, FRotator& OutRotation, float& OutHorizontalFOV);

	/** Yard hazards stay relevant across the whole neighbourhood (it is wider than the default cull distance). */
	static constexpr float HazardNetCullDistance = 50000.0f;

	/**
	 * Server: hurts a player, makes them drop whatever package they carry, and launches them (zero velocity = no
	 * launch). Used by the hazards that threaten players directly. Ignores downed players.
	 */
	void HitPlayer(AWeirdPackageCharacter* Character, float Damage, const FVector& LaunchVelocity);

	/** Server: the package this character is carrying, if any. */
	static class ADeliveryPackage* FindHeldPackage(const AWeirdPackageCharacter* Character);

protected:
	virtual void BeginPlay() override;

	/**
	 * Every machine, at the start of AYardHazard::BeginPlay (generator-placed hazards only): copy this level's
	 * values from the *ByLevel properties into the working ones. Subclasses read them after Super::BeginPlay.
	 */
	virtual void ApplyHazardLevel(int32 Level) {}

	/** Runs on every machine at BeginPlay once the yard is known (generator-placed hazards only). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard", meta = (DisplayName = "On Yard Hazard Placed"))
	void BP_OnYardHazardPlaced();
};
