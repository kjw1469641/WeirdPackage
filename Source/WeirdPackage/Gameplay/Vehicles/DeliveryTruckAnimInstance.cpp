// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryTruckAnimInstance.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "GameFramework/Actor.h"

FDeliveryTruckAnimInstanceProxy::FDeliveryTruckAnimInstanceProxy()
	: FVehicleAnimationInstanceProxy()
{
}

FDeliveryTruckAnimInstanceProxy::FDeliveryTruckAnimInstanceProxy(UAnimInstance* Instance)
	: FVehicleAnimationInstanceProxy(Instance)
{
}

void FDeliveryTruckAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FVehicleAnimationInstanceProxy::Initialize(InAnimInstance);
	ConstructNodes();
}

void FDeliveryTruckAnimInstanceProxy::ConstructNodes()
{
	WheelController.ComponentPose.SetLinkNode(&MeshSpaceRefPose);
	ComponentToLocalSpace.ComponentPose.SetLinkNode(&WheelController);
}

FAnimNode_Base* FDeliveryTruckAnimInstanceProxy::GetCustomRootNode()
{
	return &ComponentToLocalSpace;
}

void FDeliveryTruckAnimInstanceProxy::GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes)
{
	OutNodes.Add(&MeshSpaceRefPose);
	OutNodes.Add(&WheelController);
	OutNodes.Add(&ComponentToLocalSpace);
}

void UDeliveryTruckAnimInstance::NativeInitializeAnimation()
{
	if (AActor* Owner = GetOwningActor())
	{
		if (UChaosWheeledVehicleMovementComponent* Movement = Owner->FindComponentByClass<UChaosWheeledVehicleMovementComponent>())
		{
			SetWheeledVehicleComponent(Movement);
			DeliveryTruckProxy.SetWheeledVehicleComponent(Movement);
		}
	}
}

FAnimInstanceProxy* UDeliveryTruckAnimInstance::CreateAnimInstanceProxy()
{
	return &DeliveryTruckProxy;
}

void UDeliveryTruckAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
}
