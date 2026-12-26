// Copyright Epic Games, Inc. All Rights Reserved.

#include "HiddenTrapHazard.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Drawn larger than modelled: about as wide as the trigger circle, and wide enough for the couriers' big shoes. */
	constexpr float HiddenTrapScale = 1.35f;
	/** The jaws' hinge line above the ground, and how far a shut jaw swings up (90 would be upright). */
	constexpr float HiddenTrapJawHeight = 3.6f * HiddenTrapScale;
	constexpr float HiddenTrapShutAngle = 80.0f;
	/** Around an ankle the jaws cannot close all the way. */
	constexpr float HiddenTrapBiteAngle = 60.0f;
	/** The shoe reaches further in front of the ankle than behind it. */
	constexpr float HiddenTrapFootForward = 5.0f;
	/** The bitten foot must be this close to the trap (a ragdolling victim's may be anywhere). */
	constexpr float HiddenTrapFootReach = 60.0f;
	const FName HiddenTrapFootBone(TEXT("foot_R"));
	/** Room kept free in front of the door (delivery zone) and inside the fence. */
	constexpr float HiddenTrapDoorClearance = 220.0f;
	constexpr float HiddenTrapFenceClearance = 60.0f;
	constexpr float HiddenTrapPathHalfWidth = 110.0f;
	/** Aim box around a held trap: wider and lower than the victim's capsule, so its top and sides are what you hit. */
	const FVector HiddenTrapAimExtent(60.0f, 60.0f, 50.0f);
	/** Progress bar above the trapped player's head. */
	constexpr float HiddenTrapBarHeight = 215.0f;
	const FVector HiddenTrapBarSize(80.0f, 6.0f, 9.0f);
}

AHiddenTrapHazard::AHiddenTrapHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	// Rusty leg-hold trap (진우 2026-12-26), SourceArt/hazard_props.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BaseFinder(TEXT("/Game/Neighborhood/HazardProps/SM_LegTrap_Base.SM_LegTrap_Base"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> JawFinder(TEXT("/Game/Neighborhood/HazardProps/SM_LegTrap_Jaw.SM_LegTrap_Jaw"));
	BaseMesh = BaseFinder.Object;
	JawMesh = JawFinder.Object;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);
}

void AHiddenTrapHazard::ApplyHazardLevel(int32 Level)
{
	TrapCount = FMath::Max(1, FMath::RoundToInt(TrapCountByLevel.Get(Level)));
	Damage = FMath::Max(0.0f, DamageByLevel.Get(Level));
	SelfEscapePresses = FMath::Max(1, FMath::RoundToInt(SelfEscapePressesByLevel.Get(Level)));
}

void AHiddenTrapHazard::BeginPlay()
{
	if (HasAuthority() && HasYard())
	{
		SetActorLocationAndRotation(YardFrame.GetLocation(), YardFrame.GetRotation());
	}
	Super::BeginPlay();
	BuryDepth = FMath::Max(0.0f, BuryDepthByLevel.Get(HazardLevel));
	Camouflage = FMath::Clamp(CamouflageByLevel.Get(HazardLevel), 0.0f, 1.0f);
	if (HasAuthority())
	{
		PlaceTraps();
		const FTransform Frame = GetActorTransform();
		for (int32 TrapIndex = 0; TrapIndex < Traps.Num(); ++TrapIndex)
		{
			FActorSpawnParameters Params;
			Params.Owner = this;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.bDeferConstruction = true;
			const FTransform HandleTransform(Frame.GetRotation(), Frame.TransformPosition(Traps[TrapIndex].YardLocation));
			if (AHiddenTrapHandle* Handle = GetWorld()->SpawnActor<AHiddenTrapHandle>(AHiddenTrapHandle::StaticClass(), HandleTransform, Params))
			{
				Handle->Hazard = this;
				Handle->TrapIndex = TrapIndex;
				Handle->FinishSpawning(HandleTransform);
			}
		}
	}
	RebuildVisuals();
}

void AHiddenTrapHazard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Never leave someone stuck when the hazard goes away.
	for (const TWeakObjectPtr<AWeirdPackageCharacter>& Rooted : RootedCharacters)
	{
		if (AWeirdPackageCharacter* Character = Rooted.Get())
		{
			if (Character->GetCharacterMovement() && !(Character->HealthComponent && Character->HealthComponent->bIsDowned))
			{
				Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
		}
	}
	RootedCharacters.Reset();
	if (HasAuthority())
	{
		for (AHiddenTrapHandle* Handle : Handles)
		{
			if (IsValid(Handle))
			{
				Handle->Destroy();
			}
		}
	}
	Handles.Reset();
	Super::EndPlay(EndPlayReason);
}

void AHiddenTrapHazard::PlaceTraps()
{
	Traps.Reset();
	const float Edge = (HasYard() ? YardHalfSize : 400.0f) - HiddenTrapFenceClearance;
	const float MinX = (HasYard() ? HouseFrontOffset : -Edge) + HiddenTrapDoorClearance;
	const float MaxX = FMath::Max(MinX + 1.0f, Edge);
	for (int32 Attempt = 0; Attempt < 80 && Traps.Num() < TrapCount; ++Attempt)
	{
		// Most traps lie on the obvious line from the gate to the door; the rest anywhere on the lawn.
		const bool bOnPath = FMath::FRand() < PathTrapShare;
		const float HalfWidth = bOnPath ? FMath::Min(HiddenTrapPathHalfWidth, Edge) : Edge;
		const FVector Candidate(FMath::FRandRange(MinX, MaxX), FMath::FRandRange(-HalfWidth, HalfWidth), 0.0f);
		const bool bSpaced = !Traps.ContainsByPredicate([this, &Candidate](const FHiddenTrap& Trap)
		{
			return FVector::Dist2D(Trap.YardLocation, Candidate) < MinTrapSpacing;
		});
		if (bSpaced)
		{
			FHiddenTrap& Trap = Traps.AddDefaulted_GetRef();
			Trap.YardLocation = Candidate;
		}
	}
	ForceNetUpdate();
}

void AHiddenTrapHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		CheckTriggers();
	}
	for (int32 TrapIndex = 0; TrapIndex < Traps.Num(); ++TrapIndex)
	{
		if (Traps[TrapIndex].State == 1)
		{
			PlaceTrapParts(TrapIndex);
		}
	}
}

void AHiddenTrapHazard::CheckTriggers()
{
	const FTransform Frame = GetActorTransform();
	for (int32 TrapIndex = 0; TrapIndex < Traps.Num(); ++TrapIndex)
	{
		FHiddenTrap& Trap = Traps[TrapIndex];
		if (Trap.State == 1 && !IsValid(Trap.Victim))
		{
			ReleaseTrap(TrapIndex);
			continue;
		}
		if (Trap.State != 0)
		{
			continue;
		}
		const FVector TrapWorld = Frame.TransformPosition(Trap.YardLocation);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
			if (!IsValid(Character) || FindTrapFor(Character) != INDEX_NONE
				|| (Character->HealthComponent && Character->HealthComponent->bIsDowned))
			{
				continue;
			}
			const FVector Feet = Character->GetActorLocation();
			if (FVector::Dist2D(Feet, TrapWorld) <= TriggerRadius && FMath::Abs(Feet.Z - TrapWorld.Z) < 200.0f)
			{
				SpringTrap(TrapIndex, Character);
				break;
			}
		}
	}
}

void AHiddenTrapHazard::SpringTrap(int32 TrapIndex, AWeirdPackageCharacter* Victim)
{
	FHiddenTrap& Trap = Traps[TrapIndex];
	Trap.State = 1;
	Trap.Victim = Victim;
	Trap.Progress = 0.0f;

	HitPlayer(Victim, Damage, FVector::ZeroVector);
	// Pull the foot onto the trap so the player stands in its jaws.
	const FVector TrapWorld = GetActorTransform().TransformPosition(Trap.YardLocation);
	Victim->SetActorLocation(FVector(TrapWorld.X, TrapWorld.Y, Victim->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);

	ApplyVictimMovement();
	UpdateVisuals();
	MulticastTrapSprung(TrapIndex, Victim);
	ForceNetUpdate();
}

void AHiddenTrapHazard::ReleaseTrap(int32 TrapIndex)
{
	FHiddenTrap& Trap = Traps[TrapIndex];
	Trap.State = 2;
	Trap.Victim = nullptr;
	Trap.Progress = 1.0f;
	ApplyVictimMovement();
	UpdateVisuals();
	MulticastTrapReleased(TrapIndex);
	ForceNetUpdate();
}

int32 AHiddenTrapHazard::FindTrapFor(const AWeirdPackageCharacter* Character) const
{
	return Traps.IndexOfByPredicate([Character](const FHiddenTrap& Trap) { return Trap.State == 1 && Trap.Victim == Character; });
}

void AHiddenTrapHazard::ApplyVictimMovement()
{
	TSet<TWeakObjectPtr<AWeirdPackageCharacter>> Held;
	for (const FHiddenTrap& Trap : Traps)
	{
		if (Trap.State == 1 && IsValid(Trap.Victim))
		{
			Held.Add(Trap.Victim);
		}
	}
	for (const TWeakObjectPtr<AWeirdPackageCharacter>& Weak : Held)
	{
		AWeirdPackageCharacter* Character = Weak.Get();
		if (Character && Character->GetCharacterMovement())
		{
			Character->GetCharacterMovement()->StopMovementImmediately();
			Character->GetCharacterMovement()->DisableMovement();
		}
	}
	for (const TWeakObjectPtr<AWeirdPackageCharacter>& Weak : RootedCharacters)
	{
		AWeirdPackageCharacter* Character = Weak.Get();
		if (Character && !Held.Contains(Weak) && Character->GetCharacterMovement()
			&& !(Character->HealthComponent && Character->HealthComponent->bIsDowned))
		{
			Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
	}
	RootedCharacters = MoveTemp(Held);
}

bool AHiddenTrapHazard::CanWorkOnTrap(int32 TrapIndex, const AWeirdPackageCharacter* Character) const
{
	if (!IsValid(Character) || !Traps.IsValidIndex(TrapIndex) || Traps[TrapIndex].State != 1)
	{
		return false;
	}
	const FHiddenTrap& Trap = Traps[TrapIndex];
	if (Trap.Victim == Character)
	{
		return true;
	}
	// A teammate stuck in a trap of their own cannot help anyone.
	return FindTrapFor(Character) == INDEX_NONE
		&& FVector::Dist2D(GetActorTransform().TransformPosition(Trap.YardLocation), Character->GetActorLocation()) <= HelpDistance;
}

FText AHiddenTrapHazard::GetTrapPrompt(int32 TrapIndex, const AWeirdPackageCharacter* Character) const
{
	if (!Traps.IsValidIndex(TrapIndex))
	{
		return FText::GetEmpty();
	}
	const FText Percent = FText::AsNumber(FMath::RoundToInt(Traps[TrapIndex].Progress * 100.0f));
	if (Traps[TrapIndex].Victim == Character)
	{
		return FText::Format(NSLOCTEXT("HiddenTrap", "PromptStruggle", "덫에서 빠져나오기 [E 연타] {0}%"), Percent);
	}
	return FText::Format(NSLOCTEXT("HiddenTrap", "PromptPry", "덫 벌려서 풀어주기 [E] {0}%"), Percent);
}

void AHiddenTrapHazard::WorkOnTrap(int32 TrapIndex, AWeirdPackageCharacter* Character)
{
	if (!HasAuthority() || !CanWorkOnTrap(TrapIndex, Character))
	{
		return;
	}
	FHiddenTrap& Trap = Traps[TrapIndex];
	const bool bSelf = Trap.Victim == Character;
	Trap.Progress += 1.0f / static_cast<float>(bSelf ? SelfEscapePresses : FMath::Max(1, HelperPresses));
	if (Trap.Progress >= 1.0f - KINDA_SMALL_NUMBER)
	{
		ReleaseTrap(TrapIndex);
		return;
	}
	UpdateVisuals();
	MulticastStruggle(TrapIndex, Trap.Progress);
	ForceNetUpdate();
}

void AHiddenTrapHazard::RegisterHandle(AHiddenTrapHandle* Handle)
{
	if (IsValid(Handle))
	{
		Handles.AddUnique(Handle);
		Handle->Refresh();
	}
}

void AHiddenTrapHazard::OnRep_Traps()
{
	if (TrapBases.Num() != Traps.Num())
	{
		RebuildVisuals();
	}
	UpdateVisuals();
	ApplyVictimMovement();
}

void AHiddenTrapHazard::RebuildVisuals()
{
	for (TArray<TObjectPtr<UStaticMeshComponent>>* Group : {&TrapBases, &TrapJawsLeft, &TrapJawsRight})
	{
		for (UStaticMeshComponent* Mesh : *Group)
		{
			if (Mesh)
			{
				Mesh->DestroyComponent();
			}
		}
		Group->Reset();
	}

	auto MakePart = [this](UStaticMesh* Mesh, const TCHAR* Prefix, int32 Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("%s%d"), Prefix, Index));
		Part->SetupAttachment(HazardRoot);
		Part->SetStaticMesh(Mesh);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCastShadow(false);
		Part->SetRelativeScale3D(FVector(HiddenTrapScale));
		// Pure visuals: the trap handle takes the interaction trace, and nobody trips over the trap.
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Stained = Part->CreateDynamicMaterialInstance(Slot))
			{
				Stained->SetVectorParameterValue(TEXT("CamouflageColor"), GrassColor);
				Stained->SetScalarParameterValue(TEXT("Camouflage"), Camouflage);
			}
		}
		Part->RegisterComponent();
		return Part;
	};
	for (int32 Index = 0; Index < Traps.Num(); ++Index)
	{
		TrapBases.Add(MakePart(BaseMesh, TEXT("TrapBase"), Index));
		TrapJawsLeft.Add(MakePart(JawMesh, TEXT("TrapJawL"), Index));
		TrapJawsRight.Add(MakePart(JawMesh, TEXT("TrapJawR"), Index));
	}
	UpdateVisuals();
}

void AHiddenTrapHazard::PlaceTrapParts(int32 Index)
{
	if (!Traps.IsValidIndex(Index) || !TrapBases.IsValidIndex(Index))
	{
		return;
	}
	const FHiddenTrap& Trap = Traps[Index];
	FVector Base = Trap.YardLocation;
	FQuat Turn = FQuat::Identity;
	float Angle = Trap.State == 0 ? 0.0f : HiddenTrapShutAngle;

	// Holding someone: the jaws sit around the victim's right ankle and follow it, so the bite is visible instead of
	// hidden between the feet. Looks only; the trap's own place (triggers, handle, help distance) stays YardLocation.
	const USkeletalMeshComponent* VictimMesh = Trap.State == 1 && IsValid(Trap.Victim) ? Trap.Victim->GetMesh() : nullptr;
	if (VictimMesh && VictimMesh->GetBoneIndex(HiddenTrapFootBone) != INDEX_NONE)
	{
		const FVector Foot = GetActorTransform().InverseTransformPosition(VictimMesh->GetBoneLocation(HiddenTrapFootBone));
		if (FVector::Dist2D(Foot, Base) <= HiddenTrapFootReach)
		{
			Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(Trap.Victim->GetActorRotation().Yaw - GetActorRotation().Yaw));
			const FVector Middle = Foot + Turn.GetForwardVector() * HiddenTrapFootForward;
			Base.X = Middle.X;
			Base.Y = Middle.Y;
			Angle = HiddenTrapBiteAngle;
		}
	}
	Base.Z -= BuryDepth;
	TrapBases[Index]->SetRelativeLocationAndRotation(Base, Turn);

	// Armed: jaws lie open, flat on either side. Shut: they swing up on their hinge and meet over the plate.
	// The jaw mesh lies toward +Y; the left one is the same mesh turned around.
	for (const float Side : {-1.0f, 1.0f})
	{
		UStaticMeshComponent* Jaw = Side < 0.0f ? TrapJawsLeft[Index] : TrapJawsRight[Index];
		Jaw->SetRelativeLocationAndRotation(Base + FVector(0.0f, 0.0f, HiddenTrapJawHeight),
			Turn * FQuat(FVector::ForwardVector, Side * FMath::DegreesToRadians(Angle)) * FQuat(FVector::UpVector, Side < 0.0f ? PI : 0.0f));
	}
}

void AHiddenTrapHazard::UpdateVisuals()
{
	for (int32 Index = 0; Index < Traps.Num(); ++Index)
	{
		PlaceTrapParts(Index);
	}
	for (AHiddenTrapHandle* Handle : Handles)
	{
		if (IsValid(Handle))
		{
			Handle->Refresh();
		}
	}
}

void AHiddenTrapHazard::MulticastTrapSprung_Implementation(int32 TrapIndex, AWeirdPackageCharacter* Victim)
{
	if (Traps.IsValidIndex(TrapIndex))
	{
		BP_OnTrapSprung(GetActorTransform().TransformPosition(Traps[TrapIndex].YardLocation), Victim);
	}
}

void AHiddenTrapHazard::MulticastStruggle_Implementation(int32 TrapIndex, float Progress)
{
	if (Traps.IsValidIndex(TrapIndex))
	{
		BP_OnTrapStruggle(GetActorTransform().TransformPosition(Traps[TrapIndex].YardLocation), Progress);
	}
}

void AHiddenTrapHazard::MulticastTrapReleased_Implementation(int32 TrapIndex)
{
	if (Traps.IsValidIndex(TrapIndex))
	{
		BP_OnTrapReleased(GetActorTransform().TransformPosition(Traps[TrapIndex].YardLocation));
	}
}

void AHiddenTrapHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHiddenTrapHazard, Traps);
}

// ---------------------------------------------------------------------------------------------------------------
// Trap handle

AHiddenTrapHandle::AHiddenTrapHandle()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);

	HandleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HandleRoot"));
	SetRootComponent(HandleRoot);
	// The aim box sits on the ground around the trap.
	AimBox = CreateDefaultSubobject<UBoxComponent>(TEXT("AimBox"));
	AimBox->SetupAttachment(HandleRoot);
	AimBox->SetRelativeLocation(FVector(0.0f, 0.0f, HiddenTrapAimExtent.Z));
	AimBox->SetBoxExtent(HiddenTrapAimExtent);
	AimBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AimBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	AimBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	AimBox->SetCanEverAffectNavigation(false);

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (TObjectPtr<UStaticMeshComponent>* Bar : {&BarBack, &BarFill})
	{
		*Bar = CreateDefaultSubobject<UStaticMeshComponent>(Bar == &BarBack ? TEXT("BarBack") : TEXT("BarFill"));
		(*Bar)->SetupAttachment(HandleRoot);
		(*Bar)->SetStaticMesh(Cube);
		(*Bar)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(*Bar)->SetCastShadow(false);
		(*Bar)->SetVisibility(false);
	}
}

void AHiddenTrapHandle::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (UStaticMeshComponent* Bar : {BarBack.Get(), BarFill.Get()})
	{
		if (UMaterialInstanceDynamic* Material = BaseMaterial ? UMaterialInstanceDynamic::Create(BaseMaterial, this) : nullptr)
		{
			Material->SetVectorParameterValue(TEXT("Color"), Bar == BarBack ? FLinearColor(0.03f, 0.03f, 0.03f) : FLinearColor(1.0f, 0.55f, 0.05f));
			Bar->SetMaterial(0, Material);
		}
	}
	OnRep_Hazard();
}

void AHiddenTrapHandle::OnRep_Hazard()
{
	if (IsValid(Hazard))
	{
		Hazard->RegisterHandle(this);
	}
}

void AHiddenTrapHandle::Refresh()
{
	const FHiddenTrap* Trap = IsValid(Hazard) && Hazard->Traps.IsValidIndex(TrapIndex) ? &Hazard->Traps[TrapIndex] : nullptr;
	const bool bHolding = Trap && Trap->State == 1;
	AimBox->SetCollisionEnabled(bHolding ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	BarBack->SetVisibility(bHolding);
	BarFill->SetVisibility(bHolding);
	if (!bHolding)
	{
		return;
	}
	const float BarZ = HiddenTrapBarHeight;
	const float Progress = FMath::Clamp(Trap->Progress, 0.0f, 1.0f);
	BarBack->SetRelativeLocation(FVector(0.0f, 0.0f, BarZ));
	BarBack->SetRelativeScale3D(HiddenTrapBarSize / 100.0f);
	// The fill grows from the left end and sits just proud of the backing on both faces.
	const float FillLength = FMath::Max(0.5f, HiddenTrapBarSize.X * Progress);
	BarFill->SetRelativeLocation(FVector(-HiddenTrapBarSize.X * 0.5f + FillLength * 0.5f, 0.0f, BarZ));
	BarFill->SetRelativeScale3D(FVector(FillLength, HiddenTrapBarSize.Y + 1.0f, HiddenTrapBarSize.Z + 1.0f) / 100.0f);
}

bool AHiddenTrapHandle::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return IsValid(Hazard) && Hazard->CanWorkOnTrap(TrapIndex, InteractingCharacter);
}

FText AHiddenTrapHandle::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return IsValid(Hazard) ? Hazard->GetTrapPrompt(TrapIndex, InteractingCharacter) : FText::GetEmpty();
}

void AHiddenTrapHandle::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (HasAuthority() && IsValid(Hazard))
	{
		Hazard->WorkOnTrap(TrapIndex, InteractingCharacter);
	}
}

void AHiddenTrapHandle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AHiddenTrapHandle, Hazard);
	DOREPLIFETIME(AHiddenTrapHandle, TrapIndex);
}
