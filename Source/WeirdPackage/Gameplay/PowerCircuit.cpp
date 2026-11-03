// Copyright Epic Games, Inc. All Rights Reserved.

#include "PowerCircuit.h"

#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Light.h"
#include "Net/UnrealNetwork.h"
#include "PackageEnvironmentVolume.h"

APowerCircuit::APowerCircuit()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
}

void APowerCircuit::BeginPlay()
{
	Super::BeginPlay();

	CacheInitialState();
	if (HasAuthority())
	{
		bPowerOn = bStartWithPowerOn;
	}

	ApplyPowerState();
}

void APowerCircuit::SetPowerEnabled(bool bEnabled)
{
	if (!HasAuthority() || bPowerOn == bEnabled)
	{
		return;
	}

	bPowerOn = bEnabled;
	ApplyPowerState();
	ForceNetUpdate();
}

void APowerCircuit::TriggerOutage()
{
	SetPowerEnabled(false);
}

void APowerCircuit::RestorePower()
{
	SetPowerEnabled(true);
}

void APowerCircuit::TogglePower()
{
	SetPowerEnabled(!bPowerOn);
}

void APowerCircuit::OnRep_PowerOn()
{
	ApplyPowerState();
}

void APowerCircuit::CacheInitialState()
{
	if (bInitialStateCached)
	{
		return;
	}

	InitialLightVisibility.Reset();
	for (ALight* LightActor : ControlledLights)
	{
		if (IsValid(LightActor) && LightActor->GetLightComponent())
		{
			InitialLightVisibility.Add(LightActor, LightActor->GetLightComponent()->IsVisible());
		}
	}

	bInitialEnvironmentDark = PackageEnvironmentVolume
		? PackageEnvironmentVolume->bDark
		: false;
	bInitialStateCached = true;
}

void APowerCircuit::ApplyPowerState()
{
	CacheInitialState();

	for (ALight* LightActor : ControlledLights)
	{
		if (!IsValid(LightActor))
		{
			continue;
		}

		if (ULightComponent* LightComponent = LightActor->GetLightComponent())
		{
			const bool* bInitiallyVisible = InitialLightVisibility.Find(TWeakObjectPtr<ALight>(LightActor));
			LightComponent->SetVisibility(bPowerOn && (!bInitiallyVisible || *bInitiallyVisible), true);
		}
	}

	// Package rules are evaluated on the authority. Clients only need the replicated
	// light state and Blueprint feedback, so avoid mutating their gameplay volume.
	if (HasAuthority() && PackageEnvironmentVolume)
	{
		PackageEnvironmentVolume->bDark = bPowerOn ? bInitialEnvironmentDark : true;
	}

	OnPowerStateChanged.Broadcast(bPowerOn);
	BP_OnPowerStateApplied(bPowerOn);
}

void APowerCircuit::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APowerCircuit, bPowerOn);
}
