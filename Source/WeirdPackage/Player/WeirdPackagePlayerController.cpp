// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackagePlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "TimerManager.h"
#include "View/MVVMView.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/UI/DeliveryJournalWidget.h"
#include "WeirdPackage/UI/PauseMenuWidget.h"
#include "WeirdPackage/UI/SettingsPanelWidget.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "WeirdPackage/UI/DeliveryPaperHUDWidget.h"
#include "WeirdPackage/UI/DeliveryRoundEndConfirmationWidget.h"
#include "WeirdPackage/UI/ViewModels/DeliveryHUDViewModel.h"
#include "WeirdPackage/Gameplay/DeliveryRoundEndZone.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Shop/ShopCatalogTerminal.h"
#include "WeirdPackage/Gameplay/Shop/ShopItemBox.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/UI/ShopCatalogWidget.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "Components/SpotLightComponent.h"
#include "Camera/CameraActor.h"
#include "WeirdPackage/Gameplay/WarehouseInfoBoard.h"
#include "WeirdPackage/Gameplay/WarehouseTv.h"
#include "WeirdPackage/Gameplay/WarehouseSign.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Player/WeirdPackageLocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

void AWeirdPackagePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		// The viewport keeps the previous map's UI input mode and cursor (round-result screen) across travel.
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
		GetWorldTimerManager().SetTimer(HUDInitializationTimerHandle, this, &AWeirdPackagePlayerController::TryInitializeHUDViewModel, 0.1f, true);
		if (const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
		{
			Settings->ApplyCustomSettings(GetWorld());
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPPauseShot")))
		{
			GetWorldTimerManager().SetTimer(PauseShotTimerHandle, this, &AWeirdPackagePlayerController::RunPauseShotStep, 1.5f, true, 14.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPUniformShot")))
		{
			GetWorldTimerManager().SetTimer(UniformShotTimerHandle, this, &AWeirdPackagePlayerController::RunUniformShotStep, 1.0f, true, 12.0f);
		}
		// Standalone only: it spawns and cushions boxes itself.
		if (FParse::Param(FCommandLine::Get(), TEXT("WPCushionShot")) && GetNetMode() == NM_Standalone)
		{
			GetWorldTimerManager().SetTimer(CushionShotTimerHandle, this, &AWeirdPackagePlayerController::RunCushionShotStep, 1.0f, true, 12.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPJournalShot")))
		{
			GetWorldTimerManager().SetTimer(JournalShotTimerHandle, this, &AWeirdPackagePlayerController::RunJournalShotStep, 1.5f, true, 22.0f);
		}
		if ((FParse::Param(FCommandLine::Get(), TEXT("WPTvShot")) || FParse::Param(FCommandLine::Get(), TEXT("WPSignShot"))) && GetNetMode() == NM_Client)
		{
			GetWorldTimerManager().SetTimer(TvShotTimerHandle, this, &AWeirdPackagePlayerController::RunTvShotStep, 1.5f, true, 12.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPBoardShot")) && GetNetMode() == NM_Client)
		{
			GetWorldTimerManager().SetTimer(BoardShotTimerHandle, this, &AWeirdPackagePlayerController::RunBoardShotStep, 1.5f, true, 14.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPCartShot")) && GetNetMode() == NM_Client)
		{
			GetWorldTimerManager().SetTimer(CartShotTimerHandle, this, &AWeirdPackagePlayerController::RunCartShotStep, 1.0f, true, 14.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPWitnessShot")) && GetNetMode() == NM_Client)
		{
			GetWorldTimerManager().SetTimer(WitnessShotTimerHandle, this, &AWeirdPackagePlayerController::RunWitnessShotStep, 1.0f, true, 14.0f);
		}
		// The shop test runs on the joining client, so the orders go through the server RPCs.
		if (FParse::Param(FCommandLine::Get(), TEXT("WPShopShot")) && GetNetMode() == NM_Client)
		{
			GetWorldTimerManager().SetTimer(ShopShotTimerHandle, this, &AWeirdPackagePlayerController::RunShopShotStep, 1.5f, true, 14.0f);
		}
	}
}

void AWeirdPackagePlayerController::TogglePauseMenu()
{
	if (!IsLocalController())
	{
		return;
	}
	if (SettingsPanelWidget)
	{
		SettingsPanelWidget->ClosePanel();
		return;
	}
	if (ShopCatalogWidget)
	{
		CloseShopCatalog();
		return;
	}
	if (PauseMenuWidget)
	{
		ClosePauseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void AWeirdPackagePlayerController::OpenPauseMenu()
{
	PauseMenuWidget = CreateWidget<UPauseMenuWidget>(this, UPauseMenuWidget::StaticClass());
	if (!PauseMenuWidget)
	{
		return;
	}
	PauseMenuWidget->OnResume = [this]() { ClosePauseMenu(); };
	PauseMenuWidget->OnOpenSettings = [this]() { OpenSettingsPanel(); };
	PauseMenuWidget->AddToViewport(50);
	SetIgnoreLookInput(true);
	SetIgnoreMoveInput(true);
	StopLocalPawnMovement();
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void AWeirdPackagePlayerController::ClosePauseMenu()
{
	if (SettingsPanelWidget)
	{
		SettingsPanelWidget->OnClosed = nullptr;
		SettingsPanelWidget->RemoveFromParent();
		SettingsPanelWidget = nullptr;
	}
	if (PauseMenuWidget)
	{
		PauseMenuWidget->RemoveFromParent();
		PauseMenuWidget = nullptr;
	}
	ResetIgnoreLookInput();
	SetIgnoreMoveInput(false);
	RestoreGameplayInput();
}

void AWeirdPackagePlayerController::OpenSettingsPanel()
{
	if (SettingsPanelWidget)
	{
		return;
	}
	SettingsPanelWidget = CreateWidget<USettingsPanelWidget>(this, USettingsPanelWidget::StaticClass());
	if (SettingsPanelWidget)
	{
		SettingsPanelWidget->OnClosed = [this]() { SettingsPanelWidget = nullptr; };
		SettingsPanelWidget->AddToViewport(60);
	}
}

void AWeirdPackagePlayerController::RestoreGameplayInput()
{
	// The round-end confirmation and result screen and the open journal want the cursor; otherwise game only.
	const bool bWantsCursor = bRoundResultInputLocked || bRoundEndConfirmationInputLocked
		|| (DeliveryJournalWidget && DeliveryJournalWidget->IsJournalOpen()) || ShopCatalogWidget != nullptr;
	if (bWantsCursor)
	{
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

void AWeirdPackagePlayerController::ClientOpenShopCatalog_Implementation(AShopCatalogTerminal* Terminal)
{
	if (!IsLocalController() || !IsValid(Terminal) || ShopCatalogWidget || PauseMenuWidget)
	{
		return;
	}
	ShopCatalogWidget = CreateWidget<UShopCatalogWidget>(this, UShopCatalogWidget::StaticClass());
	if (!ShopCatalogWidget)
	{
		return;
	}
	TWeakObjectPtr<AShopCatalogTerminal> WeakTerminal(Terminal);
	ShopCatalogWidget->Terminal = WeakTerminal;
	ShopCatalogWidget->OnOrder = [this, WeakTerminal](UShopItemDefinition* Item, int32 ColorIndex)
	{
		if (WeakTerminal.IsValid() && Item)
		{
			ServerOrderShopItem(WeakTerminal.Get(), Item, ColorIndex);
		}
	};
	ShopCatalogWidget->OnClose = [this]() { CloseShopCatalog(); };
	ShopCatalogWidget->AddToViewport(40);
	SetIgnoreLookInput(true);
	SetIgnoreMoveInput(true);
	StopLocalPawnMovement();
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void AWeirdPackagePlayerController::CloseShopCatalog()
{
	if (!ShopCatalogWidget)
	{
		return;
	}
	ShopCatalogWidget->OnOrder = nullptr;
	ShopCatalogWidget->OnClose = nullptr;
	ShopCatalogWidget->RemoveFromParent();
	ShopCatalogWidget = nullptr;
	ResetIgnoreLookInput();
	SetIgnoreMoveInput(false);
	RestoreGameplayInput();
}

void AWeirdPackagePlayerController::ServerOrderShopItem_Implementation(AShopCatalogTerminal* Terminal, UShopItemDefinition* Item, int32 ColorIndex)
{
	FText Message;
	const bool bOrdered = IsValid(Terminal) && Terminal->TryPurchase(this, Item, ColorIndex, Message);
	ClientShopOrderResult(bOrdered, Message);
}

void AWeirdPackagePlayerController::ClientShopOrderResult_Implementation(bool bOrdered, const FText& Message)
{
	if (ShopCatalogWidget)
	{
		ShopCatalogWidget->SetStatus(Message, bOrdered);
	}
}

void AWeirdPackagePlayerController::HandleHealKitKey()
{
	if (ShopCatalogWidget || PauseMenuWidget)
	{
		return;
	}
	if (const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()))
	{
		if (Courier->StatsComponent)
		{
			Courier->StatsComponent->RequestUseHealKit();
		}
	}
}

void AWeirdPackagePlayerController::HandleToolSlot1Key()
{
	if (const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()); Courier && Courier->StatsComponent)
	{
		Courier->StatsComponent->SelectedToolSlot = 0;
	}
}

void AWeirdPackagePlayerController::HandleToolSlot2Key()
{
	if (const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()); Courier && Courier->StatsComponent)
	{
		Courier->StatsComponent->SelectedToolSlot = 1;
	}
}

void AWeirdPackagePlayerController::HandleUseToolKey()
{
	if (ShopCatalogWidget || PauseMenuWidget)
	{
		return;
	}
	if (const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()); Courier && Courier->StatsComponent)
	{
		Courier->StatsComponent->RequestUseSelectedTool();
	}
}

void AWeirdPackagePlayerController::ServerShopShotUseTools_Implementation()
{
	// -WPShopShot only: the first two packages of the round, through the same code as [G] on a held box.
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	if (!FParse::Param(FCommandLine::Get(), TEXT("WPShopShot")) || !Courier || !Courier->StatsComponent)
	{
		return;
	}
	TArray<ADeliveryPackage*> Packages;
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		if (It->bRequiredForRound && !It->bIsMirrorDecoy)
		{
			Packages.Add(*It);
		}
	}
	FText Message;
	if (Packages.Num() > 0)
	{
		const bool bCushioned = Courier->StatsComponent->UseToolOnPackage(EShopItemEffect::Cushion, Packages[0], Message);
		UE_LOG(LogTemp, Display, TEXT("[ShopShot] cushion %s -> %d (%s) cushioned=%d"), *Packages[0]->GetName(), bCushioned, *Message.ToString(), Packages[0]->bCushioned);
	}
	// Tape: on a package that does not explode when damaged (carbonated cannot be repaired).
	const ADeliveryPackage* CushionTarget = Packages.Num() > 0 ? Packages[0] : nullptr;
	Packages.RemoveAll([CushionTarget](const ADeliveryPackage* Package)
	{
		return Package != CushionTarget && Package->PackageDefinition && Package->PackageDefinition->HandlingRule == EPackageHandlingRule::Carbonated;
	});
	if (Packages.Num() > 1)
	{
		const bool bTapeBefore = Courier->StatsComponent->UseToolOnPackage(EShopItemEffect::Tape, Packages[1], Message);
		UE_LOG(LogTemp, Display, TEXT("[ShopShot] tape on undamaged -> %d (%s)"), bTapeBefore, *Message.ToString());
		Packages[1]->DebugForceDamage();
		const bool bTaped = Courier->StatsComponent->UseToolOnPackage(EShopItemEffect::Tape, Packages[1], Message);
		UE_LOG(LogTemp, Display, TEXT("[ShopShot] tape on damaged -> %d (%s) damaged now=%d"), bTaped, *Message.ToString(), Packages[1]->bIsDamaged);
	}
}

void AWeirdPackagePlayerController::ServerShopShotOpenBox_Implementation(AShopItemBox* Box)
{
	// -WPShopShot only: the test client opens a box without walking to it.
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	if (FParse::Param(FCommandLine::Get(), TEXT("WPShopShot")) && IsValid(Box) && Courier)
	{
		IInteractable::Execute_Interact(Box, Courier);
	}
}

void AWeirdPackagePlayerController::RunShopShotStep()
{
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("[ShopShot] SHOT %s"), *Path);
	};
	const auto LogState = [this](const TCHAR* When)
	{
		const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
		const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
		const UCourierStatsComponent* Stats = Courier ? Courier->StatsComponent.Get() : nullptr;
		const UPlayerHealthComponent* Health = Courier ? Courier->HealthComponent.Get() : nullptr;
		const UCharacterMovementComponent* Movement = Courier ? Courier->GetCharacterMovement() : nullptr;
		UE_LOG(LogTemp, Display, TEXT("[ShopShot] %s money=%d hpLv=%d stLv=%d spLv=%d kits=%d maxHp=%.0f stamina=%.0f/%.0f walk=%.0f cushion=%d tape=%d lightLv=%d light=%.0f uniform=%d %s"),
			When, GameState ? GameState->TeamMoney : -1,
			Stats ? Stats->Upgrades.HealthLevel : -1, Stats ? Stats->Upgrades.StaminaLevel : -1, Stats ? Stats->Upgrades.SpeedLevel : -1,
			Stats ? Stats->Upgrades.HealKits : -1, Health ? Health->MaxHealth : -1.0f,
			Stats ? Stats->Stamina : -1.0f, Stats ? Stats->GetMaxStamina() : -1.0f,
			Movement ? Movement->MaxWalkSpeed : -1.0f,
			Stats ? Stats->Upgrades.CushionCount : -1, Stats ? Stats->Upgrades.TapeCount : -1, Stats ? Stats->Upgrades.FlashlightLevel : -1,
			Courier && Courier->Flashlight ? Courier->Flashlight->Intensity : -1.0f,
			Stats ? Stats->Upgrades.bHasUniformColor : -1, Stats ? *Stats->Upgrades.UniformColor.ToString() : TEXT("-"));
	};
	AShopCatalogTerminal* Terminal = nullptr;
	for (TActorIterator<AShopCatalogTerminal> It(GetWorld()); It; ++It)
	{
		Terminal = *It;
		break;
	}
	switch (ShopShotStep++)
	{
	case 0:
		LogState(TEXT("start"));
		if (!Terminal)
		{
			UE_LOG(LogTemp, Warning, TEXT("[ShopShot] no terminal in this map"));
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				UE_LOG(LogTemp, Display, TEXT("[ShopShot] package %s cushioned=%d damaged=%d"), *It->GetName(), It->bCushioned, It->bIsDamaged);
			}
			GetWorldTimerManager().ClearTimer(ShopShotTimerHandle);
			return;
		}
		ClientOpenShopCatalog_Implementation(Terminal);
		break;
	case 1: Shot(TEXT("shop_catalog")); break;
	case 2:
		// Order every catalog item once (upgrades and a heal kit): tests the server RPC, the money and the queue.
		if (Terminal)
		{
			for (UShopItemDefinition* Item : Terminal->CatalogItems)
			{
				if (Item)
				{
					// Cosmetics: the third colour, to see a non-default pick come through.
					ServerOrderShopItem(Terminal, Item, 2);
				}
			}
			// Tools twice: one of each is used by the test, the other stays to show the tool bar.
			for (UShopItemDefinition* Item : Terminal->CatalogItems)
			{
				if (Item && Item->IsTool())
				{
					ServerOrderShopItem(Terminal, Item, INDEX_NONE);
				}
			}
		}
		break;
	case 3: Shot(TEXT("shop_catalog_ordered")); LogState(TEXT("ordered")); break;
	case 4: case 5: case 6: case 7: case 8: case 9: break;
	case 10:
		CloseShopCatalog();
		for (TActorIterator<AShopItemBox> It(GetWorld()); It; ++It)
		{
			UE_LOG(LogTemp, Display, TEXT("[ShopShot] box %s item=%s"), *It->GetName(), It->GetItem() ? *It->GetItem()->ItemId.ToString() : TEXT("none"));
			ServerShopShotOpenBox(*It);
		}
		break;
	case 11: ServerShopShotUseTools(); break;
	case 12: Shot(TEXT("shop_after_open")); LogState(TEXT("opened")); break;
	case 13:
		// Look at this courier from the front to see the uniform colour (the body is normally hidden from its owner).
		if (AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()))
		{
			const FVector Forward = Courier->GetActorForwardVector();
			const FVector From = Courier->GetActorLocation() + Forward * 230.0f + FVector(0.0f, 0.0f, 40.0f);
			const FRotator Look = (Courier->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f) - From).Rotation();
			if (ACameraActor* ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, Look))
			{
				ShopShotCamera = ShotCamera;
				Courier->GetMesh()->SetOwnerNoSee(false);
				Courier->FirstPersonArms->SetHiddenInGame(true);
				SetViewTarget(ShotCamera);
			}
		}
		break;
	case 14: Shot(TEXT("shop_uniform")); break;
	case 15:
		if (AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()))
		{
			Courier->GetMesh()->SetOwnerNoSee(true);
			Courier->FirstPersonArms->SetHiddenInGame(false);
			SetViewTarget(Courier);
		}
		if (ShopShotCamera)
		{
			ShopShotCamera->Destroy();
			ShopShotCamera = nullptr;
		}
		break;
	default:
		GetWorldTimerManager().ClearTimer(ShopShotTimerHandle);
		break;
	}
}

void AWeirdPackagePlayerController::RunUniformShotStep()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	const UShopItemDefinition* Item = LoadObject<UShopItemDefinition>(nullptr, TEXT("/Game/Shop/DA_Shop_UniformColor.DA_Shop_UniformColor"));
	if (!Courier || !Item || Item->ColorChoices.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UniformShot] no courier or uniform item"));
		GetWorldTimerManager().ClearTimer(UniformShotTimerHandle);
		return;
	}
	const int32 Count = Item->ColorChoices.Num();
	const int32 Step = UniformShotStep++;
	if (Step == 0)
	{
		// From the front, as in -WPShopShot (the body is normally hidden from its owner).
		const FVector Forward = Courier->GetActorForwardVector();
		const FVector From = Courier->GetActorLocation() + Forward * 230.0f + FVector(0.0f, 0.0f, 40.0f);
		const FRotator Look = (Courier->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f) - From).Rotation();
		if (ACameraActor* ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, Look))
		{
			ShopShotCamera = ShotCamera;
			Courier->GetMesh()->SetOwnerNoSee(false);
			Courier->FirstPersonArms->SetHiddenInGame(true);
			SetViewTarget(ShotCamera);
		}
		return;
	}
	// Odd steps set a colour, even steps photograph it: Count stored colours, then Count read as sRGB.
	const int32 Index = (Step - 1) / 2;
	if (Index >= Count * 2)
	{
		UE_LOG(LogTemp, Display, TEXT("[UniformShot] DONE"));
		GetWorldTimerManager().ClearTimer(UniformShotTimerHandle);
		ConsoleCommand(TEXT("quit"));
		return;
	}
	const bool bSRGB = Index >= Count;
	const FLinearColor Stored = Item->ColorChoices[Index % Count];
	if ((Step - 1) % 2 == 0)
	{
		const FLinearColor Color = bSRGB ? FLinearColor::FromSRGBColor(Stored.ToFColor(false)) : Stored;
		Courier->ApplyShopLook(0.0f, true, Color);
		UE_LOG(LogTemp, Display, TEXT("[UniformShot] %s %d stored %s applied %s"), bSRGB ? TEXT("srgb") : TEXT("now"), Index % Count, *Stored.ToString(), *Color.ToString());
	}
	else
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/uniform_%s_%d.png"), bSRGB ? TEXT("srgb") : TEXT("now"), Index % Count);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
	}
}

void AWeirdPackagePlayerController::RunCushionShotStep()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	UClass* PackageClass = LoadClass<ADeliveryPackage>(nullptr, TEXT("/Game/testBP/BP_Package_Documents.BP_Package_Documents_C"));
	if (!Courier || !PackageClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CushionShot] no courier or package class"));
		GetWorldTimerManager().ClearTimer(CushionShotTimerHandle);
		return;
	}
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogTemp, Display, TEXT("[CushionShot] SHOT %s"), *Path);
	};
	const FRotator Yaw(0.0f, GetControlRotation().Yaw, 0.0f);
	const FVector Forward = Yaw.Vector();
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	FVector Feet = Courier->GetActorLocation();
	Feet.Z -= Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Middle = Feet + Forward * 260.0f;

	switch (CushionShotStep++)
	{
	case 0:
	{
		// Left to right: a plain small box, a cushioned small box, a cushioned large box.
		const struct { float Side; EPackageSize Size; bool bCushion; } Boxes[] = {
			{ -95.0f, EPackageSize::Small, false }, { 0.0f, EPackageSize::Small, true }, { 120.0f, EPackageSize::Large, true } };
		for (const auto& Box : Boxes)
		{
			const FTransform Where(Yaw, Middle + Right * Box.Side + FVector(0.0f, 0.0f, Box.Size == EPackageSize::Large ? 60.0f : 35.0f));
			ADeliveryPackage* Package = GetWorld()->SpawnActorDeferred<ADeliveryPackage>(PackageClass, Where, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!Package)
			{
				continue;
			}
			Package->PackageSize = Box.Size;
			UGameplayStatics::FinishSpawningActor(Package, Where);
			const bool bCushioned = Box.bCushion && Package->ApplyCushion(0.5f);
			if (Box.Side == 0.0f)
			{
				CushionShotHeld = Package;
			}
			UE_LOG(LogTemp, Display, TEXT("[CushionShot] spawned %s size=%d cushioned=%d scale=%s"), *Package->GetName(),
				int32(Box.Size), bCushioned, *Package->PackageMesh->GetComponentScale().ToString());
		}
		break;
	}
	case 3:
	{
		const FVector From = Middle - Forward * 150.0f + Right * 170.0f + FVector(0.0f, 0.0f, 150.0f);
		if (ACameraActor* ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (Middle + Right * 20.0f + FVector(0.0f, 0.0f, 30.0f) - From).Rotation()))
		{
			ShopShotCamera = ShotCamera;
			SetViewTarget(ShotCamera);
		}
		break;
	}
	case 4: Shot(TEXT("cushion_side")); break;
	case 5:
		if (ShopShotCamera)
		{
			const FVector From = Middle + Forward * 170.0f - Right * 120.0f + FVector(0.0f, 0.0f, 170.0f);
			ShopShotCamera->SetActorLocationAndRotation(From, (Middle + FVector(0.0f, 0.0f, 30.0f) - From).Rotation());
		}
		break;
	case 6: Shot(TEXT("cushion_back")); break;
	case 7:
		// First person, holding the cushioned small box (the grab RPC runs locally in standalone).
		SetViewTarget(Courier);
		if (ShopShotCamera)
		{
			ShopShotCamera->Destroy();
			ShopShotCamera = nullptr;
		}
		Courier->SetActorLocation(Courier->GetActorLocation() + Forward * 140.0f);
		if (UFunction* Grab = Courier->FindFunction(TEXT("ServerRequestGrabPackage")))
		{
			struct { ADeliveryPackage* Package; } Params{ CushionShotHeld.Get() };
			Courier->ProcessEvent(Grab, &Params);
		}
		SetControlRotation(FRotator(-12.0f, GetControlRotation().Yaw, 0.0f));
		break;
	case 9:
		UE_LOG(LogTemp, Display, TEXT("[CushionShot] held=%s"), Courier->GetHeldPackage() ? *Courier->GetHeldPackage()->GetName() : TEXT("none"));
		Shot(TEXT("cushion_held"));
		break;
	case 11:
		UE_LOG(LogTemp, Display, TEXT("[CushionShot] DONE"));
		GetWorldTimerManager().ClearTimer(CushionShotTimerHandle);
		ConsoleCommand(TEXT("quit"));
		break;
	default: break;
	}
}

void AWeirdPackagePlayerController::RunWitnessShotStep()
{
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("[WitnessShot] SHOT %s"), *Path);
	};
	switch (WitnessShotStep++)
	{
	case 0:
		LogWitnessShot(TEXT("start"));
		ServerWitnessShotBreakGlass();
		break;
	case 3:
		// Broken 2 s ago behind the courier: not seen yet.
		LogWitnessShot(TEXT("behind"));
		break;
	case 4:
		SetControlRotation(GetControlRotation() + FRotator(0.0f, 180.0f, 0.0f));
		break;
	case 5:
		Shot(TEXT("witness_view"));
		break;
	case 6:
		LogWitnessShot(TEXT("turned"));
		if (DeliveryJournalWidget)
		{
			DeliveryJournalWidget->SetJournalOpen(true);
			DeliveryJournalWidget->SelectTab(2);
		}
		break;
	case 7: Shot(TEXT("witness_guide")); break;
	case 9:
		UE_LOG(LogTemp, Display, TEXT("[WitnessShot] DONE"));
		GetWorldTimerManager().ClearTimer(WitnessShotTimerHandle);
		ConsoleCommand(TEXT("quit"));
		break;
	default: break;
	}
}

void AWeirdPackagePlayerController::LogWitnessShot(const TCHAR* When) const
{
	const UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const int32 RunId = GameState ? GameState->RunId : 0;
	UE_LOG(LogTemp, Display, TEXT("[WitnessShot] %s run=%d glass=%d carbonated=%d"), When, RunId,
		GameInstance ? GameInstance->GetWitnessedPackage(RunId, EPackageHandlingRule::FragileGlass) : -1,
		GameInstance ? GameInstance->GetWitnessedPackage(RunId, EPackageHandlingRule::Carbonated) : -1);
}

void AWeirdPackagePlayerController::ServerWitnessShotBreakGlass_Implementation()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	UClass* GlassClass = LoadClass<ADeliveryPackage>(nullptr, TEXT("/Game/testBP/BP_Package_FragileGlass.BP_Package_FragileGlass_C"));
	if (!FParse::Param(FCommandLine::Get(), TEXT("WPWitnessShot")) || !Courier || !GlassClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[WitnessShot] could not spawn the glass package"));
		return;
	}
	// 2.5 m behind the courier (out of view), on the floor, then broken.
	const FVector Behind = -FRotator(0.0f, GetControlRotation().Yaw, 0.0f).Vector();
	FVector Location = Courier->GetActorLocation() + Behind * 250.0f;
	Location.Z -= Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 30.0f;
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ADeliveryPackage* Glass = GetWorld()->SpawnActor<ADeliveryPackage>(GlassClass, Location, FRotator::ZeroRotator, Parameters);
	if (Glass)
	{
		FTimerHandle BreakTimer;
		GetWorldTimerManager().SetTimer(BreakTimer, FTimerDelegate::CreateWeakLambda(Glass, [Glass]() { Glass->DebugForceDamage(); }), 1.0f, false);
	}
	UE_LOG(LogTemp, Display, TEXT("[WitnessShot] glass spawned %s at %s"), Glass ? *Glass->GetName() : TEXT("none"), *Location.ToString());
}

void AWeirdPackagePlayerController::ServerCartShot_Implementation(int32 Action)
{
	// -WPCartShot only (hand cart auto test).
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	UWorld* World = GetWorld();
	if (!FParse::Param(FCommandLine::Get(), TEXT("WPCartShot")) || !Courier || !World)
	{
		return;
	}
	TActorIterator<ADeliveryTruck> TruckIt(World);
	ADeliveryTruck* Truck = TruckIt ? *TruckIt : nullptr;
	TActorIterator<ADeliveryHandCart> CartIt(World);
	ADeliveryHandCart* Cart = CartIt ? *CartIt : nullptr;
	const auto FloorAt = [World](const FVector& Point)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CartShotFloor), false);
		return World->LineTraceSingleByChannel(Hit, Point + FVector(0.0f, 0.0f, 200.0f), Point - FVector(0.0f, 0.0f, 500.0f), ECC_Visibility, Params)
			? Hit.ImpactPoint.Z : Point.Z;
	};
	const float HalfHeight = Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	switch (Action)
	{
	case 0:
	{
		// A cart in front of the courier with the two smallest free boxes stacked on it, already pushed.
		const float Yaw = Courier->GetActorRotation().Yaw;
		const FVector Forward = FRotator(0.0f, Yaw, 0.0f).Vector();
		FVector Location = Courier->GetActorLocation() + Forward * 130.0f;
		Location.Z = FloorAt(Location) + 1.0f;
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cart = World->SpawnActor<ADeliveryHandCart>(ADeliveryHandCart::StaticClass(), Location, FRotator(0.0f, Yaw, 0.0f), Parameters);
		if (!Cart)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CartShot] cart spawn failed"));
			return;
		}
		TArray<ADeliveryPackage*> Packages;
		for (TActorIterator<ADeliveryPackage> It(World); It; ++It)
		{
			if (!It->IsStoredInCargo() && !IsValid(It->HoldingCharacter) && !It->bIsMirrorDecoy && It->PackageMesh)
			{
				Packages.Add(*It);
			}
		}
		Packages.Sort([](const ADeliveryPackage& A, const ADeliveryPackage& B) { return A.PackageSize < B.PackageSize; });
		float Top = 21.0f;
		for (int32 Index = 0; Index < FMath::Min(2, Packages.Num()); ++Index)
		{
			const float HalfZ = Packages[Index]->PackageMesh->Bounds.BoxExtent.Z;
			const FVector At = Cart->GetActorTransform().TransformPosition(FVector(15.0f, 0.0f, Top + HalfZ + 1.0f));
			Packages[Index]->SetActorLocationAndRotation(At, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::ResetPhysics);
			Top += HalfZ * 2.0f + 1.0f;
			UE_LOG(LogTemp, Display, TEXT("[CartShot] box %s size %d on the cart"), *Packages[Index]->GetName(), static_cast<int32>(Packages[Index]->PackageSize));
		}
		UE_LOG(LogTemp, Display, TEXT("[CartShot] setup cart at %s pushed=%d"), *Location.ToCompactString(), Cart->StartPushing(Courier) ? 1 : 0);
		break;
	}
	case 1:
	{
		// Behind the truck, facing it, with the cart in front: walking on pushes it up the ramp into the cargo area.
		if (!Truck || !Cart)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CartShot] truck %d cart %d"), Truck ? 1 : 0, Cart ? 1 : 0);
			return;
		}
		Cart->StopPushing();
		const float Yaw = Truck->GetActorRotation().Yaw;
		const FTransform TruckFrame(FRotator(0.0f, Yaw, 0.0f), Truck->GetActorLocation());
		FVector CourierAt = TruckFrame.TransformPosition(FVector(-860.0f, 0.0f, 0.0f));
		CourierAt.Z = FloorAt(CourierAt) + HalfHeight + 2.0f;
		Courier->TeleportTo(CourierAt, FRotator(0.0f, Yaw, 0.0f));
		ClientSetRotation(FRotator(0.0f, Yaw, 0.0f));
		FVector CartAt = TruckFrame.TransformPosition(FVector(-730.0f, 0.0f, 0.0f));
		CartAt.Z = FloorAt(CartAt) + 1.0f;
		Cart->SetActorLocationAndRotation(CartAt, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::ResetPhysics);
		UE_LOG(LogTemp, Display, TEXT("[CartShot] behind the truck: courier %s cart %s pushed=%d"), *CourierAt.ToCompactString(), *CartAt.ToCompactString(),
			Cart->StartPushing(Courier) ? 1 : 0);
		break;
	}
	case 2:
	{
		if (Cart)
		{
			UE_LOG(LogTemp, Display, TEXT("[CartShot] before dispatch docked=%d"), Cart->IsDocked() ? 1 : 0);
		}
		int32 Loaded = 0;
		for (TActorIterator<ADeliveryPackage> It(World); It && Truck; ++It)
		{
			ADeliveryPackage* Package = *It;
			if (Package->IsStoredInCargo() || !Package->bRequiredForRound)
			{
				continue;
			}
			if (IsValid(Package->HoldingCharacter))
			{
				Package->HoldingCharacter->ForceReleasePackage(Package);
			}
			for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount(); ++Slot)
			{
				if (Truck->IsCargoSlotFree(Slot) && Truck->StorePackageInCargoSlot(Package, Slot, false))
				{
					++Loaded;
					break;
				}
			}
		}
		AWeirdPackageGameMode* GameMode = World->GetAuthGameMode<AWeirdPackageGameMode>();
		UE_LOG(LogTemp, Display, TEXT("[CartShot] RESULT dispatch=%d loaded=%d"), GameMode && Truck && GameMode->BeginDispatchFromTruck(Truck) ? 1 : 0, Loaded);
		break;
	}
	case 3:
	{
		FTimerHandle QuitHandle;
		World->GetTimerManager().SetTimer(QuitHandle, [World]() { GEngine->Exec(World, TEXT("QUIT")); }, 4.0f, false);
		break;
	}
	default:
		break;
	}
}

static void CountPackagesOnCart(const UWorld* World, const ADeliveryHandCart* Cart, int32& OutOnCart)
{
	OutOnCart = 0;
	for (TActorIterator<ADeliveryPackage> It(World); It && Cart; ++It)
	{
		const FVector Local = Cart->GetActorTransform().InverseTransformPosition(It->GetActorLocation());
		OutOnCart += (FMath::Abs(Local.X) < 62.0 && FMath::Abs(Local.Y) < 42.0 && Local.Z > 18.0 && Local.Z < 200.0) ? 1 : 0;
	}
}

void AWeirdPackagePlayerController::LogCartShotState(const TCHAR* When) const
{
	const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	const UWorld* World = GetWorld();
	int32 Carts = 0;
	for (TActorIterator<ADeliveryHandCart> It(World); It; ++It)
	{
		++Carts;
		int32 OnCart = 0;
		CountPackagesOnCart(World, *It, OnCart);
		const ADeliveryTruck* Truck = It->GetDockedTruck();
		UE_LOG(LogTemp, Display, TEXT("[CartShot] %s cart %s at %s yaw %.0f speed %.0f pusher=%s docked=%d%s boxes_on_cart=%d dist_to_me=%.0f my_walk=%.0f"),
			When, *It->GetName(), *It->GetActorLocation().ToCompactString(), It->GetActorRotation().Yaw, It->GetVelocity().Size(),
			*GetNameSafe(It->GetPusher()), Truck ? 1 : 0,
			Truck ? *FString::Printf(TEXT(" rel %s"), *It->GetActorTransform().GetRelativeTransform(FTransform(Truck->GetActorQuat(), Truck->GetActorLocation())).GetLocation().ToCompactString()) : TEXT(""),
			OnCart, Courier ? FVector::Dist2D(Courier->GetActorLocation(), It->GetActorLocation()) : -1.0f,
			Courier && Courier->GetCharacterMovement() ? Courier->GetCharacterMovement()->MaxWalkSpeed : -1.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("[CartShot] %s carts=%d pushing=%d"), When, Carts, Courier && Courier->IsPushingCart() ? 1 : 0);
}

void AWeirdPackagePlayerController::SetCartShotCamera(const FVector& From, const FVector& LookAt)
{
	ClearCartShotCamera();
	if (ACameraActor* ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (LookAt - From).Rotation()))
	{
		ShopShotCamera = ShotCamera;
		if (AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()))
		{
			Courier->GetMesh()->SetOwnerNoSee(false);
			Courier->FirstPersonArms->SetHiddenInGame(true);
		}
		SetViewTarget(ShotCamera);
	}
}

void AWeirdPackagePlayerController::ClearCartShotCamera()
{
	if (!ShopShotCamera)
	{
		return;
	}
	if (AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn()))
	{
		Courier->GetMesh()->SetOwnerNoSee(true);
		Courier->FirstPersonArms->SetHiddenInGame(false);
		SetViewTarget(Courier);
	}
	ShopShotCamera->Destroy();
	ShopShotCamera = nullptr;
}

void AWeirdPackagePlayerController::RunCartShotStep()
{
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("[CartShot] SHOT %s"), *Path);
	};
	// Walking: movement input every frame-ish, turning slowly to the right when asked.
	const auto Walk = [this](float TurnPerTick)
	{
		GetWorldTimerManager().SetTimer(CartWalkTimerHandle, [this, TurnPerTick]()
		{
			if (APawn* MyPawn = GetPawn())
			{
				SetControlRotation(GetControlRotation() + FRotator(0.0f, TurnPerTick, 0.0f));
				MyPawn->AddMovementInput(FRotator(0.0f, GetControlRotation().Yaw, 0.0f).Vector(), 1.0f);
			}
		}, 0.02f, true);
	};
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	const bool bNeighbourhood = GameState && GameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch;
	TActorIterator<ADeliveryTruck> TruckIt(GetWorld());
	const ADeliveryTruck* Truck = TruckIt ? *TruckIt : nullptr;
	const FTransform TruckFrame = Truck ? FTransform(FRotator(0.0f, Truck->GetActorRotation().Yaw, 0.0f), Truck->GetActorLocation()) : FTransform::Identity;
	TActorIterator<ADeliveryHandCart> CartIt(GetWorld());
	const ADeliveryHandCart* Cart = CartIt ? *CartIt : nullptr;
	if (!Courier)
	{
		return;
	}
	const int32 Step = CartShotStep++;
	if (bNeighbourhood)
	{
		switch (Step)
		{
		case 0:
		{
			int32 Docked = 0, Carts = 0;
			for (TActorIterator<ADeliveryHandCart> It(GetWorld()); It; ++It)
			{
				++Carts;
				Docked += It->IsDocked() ? 1 : 0;
			}
			UE_LOG(LogTemp, Display, TEXT("[CartShot] RESULT neighbourhood carts=%d docked=%d"), Carts, Docked);
			LogCartShotState(TEXT("arrived"));
			if (Truck)
			{
				SetCartShotCamera(TruckFrame.TransformPosition(FVector(-760.0f, 160.0f, 260.0f)), TruckFrame.TransformPosition(FVector(-230.0f, 0.0f, 120.0f)));
			}
			break;
		}
		case 1: Shot(TEXT("cart_neighbourhood")); break;
		case 2: ClearCartShotCamera(); ServerCartShot(3); break;
		case 3: ConsoleCommand(TEXT("quit")); break;
		default: break;
		}
		return;
	}
	switch (Step)
	{
	case 0: LogCartShotState(TEXT("start")); ServerCartShot(0); break;
	case 1: break;
	case 2: Shot(TEXT("cart_fp_push")); LogCartShotState(TEXT("pushed")); break;
	case 3: Walk(0.25f); break;
	case 4: break;
	case 5: LogCartShotState(TEXT("walking")); break;
	case 6: GetWorldTimerManager().ClearTimer(CartWalkTimerHandle); LogCartShotState(TEXT("walked")); break;
	case 7:
		if (Cart)
		{
			const FVector Right = FRotator(0.0f, Courier->GetActorRotation().Yaw, 0.0f).Quaternion().GetRightVector();
			SetCartShotCamera(Cart->GetActorLocation() + Right * 330.0f + FVector(0.0f, 0.0f, 120.0f),
				(Cart->GetActorLocation() + Courier->GetActorLocation()) * 0.5f + FVector(0.0f, 0.0f, 20.0f));
		}
		break;
	case 8: Shot(TEXT("cart_tp_push")); break;
	// Let go while walking: the cart rolls on at that speed and slows down by itself.
	case 9: ClearCartShotCamera(); Walk(0.0f); break;
	case 10: Courier->TryInteract(); GetWorldTimerManager().ClearTimer(CartWalkTimerHandle); LogCartShotState(TEXT("let_go")); break;
	case 11: LogCartShotState(TEXT("coast_1s")); break;
	case 12: LogCartShotState(TEXT("coast_2s")); Shot(TEXT("cart_coast")); break;
	case 13: LogCartShotState(TEXT("coast_3s")); ServerCartShot(1); break;
	case 14: Shot(TEXT("cart_truck_before")); Walk(0.0f); break;
	case 15: LogCartShotState(TEXT("ramp")); break;
	case 16: break;
	case 17: GetWorldTimerManager().ClearTimer(CartWalkTimerHandle); LogCartShotState(TEXT("in_truck")); break;
	case 18: Courier->TryInteract(); break;
	case 19: break;
	case 20:
		LogCartShotState(TEXT("released"));
		if (Truck)
		{
			SetCartShotCamera(TruckFrame.TransformPosition(FVector(-760.0f, 160.0f, 260.0f)), TruckFrame.TransformPosition(FVector(-230.0f, 0.0f, 120.0f)));
		}
		break;
	case 21: Shot(TEXT("cart_in_truck")); break;
	case 22: ClearCartShotCamera(); ServerCartShot(2); break;
	default: break;
	}
}

void AWeirdPackagePlayerController::RunTvShotStep()
{
	AWarehouseTv* Tv = nullptr;
	for (TActorIterator<AWarehouseTv> It(GetWorld()); It; ++It)
	{
		Tv = *It;
		break;
	}
	// -WPSignShot (instead of the TV): every station sign from 2.5 m in front (STORY.md section 5).
	static const bool bSignShots = FParse::Param(FCommandLine::Get(), TEXT("WPSignShot"));
	if (bSignShots && !FParse::Param(FCommandLine::Get(), TEXT("WPTvShot")))
	{
		TArray<AWarehouseSign*> Signs;
		for (TActorIterator<AWarehouseSign> It(GetWorld()); It; ++It)
		{
			Signs.Add(*It);
		}
		Signs.Sort([](const AWarehouseSign& A, const AWarehouseSign& B) { return A.GetName() < B.GetName(); });
		const int32 SignStep = TvShotStep++;
		// Each sign twice: 2.5 m straight in front, then where a player reads it (5 m away, eyes 1.6 m above the floor).
		const int32 SignIndex = SignStep / 4;
		const bool bFar = (SignStep / 2) % 2 == 1;
		if (!Signs.IsValidIndex(SignIndex))
		{
			GetWorldTimerManager().ClearTimer(TvShotTimerHandle);
			if (ShopShotCamera)
			{
				SetViewTarget(GetPawn());
				ShopShotCamera->Destroy();
				ShopShotCamera = nullptr;
			}
			return;
		}
		AWarehouseSign* Sign = Signs[SignIndex];
		if (SignStep % 2 == 0)
		{
			FVector From = Sign->GetActorLocation() + Sign->GetActorForwardVector() * (bFar ? 500.0f : 250.0f);
			if (bFar)
			{
				From.Z = 160.0f;
			}
			if (!ShopShotCamera)
			{
				ShopShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (Sign->GetActorLocation() - From).Rotation());
				SetViewTarget(ShopShotCamera);
			}
			ShopShotCamera->SetActorLocationAndRotation(From, (Sign->GetActorLocation() - From).Rotation());
		}
		else
		{
			const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/sign_%d%s.png"), SignIndex + 1, bFar ? TEXT("_far") : TEXT(""));
			FScreenshotRequest::RequestScreenshot(Path, false, false);
			UE_LOG(LogTemp, Display, TEXT("[SignShot] SHOT %s (%s)"), *Path, *Sign->Title.ToString());
		}
		return;
	}
	const int32 Step = TvShotStep++;
	// Tape: slides 1, 4, 7, 12. Briefing: the greeting and today's first caution.
	const TArray<int32> Shown = (!Tv || Tv->IsPlayingTape()) ? TArray<int32>{ 0, 3, 6, 11 } : TArray<int32>{ 0, 2 };
	if (!Tv || Step > Shown.Num() * 2)
	{
		if (!Tv)
		{
			UE_LOG(LogTemp, Warning, TEXT("[TvShot] no WarehouseTv in this map"));
		}
		GetWorldTimerManager().ClearTimer(TvShotTimerHandle);
		if (ShopShotCamera)
		{
			SetViewTarget(GetPawn());
			ShopShotCamera->Destroy();
			ShopShotCamera = nullptr;
		}
		return;
	}
	if (Step == 0)
	{
		const FVector Front = Tv->GetActorForwardVector();
		const FVector From = Tv->GetActorLocation() + Front * 450.0f - FVector(0.0f, 0.0f, 40.0f);
		ShopShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (Tv->GetActorLocation() - From).Rotation());
		if (ShopShotCamera)
		{
			SetViewTarget(ShopShotCamera);
		}
		UE_LOG(LogTemp, Display, TEXT("[TvShot] %s, %d lines"), Tv->IsPlayingTape() ? TEXT("tape") : TEXT("briefing"), Tv->GetLineCount());
		return;
	}
	const int32 ShotIndex = (Step - 1) / 2;
	const int32 Line = Shown[ShotIndex];
	if (Step % 2 == 1)
	{
		Tv->DebugShowLine(Line);
	}
	else
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/tv_%s_%02d.png"),
			Tv->IsPlayingTape() ? TEXT("tape") : TEXT("brief"), Line + 1);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogTemp, Display, TEXT("[TvShot] SHOT %s"), *Path);
	}
}

void AWeirdPackagePlayerController::RunBoardShotStep()
{
	AWarehouseInfoBoard* Board = nullptr;
	for (TActorIterator<AWarehouseInfoBoard> It(GetWorld()); It; ++It)
	{
		Board = *It;
		break;
	}
	const int32 Step = BoardShotStep++;
	if (!Board || Step > Board->GetPageCount() * 2 + 1)
	{
		GetWorldTimerManager().ClearTimer(BoardShotTimerHandle);
		if (ShopShotCamera)
		{
			SetViewTarget(GetPawn());
			ShopShotCamera->Destroy();
			ShopShotCamera = nullptr;
		}
		return;
	}
	if (Step == 0)
	{
		// A camera 4.5 m in front of the board's readable side (+X), at its height.
		const FVector Front = Board->GetActorForwardVector();
		const FVector From = Board->GetActorLocation() + Front * 450.0f - FVector(0.0f, 0.0f, 40.0f);
		ShopShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (Board->GetActorLocation() - From).Rotation());
		if (ShopShotCamera)
		{
			SetViewTarget(ShopShotCamera);
		}
		return;
	}
	// Odd steps show a page, even steps take its picture.
	const int32 PageIndex = (Step - 1) / 2;
	if (Step % 2 == 1)
	{
		Board->ShowPage(PageIndex);
	}
	else
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/board_page%d.png"), PageIndex + 1);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogTemp, Display, TEXT("[BoardShot] SHOT %s"), *Path);
	}
}

void AWeirdPackagePlayerController::RunJournalShotStep()
{
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("[JournalShot] SHOT %s"), *Path);
	};
	switch (JournalShotStep++)
	{
	case 0:
		if (DeliveryJournalWidget && !DeliveryJournalWidget->IsJournalOpen())
		{
			DeliveryJournalWidget->SetJournalOpen(true);
		}
		break;
	case 1: Shot(TEXT("journal")); break;
	case 2:
		if (DeliveryJournalWidget)
		{
			// The other tabs (STORY.md section 6): 업무 수첩, then 특산 택배 도감.
			DeliveryJournalWidget->SelectTab(1);
		}
		break;
	case 3: Shot(TEXT("journal_handbook")); break;
	case 4:
		if (DeliveryJournalWidget)
		{
			DeliveryJournalWidget->SelectTab(2);
		}
		break;
	case 5: Shot(TEXT("journal_guide")); break;
	case 6:
		if (DeliveryJournalWidget)
		{
			DeliveryJournalWidget->SelectTab(0);
			DeliveryJournalWidget->SetJournalOpen(false);
		}
		CreateRoundEndConfirmationWidget();
		if (RoundEndConfirmationWidget)
		{
			RoundEndConfirmationWidget->OpenConfirmation();
		}
		break;
	case 7: Shot(TEXT("round_end_confirm")); break;
	default:
		GetWorldTimerManager().ClearTimer(JournalShotTimerHandle);
		if (RoundEndConfirmationWidget)
		{
			RoundEndConfirmationWidget->CloseConfirmation();
		}
		break;
	}
}

void AWeirdPackagePlayerController::RunPauseShotStep()
{
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("[PauseShot] SHOT %s"), *Path);
	};
	switch (PauseShotStep++)
	{
	case 0:
		if (FParse::Param(FCommandLine::Get(), TEXT("WPKeyTest")))
		{
			// Key rebinding test (not saved): interact R, heal kit K, sprint Ctrl, then the input mapping copy is checked.
			if (UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
			{
				Settings->KeyOverrides.Add(TEXT("Interact"), EKeys::R);
				Settings->KeyOverrides.Add(TEXT("HealKit"), EKeys::K);
				Settings->KeyOverrides.Add(TEXT("Sprint"), EKeys::LeftControl);
				WPKeyBindings::ApplyToPlayer(this);
			}
			if (const UWeirdPackageLocalPlayer* WeirdLocalPlayer = Cast<UWeirdPackageLocalPlayer>(GetLocalPlayer()); WeirdLocalPlayer && WeirdLocalPlayer->RemappedInputContext)
			{
				for (const FEnhancedActionKeyMapping& Mapping : WeirdLocalPlayer->RemappedInputContext->GetMappings())
				{
					UE_LOG(LogTemp, Display, TEXT("[KeyTest] %s -> %s"), Mapping.Action ? *Mapping.Action->GetName() : TEXT("-"), *Mapping.Key.ToString());
				}
			}
			UE_LOG(LogTemp, Display, TEXT("[KeyTest] prompt '%s', heal key %s"),
				*WPKeyBindings::ReplaceKeyLabels(NSLOCTEXT("KeyTest", "Prompt", "잡기 [E] · [H] 회복 키트")).ToString(),
				*WPKeyBindings::GetKey(TEXT("HealKit")).ToString());
		}
		OpenPauseMenu();
		break;
	case 1: Shot(TEXT("pause_menu")); break;
	case 2: OpenSettingsPanel(); break;
	case 3: Shot(TEXT("pause_settings")); break;
	case 4:
		if (SettingsPanelWidget)
		{
			SettingsPanelWidget->ScrollToKeys();
		}
		break;
	case 5: Shot(TEXT("pause_settings_keys")); break;
	case 6:
		// The engine saves the settings when it quits: put the test keys back so they never reach the ini.
		if (FParse::Param(FCommandLine::Get(), TEXT("WPKeyTest")))
		{
			if (UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
			{
				Settings->KeyOverrides.Reset();
				WPKeyBindings::ApplyToPlayer(this);
			}
		}
		break;
	default:
		GetWorldTimerManager().ClearTimer(PauseShotTimerHandle);
		ClosePauseMenu();
		break;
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
		// Esc opens the pause menu; P too, because Esc stops PIE in the editor.
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AWeirdPackagePlayerController::TogglePauseMenu);
		InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AWeirdPackagePlayerController::TogglePauseMenu);
		// Rebindable controller keys (return vote, heal kit, tool slots, use tool): every key press is checked against
		// the player's keys (WPKeyBindings), without consuming it, so the pawn's input still gets it.
		FInputKeyBinding& AnyKey = InputComponent->BindKey(EKeys::AnyKey, IE_Pressed, this, &AWeirdPackagePlayerController::HandleAnyKeyPressed);
		AnyKey.bConsumeInput = false;
	}
}

void AWeirdPackagePlayerController::HandleAnyKeyPressed(FKey Key)
{
	if (Key == WPKeyBindings::GetKey(TEXT("ReturnVote")))
	{
		HandleReturnVoteKey();
	}
	if (Key == WPKeyBindings::GetKey(TEXT("HealKit")))
	{
		HandleHealKitKey();
	}
	if (Key == WPKeyBindings::GetKey(TEXT("ToolSlot1")))
	{
		HandleToolSlot1Key();
	}
	if (Key == WPKeyBindings::GetKey(TEXT("ToolSlot2")))
	{
		HandleToolSlot2Key();
	}
	if (Key == WPKeyBindings::GetKey(TEXT("UseTool")))
	{
		HandleUseToolKey();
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
