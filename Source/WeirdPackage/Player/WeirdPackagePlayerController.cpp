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
#include "WeirdPackage/UI/TravelLoadingScreen.h"
#include "WeirdPackage/UI/DeliveryJournalWidget.h"
#include "WeirdPackage/UI/PauseMenuWidget.h"
#include "WeirdPackage/UI/SettingsPanelWidget.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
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
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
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
#include "WeirdPackage/Gameplay/Villa/VillaModule.h"
#include "WeirdPackage/Gameplay/Villa/VillaCorridorHazards.h"
#include "WeirdPackage/Gameplay/Villa/VillaLayoutGenerator.h"
#include "Components/PointLightComponent.h"
#include "DynamicRHI.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "WeirdPackage/Player/WeirdPackageCheatManager.h"
#include "WeirdPackage/Gameplay/PowerCircuit.h"
#include "GameFramework/DamageType.h"
#include "CanvasItem.h"
#include "Debug/DebugDrawService.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"

AWeirdPackagePlayerController::AWeirdPackagePlayerController()
{
	// WP test cheats in the console (`); the engine makes the cheat manager when cheats are allowed.
	CheatClass = UWeirdPackageCheatManager::StaticClass();
}

void AWeirdPackagePlayerController::ServerRunCheat_Implementation(const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	UWeirdPackageCheatManager::RunOnServer(this, Command, Args);
#endif
}

void AWeirdPackagePlayerController::ClientCheatMessage_Implementation(const FString& Message, float Seconds)
{
	ClientMessage(Message);
#if !UE_BUILD_SHIPPING
	if (!CheatDrawHandle.IsValid())
	{
		CheatDrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &AWeirdPackagePlayerController::DrawCheatLines));
	}
	const double HideTime = FPlatformTime::Seconds() + Seconds;
	TArray<FString> Parts;
	Message.ParseIntoArrayLines(Parts, false);
	for (FString& Part : Parts)
	{
		CheatLines.Add({MoveTemp(Part), HideTime});
	}
	constexpr int32 MaxCheatLines = 30;
	if (CheatLines.Num() > MaxCheatLines)
	{
		CheatLines.RemoveAt(0, CheatLines.Num() - MaxCheatLines);
	}
#endif
}

void AWeirdPackagePlayerController::DrawCheatLines(UCanvas* Canvas, APlayerController* DrawingController)
{
	if (!Canvas || (DrawingController && DrawingController != this))
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	CheatLines.RemoveAll([Now](const FCheatLine& Line) { return Line.HideTime <= Now; });
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (CheatLines.IsEmpty() || !Font)
	{
		return;
	}

	// A line with a run of two or more spaces is a help row: command, then its description in a second column.
	struct FRow
	{
		FString Left;
		FString Right;
	};
	TArray<FRow> Rows;
	float LeftWidth = 0.0f;
	float RightWidth = 0.0f;
	float SingleWidth = 0.0f;
	float LineHeight = 0.0f;
	for (const FCheatLine& Line : CheatLines)
	{
		FRow& Row = Rows.AddDefaulted_GetRef();
		const int32 Gap = Line.Text.Find(TEXT("  "));
		Row.Left = Gap == INDEX_NONE ? Line.Text : Line.Text.Left(Gap);
		Row.Right = Gap == INDEX_NONE ? FString() : Line.Text.Mid(Gap).TrimStart();
		float XL = 0.0f;
		float YL = 0.0f;
		Canvas->StrLen(Font, Row.Left, XL, YL);
		LineHeight = FMath::Max(LineHeight, YL);
		if (Row.Right.IsEmpty())
		{
			SingleWidth = FMath::Max(SingleWidth, XL);
			continue;
		}
		LeftWidth = FMath::Max(LeftWidth, XL);
		Canvas->StrLen(Font, Row.Right, XL, YL);
		RightWidth = FMath::Max(RightWidth, XL);
	}

	const float Scale = FMath::Max(1.0f, Canvas->ClipY / 720.0f);
	const float ColumnGap = LeftWidth > 0.0f ? 14.0f : 0.0f;
	const float Width = FMath::Max(LeftWidth + ColumnGap + RightWidth, SingleWidth) * Scale;
	const float RowHeight = (LineHeight + 2.0f) * Scale;
	const float Margin = 24.0f * Scale;
	const float Pad = 8.0f * Scale;
	const float X = Canvas->ClipX - Margin - Width;
	float Y = Margin;

	FCanvasTileItem Back(FVector2D(X - Pad, Y - Pad), FVector2D(Width + Pad * 2.0f, RowHeight * Rows.Num() + Pad * 2.0f), FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
	Back.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Back);

	FFontRenderInfo RenderInfo;
	RenderInfo.bEnableShadow = true;
	for (const FRow& Row : Rows)
	{
		Canvas->SetDrawColor(FColor(255, 220, 90));
		Canvas->DrawText(Font, Row.Left, X, Y, Scale, Scale, RenderInfo);
		if (!Row.Right.IsEmpty())
		{
			Canvas->SetDrawColor(FColor(235, 235, 235));
			Canvas->DrawText(Font, Row.Right, X + (LeftWidth + ColumnGap) * Scale, Y, Scale, Scale, RenderInfo);
		}
		Y += RowHeight;
	}
}

void AWeirdPackagePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
#if !UE_BUILD_SHIPPING
		// Outside the editor the engine allows cheats only in single player; the WP cheats are for multiplayer tests too.
		if (!CheatManager)
		{
			EnableCheats();
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPCheatShot")))
		{
			GetWorldTimerManager().SetTimer(CheatShotTimerHandle, this, &AWeirdPackagePlayerController::RunCheatShotStep, 1.5f, true, 12.0f);
		}
#endif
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
		if (FParse::Param(FCommandLine::Get(), TEXT("WPLookShot")) && GetNetMode() == NM_Standalone)
		{
			GetWorldTimerManager().SetTimer(LookShotTimerHandle, this, &AWeirdPackagePlayerController::RunLookShotStep, 1.0f, true, 12.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPVillaLightShot")) && GetNetMode() == NM_Standalone)
		{
			GetWorldTimerManager().SetTimer(VillaLightShotTimerHandle, this, &AWeirdPackagePlayerController::RunVillaLightShotStep, 0.25f, true, 15.0f);
		}
		if (FCString::Strifind(FCommandLine::Get(), TEXT("-WPSoundRec=")) && GetNetMode() == NM_Standalone)
		{
			GetWorldTimerManager().SetTimer(SoundRecTimerHandle, this, &AWeirdPackagePlayerController::RunSoundRecStep, 0.02f, true, 15.0f);
		}
		// Standalone only: it spawns and cushions boxes itself.
		if (FParse::Param(FCommandLine::Get(), TEXT("WPCushionShot")) && GetNetMode() == NM_Standalone)
		{
			GetWorldTimerManager().SetTimer(CushionShotTimerHandle, this, &AWeirdPackagePlayerController::RunCushionShotStep, 1.0f, true, 12.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPCartStairShot")) && GetNetMode() == NM_Standalone)
		{
			GetWorldTimerManager().SetTimer(CartStairTimerHandle, this, &AWeirdPackagePlayerController::RunCartStairShotStep, 1.0f, true, 15.0f);
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("WPJournalShot")))
		{
			GetWorldTimerManager().SetTimer(JournalShotTimerHandle, this, &AWeirdPackagePlayerController::RunJournalShotStep, 1.5f, true, 22.0f);
		}
		if ((FParse::Param(FCommandLine::Get(), TEXT("WPTvShot")) || FParse::Param(FCommandLine::Get(), TEXT("WPSignShot")))
			&& (GetNetMode() == NM_Client || FParse::Param(FCommandLine::Get(), TEXT("WPTvDistances"))))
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
		// The settings have their own title in the same place, so the pause menu steps back while they are open.
		if (PauseMenuWidget)
		{
			PauseMenuWidget->SetVisibility(ESlateVisibility::Hidden);
		}
		SettingsPanelWidget->OnClosed = [this]()
		{
			SettingsPanelWidget = nullptr;
			if (PauseMenuWidget)
			{
				PauseMenuWidget->SetVisibility(ESlateVisibility::Visible);
			}
		};
		SettingsPanelWidget->AddToViewport(60);
	}
}

bool AWeirdPackagePlayerController::IsFullScreenMenuOpen() const
{
	return PauseMenuWidget || SettingsPanelWidget || ShopCatalogWidget || (DeliveryJournalWidget && DeliveryJournalWidget->IsJournalOpen());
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
	case 4: case 6:
		// The shop corner itself (2026-12-09: the parcel vending machine and the totes in front of its flap): a wide view,
		// then close on the totes.
		CloseShopCatalog();
		if (Terminal)
		{
			const FVector Forward = Terminal->GetActorForwardVector();
			const FVector Right = Terminal->GetActorRightVector();
			const FVector Base = Terminal->GetActorLocation();
			const bool bWide = ShopShotStep == 5;
			const FVector From = bWide ? Base + Forward * 380.0f + Right * 160.0f + FVector(0.0f, 0.0f, 60.0f)
				: Base + Forward * 200.0f + Right * 90.0f + FVector(0.0f, 0.0f, -10.0f);
			const FVector At = bWide ? Base + Forward * 40.0f + FVector(0.0f, 0.0f, 10.0f) : Base + Forward * 80.0f + FVector(0.0f, 0.0f, -55.0f);
			if (IsValid(ShopShotCamera))
			{
				ShopShotCamera->Destroy();
			}
			if (ACameraActor* ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (At - From).Rotation()))
			{
				ShopShotCamera = ShotCamera;
				SetViewTarget(ShotCamera);
			}
		}
		break;
	case 5: Shot(TEXT("shop_corner")); break;
	case 7: Shot(TEXT("shop_totes")); break;
	case 8:
		if (IsValid(ShopShotCamera))
		{
			ShopShotCamera->Destroy();
		}
		ShopShotCamera = nullptr;
		SetViewTarget(GetPawn());
		break;
	case 9: break;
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

void AWeirdPackagePlayerController::RunLookShotStep()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	if (!Courier || !Courier->StatsComponent || Courier->GetCourierLookCount() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LookShot] no courier or no CourierLooks"));
		GetWorldTimerManager().ClearTimer(LookShotTimerHandle);
		return;
	}
	const int32 Step = LookShotStep++;
	const int32 Look = Step / 4;
	if (Look >= Courier->GetCourierLookCount())
	{
		UE_LOG(LogTemp, Display, TEXT("[LookShot] DONE"));
		GetWorldTimerManager().ClearTimer(LookShotTimerHandle);
		ConsoleCommand(TEXT("quit"));
		return;
	}
	switch (Step % 4)
	{
	case 0:
	{
		// Become the look (as the wardrobe does), dyed blue to check the tint follows the new body, then view it from the front.
		Courier->StatsComponent->SetCourierLook(Look);
		Courier->ApplyShopLook(0.0f, true, FLinearColor(0.0134f, 0.0732f, 0.6038f));
		if (!ShopShotCamera)
		{
			const FVector Forward = Courier->GetActorForwardVector();
			const FVector From = Courier->GetActorLocation() + Forward * 260.0f + FVector(0.0f, 0.0f, 40.0f);
			ShopShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (Courier->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f) - From).Rotation());
		}
		Courier->GetMesh()->SetOwnerNoSee(false);
		Courier->FirstPersonArms->SetHiddenInGame(true);
		if (ShopShotCamera)
		{
			SetViewTarget(ShopShotCamera);
		}
		const USkeletalMeshComponent* Body = Courier->GetMesh();
		UE_LOG(LogTemp, Display, TEXT("[LookShot] look %d (%d) mesh %s anim %s arms %s phys %s"), Look, Courier->GetCourierLookIndex(),
			Body->GetSkeletalMeshAsset() ? *Body->GetSkeletalMeshAsset()->GetName() : TEXT("-"),
			Body->GetAnimInstance() ? *Body->GetAnimInstance()->GetName() : TEXT("-"),
			Courier->FirstPersonArms->GetSkeletalMeshAsset() ? *Courier->FirstPersonArms->GetSkeletalMeshAsset()->GetName() : TEXT("-"),
			Body->GetPhysicsAsset() ? *Body->GetPhysicsAsset()->GetName() : TEXT("-"));
		break;
	}
	case 1:
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/look_%d_front.png"), Look), false, false);
		break;
	case 2:
		// The owner's own view: first-person arms only.
		Courier->GetMesh()->SetOwnerNoSee(true);
		Courier->FirstPersonArms->SetHiddenInGame(false);
		SetViewTarget(Courier);
		break;
	default:
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/look_%d_fp.png"), Look), false, false);
		break;
	}
}

void AWeirdPackagePlayerController::RunSoundRecStep()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	float Seconds = 16.0f;
	FParse::Value(FCommandLine::Get(), TEXT("WPSoundRec="), Seconds);
	const float Now = GetWorld()->GetTimeSeconds();
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SoundRec"));
	if (SoundRecStart < 0.0f)
	{
		const AVillaModule* Dead = nullptr;
		for (TActorIterator<AVillaCorridorHazards> It(GetWorld()); It; ++It)
		{
			if (It->Generator && It->Entries.ContainsByPredicate([](const FVillaHazardEntry& Entry) { return Entry.Type == EVillaHazardType::Blackout; }))
			{
				const AVillaModule* Module = It->Generator->FindSpawnedModule(It->PlacementIndex);
				// Half way in, or short of the first thing to fall into or slip on.
				float Stop = Module ? Module->ModuleLength * 0.5f : 0.0f;
				for (const FVillaHazardEntry& Entry : It->Entries)
				{
					Stop = Entry.Type != EVillaHazardType::Blackout ? FMath::Min(Stop, Entry.StartX - 100.0f) : Stop;
				}
				if (Module && Stop > SoundRecStop)
				{
					SoundRecStop = Stop;
					Dead = Module;
					SoundRecCorridor = *It;
				}
			}
		}
		if (!Courier || !Dead)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SoundRec] no courier or no dark corridor"));
			GetWorldTimerManager().ClearTimer(SoundRecTimerHandle);
			ConsoleCommand(TEXT("quit"));
			return;
		}
		const FTransform Transform = Dead->GetActorTransform();
		SetControlRotation(FRotator(-6.0f, Transform.Rotator().Yaw, 0.0f));
		Courier->TeleportTo(Transform.TransformPosition(Dead->EntryRelativeLocation + FVector(-450.0f, 0.0f, 40.0f))
			+ FVector(0.0f, 0.0f, Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f), FRotator(0.0f, Transform.Rotator().Yaw, 0.0f));
		ConsoleCommand(TEXT("t.MaxFPS 60"));
		// The engine mutes a game whose window is not in front, and an offscreen one never is.
		FApp::SetUnfocusedVolumeMultiplier(1.0f);
		SoundRecStart = Now;
		UE_LOG(LogTemp, Display, TEXT("[SoundRec] corridor %.0f cm, recording %.0f s"), Dead->ModuleLength, Seconds);
		UAudioMixerBlueprintLibrary::StartRecordingOutput(this, Seconds);
		return;
	}
	const float Elapsed = Now - SoundRecStart;
	const AVillaCorridorHazards* Corridor = SoundRecCorridor.Get();
	if (!Courier || !Corridor || Elapsed >= Seconds)
	{
		UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("dark_corridor"), Folder);
		UE_LOG(LogTemp, Display, TEXT("[SoundRec] DONE after %.1f s"), Elapsed);
		GetWorldTimerManager().ClearTimer(SoundRecTimerHandle);
		FTimerHandle Quit;
		GetWorldTimerManager().SetTimer(Quit, FTimerDelegate::CreateWeakLambda(this, [this]() { ConsoleCommand(TEXT("quit")); }), 3.0f, false);
		return;
	}
	if (Elapsed > 2.5f && !Courier->bFlashlightOn)
	{
		Courier->ToggleFlashlight();
	}
	// Walks in, then stands still in the dark for the rest.
	const float Into = Corridor->GetActorTransform().InverseTransformPosition(Courier->GetActorLocation()).X;
	if (Elapsed > 1.0f && Into < SoundRecStop)
	{
		Courier->AddMovementInput(FRotator(0.0f, GetControlRotation().Yaw, 0.0f).Vector());
	}
}

void AWeirdPackagePlayerController::RunVillaLightShotStep()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	if (VillaLightSpots.IsEmpty())
	{
		AVillaLayoutGenerator* Villa = nullptr;
		for (TActorIterator<AVillaLayoutGenerator> It(GetWorld()); It; ++It)
		{
			Villa = *It;
			break;
		}
		if (!Courier || !Villa || Villa->GeneratedLayout.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[VillaLight] no courier or no generated villa"));
			GetWorldTimerManager().ClearTimer(VillaLightShotTimerHandle);
			ConsoleCommand(TEXT("quit"));
			return;
		}
		int32 DeadIndex = INDEX_NONE;
		float DeadHoleStart = -1.0f;
		for (TActorIterator<AVillaCorridorHazards> It(GetWorld()); It; ++It)
		{
			if (It->Entries.ContainsByPredicate([](const FVillaHazardEntry& Entry) { return Entry.Type == EVillaHazardType::Blackout; }))
			{
				DeadIndex = It->PlacementIndex;
				if (const FVillaHazardEntry* Hole = It->Entries.FindByPredicate([](const FVillaHazardEntry& Entry) { return Entry.Type == EVillaHazardType::CollapsedFloor; }))
				{
					DeadHoleStart = Hole->StartX;
				}
				break;
			}
		}
		const AVillaModule* Corridor = nullptr;
		const AVillaModule* Hall = nullptr;
		const AVillaModule* Stair = nullptr;
		int32 Lamps = 0;
		int32 ShadowedLamps = 0;
		for (int32 Index = 0; Index < Villa->GeneratedLayout.Num(); ++Index)
		{
			const AVillaModule* Module = Villa->FindSpawnedModule(Index);
			if (!Module)
			{
				continue;
			}
			for (const UPointLightComponent* Lamp : Module->GetCeilingLights())
			{
				Lamps += Lamp->IsVisible() ? 1 : 0;
				ShadowedLamps += Lamp->IsVisible() && Lamp->CastShadows ? 1 : 0;
			}
			if (Index == DeadIndex)
			{
				continue;
			}
			const bool bFlat = FMath::IsNearlyZero(Module->VerticalRise);
			if (!Corridor && bFlat && Module->ModuleKind == EVillaModuleKind::Corridor && Module->ModuleLength >= 1200.0f && Module->ModuleWidth < 900.0f)
			{
				Corridor = Module;
			}
			if (!Hall && bFlat && Module->ModuleWidth >= 1200.0f && Module->ModuleLength >= 1200.0f)
			{
				Hall = Module;
			}
			if (!Stair && Module->VerticalRise > 0.0f
				&& (Module->StairStyle == EVillaStairStyle::StraightSteps || Module->StairStyle == EVillaStairStyle::Grand))
			{
				Stair = Module;
			}
		}
		auto AddSpot = [this](const TCHAR* Name, const AVillaModule* Module, const FVector& FromEntry, float Pitch, float Yaw, bool bFlashlight)
		{
			const FTransform Transform = Module->GetActorTransform();
			const FVector Feet = Transform.TransformPosition(Module->EntryRelativeLocation + FromEntry);
			VillaLightSpots.Add({Name, Feet, FRotator(Pitch, Transform.Rotator().Yaw + Yaw, 0.0f), bFlashlight});
			UE_LOG(LogTemp, Display, TEXT("[VillaLight] spot %s in %s at %s"), Name, *Module->GetClass()->GetName(), *Feet.ToCompactString());
		};
		// "-WPVillaDeadOnly": just the dead corridor.
		if (FParse::Param(FCommandLine::Get(), TEXT("WPVillaDeadOnly"))) { Corridor = Hall = Stair = nullptr; }
		if (Corridor) { AddSpot(TEXT("corridor"), Corridor, FVector(60.0f, 0.0f, 0.0f), -4.0f, 0.0f, false); }
		if (Hall) { AddSpot(TEXT("hall"), Hall, FVector(80.0f, 0.0f, 0.0f), -4.0f, 0.0f, false); }
		if (Stair) { AddSpot(TEXT("stair"), Stair, FVector(40.0f, 0.0f, 0.0f), 12.0f, 0.0f, false); }
		if (const AVillaModule* Dead = DeadIndex != INDEX_NONE ? Villa->FindSpawnedModule(DeadIndex) : nullptr)
		{
			// From outside, at the threshold (does the darkness begin without a line?), then inside.
			const float Length = Dead->ModuleLength;
			AddSpot(TEXT("dead_from_entry"), Dead, FVector(-350.0f, 0.0f, 40.0f), -4.0f, 0.0f, false);
			AddSpot(TEXT("dead_from_entry_light"), Dead, FVector(-350.0f, 0.0f, 40.0f), -4.0f, 0.0f, true);
			AddSpot(TEXT("dead_doorway"), Dead, FVector(-120.0f, 0.0f, 40.0f), -18.0f, 0.0f, false);
			AddSpot(TEXT("dead_doorway_light"), Dead, FVector(-120.0f, 0.0f, 40.0f), -18.0f, 0.0f, true);
			AddSpot(TEXT("dead_step_in"), Dead, FVector(120.0f, 0.0f, 0.0f), -18.0f, 0.0f, false);
			AddSpot(TEXT("dead_inside"), Dead, FVector(Length * 0.4f, 0.0f, 0.0f), -4.0f, 0.0f, false);
			AddSpot(TEXT("dead_flashlight"), Dead, FVector(Length * 0.4f, 0.0f, 0.0f), -4.0f, 0.0f, true);
			AddSpot(TEXT("dead_flashlight_floor"), Dead, FVector(Length * 0.4f, 0.0f, 0.0f), -30.0f, 0.0f, true);
			if (DeadHoleStart > 0.0f)
			{
				// Standing before the hole in its floor (-WPVillaDeadHole).
				AddSpot(TEXT("dead_hole"), Dead, FVector(DeadHoleStart - 90.0f, 0.0f, 0.0f), -30.0f, 0.0f, false);
				AddSpot(TEXT("dead_hole_light"), Dead, FVector(DeadHoleStart - 90.0f, 0.0f, 0.0f), -30.0f, 0.0f, true);
			}
			AddSpot(TEXT("dead_leaving"), Dead, FVector(Length - 200.0f, 0.0f, 0.0f), -4.0f, 0.0f, true);
		}
		UE_LOG(LogTemp, Display, TEXT("[VillaLight] seed %d modules %d lamps %d shadowed %d dead %d legacy %d"), Villa->GenerationSeed,
			Villa->GeneratedLayout.Num(), Lamps, ShadowedLamps, DeadIndex, AVillaModule::UsesLegacyLighting() ? 1 : 0);
		if (VillaLightSpots.IsEmpty())
		{
			GetWorldTimerManager().ClearTimer(VillaLightShotTimerHandle);
			ConsoleCommand(TEXT("quit"));
			return;
		}
		// The dead corridor alone is about its look: capped, so the run stays light on the PC.
		ConsoleCommand(FParse::Param(FCommandLine::Get(), TEXT("WPVillaDeadOnly")) ? TEXT("t.MaxFPS 30") : TEXT("t.MaxFPS 0"));
	}

	// Per spot: move there, let lighting and shadows settle, sample frame and GPU time for 3 s, photograph.
	constexpr int32 TicksPerSpot = 26;
	const int32 SpotIndex = VillaLightShotStep / TicksPerSpot;
	const int32 SpotTick = VillaLightShotStep++ % TicksPerSpot;
	if (!Courier || SpotIndex >= VillaLightSpots.Num())
	{
		UE_LOG(LogTemp, Display, TEXT("[VillaLight] DONE"));
		GetWorldTimerManager().ClearTimer(VillaLightShotTimerHandle);
		ConsoleCommand(TEXT("quit"));
		return;
	}
	const FVillaLightSpot& Spot = VillaLightSpots[SpotIndex];
	SetControlRotation(Spot.View);
	if (SpotTick == 0)
	{
		Courier->GetCharacterMovement()->StopMovementImmediately();
		Courier->TeleportTo(Spot.Feet + FVector(0.0f, 0.0f, Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f),
			FRotator(0.0f, Spot.View.Yaw, 0.0f));
		if (Courier->bFlashlightOn != Spot.bFlashlight)
		{
			Courier->ToggleFlashlight();
		}
		VillaLightFrameMs.Reset();
		VillaLightGpuMs.Reset();
	}
	else if (SpotTick >= 12 && SpotTick < 24)
	{
		VillaLightFrameMs.Add(FApp::GetDeltaTime() * 1000.0f);
		VillaLightGpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	}
	else if (SpotTick == 24)
	{
		FString Tag = TEXT("shot");
		FParse::Value(FCommandLine::Get(), TEXT("WPShotTag="), Tag);
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/villa_light/%s_%s.png"), *Tag, *Spot.Name), false, false);
	}
	else if (SpotTick == 25)
	{
		auto Average = [](const TArray<float>& Values)
		{
			float Total = 0.0f;
			for (const float Value : Values) { Total += Value; }
			return Values.IsEmpty() ? 0.0f : Total / Values.Num();
		};
		UE_LOG(LogTemp, Display, TEXT("[VillaLight] RESULT villa_light %s frame_ms=%.1f gpu_ms=%.1f at %s"), *Spot.Name,
			Average(VillaLightFrameMs), Average(VillaLightGpuMs), *Courier->GetActorLocation().ToCompactString());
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

void AWeirdPackagePlayerController::RunCartStairShotStep()
{
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	UWorld* World = GetWorld();
	if (!Courier || !World)
	{
		return;
	}
	const int32 Step = CartStairStep++;
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogTemp, Display, TEXT("[CartStair] SHOT %s"), *Path);
	};
	const auto Finish = [this](const TCHAR* Why)
	{
		UE_LOG(LogTemp, Display, TEXT("[CartStair] DONE %s"), Why);
		GetWorldTimerManager().ClearTimer(CartStairWalkHandle);
		GetWorldTimerManager().ClearTimer(CartStairTimerHandle);
		ConsoleCommand(TEXT("quit"));
	};
	const auto Log = [&](const TCHAR* When)
	{
		const ADeliveryHandCart* Cart = CartStairCart.Get();
		const FVector CartAt = Cart ? Cart->GetActorLocation() : FVector::ZeroVector;
		const double Feet = Courier->GetActorLocation().Z - Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		UE_LOG(LogTemp, Display, TEXT("[CartStair] %s wp=%d cart(local)=%s courier(local)=%s cart_rise=%.0f courier_rise=%.0f pitch=%.0f roll=%.0f pushing=%d gap=%.0f"),
			When, CartStairWaypoint, *CartStairModule.InverseTransformPosition(CartAt).ToCompactString(),
			*CartStairModule.InverseTransformPosition(Courier->GetActorLocation()).ToCompactString(), CartAt.Z - CartStairEntry.Z, Feet - CartStairEntry.Z,
			Cart ? Cart->GetActorRotation().Pitch : 0.0, Cart ? Cart->GetActorRotation().Roll : 0.0, Courier->IsPushingCart() ? 1 : 0,
			Cart ? FVector::Dist2D(CartAt, Courier->GetActorLocation()) : -1.0);
	};
	// A camera beside and behind the courier, looking at the cart.
	const auto Camera = [&]()
	{
		const FVector Facing = FRotator(0.0f, Courier->GetActorRotation().Yaw, 0.0f).Vector();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
		const FVector Target = CartStairCart ? CartStairCart->GetActorLocation() : Courier->GetActorLocation();
		const FVector From = Courier->GetActorLocation() - Facing * 260.0f + Side * 90.0f + FVector(0.0f, 0.0f, 120.0f);
		if (!ShopShotCamera)
		{
			ShopShotCamera = World->SpawnActor<ACameraActor>(From, (Target - From).Rotation());
		}
		if (ShopShotCamera)
		{
			ShopShotCamera->SetActorLocationAndRotation(From, (Target - From).Rotation());
			Courier->GetMesh()->SetOwnerNoSee(false);
			Courier->FirstPersonArms->SetHiddenInGame(true);
			SetViewTarget(ShopShotCamera);
		}
	};
	// Walks along the path every frame (standalone runs faster than 50 fps, and frames without input braked the courier
	// to a crawl), steering at the path point in hand; it is passed once the courier is near it. Up the path Ahead is +1,
	// back down -1.
	const auto Walk = [this](int32 Ahead)
	{
		GetWorldTimerManager().SetTimer(CartStairWalkHandle, [this, Ahead]()
		{
			APawn* MyPawn = GetPawn();
			if (!MyPawn || !CartStairPath.IsValidIndex(CartStairWaypoint))
			{
				return;
			}
			const FVector Point = CartStairPath[CartStairWaypoint];
			const bool bLast = !CartStairPath.IsValidIndex(CartStairWaypoint + Ahead);
			if (!bLast && FVector::Dist2D(MyPawn->GetActorLocation(), Point) < 60.0)
			{
				CartStairWaypoint += Ahead;
				UE_LOG(LogTemp, Display, TEXT("[CartStair] next point %d"), CartStairWaypoint);
				return;
			}
			const FVector Dir = (Point - MyPawn->GetActorLocation()).GetSafeNormal2D();
			SetControlRotation(FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));
			// As a player would: after a sharp turn, wait for the cart to come round in front before walking on.
			const FVector ToCart = CartStairCart ? (CartStairCart->GetActorLocation() - MyPawn->GetActorLocation()).GetSafeNormal2D() : Dir;
			if ((ToCart | Dir) > 0.9)
			{
				MyPawn->AddMovementInput(Dir, 1.0f);
			}
		}, 0.005f, true);
	};

	if (CartStairPhase == 0)
	{
		// A stair of the style asked for (-WPCartStairStyle=N, EVillaStairStyle), else the first straight one, else any.
		int32 WantedStyle = -1;
		FParse::Value(FCommandLine::Get(), TEXT("WPCartStairStyle="), WantedStyle);
		const auto Rank = [WantedStyle](const AVillaModule* Module)
		{
			return int32(Module->StairStyle) == WantedStyle ? 2 : (Module->StairStyle == EVillaStairStyle::StraightSteps ? 1 : 0);
		};
		AVillaModule* Stair = nullptr;
		for (TActorIterator<AVillaModule> It(World); It; ++It)
		{
			if (It->ModuleKind == EVillaModuleKind::Stair && (!Stair || Rank(*It) > Rank(Stair)))
			{
				Stair = *It;
			}
		}
		if (!Stair)
		{
			Finish(TEXT("no stair module in this map"));
			return;
		}
		const FTransform Module = Stair->GetActorTransform();
		CartStairModule = Module;
		const TArray<FTransform> Exits = Stair->GetExitConnectorRelativeTransforms();
		const FTransform Exit = (Exits.IsEmpty() ? Stair->GetExitConnectorRelativeTransform() : Exits[0]) * Module;
		const FVector EntryLocal = Stair->GetEntryConnectorRelativeTransform().GetLocation();
		CartStairEntry = Module.TransformPosition(EntryLocal);
		CartStairPath.Reset();
		CartStairPath.Add(CartStairEntry);
		if (Stair->StairStyle == EVillaStairStyle::HalfTurn)
		{
			// Up the first flight, a step onto the far landing (the cart, ahead, then just clears the end wall), across it,
			// and back up the second flight; as a player would turn there. Turning before the courier was on the landing
			// swung the cart over the second flight's step edges and tipped it.
			const float LandingDepth = FMath::Clamp(Stair->ModuleLength * 0.22f, 160.0f, 300.0f);
			const float LandingX = Stair->ModuleLength - LandingDepth + 40.0f;
			CartStairPath.Add(Module.TransformPosition(FVector(LandingX, EntryLocal.Y, Stair->VerticalRise * 0.5f)));
			CartStairPath.Add(Module.TransformPosition(FVector(LandingX, -EntryLocal.Y, Stair->VerticalRise * 0.5f)));
		}
		CartStairPath.Add(Exit.GetLocation());
		CartStairPath.Add(Exit.GetLocation() + (Exit.GetLocation() - CartStairPath.Last(1)).GetSafeNormal2D() * 150.0f);
		CartStairDir = (CartStairPath[1] - CartStairEntry).GetSafeNormal2D();
		CartStairPath.Insert(CartStairEntry - CartStairDir * 250.0f, 0);
		CartStairWaypoint = 1;
		FString Points;
		for (const FVector& Point : CartStairPath)
		{
			Points += Module.InverseTransformPosition(Point).ToCompactString() + TEXT(" ");
		}
		UE_LOG(LogTemp, Display, TEXT("[CartStair] stair %s style=%d rise=%.0f length=%.0f width=%.0f path(local)=%s"), *Stair->GetName(),
			int32(Stair->StairStyle), Stair->VerticalRise, Stair->ModuleLength, Stair->ModuleWidth, *Points);

		const float HalfHeight = Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector CourierAt = CartStairEntry - CartStairDir * 300.0f + FVector(0.0f, 0.0f, HalfHeight + 5.0f);
		Courier->TeleportTo(CourierAt, CartStairDir.Rotation());
		SetControlRotation(FRotator(0.0f, CartStairDir.Rotation().Yaw, 0.0f));
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CartStairCart = World->SpawnActor<ADeliveryHandCart>(ADeliveryHandCart::StaticClass(), CartStairEntry - CartStairDir * 170.0f + FVector(0.0f, 0.0f, 2.0f),
			FRotator(0.0f, CartStairDir.Rotation().Yaw, 0.0f), Parameters);
		CartStairPhase = 1;
		CartStairPhaseStart = Step + 2;
		return;
	}
	if (Step == CartStairPhaseStart - 1 && CartStairPhase == 1)
	{
		UE_LOG(LogTemp, Display, TEXT("[CartStair] pushed=%d"), CartStairCart && CartStairCart->StartPushing(Courier) ? 1 : 0);
		Log(TEXT("start"));
		Camera();
		return;
	}
	if (Step == CartStairPhaseStart && CartStairPhase == 1)
	{
		Shot(TEXT("stair_start"));
		Walk(1);
		return;
	}

	const int32 InPhase = Step - CartStairPhaseStart;
	const FVector CourierAt = Courier->GetActorLocation();
	if (CartStairPhase == 1)
	{
		Log(*FString::Printf(TEXT("up_%ds"), InPhase));
		Camera();
		if (InPhase == 2 || InPhase == 5)
		{
			Shot(InPhase == 2 ? TEXT("stair_up") : TEXT("stair_up2"));
		}
		const bool bTop = CartStairWaypoint == CartStairPath.Num() - 1 && FVector::Dist2D(CourierAt, CartStairPath.Last()) < 80.0;
		if (bTop || InPhase >= 20 || !Courier->IsPushingCart())
		{
			GetWorldTimerManager().ClearTimer(CartStairWalkHandle);
			Log(bTop ? TEXT("TOP reached") : (Courier->IsPushingCart() ? TEXT("TOP timeout") : TEXT("TOP lost the cart")));
			Shot(TEXT("stair_top"));
			// Turn round with the cart and go back down the same way.
			CartStairPhase = 2;
			CartStairPhaseStart = Step + 1;
			if (Courier->IsPushingCart())
			{
				CartStairWaypoint = CartStairPath.Num() - 2;
				Walk(-1);
			}
			else
			{
				// From above, to see what it is caught on; quit on the next step.
				if (ShopShotCamera && CartStairCart)
				{
					const FVector Above = CartStairCart->GetActorLocation() + FVector(0.0f, 0.0f, 320.0f) - CartStairDir * 60.0f;
					ShopShotCamera->SetActorLocationAndRotation(Above, (CartStairCart->GetActorLocation() - Above).Rotation());
				}
				CartStairPhase = 3;
			}
		}
		return;
	}
	if (CartStairPhase == 2)
	{
		Log(*FString::Printf(TEXT("down_%ds"), InPhase));
		Camera();
		const bool bBottom = CartStairWaypoint == 0 && FVector::Dist2D(CourierAt, CartStairPath[0]) < 80.0;
		if (InPhase == 3 || InPhase == 6)
		{
			Shot(InPhase == 3 ? TEXT("stair_down") : TEXT("stair_down2"));
		}
		if (bBottom || InPhase >= 20 || !Courier->IsPushingCart())
		{
			GetWorldTimerManager().ClearTimer(CartStairWalkHandle);
			Log(bBottom ? TEXT("BOTTOM reached") : (Courier->IsPushingCart() ? TEXT("BOTTOM timeout") : TEXT("BOTTOM lost the cart")));
			if (!bBottom && ShopShotCamera && CartStairCart)
			{
				const FVector Above = CartStairCart->GetActorLocation() + FVector(0.0f, 0.0f, 320.0f) + CartStairDir * 60.0f;
				ShopShotCamera->SetActorLocationAndRotation(Above, (CartStairCart->GetActorLocation() - Above).Rotation());
				CartStairPhase = 3;
				return;
			}
			Finish(TEXT("round trip"));
		}
		return;
	}
	if (CartStairPhase == 3)
	{
		// The cart slipped out of the hands: seen from above (the camera was moved there a second ago).
		Log(TEXT("caught"));
		Shot(TEXT("stair_caught"));
		CartStairPhase = 4;
		return;
	}
	if (CartStairPhase == 4)
	{
		Finish(TEXT("lost the cart"));
	}
}

void AWeirdPackagePlayerController::RunCheatShotStep()
{
	// Survives the travels (standalone keeps the process): back in the warehouse after WPReturn, it is done.
	static bool bReturned = false;
	UWorld* World = GetWorld();
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetPawn());
	const AWeirdPackageGameState* GameState = World ? World->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (!World || !Courier || !GameState)
	{
		return;
	}
	const auto Shot = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s.png"), Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("[CheatShot] SHOT %s"), *Path);
	};
	const auto Type = [this](const TCHAR* Line)
	{
		UE_LOG(LogTemp, Display, TEXT("[CheatShot] > %s"), Line);
		ConsoleCommand(Line);
	};
	const auto Log = [&](const TCHAR* When)
	{
		const UPlayerHealthComponent* Health = Courier->FindComponentByClass<UPlayerHealthComponent>();
		const UCourierStatsComponent* Stats = Courier->FindComponentByClass<UCourierStatsComponent>();
		int32 Packages = 0, Spare = 0, Carts = 0, PowerOff = 0;
		for (TActorIterator<ADeliveryPackage> It(World); It; ++It)
		{
			++Packages;
			Spare += It->bRequiredForRound ? 0 : 1;
		}
		for (TActorIterator<ADeliveryHandCart> It(World); It; ++It)
		{
			++Carts;
		}
		for (TActorIterator<APowerCircuit> It(World); It; ++It)
		{
			PowerOff += It->bPowerOn ? 0 : 1;
		}
		const ADeliveryTruck* Truck = TActorIterator<ADeliveryTruck>(World) ? *TActorIterator<ADeliveryTruck>(World) : nullptr;
		UE_LOG(LogTemp, Display, TEXT("[CheatShot] %s phase=%d money=%d rating=%.1f health=%.0f stamina=%.0f infinite=%d can_be_damaged=%d packages=%d not_required=%d carts=%d power_off=%d truck_dist=%.0f look=%d mesh=%s cheat_manager=%s"),
			When, int32(GameState->DeliveryPhase), GameState->TeamMoney, GameState->TeamRating, Health ? Health->CurrentHealth : -1.0f,
			Stats ? Stats->Stamina : -1.0f, Stats && Stats->bCheatInfiniteStamina ? 1 : 0, Courier->CanBeDamaged() ? 1 : 0, Packages, Spare, Carts,
			PowerOff, Truck ? FVector::Dist2D(Truck->GetActorLocation(), Courier->GetActorLocation()) : -1.0, Courier->GetCourierLookIndex(),
			*GetNameSafe(Courier->GetMesh() ? Courier->GetMesh()->GetSkeletalMeshAsset() : nullptr), *GetNameSafe(CheatManager));
	};

	const int32 Step = CheatShotStep++;
	if (GameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
	{
		// The delivery map: end the round, then go back.
		switch (Step)
		{
		case 0: Log(TEXT("arrived")); Type(TEXT("WPEndRound")); break;
		case 1: Log(TEXT("ended")); Shot(TEXT("cheat_ended")); break;
		case 2: bReturned = true; Type(TEXT("WPReturn")); break;
		default: break;
		}
		return;
	}
	if (bReturned)
	{
		Log(TEXT("back_in_warehouse"));
		UE_LOG(LogTemp, Display, TEXT("[CheatShot] DONE"));
		GetWorldTimerManager().ClearTimer(CheatShotTimerHandle);
		ConsoleCommand(TEXT("quit"));
		return;
	}
	switch (Step)
	{
	case 0: Log(TEXT("start")); Type(TEXT("WPHelp")); break;
	case 1: Shot(TEXT("cheat_help")); break;
	case 2: Type(TEXT("WPMoney 500")); Type(TEXT("wprating 2.5")); break;
	case 3: Log(TEXT("money_rating")); Type(TEXT("WPPackage glass 3")); Type(TEXT("WPPackage cola")); Type(TEXT("WPCart")); break;
	case 4: Log(TEXT("spawned")); Shot(TEXT("cheat_spawned")); break;
	case 5: Type(TEXT("WPGod")); UGameplayStatics::ApplyDamage(Courier, 40.0f, nullptr, nullptr, UDamageType::StaticClass()); break;
	case 6: Log(TEXT("god_hit40")); Type(TEXT("WPGod")); UGameplayStatics::ApplyDamage(Courier, 40.0f, nullptr, nullptr, UDamageType::StaticClass()); break;
	case 7: Log(TEXT("mortal_hit40")); Type(TEXT("WPHeal")); Type(TEXT("WPStamina")); break;
	case 8: Log(TEXT("healed")); Type(TEXT("WPPower")); break;
	case 9: Log(TEXT("power")); Shot(TEXT("cheat_power")); Type(TEXT("WPPower")); Type(TEXT("WPDebug rules")); Type(TEXT("WPPackage nothing")); break;
	// WPLook (2026-12-21): next, by letter, by number, a wrong one, then back to A.
	case 10: Type(TEXT("WPLook")); break;
	case 11: Log(TEXT("look_next")); Type(TEXT("WPLook d")); break;
	case 12: Log(TEXT("look_d")); Type(TEXT("WPLook 2")); break;
	case 13: Log(TEXT("look_2")); Type(TEXT("WPLook z")); Type(TEXT("WPLook a")); break;
	case 14: Log(TEXT("look_a")); Type(TEXT("WPTruck")); break;
	case 15: Log(TEXT("at_truck")); Shot(TEXT("cheat_truck")); Type(TEXT("WPLoad")); break;
	case 16: Log(TEXT("loaded")); Shot(TEXT("cheat_loaded")); Type(TEXT("WPDispatch")); break;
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
	// -WPTvDistances (standalone, 2026-12-08 TV size trials): slide 4 from where players stand, 5 m, 12 m and the
	// entrance (24.5 m), eyes 1.6 m above the floor, then quits.
	static const bool bDistances = FParse::Param(FCommandLine::Get(), TEXT("WPTvDistances"));
	if (bDistances && Tv)
	{
		static const float Distances[] = { 500.0f, 1200.0f, 2450.0f };
		const int32 DistanceStep = TvShotStep++;
		const int32 DistanceIndex = DistanceStep / 2;
		if (DistanceIndex >= UE_ARRAY_COUNT(Distances))
		{
			GetWorldTimerManager().ClearTimer(TvShotTimerHandle);
			UE_LOG(LogTemp, Display, TEXT("[TvShot] DONE"));
			ConsoleCommand(TEXT("quit"));
			return;
		}
		if (DistanceStep % 2 == 0)
		{
			Tv->DebugShowLine(3);
			FVector From = Tv->GetActorLocation() + Tv->GetActorForwardVector() * Distances[DistanceIndex];
			From.Z = 160.0f;
			const FRotator Look = (Tv->GetActorLocation() - From).Rotation();
			if (!ShopShotCamera)
			{
				ShopShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, Look);
				SetViewTarget(ShopShotCamera);
			}
			ShopShotCamera->SetActorLocationAndRotation(From, Look);
		}
		else
		{
			const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/tv_dist_%02d.png"), FMath::RoundToInt(Distances[DistanceIndex] / 100.0f));
			FScreenshotRequest::RequestScreenshot(Path, false, false);
			UE_LOG(LogTemp, Display, TEXT("[TvShot] SHOT %s tv_z=%.0f"), *Path, Tv->GetActorLocation().Z);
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
			SettingsPanelWidget->ShowCategory(4);
		}
		break;
	case 5: Shot(TEXT("pause_settings_keys")); break;
	case 6:
		if (SettingsPanelWidget)
		{
			SettingsPanelWidget->ShowCategory(5);
		}
		break;
	case 7: Shot(TEXT("pause_settings_text")); break;
	case 8:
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
	if (CheatDrawHandle.IsValid())
	{
		UDebugDrawService::Unregister(CheatDrawHandle);
		CheatDrawHandle.Reset();
	}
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

void AWeirdPackagePlayerController::PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel)
{
	Super::PreClientTravel(PendingURL, TravelType, bIsSeamlessTravel);
	// Joining from the menu also comes through here, with an address instead of a map: the menu shows that itself.
	if (IsLocalController() && GetNetMode() != NM_Standalone)
	{
		SetIgnoreMoveInput(true);
		if (UTravelLoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<UTravelLoadingScreenSubsystem>())
		{
			Loading->BeginTravel(PendingURL);
		}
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
