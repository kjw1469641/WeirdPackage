// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryDropoffZone.h"

#include "DeliveryPackage.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"


ADeliveryDropoffZone::ADeliveryDropoffZone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	AcceptanceVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("AcceptanceVolume"));
	SetRootComponent(AcceptanceVolume);
	AcceptanceVolume->SetBoxExtent(FVector(100.0f, 100.0f, 75.0f));
	AcceptanceVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AcceptanceVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	AcceptanceVolume->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	AcceptanceVolume->OnComponentBeginOverlap.AddDynamic(this, &ADeliveryDropoffZone::HandleAcceptanceOverlap);
	AcceptanceVolume->OnComponentEndOverlap.AddDynamic(this, &ADeliveryDropoffZone::HandleAcceptanceEndOverlap);

	AddressText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("AddressText"));
	AddressText->SetupAttachment(AcceptanceVolume);
	AddressText->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));
	AddressText->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
	AddressText->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	AddressText->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
	AddressText->SetWorldSize(28.0f);
	AddressText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AddressText->SetTextRenderColor(FColor(232, 190, 96));

	// Plate boxes sit just behind the text (TextRender faces its local +X) and are sized to it at runtime.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlateCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakePlatePart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(AddressText);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		if (PlateCube.Succeeded())
		{
			Part->SetStaticMesh(PlateCube.Object);
		}
		return Part;
	};
	PlateFrame = MakePlatePart(TEXT("PlateFrame"));
	PlateFace = MakePlatePart(TEXT("PlateFace"));
}

void ADeliveryDropoffZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshAddressDisplay();
}

void ADeliveryDropoffZone::ConfigureDeliveryAddress(FName NewAddressId, const FText& NewDisplayAddress, const FText& NewPlateLabel)
{
	if (!HasAuthority())
	{
		return;
	}

	DeliveryAddressId = NewAddressId;
	DisplayAddress = NewDisplayAddress;
	PlateLabel = NewPlateLabel;
	RefreshAddressDisplay();
	ForceNetUpdate();
}

void ADeliveryDropoffZone::SetPlateSurfaceOffset(float NewOffset)
{
	if (!HasAuthority())
	{
		return;
	}

	PlateSurfaceOffset = NewOffset;
	RefreshAddressDisplay();
	ForceNetUpdate();
}

void ADeliveryDropoffZone::SetAddressPlateVisible(bool bVisible)
{
	if (!HasAuthority())
	{
		return;
	}

	bShowAddressPlate = bVisible;
	RefreshAddressDisplay();
	ForceNetUpdate();
}

void ADeliveryDropoffZone::OnRep_DeliveryAddress()
{
	RefreshAddressDisplay();
}

void ADeliveryDropoffZone::RefreshAddressDisplay()
{
	if (!AddressText)
	{
		return;
	}

	FText ResolvedAddress = PlateLabel;
	if (ResolvedAddress.IsEmptyOrWhitespace())
	{
		ResolvedAddress = DisplayAddress.IsEmptyOrWhitespace() ? FText::FromName(DeliveryAddressId) : DisplayAddress;
	}
	AddressText->SetText(ResolvedAddress);
	if (!bHasAddressTextBaseLocation)
	{
		AddressTextBaseLocation = AddressText->GetRelativeLocation();
		bHasAddressTextBaseLocation = true;
	}
	AddressText->SetRelativeLocation(AddressTextBaseLocation - AddressText->GetRelativeRotation().Vector() * PlateSurfaceOffset);
	const bool bVisible = bShowAddressText && bShowAddressPlate && !ResolvedAddress.IsEmptyOrWhitespace();
	AddressText->SetVisibility(bVisible, true);
	if (!bVisible || !PlateFace || !PlateFrame)
	{
		return;
	}

	// Size the plate to the text: Y is width and Z is height in the text's local space.
	ApplyPlateColors();
	const FVector TextSize = AddressText->GetTextLocalSize();
	const FVector FaceSize(1.5f, TextSize.Y + PlatePadding.X * 2.0f, TextSize.Z + PlatePadding.Y * 2.0f);
	const FVector FrameSize(2.0f, FaceSize.Y + PlateFrameWidth * 2.0f, FaceSize.Z + PlateFrameWidth * 2.0f);
	PlateFace->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(-1.0f, 0.0f, 0.0f), FaceSize / 100.0f));
	PlateFrame->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(-1.6f, 0.0f, 0.0f), FrameSize / 100.0f));
}

void ADeliveryDropoffZone::ApplyPlateColors()
{
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMaterial)
	{
		return;
	}
	if (!PlateFaceMaterial)
	{
		PlateFaceMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		PlateFace->SetMaterial(0, PlateFaceMaterial);
	}
	if (!PlateFrameMaterial)
	{
		PlateFrameMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		PlateFrame->SetMaterial(0, PlateFrameMaterial);
	}
	PlateFaceMaterial->SetVectorParameterValue(TEXT("Color"), PlateFaceColor);
	PlateFrameMaterial->SetVectorParameterValue(TEXT("Color"), PlateFrameColor);
}

void ADeliveryDropoffZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		TryAcceptSettledPackages(DeltaSeconds);
	}
}

void ADeliveryDropoffZone::HandleAcceptanceOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority())
	{
		return;
	}

	ADeliveryPackage* DeliveryPackage = Cast<ADeliveryPackage>(OtherActor);
	if (!DeliveryPackage || DeliveryPackage->bIsLost)
	{
		return;
	}

	if (DeliveryPackage->bIsMirrorDecoy
		|| DeliveryPackage->bIsDetonated
		|| DeliveryPackage->DeliveryAddressId != DeliveryAddressId)
	{
		MulticastPackageRejected(DeliveryPackage);
		return;
	}

	OverlappingPackages.Add(DeliveryPackage);
	SettleStates.Add(DeliveryPackage, { DeliveryPackage->GetActorLocation(), 0.0f });
}

void ADeliveryDropoffZone::HandleAcceptanceEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	ADeliveryPackage* DeliveryPackage = Cast<ADeliveryPackage>(OtherActor);
	if (!DeliveryPackage || DeliveryPackage->DeliveryAddressId != DeliveryAddressId)
	{
		return;
	}

	OverlappingPackages.Remove(DeliveryPackage);
	SettleStates.Remove(DeliveryPackage);
	RemoveDeliveredPackage(DeliveryPackage);
}

void ADeliveryDropoffZone::TryAcceptSettledPackages(float DeltaSeconds)
{
	for (auto It = OverlappingPackages.CreateIterator(); It; ++It)
	{
		ADeliveryPackage* DeliveryPackage = It->Get();
		if (!IsValid(DeliveryPackage) || DeliveryPackage->bIsLost)
		{
			SettleStates.Remove(*It);
			It.RemoveCurrent();
			continue;
		}

		// By place, not by speed: a box touching a player shakes without moving off (see MaximumSettleDrift).
		const FVector Place = DeliveryPackage->GetActorLocation();
		FSettleState& Settle = SettleStates.FindOrAdd(DeliveryPackage);
		if (DeliveryPackage->HoldingCharacter || FVector::DistSquared(Place, Settle.Place) > FMath::Square(MaximumSettleDrift))
		{
			Settle.Place = Place;
			Settle.Time = 0.0f;
			continue;
		}
		Settle.Time += DeltaSeconds;
		if (Settle.Time < RequiredSettleTime || !DeliveryPackage->SetDeliveryZonePresence(this, true))
		{
			continue;
		}

		if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
		{
			DeliveryGameState->AddRoundRatingDelta(DeliveryPackage->DeliveryRatingReward);
			DeliveryGameState->RegisterDeliveredPackage(DeliveryPackage);
			DeliveryGameState->SetPackageDeliveredForManifest(DeliveryPackage, true);
		}

		MulticastPackageAccepted(DeliveryPackage);
	}
}

void ADeliveryDropoffZone::RemoveDeliveredPackage(ADeliveryPackage* DeliveryPackage)
{
	if (!DeliveryPackage->SetDeliveryZonePresence(this, false))
	{
		return;
	}

	if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		DeliveryGameState->AddRoundRatingDelta(-DeliveryPackage->DeliveryRatingReward);
		DeliveryGameState->UnregisterDeliveredPackage(DeliveryPackage);
		DeliveryGameState->SetPackageDeliveredForManifest(DeliveryPackage, false);
	}

	MulticastPackageRemoved(DeliveryPackage);
}

void ADeliveryDropoffZone::MulticastPackageAccepted_Implementation(ADeliveryPackage* Package)
{
	OnPackageAccepted.Broadcast(Package);
	UWorldFeedbackLibrary::PlayFeedbackCue(this, PackageAcceptedFeedback, GetActorTransform());
	BP_OnPackageAcceptedEffect(Package);
}

void ADeliveryDropoffZone::MulticastPackageRejected_Implementation(ADeliveryPackage* Package)
{
	OnPackageRejected.Broadcast(Package);
	UWorldFeedbackLibrary::PlayFeedbackCue(this, PackageRejectedFeedback, GetActorTransform());
	BP_OnPackageRejectedEffect(Package);
}

void ADeliveryDropoffZone::MulticastPackageRemoved_Implementation(ADeliveryPackage* Package)
{
	OnPackageRemoved.Broadcast(Package);
	UWorldFeedbackLibrary::PlayFeedbackCue(this, PackageRemovedFeedback, GetActorTransform());
	BP_OnPackageRemovedEffect(Package);
}

void ADeliveryDropoffZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADeliveryDropoffZone, DeliveryAddressId);
	DOREPLIFETIME(ADeliveryDropoffZone, DisplayAddress);
	DOREPLIFETIME(ADeliveryDropoffZone, PlateLabel);
	DOREPLIFETIME(ADeliveryDropoffZone, bShowAddressPlate);
	DOREPLIFETIME(ADeliveryDropoffZone, PlateSurfaceOffset);
}
