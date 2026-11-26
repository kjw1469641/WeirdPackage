// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackagePlayerController.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "TimerManager.h"
#include "View/MVVMView.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/UI/DeliveryJournalWidget.h"
#include "WeirdPackage/UI/DeliveryPaperHUDWidget.h"
#include "WeirdPackage/UI/DeliveryRoundEndConfirmationWidget.h"
#include "WeirdPackage/UI/ViewModels/DeliveryHUDViewModel.h"
#include "WeirdPackage/Gameplay/DeliveryRoundEndZone.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"

void AWeirdPackagePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		// The viewport keeps the previous map's UI input mode and cursor (round-result screen) across travel.
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
		GetWorldTimerManager().SetTimer(HUDInitializationTimerHandle, this, &AWeirdPackagePlayerController::TryInitializeHUDViewModel, 0.1f, true);
	}
}

void AWeirdPackagePlayerController::PawnLeavingGame()
{
	if (HasAuthority())
	{
		APawn* LeavingPawn = GetPawn();
		ADeliveryTruck* Truck = Cast<ADeliveryTruck>(LeavingPawn);
		if (!Truck && LeavingPawn)
		{
			// Passengers keep possessing their own character, which is attached to the truck.
			Truck = Cast<ADeliveryTruck>(LeavingPawn->GetAttachParentActor());
		}

		if (Truck)
		{
			AWeirdPackageCharacter* ReleasedCharacter = Truck->ReleaseOccupantForLeavingController(this);

			// A driver's character is no longer possessed after the release, so the base
			// implementation would not clean it up. Remove it the same way a walking player's
			// pawn is removed on disconnect.
			if (IsValid(ReleasedCharacter) && ReleasedCharacter != GetPawn())
			{
				ReleasedCharacter->Destroy();
			}
		}
	}

	Super::PawnLeavingGame();
}

void AWeirdPackagePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(HUDInitializationTimerHandle);
	if (ObservedDeliveryGameState)
	{
		ObservedDeliveryGameState->OnDeliverySucceeded.RemoveDynamic(this, &AWeirdPackagePlayerController::HandleDeliveryRoundResolved);
		ObservedDeliveryGameState->OnDeliveryFailed.RemoveDynamic(this, &AWeirdPackagePlayerController::HandleDeliveryRoundResolved);
		ObservedDeliveryGameState = nullptr;
	}
	if (DeliveryHUDViewModel)
	{
		DeliveryHUDViewModel->ClearDataSources();
	}
	if (DeliveryHUDWidget)
	{
		DeliveryHUDWidget->RemoveFromParent();
	}
	if (DeliveryJournalWidget)
	{
		DeliveryJournalWidget->RemoveFromParent();
	}
	if (RoundEndConfirmationWidget)
	{
		RoundEndConfirmationWidget->RemoveFromParent();
	}

	Super::EndPlay(EndPlayReason);
}

void AWeirdPackagePlayerController::ClientShowRoundEndConfirmation_Implementation(ADeliveryRoundEndZone* EndZone)
{
	if (!IsLocalController() || !IsValid(EndZone) || bRoundEndConfirmationInputLocked)
	{
		return;
	}

	CreateRoundEndConfirmationWidget();
	if (!RoundEndConfirmationWidget)
	{
		return;
	}

	PendingRoundEndZone = EndZone;
	RoundEndConfirmationWidget->OpenConfirmation();
	EndZone->PlayConfirmationOpenedFeedback();

	// UI-only input prevents future movement events, but it does not clear movement that was
	// already active when the overlap opened this dialog. Stop it and release held keys first.
	SetIgnoreMoveInput(true);
	bRoundEndConfirmationInputLocked = true;
	StopLocalPawnMovement();

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(RoundEndConfirmationWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void AWeirdPackagePlayerController::ClientHideRoundEndConfirmation_Implementation(ADeliveryRoundEndZone* EndZone)
{
	if (IsLocalController() && PendingRoundEndZone == EndZone)
	{
		CancelRoundEndConfirmation();
	}
}

void AWeirdPackagePlayerController::ConfirmRoundEnd()
{
	if (!IsLocalController() || !IsValid(PendingRoundEndZone))
	{
		return;
	}

	ServerConfirmRoundEnd(PendingRoundEndZone);
	CancelRoundEndConfirmation();
}

void AWeirdPackagePlayerController::CancelRoundEndConfirmation()
{
	if (!IsLocalController())
	{
		return;
	}

	if (RoundEndConfirmationWidget)
	{
		RoundEndConfirmationWidget->CloseConfirmation();
	}
	PendingRoundEndZone = nullptr;
	if (bRoundEndConfirmationInputLocked)
	{
		SetIgnoreMoveInput(false);
		bRoundEndConfirmationInputLocked = false;
	}
	if (!bRoundResultInputLocked)
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

void AWeirdPackagePlayerController::ServerConfirmRoundEnd_Implementation(ADeliveryRoundEndZone* EndZone)
{
	AWeirdPackageCharacter* DeliveryCharacter = Cast<AWeirdPackageCharacter>(GetPawn());
	if (IsValid(EndZone) && IsValid(DeliveryCharacter))
	{
		EndZone->TryConfirmRoundEnd(DeliveryCharacter);
	}
}

void AWeirdPackagePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AWeirdPackagePlayerController::HandleReturnVoteKey);
	}
}

void AWeirdPackagePlayerController::HandleReturnVoteKey()
{
	if (bRoundResultInputLocked)
	{
		RequestReturnToWarehouse();
	}
}

void AWeirdPackagePlayerController::RequestReturnToWarehouse()
{
	if (IsLocalController())
	{
		ServerRequestReturnToWarehouse();
	}
}

void AWeirdPackagePlayerController::ServerRequestReturnToWarehouse_Implementation()
{
	if (AWeirdPackageGameMode* DeliveryGameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>() : nullptr)
	{
		DeliveryGameMode->RegisterReturnToWarehouseVote(this);
	}
}

void AWeirdPackagePlayerController::TryInitializeHUDViewModel()
{
	AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	AWeirdPackageCharacter* DeliveryCharacter = Cast<AWeirdPackageCharacter>(GetPawn());
	if (!DeliveryGameState || !DeliveryCharacter)
	{
		return;
	}

	if (!DeliveryHUDViewModel)
	{
		DeliveryHUDViewModel = NewObject<UDeliveryHUDViewModel>(this);
	}

	DeliveryHUDViewModel->SetDataSources(DeliveryGameState, DeliveryCharacter);
	CreateDeliveryHUDWidget();
	CreateDeliveryJournalWidget();

	if (ObservedDeliveryGameState != DeliveryGameState)
	{
		if (ObservedDeliveryGameState)
		{
			ObservedDeliveryGameState->OnDeliverySucceeded.RemoveDynamic(this, &AWeirdPackagePlayerController::HandleDeliveryRoundResolved);
			ObservedDeliveryGameState->OnDeliveryFailed.RemoveDynamic(this, &AWeirdPackagePlayerController::HandleDeliveryRoundResolved);
		}

		ObservedDeliveryGameState = DeliveryGameState;
		ObservedDeliveryGameState->OnDeliverySucceeded.AddDynamic(this, &AWeirdPackagePlayerController::HandleDeliveryRoundResolved);
		ObservedDeliveryGameState->OnDeliveryFailed.AddDynamic(this, &AWeirdPackagePlayerController::HandleDeliveryRoundResolved);
	}

	if (DeliveryGameState->DeliveryPhase == EDeliveryRoundPhase::Resolved)
	{
		HandleDeliveryRoundResolved();
	}
	GetWorldTimerManager().ClearTimer(HUDInitializationTimerHandle);
}

void AWeirdPackagePlayerController::HandleDeliveryRoundResolved()
{
	if (!IsLocalController() || bRoundResultInputLocked)
	{
		return;
	}

	if (RoundEndConfirmationWidget)
	{
		RoundEndConfirmationWidget->CloseConfirmation();
	}
	if (DeliveryJournalWidget && DeliveryJournalWidget->IsJournalOpen())
	{
		DeliveryJournalWidget->SetJournalOpen(false);
	}
	PendingRoundEndZone = nullptr;
	if (bRoundEndConfirmationInputLocked)
	{
		SetIgnoreMoveInput(false);
		bRoundEndConfirmationInputLocked = false;
	}

	SetIgnoreMoveInput(true);
	bRoundResultInputLocked = true;
	StopLocalPawnMovement();

	FInputModeGameAndUI InputMode;
	if (DeliveryHUDWidget)
	{
		InputMode.SetWidgetToFocus(DeliveryHUDWidget->TakeWidget());
	}
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void AWeirdPackagePlayerController::StopLocalPawnMovement()
{
	if (PlayerInput)
	{
		PlayerInput->FlushPressedKeys();
	}
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->ConsumeMovementInputVector();
		if (UPawnMovementComponent* MovementComponent = ControlledPawn->GetMovementComponent())
		{
			MovementComponent->StopMovementImmediately();
		}
	}
}

void AWeirdPackagePlayerController::ToggleDeliveryJournal()
{
	if (!IsLocalController() || !DeliveryJournalWidget || bRoundEndConfirmationInputLocked || bRoundResultInputLocked)
	{
		return;
	}

	const bool bOpeningJournal = !DeliveryJournalWidget->IsJournalOpen();
	DeliveryJournalWidget->SetJournalOpen(bOpeningJournal);

	if (bOpeningJournal)
	{
		// Game and UI keeps the journal scrollable while the same input action can still close it.
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

void AWeirdPackagePlayerController::CreateDeliveryHUDWidget()
{
	if (DeliveryHUDWidget || !DeliveryHUDWidgetClass || !DeliveryHUDViewModel)
	{
		return;
	}

	UUserWidget* NewHUDWidget = CreateWidget<UUserWidget>(this, DeliveryHUDWidgetClass);
	if (!NewHUDWidget)
	{
		return;
	}

	TScriptInterface<INotifyFieldValueChanged> ViewModelInterface(DeliveryHUDViewModel);
	if (UMVVMView* MVVMView = NewHUDWidget->GetExtension<UMVVMView>())
	{
		MVVMView->SetViewModelByClass(ViewModelInterface);
	}
	// The code-built paper HUD reads the view model directly (no MVVM bindings).
	if (UDeliveryPaperHUDWidget* PaperHUD = Cast<UDeliveryPaperHUDWidget>(NewHUDWidget))
	{
		PaperHUD->SetViewModel(DeliveryHUDViewModel);
	}
	NewHUDWidget->AddToViewport();
	DeliveryHUDWidget = NewHUDWidget;
}

void AWeirdPackagePlayerController::CreateDeliveryJournalWidget()
{
	if (DeliveryJournalWidget || !DeliveryJournalWidgetClass)
	{
		return;
	}

	AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!DeliveryGameState)
	{
		return;
	}

	UDeliveryJournalWidget* NewJournalWidget = CreateWidget<UDeliveryJournalWidget>(this, DeliveryJournalWidgetClass);
	if (!NewJournalWidget)
	{
		return;
	}

	NewJournalWidget->SetDeliveryGameState(DeliveryGameState);
	NewJournalWidget->AddToViewport(5);
	DeliveryJournalWidget = NewJournalWidget;
}

void AWeirdPackagePlayerController::CreateRoundEndConfirmationWidget()
{
	if (RoundEndConfirmationWidget || !RoundEndConfirmationWidgetClass)
	{
		return;
	}

	UDeliveryRoundEndConfirmationWidget* NewConfirmationWidget = CreateWidget<UDeliveryRoundEndConfirmationWidget>(this, RoundEndConfirmationWidgetClass);
	if (!NewConfirmationWidget)
	{
		return;
	}

	NewConfirmationWidget->AddToViewport(20);
	NewConfirmationWidget->CloseConfirmation();
	RoundEndConfirmationWidget = NewConfirmationWidget;
}
