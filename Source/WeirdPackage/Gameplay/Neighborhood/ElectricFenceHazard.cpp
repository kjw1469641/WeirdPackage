// Copyright Epic Games, Inc. All Rights Reserved.

#include "ElectricFenceHazard.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	constexpr float ElectricGateThickness = 8.0f;
	constexpr float ElectricWireThickness = 2.5f;
	/** Wire heights on the 130 cm fence. */
	constexpr float ElectricWireHeights[] = {100.0f, 125.0f};
	constexpr float ElectricFlashDuration = 0.25f;
}

AElectricFenceHazard::AElectricFenceHazard()
{
	PrimaryActorTick.bCanEverTick = true;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	SignalLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignalLamp"));
	SignalLamp->SetupAttachment(HazardRoot);
	SignalLamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SignalLamp->SetCastShadow(false);
	if (SphereMesh.Succeeded())
	{
		SignalLamp->SetStaticMesh(SphereMesh.Object);
	}
	SignalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SignalLight"));
	SignalLight->SetupAttachment(SignalLamp);
	SignalLight->SetAttenuationRadius(450.0f);
	SignalLight->SetCastShadows(false);
	SignalLight->SetIntensity(0.0f);

	GatePanel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GatePanel"));
	GatePanel->SetupAttachment(HazardRoot);
	GatePanel->SetCollisionProfileName(TEXT("BlockAll"));

	WarningPlate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarningPlate"));
	WarningPlate->SetupAttachment(GatePanel);
	WarningPlate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarningPlate->SetCastShadow(false);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		UStaticMeshComponent* Wire = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wire%d"), Index));
		Wire->SetupAttachment(HazardRoot);
		Wire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wire->SetCastShadow(false);
		Wires.Add(Wire);
	}

	if (CubeMesh.Succeeded())
	{
		GatePanel->SetStaticMesh(CubeMesh.Object);
		WarningPlate->SetStaticMesh(CubeMesh.Object);
		for (UStaticMeshComponent* Wire : Wires)
		{
			Wire->SetStaticMesh(CubeMesh.Object);
		}
	}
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
	// Stand in the fence gap, facing the road (+X).
	if (HasAuthority() && HasYard())
	{
		SetActorLocationAndRotation(YardToWorld(FVector(YardHalfSize, 0.0f, 0.0f)), YardFrame.GetRotation());
	}
	Super::BeginPlay();

	GateWidth = IsValid(Generator) ? Generator->GateWidth : FallbackGateWidth;
	const float FenceHalf = HasYard() ? YardHalfSize : GateWidth;
	const float WireLength = FMath::Max(10.0f, FenceHalf - GateWidth * 0.5f);
	for (int32 Index = 0; Index < Wires.Num(); ++Index)
	{
		const float Side = Index < 2 ? -1.0f : 1.0f;
		Wires[Index]->SetRelativeLocation(FVector(0.0f, Side * (GateWidth * 0.5f + WireLength * 0.5f), ElectricWireHeights[Index % 2]));
		Wires[Index]->SetRelativeScale3D(FVector(ElectricWireThickness, WireLength, ElectricWireThickness) / 100.0f);
	}
	// On top of the hinge post, a little above head height so it shows from the road.
	SignalLamp->SetRelativeLocation(FVector(0.0f, -GateWidth * 0.5f - 8.0f, 190.0f));
	SignalLamp->SetRelativeScale3D(FVector(0.24f));

	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* PanelMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		PanelMaterial->SetVectorParameterValue(TEXT("Color"), PanelColor);
		GatePanel->SetMaterial(0, PanelMaterial);
		UMaterialInstanceDynamic* PlateMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		PlateMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.75f, 0.02f));
		WarningPlate->SetMaterial(0, PlateMaterial);
		LampMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		SignalLamp->SetMaterial(0, LampMaterial);
		WireMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		for (UStaticMeshComponent* Wire : Wires)
		{
			Wire->SetMaterial(0, WireMaterial);
		}
	}

	if (HasAuthority())
	{
		Charge = EElectricFenceCharge::Off;
		StateTimeLeft = RandomizedDuration(OffDuration);
	}
	UpdateGate(0.0f);
	UpdateWireLook();
	Hum = UGameSoundSet::MakeLoop(this, &UGameSoundSet::FenceLoop, RootComponent, FVector(0.0f, 0.0f, 110.0f));
}

float AElectricFenceHazard::RandomizedDuration(float Base) const
{
	return FMath::Max(0.1f, Base * (1.0f + FMath::FRandRange(-RhythmJitter, RhythmJitter)));
}

void AElectricFenceHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		UpdateCharge(DeltaSeconds);
		if (Charge == EElectricFenceCharge::Live)
		{
			ShockTouchingPlayers();
		}
	}
	UpdateGate(DeltaSeconds);
	LookTime += DeltaSeconds;
	FlashTimeLeft = FMath::Max(0.0f, FlashTimeLeft - DeltaSeconds);
	UpdateWireLook();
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
	Hum->SetVolumeMultiplier(Sounds->FenceLoop.Volume * (bWarning ? Sounds->FenceWarningScale : 1.0f));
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

bool AElectricFenceHazard::IsInGateway(const FVector& WorldLocation) const
{
	// The gap itself plus the square inside the yard the open panel swings through.
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	return Local.X <= 70.0f && Local.X >= -GateWidth - 40.0f && FMath::Abs(Local.Y) <= GateWidth * 0.5f + 20.0f;
}

bool AElectricFenceHazard::IsTouchingFenceOrGate(const FVector& WorldLocation) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	if (Local.Z > 250.0f)
	{
		return false;
	}
	const float HalfGap = GateWidth * 0.5f;
	const float FenceHalf = HasYard() ? YardHalfSize + 20.0f : GateWidth;
	const float AbsY = FMath::Abs(Local.Y);
	// Front fence on either side of the gap.
	if (FMath::Abs(Local.X) <= TouchDistance && AbsY >= HalfGap && AbsY <= FenceHalf)
	{
		return true;
	}
	// The gate panel: across the gap when shut, along the hinge side inside the yard when open.
	if (SwingAngle < 45.0f)
	{
		return FMath::Abs(Local.X) <= TouchDistance && AbsY < HalfGap;
	}
	return FMath::Abs(Local.Y + HalfGap) <= TouchDistance && Local.X <= TouchDistance && Local.X >= -GateWidth - TouchDistance;
}

void AElectricFenceHazard::ShockTouchingPlayers()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
		if (IsValid(Character) && IsTouchingFenceOrGate(Character->GetActorLocation()))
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

	// Thrown away from the fence line, to whichever side the player is on.
	const FVector Local = GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
	const FVector Away = GetActorForwardVector() * (Local.X >= 0.0f ? 1.0f : -1.0f);
	HitPlayer(Character, Damage, Away * ShockKnockbackSpeed + FVector::UpVector * 250.0f);
	MulticastShock(Character->GetActorLocation());
}

void AElectricFenceHazard::UpdateGate(float DeltaSeconds)
{
	if (HasAuthority() && bGateOpen)
	{
		OpenTime += DeltaSeconds;
		bool bGatewayClear = true;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && bGatewayClear; ++It)
		{
			const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
			bGatewayClear = !(Pawn && IsInGateway(Pawn->GetActorLocation()));
		}
		if (OpenTime >= AutoCloseDelay && bGatewayClear)
		{
			bGateOpen = false;
			ForceNetUpdate();
		}
	}

	// Hinged on the -Y post, swinging into the yard.
	const float TargetAngle = bGateOpen ? 90.0f : 0.0f;
	SwingAngle = FMath::FInterpConstantTo(SwingAngle, TargetAngle, DeltaSeconds, SwingSpeed);
	const float HalfGap = GateWidth * 0.5f;
	const float Radians = FMath::DegreesToRadians(SwingAngle);
	const FVector Hinge(0.0f, -HalfGap, 0.0f);
	const FVector Center = Hinge + FVector(-HalfGap * FMath::Sin(Radians), HalfGap * FMath::Cos(Radians), PanelHeight * 0.5f);
	GatePanel->SetRelativeLocationAndRotation(Center, FRotator(0.0f, SwingAngle, 0.0f));
	GatePanel->SetRelativeScale3D(FVector(ElectricGateThickness, GateWidth - 6.0f, PanelHeight) / 100.0f);
	// Plate on the road-side face, in cube-mesh units of the scaled panel; turned 45 degrees into a diamond.
	WarningPlate->SetRelativeLocation(FVector(55.0f, 0.0f, 15.0f));
	WarningPlate->SetRelativeRotation(FRotator(0.0f, 0.0f, 45.0f));
	WarningPlate->SetRelativeScale3D(FVector(0.4f, 30.0f / GateWidth, 30.0f / PanelHeight));
}

FText AElectricFenceHazard::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return bGateOpen
		? NSLOCTEXT("ElectricFence", "PromptClose", "대문 닫기")
		: NSLOCTEXT("ElectricFence", "PromptOpen", "대문 열기");
}

void AElectricFenceHazard::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority())
	{
		return;
	}
	if (Charge == EElectricFenceCharge::Live)
	{
		Shock(InteractingCharacter);
		return;
	}
	if (bGateOpen)
	{
		// Nobody gets shut in the gateway.
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (Pawn && Pawn != InteractingCharacter && IsInGateway(Pawn->GetActorLocation()))
			{
				return;
			}
		}
	}
	bGateOpen = !bGateOpen;
	OpenTime = 0.0f;
	ForceNetUpdate();
}

void AElectricFenceHazard::OnRep_ChargeState()
{
	BP_OnChargeChanged(Charge);
}

void AElectricFenceHazard::UpdateWireLook()
{
	if (!WireMaterial)
	{
		return;
	}
	FLinearColor Color(0.25f, 0.25f, 0.25f);
	if (FlashTimeLeft > 0.0f)
	{
		Color = FLinearColor(3.0f, 3.0f, 4.0f);
	}
	else if (Charge == EElectricFenceCharge::Live)
	{
		Color = FMath::Fmod(LookTime, 0.12f) < 0.06f ? FLinearColor(0.6f, 0.8f, 2.0f) : FLinearColor(0.3f, 0.45f, 1.2f);
	}
	else if (Charge == EElectricFenceCharge::Warning)
	{
		// Crackling amber flicker, faster as the current nears.
		Color = FMath::Fmod(LookTime, 0.16f) < 0.08f ? FLinearColor(1.0f, 0.55f, 0.05f) : FLinearColor(0.35f, 0.3f, 0.2f);
	}
	WireMaterial->SetVectorParameterValue(TEXT("Color"), Color);

	// Signal lamp: the clearest tell, seen from the road.
	FLinearColor LampColor(0.05f, 0.35f, 0.08f);
	float LightIntensity = 0.0f;
	if (Charge == EElectricFenceCharge::Warning)
	{
		const bool bBlink = FMath::Fmod(LookTime, 0.25f) < 0.125f;
		LampColor = bBlink ? FLinearColor(1.0f, 0.6f, 0.0f) : FLinearColor(0.25f, 0.15f, 0.0f);
		LightIntensity = bBlink ? 4000.0f : 0.0f;
		SignalLight->SetLightColor(FLinearColor(1.0f, 0.55f, 0.05f));
	}
	else if (Charge == EElectricFenceCharge::Live || FlashTimeLeft > 0.0f)
	{
		LampColor = FLinearColor(1.0f, 0.05f, 0.02f);
		LightIntensity = 3000.0f;
		SignalLight->SetLightColor(FLinearColor(1.0f, 0.1f, 0.05f));
	}
	if (LampMaterial)
	{
		LampMaterial->SetVectorParameterValue(TEXT("Color"), LampColor);
	}
	SignalLight->SetIntensity(LightIntensity);
}

void AElectricFenceHazard::MulticastShock_Implementation(FVector Location)
{
	FlashTimeLeft = ElectricFlashDuration;
	UGameSoundSet::Play(this, &UGameSoundSet::FenceShock, Location);
	BP_OnShock(Location);
}

void AElectricFenceHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AElectricFenceHazard, Charge);
	DOREPLIFETIME(AElectricFenceHazard, bGateOpen);
}
