// Copyright Epic Games, Inc. All Rights Reserved.

#include "KeyBindings.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "UObject/Package.h"
#include "WeirdPackageGameUserSettings.h"
#include "WeirdPackage/Player/WeirdPackageLocalPlayer.h"

#define LOCTEXT_NAMESPACE "KeyBindings"

namespace WPKeyBindings
{
	const TCHAR* const PlayerContextPath = TEXT("/Game/EnhancedInput/IMC_Player.IMC_Player");

	const TArray<FWPKeyBinding>& All()
	{
		static const TArray<FWPKeyBinding> Bindings = {
			{ TEXT("MoveForward"), LOCTEXT("MoveForward", "앞으로"), EKeys::W, TEXT("IA_Move") },
			{ TEXT("MoveBack"), LOCTEXT("MoveBack", "뒤로"), EKeys::S, TEXT("IA_Move") },
			{ TEXT("MoveLeft"), LOCTEXT("MoveLeft", "왼쪽"), EKeys::A, TEXT("IA_Move") },
			{ TEXT("MoveRight"), LOCTEXT("MoveRight", "오른쪽"), EKeys::D, TEXT("IA_Move") },
			{ TEXT("Sprint"), LOCTEXT("Sprint", "달리기"), EKeys::LeftShift, TEXT("IA_Sprint") },
			{ TEXT("Jump"), LOCTEXT("Jump", "점프 (트럭: 핸드브레이크)"), EKeys::SpaceBar, TEXT("IA_Jump") },
			{ TEXT("Interact"), LOCTEXT("Interact", "들기·놓기·꽂기·상호작용"), EKeys::E, TEXT("IA_Interact") },
			{ TEXT("Throw"), LOCTEXT("Throw", "던지기"), EKeys::LeftMouseButton, TEXT("IA_Throw") },
			{ TEXT("Flashlight"), LOCTEXT("Flashlight", "손전등"), EKeys::F, TEXT("IA_Flashlight") },
			{ TEXT("Journal"), LOCTEXT("Journal", "배송 일지"), EKeys::J, TEXT("IA_Journal") },
			{ TEXT("HealKit"), LOCTEXT("HealKit", "회복 키트"), EKeys::H, NAME_None },
			{ TEXT("ToolSlot1"), LOCTEXT("ToolSlot1", "도구 칸 1 (완충재)"), EKeys::One, NAME_None },
			{ TEXT("ToolSlot2"), LOCTEXT("ToolSlot2", "도구 칸 2 (테이프)"), EKeys::Two, NAME_None },
			{ TEXT("UseTool"), LOCTEXT("UseTool", "도구 쓰기"), EKeys::G, NAME_None },
			{ TEXT("ReturnVote"), LOCTEXT("ReturnVote", "복귀 투표"), EKeys::Enter, NAME_None },
		};
		return Bindings;
	}

	const FWPKeyBinding* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FWPKeyBinding& Binding) { return Binding.Id == Id; });
	}

	FKey GetKey(FName Id)
	{
		const FWPKeyBinding* Binding = Find(Id);
		if (!Binding)
		{
			return EKeys::Invalid;
		}
		if (const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get())
		{
			if (const FKey* Override = Settings->KeyOverrides.Find(Id); Override && Override->IsValid())
			{
				return *Override;
			}
		}
		return Binding->DefaultKey;
	}

	FText KeyLabel(const FKey& Key)
	{
		if (Key == EKeys::LeftMouseButton) { return LOCTEXT("Lmb", "좌클릭"); }
		if (Key == EKeys::RightMouseButton) { return LOCTEXT("Rmb", "우클릭"); }
		if (Key == EKeys::MiddleMouseButton) { return LOCTEXT("Mmb", "휠 클릭"); }
		if (Key == EKeys::ThumbMouseButton) { return LOCTEXT("Mb4", "마우스 4"); }
		if (Key == EKeys::ThumbMouseButton2) { return LOCTEXT("Mb5", "마우스 5"); }
		if (Key == EKeys::SpaceBar) { return FText::FromString(TEXT("Space")); }
		if (Key == EKeys::LeftShift || Key == EKeys::RightShift) { return FText::FromString(TEXT("Shift")); }
		if (Key == EKeys::LeftControl || Key == EKeys::RightControl) { return FText::FromString(TEXT("Ctrl")); }
		if (Key == EKeys::LeftAlt || Key == EKeys::RightAlt) { return FText::FromString(TEXT("Alt")); }
		if (Key == EKeys::Enter) { return FText::FromString(TEXT("Enter")); }
		if (Key == EKeys::Tab) { return FText::FromString(TEXT("Tab")); }
		return Key.GetDisplayName(false);
	}

	bool IsReserved(const FKey& Key)
	{
		return Key == EKeys::Escape || Key == EKeys::P || !Key.IsValid() || Key.IsGamepadKey() || Key.IsAxis1D() || Key.IsAxis2D()
			|| Key == EKeys::MouseWheelAxis || Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown;
	}

	FText ReplaceKeyLabels(const FText& Text)
	{
		const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get();
		if (!Settings || Settings->KeyOverrides.IsEmpty() || Text.IsEmpty())
		{
			return Text;
		}
		FString String = Text.ToString();
		bool bChanged = false;
		for (const FWPKeyBinding& Binding : All())
		{
			const FKey Bound = GetKey(Binding.Id);
			if (Bound == Binding.DefaultKey)
			{
				continue;
			}
			const FString From = FString::Printf(TEXT("[%s]"), *KeyLabel(Binding.DefaultKey).ToString());
			if (String.Contains(From, ESearchCase::CaseSensitive))
			{
				String.ReplaceInline(*From, *FString::Printf(TEXT("[%s]"), *KeyLabel(Bound).ToString()), ESearchCase::CaseSensitive);
				bChanged = true;
			}
		}
		return bChanged ? FText::FromString(String) : Text;
	}

	void ApplyToPlayer(APlayerController* PlayerController)
	{
		ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
		UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer) : nullptr;
		UInputMappingContext* Source = LoadObject<UInputMappingContext>(nullptr, PlayerContextPath);
		if (!Subsystem || !Source)
		{
			return;
		}
		UWeirdPackageLocalPlayer* WeirdLocalPlayer = Cast<UWeirdPackageLocalPlayer>(LocalPlayer);
		if (WeirdLocalPlayer && WeirdLocalPlayer->RemappedInputContext)
		{
			Subsystem->RemoveMappingContext(WeirdLocalPlayer->RemappedInputContext);
		}
		Subsystem->RemoveMappingContext(Source);
		if (!WeirdLocalPlayer)
		{
			// Without the project's local player there is nowhere to keep a copy: the plain asset.
			Subsystem->AddMappingContext(Source, 0);
			return;
		}

		UInputMappingContext* Copy = DuplicateObject<UInputMappingContext>(Source, GetTransientPackage(),
			MakeUniqueObjectName(GetTransientPackage(), UInputMappingContext::StaticClass(), TEXT("IMC_Player_Keys")));
		int32 Changed = 0;
		for (int32 Index = 0; Index < Copy->GetMappings().Num(); ++Index)
		{
			FEnhancedActionKeyMapping& Mapping = Copy->GetMapping(Index);
			if (!Mapping.Action)
			{
				continue;
			}
			for (const FWPKeyBinding& Binding : All())
			{
				if (!Binding.InputAction.IsNone() && Mapping.Action->GetFName() == Binding.InputAction && Mapping.Key == Binding.DefaultKey)
				{
					const FKey Bound = GetKey(Binding.Id);
					if (Bound != Mapping.Key)
					{
						Mapping.Key = Bound;
						++Changed;
					}
					break;
				}
			}
		}
		WeirdLocalPlayer->RemappedInputContext = Copy;
		Subsystem->AddMappingContext(Copy, 0);
		UE_LOG(LogTemp, Display, TEXT("[KeyBindings] applied IMC_Player copy, %d key(s) changed"), Changed);
	}

	void ApplyToAllLocalPlayers(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PlayerController = It->Get();
			// Only where the game has put the player mapping context (the main menu has none).
			if (PlayerController && PlayerController->IsLocalController() && PlayerController->GetPawn())
			{
				ApplyToPlayer(PlayerController);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
