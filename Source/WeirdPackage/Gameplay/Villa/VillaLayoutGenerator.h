// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VillaLayoutGenerator.generated.h"

class ADeliveryDropoffZone;
class AVillaModule;
class USceneComponent;
class UVillaGenerationDefinition;

/** One numbered unit door inside a placed module. */
USTRUCT(BlueprintType)
struct FVillaDoorAssignment
{
	GENERATED_BODY()

	/** Index into the module's DoorSlots. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 DoorSlotIndex = INDEX_NONE;

	/** Order address; None for a decoy door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FName DeliveryAddressId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FText DisplayAddress;

	/** Unit number on the door plate (207); 0 when the label did not come from a generated unit number. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 UnitNumber = 0;
};

USTRUCT(BlueprintType)
struct FVillaModulePlacement
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TSubclassOf<AVillaModule> ModuleClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FTransform RelativeTransform = FTransform::Identity;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FName ModuleId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 FloorIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FName DeliveryAddressId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	FText DisplayAddress;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 ParentModuleIndex = INDEX_NONE;

	/** Exact connector on the parent that owns this placement. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 ParentExitConnectorIndex = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	int32 Depth = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	bool bAnomaly = false;

	/** Exit sockets that are connected to child modules. Every other exit stays blocked by its owning module. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TArray<int32> OpenExitConnectorIndices;

	/** True for the guaranteed route grown before optional branches. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	bool bMainPath = false;

	/** Unit doors shown in this module. DeliveryAddressId/DisplayAddress above mirror the first one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa|Generated")
	TArray<FVillaDoorAssignment> Doors;
};

/**
 * Server-authoritative, seed-based villa layout generator.
 *
 * Only the compact placement plan is replicated. Each machine reconstructs
 * non-replicated static module actors locally, while delivery zones are spawned
 * by the server as replicated gameplay actors.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AVillaLayoutGenerator : public AActor
{
	GENERATED_BODY()

public:
	AVillaLayoutGenerator();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Villa")
	TObjectPtr<USceneComponent> GeneratorRoot;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa|Rules")
	TObjectPtr<UVillaGenerationDefinition> GenerationDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villa|Delivery")
	TSubclassOf<ADeliveryDropoffZone> DropoffZoneClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation")
	bool bGenerateOnBeginPlay = true;

	/** True: seed from the round's world seed (UWeirdPackageGameInstance), so a round always rebuilds the same villa. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation")
	bool bUseRandomSeed = true;

	/** Extra seeds tried with the definition's own sizes when the round's layout cannot be built. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Villa|Generation", meta = (ClampMin = "0", ClampMax = "20"))
	int32 FallbackSeedCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Villa|Generation")
	int32 GenerationSeed = 1337;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_GeneratedLayout, Category = "Villa|Generated")
	TArray<FVillaModulePlacement> GeneratedLayout;

	/** Generates a new plan. This has an effect only on the authoritative server. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Villa|Generation")
	bool GenerateVillaLayout(int32 RequestedSeed);

	UFUNCTION(BlueprintCallable, Category = "Villa|Generation")
	void RebuildGeneratedActors();

	UFUNCTION(BlueprintCallable, Category = "Villa|Generation")
	void ClearGeneratedActors();

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa|Generation", meta = (DisplayName = "On Villa Layout Generated"))
	void BP_OnVillaLayoutGenerated(int32 Seed, int32 ModuleCount);

	UFUNCTION(BlueprintImplementableEvent, Category = "Villa|Generation", meta = (DisplayName = "On Villa Generation Failed"))
	void BP_OnVillaGenerationFailed(const FString& Reason);

protected:
	UFUNCTION()
	void OnRep_GeneratedLayout();

private:
	/** GenerationDefinition without the addresses that are neighbourhood houses this round. */
	UVillaGenerationDefinition* MakeBaseDefinition();
	/** BaseDefinition with the current round's world band applied, or BaseDefinition itself. */
	UVillaGenerationDefinition* MakeRoundDefinition(UVillaGenerationDefinition* BaseDefinition);
	bool TryGenerateWithActiveDefinition(FString& OutFailureReason);
	bool BuildLayoutPlan(FRandomStream& RandomStream, FString& OutFailureReason);
	bool ValidateLayout(FString& OutFailureReason) const;
	bool AssignDeliveryAddresses(FRandomStream& RandomStream, FString& OutFailureReason);
	void SpawnDeliveryZones();
	void ReportGenerationFailure(const FString& Reason);

	/** Definition used by the generation in progress (round-scaled copy or GenerationDefinition). */
	UPROPERTY(Transient)
	TObjectPtr<UVillaGenerationDefinition> ActiveDefinition;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVillaModule>> SpawnedModules;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADeliveryDropoffZone>> SpawnedDropoffZones;
};
