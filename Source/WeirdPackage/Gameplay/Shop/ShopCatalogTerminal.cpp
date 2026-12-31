// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShopCatalogTerminal.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Shop/ShopItemBox.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"

#define LOCTEXT_NAMESPACE "ShopCatalogTerminal"

AShopCatalogTerminal::AShopCatalogTerminal()
{
	bReplicates = true;
	ItemBoxClass = AShopItemBox::StaticClass();

	InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
	SetRootComponent(InteractionVolume);
	InteractionVolume->SetBoxExtent(FVector(35.0f, 45.0f, 70.0f));
	InteractionVolume->SetRelativeLocation(FVector::ZeroVector);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	// The parcel vending machine (진우 picked concept C, 2026-12-09; SourceArt/shop_props): 66 x 90 x 182 cm, pivot on
	// the floor, front +X. The actor stands 70 up (as the old 140 cm placeholder did), so the body sits 70 down.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(InteractionVolume);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MachineMesh(TEXT("/Game/Shop/Props/SM_ShopVendingMachine.SM_ShopVendingMachine"));
	if (MachineMesh.Succeeded())
	{
		Body->SetStaticMesh(MachineMesh.Object);
	}
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, -70.0f));
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	// Ordered boxes come out in front of the pickup flap (low on the machine's front).
	DeliveryPoint = CreateDefaultSubobject<USceneComponent>(TEXT("DeliveryPoint"));
	DeliveryPoint->SetupAttachment(InteractionVolume);
	DeliveryPoint->SetRelativeLocation(FVector(70.0f, 0.0f, -40.0f));
}

bool AShopCatalogTerminal::IsShopOpen() const
{
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	return GameState && GameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch;
}

bool AShopCatalogTerminal::CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return IsShopOpen() && CatalogItems.Num() > 0;
}

FText AShopCatalogTerminal::GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const
{
	return LOCTEXT("Prompt", "주문 카탈로그 [E]");
}

void AShopCatalogTerminal::Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter)
{
	if (!HasAuthority() || !InteractingCharacter || !IsShopOpen())
	{
		return;
	}
	if (AWeirdPackagePlayerController* Controller = Cast<AWeirdPackagePlayerController>(InteractingCharacter->GetController()))
	{
		Controller->ClientOpenShopCatalog(this);
	}
}

bool AShopCatalogTerminal::TryPurchase(AWeirdPackagePlayerController* Buyer, UShopItemDefinition* Item, int32 ColorIndex, FText& OutMessage)
{
	if (!HasAuthority() || !Item || !CatalogItems.Contains(Item))
	{
		OutMessage = LOCTEXT("NotInCatalog", "카탈로그에 없는 물건입니다");
		return false;
	}
	if (!IsShopOpen())
	{
		OutMessage = LOCTEXT("Closed", "출발한 뒤에는 주문할 수 없습니다");
		return false;
	}
	const APawn* BuyerPawn = Buyer ? Buyer->GetPawn() : nullptr;
	// -WPShopShot: the auto test orders from wherever its client stands.
	static const bool bOrderFromAnywhere = FParse::Param(FCommandLine::Get(), TEXT("WPShopShot"));
	if (!BuyerPawn || (!bOrderFromAnywhere && FVector::Dist(BuyerPawn->GetActorLocation(), GetActorLocation()) > MaxOrderDistance))
	{
		OutMessage = LOCTEXT("TooFar", "단말기에서 너무 멉니다");
		return false;
	}
	if (Item->Effect == EShopItemEffect::HandCart)
	{
		// A team tool: carts standing anywhere, boxes not opened yet and orders on the way all count.
		int32 Owned = 0;
		for (const UShopItemDefinition* Pending : PendingItems)
		{
			Owned += (Pending && Pending->Effect == EShopItemEffect::HandCart) ? 1 : 0;
		}
		for (TActorIterator<ADeliveryHandCart> It(GetWorld()); It; ++It)
		{
			++Owned;
		}
		for (TActorIterator<AShopItemBox> It(GetWorld()); It; ++It)
		{
			Owned += (!It->IsOpened() && It->GetItem() && It->GetItem()->Effect == EShopItemEffect::HandCart) ? 1 : 0;
		}
		if (Owned >= Item->MaxCount)
		{
			OutMessage = FText::Format(LOCTEXT("CartLimit", "손수레는 팀에 {0}대까지입니다"), Item->MaxCount);
			return false;
		}
	}
	AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	if (!GameState || !GameState->TrySpendTeamMoney(Item->Price))
	{
		OutMessage = LOCTEXT("NoMoney", "팀 지갑이 모자랍니다");
		return false;
	}

	PendingItems.Add(Item);
	PendingColors.Add(Item->UsesColorChoice() ? FMath::Clamp(ColorIndex, 0, Item->ColorChoices.Num() - 1) : INDEX_NONE);
	if (!GetWorldTimerManager().IsTimerActive(DeliveryTimerHandle))
	{
		GetWorldTimerManager().SetTimer(DeliveryTimerHandle, this, &AShopCatalogTerminal::DeliverNext, DeliveryDelay, false);
	}
	UE_LOG(LogTemp, Display, TEXT("[Shop] ordered %s for %d, money left %d"), *Item->ItemId.ToString(), Item->Price, GameState->TeamMoney);
	OutMessage = FText::Format(LOCTEXT("Ordered", "{0} 주문 완료 · 곧 나옵니다"), Item->DisplayName);
	return true;
}

void AShopCatalogTerminal::AppendPendingOrders(TArray<TObjectPtr<UShopItemDefinition>>& OutItems, TArray<int32>& OutColorIndices) const
{
	OutItems.Append(PendingItems);
	OutColorIndices.Append(PendingColors);
}

void AShopCatalogTerminal::QueuePaidOrders(const TArray<TObjectPtr<UShopItemDefinition>>& Items, const TArray<int32>& ColorIndices)
{
	if (!HasAuthority())
	{
		return;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index])
		{
			PendingItems.Add(Items[Index]);
			PendingColors.Add(ColorIndices.IsValidIndex(Index) ? ColorIndices[Index] : INDEX_NONE);
		}
	}
	if (!PendingItems.IsEmpty() && !GetWorldTimerManager().IsTimerActive(DeliveryTimerHandle))
	{
		GetWorldTimerManager().SetTimer(DeliveryTimerHandle, this, &AShopCatalogTerminal::DeliverNext, DeliveryDelay, false);
	}
}

void AShopCatalogTerminal::DeliverNext()
{
	if (PendingItems.IsEmpty())
	{
		return;
	}
	UShopItemDefinition* Item = PendingItems[0];
	PendingItems.RemoveAt(0);
	const int32 ColorIndex = PendingColors.IsEmpty() ? INDEX_NONE : PendingColors[0];
	if (!PendingColors.IsEmpty())
	{
		PendingColors.RemoveAt(0);
	}

	// Boxes drop in a small 3 x 2 pattern around the delivery point so they do not land inside each other.
	const int32 Spot = DeliveredCount++ % 6;
	const FVector Offset((Spot / 3) * 50.0f, ((Spot % 3) - 1) * 50.0f, 0.0f);
	const FVector Location = DeliveryPoint->GetComponentLocation() + GetActorRotation().RotateVector(Offset);
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	UClass* BoxClass = ItemBoxClass ? ItemBoxClass.Get() : AShopItemBox::StaticClass();
	if (AShopItemBox* Box = GetWorld()->SpawnActor<AShopItemBox>(BoxClass, Location, GetActorRotation(), SpawnParameters))
	{
		Box->SetItem(Item, ColorIndex);
		UE_LOG(LogTemp, Display, TEXT("[Shop] delivered %s at %s"), *Item->ItemId.ToString(), *Location.ToCompactString());
		BP_OnBoxDelivered(Box);
	}

	if (!PendingItems.IsEmpty())
	{
		GetWorldTimerManager().SetTimer(DeliveryTimerHandle, this, &AShopCatalogTerminal::DeliverNext, DeliverySpacing, false);
	}
}

#undef LOCTEXT_NAMESPACE
