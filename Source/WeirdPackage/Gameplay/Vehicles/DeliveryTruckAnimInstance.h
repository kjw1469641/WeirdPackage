// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "AnimNodes/AnimNode_RefPose.h"
#include "AnimNode_WheelController.h"
#include "VehicleAnimationInstance.h"
#include "DeliveryTruckAnimInstance.generated.h"

/** Native animation graph: truck reference pose -> Chaos wheel controller -> local pose. */
USTRUCT()
struct WEIRDPACKAGE_API FDeliveryTruckAnimInstanceProxy : public FVehicleAnimationInstanceProxy
{
	GENERATED_BODY()

	FDeliveryTruckAnimInstanceProxy();
	explicit FDeliveryTruckAnimInstanceProxy(UAnimInstance* Instance);

	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual FAnimNode_Base* GetCustomRootNode() override;
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes) override;

private:
	void ConstructNodes();

	FAnimNode_MeshSpaceRefPose MeshSpaceRefPose;
	FAnimNode_WheelController WheelController;
	FAnimNode_ConvertComponentToLocalSpace ComponentToLocalSpace;
};

/** Delivery-truck animation instance with no dependency on the Offroad vehicle assets. */
UCLASS(Transient)
class WEIRDPACKAGE_API UDeliveryTruckAnimInstance : public UVehicleAnimationInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	FDeliveryTruckAnimInstanceProxy DeliveryTruckProxy;
};
