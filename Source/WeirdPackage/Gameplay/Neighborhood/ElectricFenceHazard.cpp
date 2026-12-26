// Copyright Epic Games, Inc. All Rights Reserved.

#include "ElectricFenceHazard.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** The latch, where the leaves meet. */
	const FVector ElectricLatchLocation(0.0f, 0.0f, 92.0f);
	constexpr float ElectricSparkDuration = 0.05f;
	constexpr float ElectricShockSparkDuration = 0.25f;
}

AElectricFenceHazard::AElectricFenceHazard()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SparkMesh(TEXT("/Game/Neighborhood/YardGates/SM_GateSpark.SM_GateSpark"));
	Spark = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Spark"));
	Spark->SetupAttachment(HazardRoot);
	Spark->SetRelativeLocation(ElectricLatchLocation);
	Spark->SetStaticMesh(SparkMesh.Object);
	Spark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spark->SetCastShadow(false);
	Spark->SetVisibility(false);
}

void AElectricFenceHazard::ApplyHazardLevel(int32 Level)
{
	OffDuration = FMath::Max(0.2f, OffDurationByLevel.Get(Level));
	WarningDuration = FMath::Max(0.0f, WarningDurationByLevel.Get(Level));
	LiveDuration = FMath::Max(0.2f, LiveDurationByLevel.Get(Level));
	RhythmJitter = FMath::Clamp(RhythmJitterByLevel.Get(Level), 0.0f, 0.9f);
	Damage = FMath::Max(0.0f, DamageByLevel.Get(Level));
}

void AElectricFenceHazard::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Charge = EElectricFenceCharge::Off;
		StateTimeLeft = RandomizedDuration(OffDuration);
	}
	Hum = UGameSoundSet::MakeLoop(this, &UGameSoundSet::FenceLoop, RootComponent, FVector(0.0f, 0.0f, 110.0f));
}

float AElectricFenceHazard::RandomizedDuration(float Base) const
{
	return FMath::Max(0.1f, Base * (1.0f + FMath::FRandRange(-RhythmJitter, RhythmJitter)));
}

void AElectricFenceHazard::Tick(float DeltaSeconds)
{
	if (HasAuthority())
	{
		UpdateCharge(DeltaSeconds);
	}
	// Moves the gate and finds out who is pushing it with a package.
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && Charge == EElectricFenceCharge::Live && !IsGateOpen())
	{
		ShockTouchingPlayers();
	}
	UpdateSpark(DeltaSeconds);
	UpdateHum();
}

void AElectricFenceHazard::UpdateHum()
{
	if (Charge == HumCharge)
	{
		return;
	}
	const EElectricFenceCharge Before = HumCharge;
	HumCharge = Charge;
	const UGameSoundSet* Sounds = Hum ? UGameSoundSet::Get(this) : nullptr;
	if (!Sounds)
	{
		return;
	}
	if (Charge == EElectricFenceCharge::Off)
	{
		Hum->FadeOut(0.15f, 0.0f);
		return;
	}
	const bool bWarning = Charge == EElectricFenceCharge::Warning;
	Hum->SetVolumeMultiplier(Sounds->FenceLoop.Volume * HumScale * (bWarning ? Sounds->FenceWarningScale : 1.0f));
	if (Before == EElectricFenceCharge::Off)
	{
		Hum->Play();
	}
	UE_LOG(LogWPSound, Verbose, TEXT("%s hum %s"), *GetName(), bWarning ? TEXT("warning") : TEXT("live"));
}

void AElectricFenceHazard::UpdateCharge(float DeltaSeconds)
{
	StateTimeLeft -= DeltaSeconds;
	if (StateTimeLeft > 0.0f)
	{
		return;
	}
	switch (Charge)
	{
	case EElectricFenceCharge::Off:
		Charge = WarningDuration > 0.0f ? EElectricFenceCharge::Warning : EElectricFenceCharge::Live;
		StateTimeLeft = Charge == EElectricFenceCharge::Warning ? WarningDuration : RandomizedDuration(LiveDuration);
		break;
	case EElectricFenceCharge::Warning:
		Charge = EElectricFenceCharge::Live;
		StateTimeLeft = RandomizedDuration(LiveDuration);
		break;
	default:
		Charge = EElectricFenceCharge::Off;
		StateTimeLeft = RandomizedDuration(OffDuration);
		break;
	}
	OnRep_ChargeState();
	ForceNetUpdate();
}

void AElectricFenceHazard::ShockTouchingPlayers()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
		// A package held against the gate keeps its carrier's body off it.
		if (!IsValid(Character) || PushingCharacter == Character)
		{
			continue;
		}
		const FVector Local = GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
		if (FMath::Abs(Local.X) <= TouchDistance && FMath::Abs(Local.Y) <= GateWidth * 0.5f && Local.Z <= GateHeight + 100.0f)
		{
			Shock(Character);
		}
	}
}

void AElectricFenceHazard::Shock(AWeirdPackageCharacter* Character)
{
	if (!IsValid(Character) || (Character->HealthComponent && Character->HealthComponent->bIsDowned))
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (const float* Last = LastShockTimes.Find(Character))
	{
		if (Now - *Last < ShockCooldown)
		{
			return;
		}
	}
	LastShockTimes.Add(Character, Now);

	// Thrown away from the gate, to whichever side the player is on.
	const FVector Local = GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
	const FVector Away = GetActorForwardVector() * (Local.X >= 0.0f ? 1.0f : -1.0f);
	HitPlayer(Character, Damage, Away * ShockKnockbackSpeed + FVector::UpVector * 250.0f);
	MulticastShock(Character->GetActorLocation());
}

void AElectricFenceHazard::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (HasAuthority() && Charge == EElectricFenceCharge::Live)
	{
		Shock(InteractingCharacter);
		return;
	}
	Super::Interact_Implementation(InteractingCharacter);
}

void AElectricFenceHazard::OnRep_ChargeState()
{
	BP_OnChargeChanged(Charge);
}

void AElectricFenceHazard::UpdateSpark(float DeltaSeconds)
{
	SparkTimeLeft -= DeltaSeconds;
	// The latch is where the leaves meet, so there is nothing to jump across while they stand apart.
	if (Charge != EElectricFenceCharge::Off && !IsGateOpen())
	{
		NextSparkIn -= DeltaSeconds;
		if (NextSparkIn <= 0.0f)
		{
			NextSparkIn = FMath::FRandRange(0.4f, 1.6f) * (Charge == EElectricFenceCharge::Live ? LiveSparkInterval : WarningSparkInterval);
			SparkTimeLeft = ElectricSparkDuration;
			// Another shape every time.
			Spark->SetRelativeScale3D(FVector(1.0f, FMath::RandBool() ? 1.0f : -1.0f, FMath::FRandRange(0.7f, 1.2f) * (FMath::RandBool() ? 1.0f : -1.0f)));
		}
	}
	const bool bShow = SparkTimeLeft > 0.0f;
	if (Spark->GetVisibleFlag() != bShow)
	{
		Spark->SetVisibility(bShow);
	}
}

void AElectricFenceHazard::MulticastShock_Implementation(FVector Location)
{
	SparkTimeLeft = ElectricShockSparkDuration;
	UGameSoundSet::Play(this, &UGameSoundSet::FenceShock, Location);
	BP_OnShock(Location);
}

void AElectricFenceHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AElectricFenceHazard, Charge);
}
