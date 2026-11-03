// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryJournalWidget.h"

#include "Components/VerticalBox.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/UI/DeliveryJournalEntryWidget.h"

void UDeliveryJournalWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetJournalOpen(false);
	BindToGameState();
	RefreshManifest();
}

void UDeliveryJournalWidget::NativeDestruct()
{
	UnbindFromGameState();
	Super::NativeDestruct();
}

void UDeliveryJournalWidget::SetDeliveryGameState(AWeirdPackageGameState* NewGameState)
{
	if (DeliveryGameState.Get() == NewGameState)
	{
		return;
	}

	UnbindFromGameState();
	DeliveryGameState = NewGameState;
	BindToGameState();
	RefreshManifest();
}

void UDeliveryJournalWidget::SetJournalOpen(bool bOpen)
{
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDeliveryJournalWidget::ToggleJournal()
{
	SetJournalOpen(!IsJournalOpen());
}

bool UDeliveryJournalWidget::IsJournalOpen() const
{
	return GetVisibility() != ESlateVisibility::Collapsed && GetVisibility() != ESlateVisibility::Hidden;
}

void UDeliveryJournalWidget::RefreshManifest()
{
	if (!BOX_Entries)
	{
		return;
	}

	BOX_Entries->ClearChildren();
	if (!JournalEntryWidgetClass || !DeliveryGameState.IsValid())
	{
		return;
	}

	for (const FDeliveryManifestEntry& Entry : DeliveryGameState->DeliveryManifest)
	{
		UDeliveryJournalEntryWidget* EntryWidget = CreateWidget<UDeliveryJournalEntryWidget>(this, JournalEntryWidgetClass);
		if (!EntryWidget)
		{
			continue;
		}

		EntryWidget->SetManifestEntry(Entry);
		BOX_Entries->AddChild(EntryWidget);
	}
}

void UDeliveryJournalWidget::BindToGameState()
{
	if (DeliveryGameState.IsValid())
	{
		DeliveryGameState->OnDeliveryManifestChanged.AddUniqueDynamic(this, &UDeliveryJournalWidget::RefreshManifest);
	}
}

void UDeliveryJournalWidget::UnbindFromGameState()
{
	if (DeliveryGameState.IsValid())
	{
		DeliveryGameState->OnDeliveryManifestChanged.RemoveDynamic(this, &UDeliveryJournalWidget::RefreshManifest);
	}
}
