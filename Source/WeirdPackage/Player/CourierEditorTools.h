// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CourierEditorTools.generated.h"

class UMaterial;
class UPhysicsAsset;
class USkeletalMesh;

/** Editor-only helpers called from Content/Python scripts. Do nothing in a cooked game. */
UCLASS()
class WEIRDPACKAGE_API UCourierEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Fits a ragdoll physics asset (capsules per bone, limited constraints) to Mesh, replacing the bodies of an
	 * existing one at AssetPath or creating it there, and assigns it to the mesh. MinBoneSize is in the bone's own
	 * units: the CourierA1 rig is authored in metres, so the editor default of 20 keeps only two bodies.
	 * Returns the asset; the caller saves it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Courier|Editor")
	static UPhysicsAsset* CreateRagdollPhysicsAsset(USkeletalMesh* Mesh, const FString& AssetPath, float MinBoneSize);

	/**
	 * Makes Material masked and shows only the arms: OpacityMask = 1 where the vertex's pre-skinned (reference pose)
	 * position is at least MinSide out from the middle and between MinZ and MaxZ. The CourierA1 reference pose is a
	 * T-pose, so that is the arms. Recompiles; the caller saves.
	 */
	UFUNCTION(BlueprintCallable, Category = "Courier|Editor")
	static bool AddFirstPersonArmMask(UMaterial* Material, float MinSide, float MinZ, float MaxZ);
};
