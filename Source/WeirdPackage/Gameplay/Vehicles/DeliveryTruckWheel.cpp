// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryTruckWheel.h"

namespace
{
	void ConfigureTruckWheel(UChaosVehicleWheel& Wheel)
	{
		// Measured directly from the delivery-truck FBX (1.25x build), not from the old test vehicle.
		Wheel.WheelRadius = 44.41f;
		Wheel.WheelWidth = 30.0f;
		Wheel.WheelMass = 32.0f;
		Wheel.CorneringStiffness = 900.0f;
		Wheel.FrictionForceMultiplier = 2.2f;
		Wheel.SideSlipModifier = 0.9f;
		Wheel.SlipThreshold = 30.0f;
		Wheel.SkidThreshold = 30.0f;
		Wheel.bAffectedByBrake = true;
		Wheel.bABSEnabled = true;
		Wheel.bTractionControlEnabled = true;
		Wheel.MaxBrakeTorque = 2200.0f;
		Wheel.SuspensionAxis = FVector(0.0f, 0.0f, -1.0f);
		Wheel.SuspensionMaxRaise = 10.0f;
		Wheel.SuspensionMaxDrop = 15.0f;
		Wheel.SuspensionDampingRatio = 0.65f;
		Wheel.SpringRate = 350.0f;
		Wheel.SpringPreload = 80.0f;
		Wheel.WheelLoadRatio = 0.65f;
		Wheel.RollbarScaling = 0.25f;
	}
}

UDeliveryTruckFrontWheel::UDeliveryTruckFrontWheel(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ConfigureTruckWheel(*this);
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	bAffectedByEngine = false;
	bAffectedByHandbrake = false;
	MaxSteerAngle = 38.0f;
}

UDeliveryTruckRearWheel::UDeliveryTruckRearWheel(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ConfigureTruckWheel(*this);
	AxleType = EAxleType::Rear;
	bAffectedBySteering = false;
	bAffectedByEngine = true;
	bAffectedByHandbrake = true;
	MaxSteerAngle = 0.0f;
	MaxHandBrakeTorque = 3500.0f;
}
