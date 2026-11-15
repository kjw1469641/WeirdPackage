// Copyright Epic Games, Inc. All Rights Reserved.

#include "HiddenTrapHazard.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Trap blockout in cm. */
	constexpr float HiddenTrapPlateRadius = 26.0f;
	constexpr float HiddenTrapPlateHeight = 3.0f;
	const FVector HiddenTrapJawSize(44.0f, 4.0f, 14.0f);
	/** Room kept free in front of the door (delivery zone) and inside the fence. */
	constexpr float HiddenTrapDoorClearance = 220.0f;
	constexpr float HiddenTrapFenceClearance = 60.0f;
	constexpr float HiddenTrapPathHalfWidth = 110.0f;
}

AHiddenTrapHazard::AHiddenTrapHazard()
{
	PrimaryActorTick.bCanEverTick = true;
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

bool AHiddenTrapHazard::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (!IsValid(InteractingCharacter))
	{
		return false;
	}
	if (FindTrapFor(InteractingCharacter) != INDEX_NONE)
	{
		return true;
	}
	const FTransform Frame = GetActorTransform();
	return Traps.ContainsByPredicate([this, &Frame, InteractingCharacter](const FHiddenTrap& Trap)
	{
		return Trap.State == 1
			&& FVector::Dist2D(Frame.TransformPosition(Trap.YardLocation), InteractingCharacter->GetActorLocation()) <= HelpDistance;
	});
}

FText AHiddenTrapHazard::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	const int32 OwnTrap = FindTrapFor(InteractingCharacter);
	if (OwnTrap != INDEX_NONE)
	{
		return FText::Format(NSLOCTEXT("HiddenTrap", "PromptStruggle", "덫에서 빠져나오기 ({0}%)"),
			FText::AsNumber(FMath::RoundToInt(Traps[OwnTrap].Progress * 100.0f)));
	}
	return NSLOCTEXT("HiddenTrap", "PromptPry", "덫 벌려서 풀어주기");
}

void AHiddenTrapHazard::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !IsValid(InteractingCharacter))
	{
		return;
	}
	// The trapped player works on their own trap; anyone else helps the nearest trapped teammate.
	int32 TrapIndex = FindTrapFor(InteractingCharacter);
	const bool bSelf = TrapIndex != INDEX_NONE;
	if (!bSelf)
	{
		const FTransform Frame = GetActorTransform();
		float BestDistance = HelpDistance;
		for (int32 Index = 0; Index < Traps.Num(); ++Index)
		{
			const float Distance = FVector::Dist2D(Frame.TransformPosition(Traps[Index].YardLocation), InteractingCharacter->GetActorLocation());
			if (Traps[Index].State == 1 && Distance <= BestDistance)
			{
				BestDistance = Distance;
				TrapIndex = Index;
			}
		}
	}
	if (TrapIndex == INDEX_NONE)
	{
		return;
	}
	FHiddenTrap& Trap = Traps[TrapIndex];
	Trap.Progress += 1.0f / static_cast<float>(bSelf ? SelfEscapePresses : FMath::Max(1, HelperPresses));
	if (Trap.Progress >= 1.0f - KINDA_SMALL_NUMBER)
	{
		ReleaseTrap(TrapIndex);
		return;
	}
	MulticastStruggle(TrapIndex, Trap.Progress);
	ForceNetUpdate();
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

	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* TrapMaterial = BaseMaterial ? UMaterialInstanceDynamic::Create(BaseMaterial, this) : nullptr;
	if (TrapMaterial)
	{
		TrapMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(SteelColor, GrassColor, Camouflage));
	}

	auto MakePart = [this, TrapMaterial](UStaticMesh* Mesh, const TCHAR* Prefix, int32 Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("%s%d"), Prefix, Index));
		Part->SetupAttachment(HazardRoot);
		Part->SetStaticMesh(Mesh);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCastShadow(false);
		// Visible to the interaction trace only, so a held trap can be pried; nobody trips over it.
		Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		if (TrapMaterial)
		{
			Part->SetMaterial(0, TrapMaterial);
		}
		Part->RegisterComponent();
		return Part;
	};
	for (int32 Index = 0; Index < Traps.Num(); ++Index)
	{
		TrapBases.Add(MakePart(Cylinder, TEXT("TrapBase"), Index));
		TrapJawsLeft.Add(MakePart(Cube, TEXT("TrapJawL"), Index));
		TrapJawsRight.Add(MakePart(Cube, TEXT("TrapJawR"), Index));
	}
	UpdateVisuals();
}

void AHiddenTrapHazard::UpdateVisuals()
{
	for (int32 Index = 0; Index < Traps.Num() && Index < TrapBases.Num(); ++Index)
	{
		const FHiddenTrap& Trap = Traps[Index];
		const FVector Base = Trap.YardLocation + FVector(0.0f, 0.0f, -BuryDepth);
		TrapBases[Index]->SetRelativeLocation(Base + FVector(0.0f, 0.0f, HiddenTrapPlateHeight * 0.5f));
		TrapBases[Index]->SetRelativeScale3D(FVector(HiddenTrapPlateRadius * 2.0f, HiddenTrapPlateRadius * 2.0f, HiddenTrapPlateHeight) / 100.0f);

		// Armed: jaws lie open, flat on either side. Shut: they stand up and meet in the middle.
		const bool bShut = Trap.State != 0;
		for (const float Side : {-1.0f, 1.0f})
		{
			UStaticMeshComponent* Jaw = Side < 0.0f ? TrapJawsLeft[Index] : TrapJawsRight[Index];
			const FVector Offset = bShut
				? FVector(0.0f, Side * HiddenTrapJawSize.Y * 0.5f, HiddenTrapPlateHeight + HiddenTrapJawSize.Z * 0.5f)
				: FVector(0.0f, Side * (HiddenTrapPlateRadius - 4.0f), HiddenTrapPlateHeight + HiddenTrapJawSize.Y * 0.5f);
			Jaw->SetRelativeLocation(Base + Offset);
			Jaw->SetRelativeRotation(bShut ? FRotator::ZeroRotator : FRotator(0.0f, 0.0f, 90.0f));
			Jaw->SetRelativeScale3D(HiddenTrapJawSize / 100.0f);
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
