// Copyright Epic Games, Inc. All Rights Reserved.

#include "YardGate.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NeighborhoodGenerator.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Gap width the leaf meshes were made for. */
	constexpr float LeafMeshGateWidth = 220.0f;
	constexpr float GateOpenAngle = 88.0f;
	/** Half thickness of the shut gate. */
	constexpr float GateHalfDepth = 4.0f;
	/** How close a carried package or a cart has to be to count as leaning on the gate. */
	constexpr float PackageContact = 10.0f;
	/** A thrown package is caught this far ahead of the gate, before it bounces off. */
	constexpr float PackageReach = 45.0f;
}

AYardGate::AYardGate()
{
	PrimaryActorTick.bCanEverTick = true;

	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);

	// Assets: Content/Python/configure_yard_gates_assets.py.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LeftMesh(TEXT("/Game/Neighborhood/YardGates/SM_GardenGate_Left.SM_GardenGate_Left"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RightMesh(TEXT("/Game/Neighborhood/YardGates/SM_GardenGate_Right.SM_GardenGate_Right"));
	auto MakeLeaf = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Leaf = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Leaf->SetupAttachment(HazardRoot);
		Leaf->SetStaticMesh(Mesh);
		Leaf->SetCollisionProfileName(TEXT("BlockAll"));
		return Leaf;
	};
	LeafLeft = MakeLeaf(TEXT("LeafLeft"), LeftMesh.Object);
	LeafRight = MakeLeaf(TEXT("LeafRight"), RightMesh.Object);
}

void AYardGate::BeginPlay()
{
	// Stand in the fence gap, facing the road (+X).
	if (HasAuthority() && HasYard())
	{
		SetActorLocationAndRotation(YardToWorld(FVector(YardHalfSize, 0.0f, 0.0f)), YardFrame.GetRotation());
	}
	Super::BeginPlay();

	GateWidth = IsValid(Generator) ? Generator->GateWidth : FallbackGateWidth;
	LeafLeft->SetRelativeLocation(FVector(0.0f, -GateWidth * 0.5f, 0.0f));
	LeafRight->SetRelativeLocation(FVector(0.0f, GateWidth * 0.5f, 0.0f));
	// The same paint as the picket fence, whatever colour the generator gives it.
	UMaterialInstanceDynamic* Paint = nullptr;
	if (UMaterialInterface* BaseMaterial = IsValid(Generator)
		? LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")) : nullptr)
	{
		Paint = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Paint->SetVectorParameterValue(TEXT("Color"), Generator->FenceColor);
	}
	for (UStaticMeshComponent* Leaf : {LeafLeft.Get(), LeafRight.Get()})
	{
		Leaf->SetRelativeScale3D(FVector(1.0f, GateWidth / LeafMeshGateWidth, 1.0f));
		if (Paint)
		{
			Leaf->SetMaterialByName(TEXT("GateWhite"), Paint);
		}
	}
	// Joining later (or becoming relevant again) shows the gate where it stands.
	Swing = OpenSide * -GateOpenAngle;
	LeafLeft->SetRelativeRotation(FRotator(0.0f, Swing, 0.0f));
	LeafRight->SetRelativeRotation(FRotator(0.0f, -Swing, 0.0f));
	SetLeavesSolid(OpenSide == 0);
}

void AYardGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		if (OpenSide == 0)
		{
			UpdatePush(DeltaSeconds);
		}
		else
		{
			UpdateAutoClose(DeltaSeconds);
		}
	}
	UpdateLeaves(DeltaSeconds);
}

void AYardGate::SetOpenSide(int32 NewSide)
{
	if (OpenSide == NewSide)
	{
		return;
	}
	OpenSide = NewSide;
	AloneTime = 0.0f;
	PushedFor = 0.0f;
	PushingCharacter = nullptr;
	OnRep_OpenSide();
	ForceNetUpdate();
}

void AYardGate::OnRep_OpenSide()
{
	OnGateMoved();
	BP_OnGateMoved(OpenSide != 0);
}

int32 AYardGate::SideAwayFrom(const FVector& WorldLocation) const
{
	// A hedge maze grows right up to the fence: there the leaves only have room toward the road.
	if (IsValid(Generator) && Generator->Houses.IsValidIndex(HouseIndex)
		&& Generator->Houses[HouseIndex].Hazards.Contains(EYardHazardType::HedgeMaze))
	{
		return 1;
	}
	return GetActorTransform().InverseTransformPosition(WorldLocation).X >= 0.0f ? -1 : 1;
}

void AYardGate::FindThingsAtGate(float HalfDepth, TArray<AActor*>& OutThings) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YardGatePackages), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, GateHeight * 0.5f)), GetActorQuat(),
		FCollisionObjectQueryParams(ECC_PhysicsBody), FCollisionShape::MakeBox(FVector(HalfDepth, GateWidth * 0.5f - 5.0f, GateHeight * 0.5f)), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (IsValid(Actor) && (Actor->IsA<ADeliveryPackage>() || Actor->IsA<ADeliveryHandCart>()))
		{
			OutThings.AddUnique(Actor);
		}
	}
}

void AYardGate::UpdatePush(float DeltaSeconds)
{
	PushingCharacter = nullptr;
	if (!CanPushOpen())
	{
		PushedFor = 0.0f;
		return;
	}
	TArray<AActor*> Things;
	FindThingsAtGate(PackageReach, Things);
	if (Things.IsEmpty())
	{
		PushedFor = 0.0f;
		return;
	}
	TArray<AActor*> Touching;
	FindThingsAtGate(GateHalfDepth + PackageContact, Touching);
	const FVector Forward = GetActorForwardVector();
	for (AActor* Thing : Things)
	{
		const ADeliveryPackage* Package = Cast<ADeliveryPackage>(Thing);
		const ADeliveryHandCart* Cart = Cast<ADeliveryHandCart>(Thing);
		AWeirdPackageCharacter* Holder = Package ? Package->HoldingCharacter.Get() : Cart->GetPusher();
		if (IsValid(Holder))
		{
			// From the moment it is this close, the box is between its carrier and the gate.
			PushingCharacter = Holder;
			if (Touching.Contains(Thing))
			{
				PushedFor += DeltaSeconds;
				if (PushedFor >= PushTime)
				{
					SetOpenSide(SideAwayFrom(Holder->GetActorLocation()));
				}
				return;
			}
		}
		else
		{
			// Flying at the gate, from whichever side it is on.
			const FVector Location = Thing->GetActorLocation();
			const float Toward = GetActorTransform().InverseTransformPosition(Location).X >= 0.0f ? -1.0f : 1.0f;
			if ((Thing->GetVelocity() | Forward) * Toward >= ThrowOpenSpeed)
			{
				SetOpenSide(SideAwayFrom(Location));
				return;
			}
		}
	}
	PushedFor = 0.0f;
}

void AYardGate::UpdateAutoClose(float DeltaSeconds)
{
	AloneTime = IsAnyPlayerWithin(AutoCloseDistance) || IsGatewayOccupied() ? 0.0f : AloneTime + DeltaSeconds;
	if (AloneTime >= AutoCloseDelay)
	{
		SetOpenSide(0);
	}
}

bool AYardGate::IsAnyPlayerWithin(float Distance) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (Pawn && FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) <= Distance)
		{
			return true;
		}
	}
	return false;
}

bool AYardGate::IsGatewayOccupied(const AActor* Ignored) const
{
	const float HalfGap = GateWidth * 0.5f;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (!Pawn || Pawn == Ignored)
		{
			continue;
		}
		const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
		if (FMath::Abs(Local.X) <= HalfGap + 40.0f && FMath::Abs(Local.Y) <= HalfGap + 20.0f)
		{
			return true;
		}
	}
	TArray<AActor*> Things;
	FindThingsAtGate(GateHalfDepth + PackageContact, Things);
	return !Things.IsEmpty();
}

void AYardGate::UpdateLeaves(float DeltaSeconds)
{
	const float Target = OpenSide * -GateOpenAngle;
	if (Swing != Target)
	{
		Swing = FMath::FInterpConstantTo(Swing, Target, DeltaSeconds, GetSwingSpeed());
		LeafLeft->SetRelativeRotation(FRotator(0.0f, Swing, 0.0f));
		LeafRight->SetRelativeRotation(FRotator(0.0f, -Swing, 0.0f));
	}

	const bool bShut = OpenSide == 0 && Swing == 0.0f;
	if (bShut == bLeavesSolid)
	{
		return;
	}
	if (bShut)
	{
		// Never close solid leaves on somebody standing in the gateway.
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(YardGateLeaves), false, this);
		if (GetWorld()->OverlapAnyTestByObjectType(GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, GateHeight * 0.5f)), GetActorQuat(),
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(GateHalfDepth, GateWidth * 0.5f, GateHeight * 0.5f)), Params))
		{
			return;
		}
	}
	SetLeavesSolid(bShut);
}

void AYardGate::SetLeavesSolid(bool bSolid)
{
	bLeavesSolid = bSolid;
	for (UStaticMeshComponent* Leaf : {LeafLeft.Get(), LeafRight.Get()})
	{
		// Open or swinging leaves stop nothing, but can still be looked at to interact.
		Leaf->SetCollisionResponseToAllChannels(bSolid ? ECR_Block : ECR_Ignore);
		Leaf->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
}

FText AYardGate::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return IsGateOpen()
		? NSLOCTEXT("YardGate", "PromptClose", "대문 닫기")
		: NSLOCTEXT("YardGate", "PromptOpen", "대문 열기");
}

void AYardGate::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !IsValid(InteractingCharacter))
	{
		return;
	}
	if (!IsGateOpen())
	{
		SetOpenSide(SideAwayFrom(InteractingCharacter->GetActorLocation()));
	}
	else if (!IsGatewayOccupied(InteractingCharacter))
	{
		SetOpenSide(0);
	}
}

void AYardGate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AYardGate, OpenSide);
}
