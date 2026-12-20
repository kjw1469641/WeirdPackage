// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierEditorTools.h"

#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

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

bool UCourierEditorTools::AddRagdollRootAnchor(UPhysicsAsset* PhysicsAsset, USkeletalMesh* Mesh, float RadiusInBoneUnits, float MassKg)
{
#if WITH_EDITOR
	if (!PhysicsAsset || !Mesh || Mesh->GetRefSkeleton().GetNum() == 0)
	{
		return false;
	}
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	const FName RootName = RefSkeleton.GetBoneName(0);

	// The top body: a body whose bone has no ancestor with a body (the pelvis).
	FName TopBody = NAME_None;
	for (int32 BoneIndex = 1; BoneIndex < RefSkeleton.GetNum() && TopBody.IsNone(); ++BoneIndex)
	{
		const FName BoneName = RefSkeleton.GetBoneName(BoneIndex);
		if (BoneName == RootName || PhysicsAsset->FindBodyIndex(BoneName) == INDEX_NONE)
		{
			continue;
		}
		bool bHasBodyAbove = false;
		for (int32 Parent = RefSkeleton.GetParentIndex(BoneIndex); Parent > 0; Parent = RefSkeleton.GetParentIndex(Parent))
		{
			bHasBodyAbove |= PhysicsAsset->FindBodyIndex(RefSkeleton.GetBoneName(Parent)) != INDEX_NONE;
		}
		if (!bHasBodyAbove)
		{
			TopBody = BoneName;
		}
	}
	if (TopBody.IsNone())
	{
		UE_LOG(LogTemp, Error, TEXT("[CourierPhys] %s: no top body below %s"), *GetNameSafe(PhysicsAsset), *RootName.ToString());
		return false;
	}

	int32 AnchorIndex = PhysicsAsset->FindBodyIndex(RootName);
	if (AnchorIndex == INDEX_NONE)
	{
		FPhysAssetCreateParams Params;
		AnchorIndex = FPhysicsAssetUtils::CreateNewBody(PhysicsAsset, RootName, Params);
	}
	UBodySetup* Anchor = PhysicsAsset->SkeletalBodySetups[AnchorIndex];
	Anchor->Modify();
	Anchor->AggGeom.EmptyElements();
	Anchor->AggGeom.SphereElems.Add(FKSphereElem(RadiusInBoneUnits));
	// It only carries the bone: never touches anything.
	Anchor->CollisionReponse = EBodyCollisionResponse::BodyCollision_Disabled;
	Anchor->PhysicsType = PhysType_Default;
	Anchor->DefaultInstance.SetMassOverride(MassKg, true);
	Anchor->InvalidatePhysicsData();
	Anchor->CreatePhysicsMeshes();

	// One fully locked joint to the top body, at the top body's bone (where the generator puts joints).
	const FName JointName = FName(*FString::Printf(TEXT("%s_RootAnchor"), *TopBody.ToString()));
	int32 JointIndex = PhysicsAsset->FindConstraintIndex(JointName);
	if (JointIndex == INDEX_NONE)
	{
		JointIndex = FPhysicsAssetUtils::CreateNewConstraint(PhysicsAsset, JointName);
	}
	UPhysicsConstraintTemplate* Joint = PhysicsAsset->ConstraintSetup[JointIndex];
	Joint->Modify();
	Joint->DefaultInstance.ConstraintBone1 = TopBody;
	Joint->DefaultInstance.ConstraintBone2 = RootName;
	Joint->DefaultInstance.SetLinearXMotion(LCM_Locked);
	Joint->DefaultInstance.SetLinearYMotion(LCM_Locked);
	Joint->DefaultInstance.SetLinearZMotion(LCM_Locked);
	Joint->DefaultInstance.SetAngularSwing1Motion(ACM_Locked);
	Joint->DefaultInstance.SetAngularSwing2Motion(ACM_Locked);
	Joint->DefaultInstance.SetAngularTwistMotion(ACM_Locked);
	Joint->DefaultInstance.SnapTransformsToDefault(EConstraintTransformComponentFlags::All, PhysicsAsset);
	Joint->SetDefaultProfile(Joint->DefaultInstance);
	PhysicsAsset->DisableCollision(AnchorIndex, PhysicsAsset->FindBodyIndex(TopBody));

	PhysicsAsset->UpdateBodySetupIndexMap();
	PhysicsAsset->UpdateBoundsBodiesArray();
	PhysicsAsset->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

TArray<FString> UCourierEditorTools::DescribeRagdoll(UPhysicsAsset* PhysicsAsset)
{
	TArray<FString> Lines;
	if (!PhysicsAsset)
	{
		return Lines;
	}
	for (const USkeletalBodySetup* Body : PhysicsAsset->SkeletalBodySetups)
	{
		if (Body)
		{
			Lines.Add(FString::Printf(TEXT("body %s spheres=%d capsules=%d collision=%s"), *Body->BoneName.ToString(),
				Body->AggGeom.SphereElems.Num(), Body->AggGeom.SphylElems.Num(),
				Body->CollisionReponse == EBodyCollisionResponse::BodyCollision_Disabled ? TEXT("off") : TEXT("on")));
		}
	}
	for (const UPhysicsConstraintTemplate* Joint : PhysicsAsset->ConstraintSetup)
	{
		if (Joint)
		{
			const FConstraintInstance& C = Joint->DefaultInstance;
			Lines.Add(FString::Printf(TEXT("joint %s>%s locked=%d"), *C.ConstraintBone1.ToString(), *C.ConstraintBone2.ToString(),
				C.GetAngularSwing1Motion() == ACM_Locked && C.GetAngularTwistMotion() == ACM_Locked && C.GetLinearXMotion() == LCM_Locked ? 1 : 0));
		}
	}
	return Lines;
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
