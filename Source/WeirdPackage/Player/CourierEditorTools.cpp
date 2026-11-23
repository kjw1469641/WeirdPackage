// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierEditorTools.h"

#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"

#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPreSkinnedPosition.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "PhysicsAssetUtils.h"
#include "UObject/Package.h"
#endif

UPhysicsAsset* UCourierEditorTools::CreateRagdollPhysicsAsset(USkeletalMesh* Mesh, const FString& AssetPath, float MinBoneSize)
{
#if WITH_EDITOR
	if (!Mesh || AssetPath.IsEmpty())
	{
		return nullptr;
	}
	const FString PackageName = FPackageName::ObjectPathToPackageName(AssetPath);
	const FString ObjectName = FPackageName::GetLongPackageAssetName(PackageName);
	UPackage* Package = CreatePackage(*PackageName);
	UPhysicsAsset* PhysicsAsset = FindObject<UPhysicsAsset>(Package, *ObjectName);
	const bool bNew = PhysicsAsset == nullptr;
	if (bNew)
	{
		PhysicsAsset = NewObject<UPhysicsAsset>(Package, *ObjectName, RF_Public | RF_Standalone);
	}

	FPhysAssetCreateParams Params;
	Params.MinBoneSize = MinBoneSize;
	Params.GeomType = EFG_Sphyl;
	Params.VertWeight = EVW_DominantWeight;
	Params.bAutoOrientToBone = true;
	Params.bCreateConstraints = true;
	Params.bWalkPastSmall = true;
	Params.bBodyForAll = false;
	Params.bDisableCollisionsByDefault = true;
	Params.AngularConstraintMode = ACM_Limited;

	FText Error;
	if (!FPhysicsAssetUtils::CreateFromSkeletalMesh(PhysicsAsset, Mesh, Params, Error, true, false))
	{
		UE_LOG(LogTemp, Error, TEXT("[CourierPhys] CreateFromSkeletalMesh failed: %s"), *Error.ToString());
		return nullptr;
	}
	if (bNew)
	{
		FAssetRegistryModule::AssetCreated(PhysicsAsset);
	}
	PhysicsAsset->MarkPackageDirty();
	Mesh->MarkPackageDirty();
	return PhysicsAsset;
#else
	return nullptr;
#endif
}

bool UCourierEditorTools::AddFirstPersonArmMask(UMaterial* Material, float MinSide, float MinZ, float MaxZ)
{
#if WITH_EDITOR
	if (!Material)
	{
		return false;
	}
	Material->PreEditChange(nullptr);
	// Pre-skinned position exists only in the vertex shader: the mask is computed per vertex and interpolated.
	UMaterialExpressionPreSkinnedPosition* Position = NewObject<UMaterialExpressionPreSkinnedPosition>(Material);
	Position->MaterialExpressionEditorX = -600;
	Position->MaterialExpressionEditorY = 400;
	Material->GetExpressionCollection().AddExpression(Position);

	UMaterialExpressionCustom* Mask = NewObject<UMaterialExpressionCustom>(Material);
	Mask->MaterialExpressionEditorX = -350;
	Mask->MaterialExpressionEditorY = 400;
	Mask->Description = TEXT("FirstPersonArmMask");
	Mask->OutputType = CMOT_Float1;
	Mask->Code = FString::Printf(TEXT("return (abs(P.y) > %.1f && P.z > %.1f && P.z < %.1f) ? 1.0 : 0.0;"), MinSide, MinZ, MaxZ);
	Mask->Inputs.Reset();
	FCustomInput Input;
	Input.InputName = TEXT("P");
	Input.Input.Connect(0, Position);
	Mask->Inputs.Add(Input);
	Material->GetExpressionCollection().AddExpression(Mask);

	UMaterialExpressionVertexInterpolator* ToPixel = NewObject<UMaterialExpressionVertexInterpolator>(Material);
	ToPixel->MaterialExpressionEditorX = -150;
	ToPixel->MaterialExpressionEditorY = 400;
	ToPixel->Input.Connect(0, Mask);
	Material->GetExpressionCollection().AddExpression(ToPixel);

	Material->GetEditorOnlyData()->OpacityMask.Connect(0, ToPixel);
	Material->BlendMode = BLEND_Masked;
	Material->OpacityMaskClipValue = 0.5f;
	Material->PostEditChange();
	Material->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
