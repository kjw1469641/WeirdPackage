// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "YardHazard.h"
#include "HedgeMazeHazard.generated.h"

class UInstancedStaticMeshComponent;
class USceneComponent;

/**
 * Yard hazard: a hedge maze fills the front yard between the porch and the fence. The entrance is at the gate,
 * the exit at the porch, and the maze is a perfect maze (exactly one route) generated from a seed made of the
 * round's neighbourhood seed and the house index, so it is new every round and the same for every player.
 * Only the seed replicates; every machine builds the same hedges (with collision) locally. Hedges are taller
 * than eye level but low enough to throw a package over. The generator leaves out the footpath for this yard
 * and never puts a garden ornament or guard dog in the same yard.
 * The solid part is a row of invisible boxes (Hedges); what shows is an overgrown hedge of real leaves (HedgeLooks).
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AHedgeMazeHazard : public AYardHazard
{
	GENERATED_BODY()

public:
	AHedgeMazeHazard();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard")
	TObjectPtr<USceneComponent> HazardRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze")
	TObjectPtr<UInstancedStaticMeshComponent> Hedges;

	/** Leafy pieces about a metre long, one component per variant. No collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> HedgeLooks;

	/** Cells from the porch to the fence (X) and along the fence (Y). Columns should be odd so one sits on the gate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze", meta = (ClampMin = "1", ClampMax = "12"))
	int32 Rows = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze", meta = (ClampMin = "1", ClampMax = "31"))
	int32 Columns = 11;

	/** Columns per hazard level: fewer columns are wider and easier. Keep them odd (entrance and exit sit in the middle). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze|Level")
	FYardHazardLevelValue ColumnsByLevel = FYardHazardLevelValue(7.0f, 9.0f, 11.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze", meta = (ClampMin = "50.0"))
	float HedgeHeight = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze", meta = (ClampMin = "10.0"))
	float HedgeThickness = 50.0f;

	/** Maze back edge from the house front wall. Must match the generator's porch depth (NeighborhoodGenerator.cpp). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze", meta = (ClampMin = "0.0"))
	float PorchDepth = 200.0f;

	/** Must match the generator's fence thickness. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze", meta = (ClampMin = "0.0"))
	float FenceThickness = 15.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MazeSeed, Category = "Yard Hazard|Hedge Maze")
	int32 MazeSeed = 0;

	/** Cells on the one route from the gate to the porch (0 until built). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Yard Hazard|Hedge Maze")
	int32 SolutionLength = 0;

protected:
	virtual void BeginPlay() override;
	virtual void ApplyHazardLevel(int32 Level) override;

	UFUNCTION()
	void OnRep_MazeSeed();

	/** Runs on every machine once the hedges exist. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yard Hazard|Hedge Maze", meta = (DisplayName = "On Maze Built"))
	void BP_OnMazeBuilt();

private:
	/** Cell link bits. */
	enum : uint8
	{
		LinkFront = 1 << 0, // +X, toward the fence
		LinkBack = 1 << 1,  // -X, toward the house
		LinkLeft = 1 << 2,  // +Y
		LinkRight = 1 << 3, // -Y
	};

	void BuildMaze();
	/** Carves a perfect maze into Links (Rows x Columns, row 0 at the porch) with a depth-first backtracker. */
	void CarveMaze(FRandomStream& Random, TArray<uint8>& Links) const;
	int32 CountSolutionCells(const TArray<uint8>& Links) const;

	bool bMazeBuilt = false;
};
