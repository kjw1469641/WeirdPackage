// Copyright Epic Games, Inc. All Rights Reserved.

#include "CourierWardrobe.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Player/CourierLookDefinition.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

#define LOCTEXT_NAMESPACE "CourierWardrobe"

ACourierWardrobe::ACourierWardrobe()
{
	bReplicates = true;

	// 80 cm wide, 55 deep, 200 tall; the pivot on the floor at its middle, the mirror facing +X.
	InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
	SetRootComponent(InteractionVolume);
	InteractionVolume->SetBoxExtent(FVector(30.0f, 42.0f, 100.0f));
	InteractionVolume->SetRelativeLocation(FVector(0.0f, 0.0f, 100.0f));
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Shape(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ShapeMaterial = Shape.Succeeded() ? Shape.Object : nullptr;

	// The engine cube is 100 cm with its pivot in the middle.
	Cabinet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabinet"));
	Cabinet->SetupAttachment(InteractionVolume);
	Cabinet->SetRelativeScale3D(FVector(0.55f, 0.8f, 2.0f));
	Cabinet->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Cabinet->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	Mirror = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mirror"));
	Mirror->SetupAttachment(InteractionVolume);
	Mirror->SetRelativeLocation(FVector(28.0f, 0.0f, 8.0f));
	Mirror->SetRelativeScale3D(FVector(0.02f, 0.6f, 1.6f));
	Mirror->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (CubeMesh.Succeeded())
	{
		Cabinet->SetStaticMesh(CubeMesh.Object);
		Mirror->SetStaticMesh(CubeMesh.Object);
	}
}

void ACourierWardrobe::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (!ShapeMaterial)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Material = Cabinet->CreateDynamicMaterialInstance(0, ShapeMaterial))
	{
		Material->SetVectorParameterValue(TEXT("Color"), CabinetColor);
	}
	if (UMaterialInstanceDynamic* Material = Mirror->CreateDynamicMaterialInstance(0, ShapeMaterial))
	{
		Material->SetVectorParameterValue(TEXT("Color"), MirrorColor);
	}
}

int32 ACourierWardrobe::NextLook(const AWeirdPackageCharacter* Character)
{
	const int32 Count = Character ? Character->GetCourierLookCount() : 0;
	if (Count <= 0)
	{
		return INDEX_NONE;
	}
	const int32 Current = Character->StatsComponent ? Character->StatsComponent->Upgrades.CourierLook : 0;
	return (FMath::Clamp(Current, 0, Count - 1) + 1) % Count;
}

bool ACourierWardrobe::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return InteractingCharacter && InteractingCharacter->StatsComponent && InteractingCharacter->GetCourierLookCount() > 1
		&& !InteractingCharacter->IsRagdolling();
}

FText ACourierWardrobe::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	const int32 Next = NextLook(InteractingCharacter);
	const UCourierLookDefinition* Look = Next != INDEX_NONE ? InteractingCharacter->CourierLooks[Next].Get() : nullptr;
	if (!Look || Look->DisplayName.IsEmpty())
	{
		return LOCTEXT("ChangePrompt", "캐릭터 바꾸기 [E]");
	}
	return FText::Format(LOCTEXT("ChangeToPrompt", "{0}(으)로 바꾸기 [E]"), Look->DisplayName);
}

void ACourierWardrobe::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !CanInteract_Implementation(InteractingCharacter))
	{
		return;
	}
	InteractingCharacter->StatsComponent->SetCourierLook(NextLook(InteractingCharacter));
}

#undef LOCTEXT_NAMESPACE
