// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShopItemBox.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

#define LOCTEXT_NAMESPACE "ShopItemBox"

AShopItemBox::AShopItemBox()
{
	bReplicates = true;
	SetReplicatingMovement(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	// A lidded plastic tote in the item's colour (진우 picked concept C, 2026-12-09; SourceArt/shop_props), about
	// 42 x 42 x 38 cm with its pivot at the centre. It falls and can be pushed around; the interaction ray hits it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ToteMesh(TEXT("/Game/Shop/Props/SM_ShopTote.SM_ShopTote"));
	if (ToteMesh.Succeeded())
	{
		Mesh->SetStaticMesh(ToteMesh.Object);
	}
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetSimulatePhysics(true);
}

void AShopItemBox::BeginPlay()
{
	Super::BeginPlay();
	// Not in the constructor: the physical material is not available during CDO construction.
	Mesh->SetMassOverrideInKg(NAME_None, 4.0f, true);
	ApplyLook();
}

void AShopItemBox::SetItem(UShopItemDefinition* NewItem, int32 NewColorIndex)
{
	if (!HasAuthority())
	{
		return;
	}
	Item = NewItem;
	ColorIndex = NewColorIndex;
	ApplyLook();
}

void AShopItemBox::OnRep_Item()
{
	ApplyLook();
}

void AShopItemBox::ApplyLook()
{
	if (!Item || !Mesh)
	{
		return;
	}
	// The tote's body slot (MI_Shop_ToteBody, on M_WarehouseTile) takes the item colour; handles and label stay.
	const int32 BodySlot = FMath::Max(0, Mesh->GetMaterialIndex(TEXT("ToteBody")));
	if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(BodySlot))
	{
		// A cosmetic box shows the colour that was picked.
		const FLinearColor Tint = Item->UsesColorChoice() && Item->ColorChoices.IsValidIndex(ColorIndex) ? Item->ColorChoices[ColorIndex] : Item->BoxColor;
		Material->SetVectorParameterValue(TEXT("TileColor"), Tint);
		Material->SetVectorParameterValue(TEXT("Color"), Tint);
	}
}

bool AShopItemBox::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return Item && !bOpened && InteractingCharacter && InteractingCharacter->StatsComponent;
}

FText AShopItemBox::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	if (!Item)
	{
		return FText::GetEmpty();
	}
	FText Reason;
	if (InteractingCharacter && InteractingCharacter->StatsComponent && !InteractingCharacter->StatsComponent->CanApplyShopItem(Item, Reason))
	{
		return FText::Format(LOCTEXT("BlockedPrompt", "{0} · {1}"), Item->DisplayName, Reason);
	}
	return FText::Format(LOCTEXT("OpenPrompt", "{0} 상자 열기 [E]"), Item->DisplayName);
}

void AShopItemBox::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || bOpened || !Item || !InteractingCharacter || !InteractingCharacter->StatsComponent)
	{
		return;
	}
	if (Item->Effect == EShopItemEffect::HandCart)
	{
		// The box opens into a hand cart standing where the box was, handle toward the opener.
		const FVector Location = FVector(GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z - Mesh->Bounds.BoxExtent.Z + 1.0f);
		const FRotator Facing(0.0f, (Location - InteractingCharacter->GetActorLocation()).Rotation().Yaw, 0.0f);
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (!GetWorld()->SpawnActor<ADeliveryHandCart>(ADeliveryHandCart::StaticClass(), Location, Facing, Parameters))
		{
			return;
		}
	}
	else if (!InteractingCharacter->StatsComponent->ApplyShopItem(Item, ColorIndex))
	{
		return;
	}
	bOpened = true;
	UE_LOG(LogTemp, Display, TEXT("[Shop] %s opened by %s"), *Item->ItemId.ToString(), *GetNameSafe(InteractingCharacter));
	MulticastOpened(InteractingCharacter);
	SetLifeSpan(0.2f);
}

void AShopItemBox::MulticastOpened_Implementation(AWeirdPackageCharacter* Opener)
{
	bOpened = true;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	BP_OnOpened(Opener);
}

void AShopItemBox::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShopItemBox, Item);
	DOREPLIFETIME(AShopItemBox, ColorIndex);
}

#undef LOCTEXT_NAMESPACE
