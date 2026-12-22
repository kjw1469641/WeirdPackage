// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageCheatManager.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Parse.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/PowerCircuit.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Player/CourierLookDefinition.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Player/WeirdPackagePlayerController.h"

namespace WeirdPackageCheats
{
	/** Console words for the package kinds and their Blueprint classes. */
	struct FPackageKind
	{
		const TCHAR* Word;
		const TCHAR* Blueprint;
	};
	constexpr FPackageKind PackageKinds[] = {
		{ TEXT("glass"), TEXT("BP_Package_FragileGlass") },
		{ TEXT("cola"), TEXT("BP_Package_Carbonated") },
		{ TEXT("flower"), TEXT("BP_Package_Flowers") },
		{ TEXT("mirror"), TEXT("BP_Package_VintageMirror") },
		{ TEXT("toy"), TEXT("BP_Package_RecipientNameToy") },
		{ TEXT("doc"), TEXT("BP_Package_Documents") },
	};

	const TCHAR* const HelpLines[] = {
		TEXT("WPMoney [금액]        팀 지갑에 돈 더하기 (기본 1000, 음수면 빼기)"),
		TEXT("WPRating [평점]       팀 평점 정하기 (기본 3.0)"),
		TEXT("WPHeal                체력·스태미나 가득"),
		TEXT("WPGod                 데미지 안 받기 켜고 끄기"),
		TEXT("WPStamina             스태미나 무한 켜고 끄기"),
		TEXT("WPPackage [종류] [개수]  앞에 택배: glass cola flower mirror toy doc"),
		TEXT("WPCart                앞에 손수레"),
		TEXT("WPTruck               트럭 뒤 경사로 앞으로 이동"),
		TEXT("WPLoad [all]          이번 주문 택배를 트럭 선반에 싣기 (all: 선택 주문도)"),
		TEXT("WPDispatch            필수 택배 싣고 바로 출발"),
		TEXT("WPEndRound            배달 라운드 바로 끝내기"),
		TEXT("WPReturn              바로 창고로 복귀"),
		TEXT("WPPower               정전 켜고 끄기"),
		TEXT("WPDebug [impact|rules|rating]  디버그 글자 켜고 끄기 (호스트 화면)"),
		TEXT("WPLook [A|B|C|D]      캐릭터 바꾸기 (비우면 다음 캐릭터, 어느 맵에서나)"),
		TEXT("엔진 치트: Fly Ghost Walk Slomo 0.5 Teleport (호스트만)"),
	};

	FVector FlatForward(const AWeirdPackagePlayerController* Controller, const APawn* Pawn)
	{
		const float Yaw = Controller ? Controller->GetControlRotation().Yaw : Pawn->GetActorRotation().Yaw;
		return FRotator(0.0f, Yaw, 0.0f).Vector();
	}

	/** Loads this round's packages into free truck slots; returns how many went in. */
	int32 LoadTruck(UWorld* World, ADeliveryTruck* Truck, bool bOptionalToo, int32& OutNoRoom)
	{
		int32 Loaded = 0;
		OutNoRoom = 0;
		for (TActorIterator<ADeliveryPackage> It(World); It; ++It)
		{
			ADeliveryPackage* Package = *It;
			if (Package->IsStoredInCargo() || Package->bIsMirrorDecoy || (!Package->bRequiredForRound && !bOptionalToo))
			{
				continue;
			}
			if (IsValid(Package->HoldingCharacter))
			{
				Package->HoldingCharacter->ForceReleasePackage(Package);
			}
			bool bStored = false;
			for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount() && !bStored; ++Slot)
			{
				bStored = Truck->IsCargoSlotFree(Slot) && Truck->StorePackageInCargoSlot(Package, Slot, false);
			}
			bStored ? ++Loaded : ++OutNoRoom;
		}
		return Loaded;
	}
}

bool UWeirdPackageCheatManager::ProcessConsoleExec(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor)
{
	const TCHAR* Rest = Cmd;
	FString Word;
	if (FParse::Token(Rest, Word, false) && Word.Len() > 2 && Word.StartsWith(TEXT("WP")) && FindFunction(FName(*Word)))
	{
		const FString Command = Word.Mid(2);
		if (Command.Equals(TEXT("Help"), ESearchCase::IgnoreCase))
		{
			WPHelp();
		}
		else
		{
			Send(Command, FString(Rest).TrimStartAndEnd());
		}
		return true;
	}
	return Super::ProcessConsoleExec(Cmd, Ar, Executor);
}

void UWeirdPackageCheatManager::Send(const FString& Command, const FString& Args)
{
	AWeirdPackagePlayerController* Controller = Cast<AWeirdPackagePlayerController>(GetOuterAPlayerController());
	if (!Controller)
	{
		return;
	}
	if (Controller->HasAuthority())
	{
		RunOnServer(Controller, Command, Args);
	}
	else
	{
		Controller->ServerRunCheat(Command, Args);
	}
}

void UWeirdPackageCheatManager::WPHelp()
{
	AWeirdPackagePlayerController* Controller = Cast<AWeirdPackagePlayerController>(GetOuterAPlayerController());
	if (!Controller)
	{
		return;
	}
	Controller->ClientCheatMessage(TEXT("[치트] ` 키로 콘솔을 열고 입력"), 12.0f);
	for (const TCHAR* Line : WeirdPackageCheats::HelpLines)
	{
		Controller->ClientCheatMessage(Line, 12.0f);
	}
}

void UWeirdPackageCheatManager::WPMoney(const FString& Args) { Send(TEXT("Money"), Args); }
void UWeirdPackageCheatManager::WPRating(const FString& Args) { Send(TEXT("Rating"), Args); }
void UWeirdPackageCheatManager::WPHeal() { Send(TEXT("Heal")); }
void UWeirdPackageCheatManager::WPGod() { Send(TEXT("God")); }
void UWeirdPackageCheatManager::WPStamina() { Send(TEXT("Stamina")); }
void UWeirdPackageCheatManager::WPPackage(const FString& Args) { Send(TEXT("Package"), Args); }
void UWeirdPackageCheatManager::WPCart() { Send(TEXT("Cart")); }
void UWeirdPackageCheatManager::WPTruck() { Send(TEXT("Truck")); }
void UWeirdPackageCheatManager::WPLoad(const FString& Args) { Send(TEXT("Load"), Args); }
void UWeirdPackageCheatManager::WPDispatch() { Send(TEXT("Dispatch")); }
void UWeirdPackageCheatManager::WPEndRound() { Send(TEXT("EndRound")); }
void UWeirdPackageCheatManager::WPReturn() { Send(TEXT("Return")); }
void UWeirdPackageCheatManager::WPPower() { Send(TEXT("Power")); }
void UWeirdPackageCheatManager::WPDebug(const FString& Args) { Send(TEXT("Debug"), Args); }
void UWeirdPackageCheatManager::WPLook(const FString& Args) { Send(TEXT("Look"), Args); }

void UWeirdPackageCheatManager::RunOnServer(AWeirdPackagePlayerController* Controller, const FString& Command, const FString& Args)
{
#if !UE_BUILD_SHIPPING
	using namespace WeirdPackageCheats;
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	if (!World || !Controller->HasAuthority())
	{
		return;
	}
	AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(Controller->GetPawn());
	AWeirdPackageGameState* GameState = World->GetGameState<AWeirdPackageGameState>();
	AWeirdPackageGameMode* GameMode = World->GetAuthGameMode<AWeirdPackageGameMode>();
	TArray<FString> Words;
	Args.ParseIntoArrayWS(Words);
	const auto Say = [Controller](const FString& Message)
	{
		UE_LOG(LogTemp, Display, TEXT("[Cheat] %s"), *Message);
		Controller->ClientCheatMessage(Message, 5.0f);
	};
	const auto Is = [&Command](const TCHAR* Name) { return Command.Equals(Name, ESearchCase::IgnoreCase); };
	const auto FindTruck = [World]() -> ADeliveryTruck*
	{
		TActorIterator<ADeliveryTruck> It(World);
		return It ? *It : nullptr;
	};

	if (Is(TEXT("Money")))
	{
		if (!GameState)
		{
			return Say(TEXT("게임 상태가 없음"));
		}
		const int32 Amount = Words.IsEmpty() ? 1000 : FCString::Atoi(*Words[0]);
		GameState->AddTeamMoney(Amount);
		return Say(FString::Printf(TEXT("팀 지갑 %+d → %d"), Amount, GameState->TeamMoney));
	}
	if (Is(TEXT("Rating")))
	{
		if (!GameState)
		{
			return Say(TEXT("게임 상태가 없음"));
		}
		const float Rating = FMath::Clamp(Words.IsEmpty() ? 3.0f : FCString::Atof(*Words[0]), 0.0f, 5.0f);
		GameState->InitializeTeamRating(Rating);
		// The GameMode puts the stored rating back after each map change, so it has to change there too.
		if (UWeirdPackageGameInstance* GameInstance = World->GetGameInstance<UWeirdPackageGameInstance>())
		{
			GameInstance->StoreTeamRating(GameState->TeamRating);
		}
		return Say(FString::Printf(TEXT("팀 평점 %.1f"), GameState->TeamRating));
	}
	if (!Courier && (Is(TEXT("Heal")) || Is(TEXT("God")) || Is(TEXT("Stamina")) || Is(TEXT("Package")) || Is(TEXT("Cart")) || Is(TEXT("Truck")) || Is(TEXT("Look"))))
	{
		return Say(TEXT("조종하는 배달원이 없음"));
	}
	if (Is(TEXT("Heal")))
	{
		UPlayerHealthComponent* Health = Courier->FindComponentByClass<UPlayerHealthComponent>();
		if (Health && Health->bIsDowned)
		{
			return Say(TEXT("쓰러진 배달원은 일으킬 수 없음 (다음 라운드에 돌아옴)"));
		}
		if (Health)
		{
			Health->ResetHealth();
		}
		if (UCourierStatsComponent* Stats = Courier->FindComponentByClass<UCourierStatsComponent>())
		{
			Stats->Stamina = Stats->GetMaxStamina();
		}
		return Say(TEXT("체력·스태미나 가득"));
	}
	if (Is(TEXT("God")))
	{
		Courier->SetCanBeDamaged(!Courier->CanBeDamaged());
		return Say(Courier->CanBeDamaged() ? TEXT("무적 끔") : TEXT("무적 켬 (데미지 안 받음)"));
	}
	if (Is(TEXT("Stamina")))
	{
		UCourierStatsComponent* Stats = Courier->FindComponentByClass<UCourierStatsComponent>();
		if (!Stats)
		{
			return Say(TEXT("스태미나 부품이 없음"));
		}
		Stats->bCheatInfiniteStamina = !Stats->bCheatInfiniteStamina;
		return Say(Stats->bCheatInfiniteStamina ? TEXT("스태미나 무한 켬") : TEXT("스태미나 무한 끔"));
	}
	if (Is(TEXT("Package")))
	{
		const FString Kind = Words.IsEmpty() ? FString(TEXT("glass")) : Words[0];
		const FPackageKind* Found = nullptr;
		for (const FPackageKind& Entry : PackageKinds)
		{
			if (Kind.Equals(Entry.Word, ESearchCase::IgnoreCase) || FString(Entry.Blueprint).Contains(Kind))
			{
				Found = &Entry;
				break;
			}
		}
		if (!Found)
		{
			return Say(FString::Printf(TEXT("모르는 종류 '%s' (glass cola flower mirror toy doc)"), *Kind));
		}
		const FString Path = FString::Printf(TEXT("/Game/testBP/%s.%s_C"), Found->Blueprint, Found->Blueprint);
		UClass* PackageClass = LoadClass<ADeliveryPackage>(nullptr, *Path);
		if (!PackageClass)
		{
			return Say(FString::Printf(TEXT("택배 BP를 못 찾음: %s"), *Path));
		}
		const int32 Count = FMath::Clamp(Words.Num() > 1 ? FCString::Atoi(*Words[1]) : 1, 1, 10);
		const FVector Forward = FlatForward(Controller, Courier);
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
		int32 Spawned = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector Location = Courier->GetActorLocation() + Forward * 160.0f + Right * ((Index - (Count - 1) * 0.5f) * 70.0f)
				+ FVector(0.0f, 0.0f, 30.0f + (Index / 5) * 60.0f);
			const FTransform Transform(Forward.Rotation(), Location);
			// Not one of the round's orders: it neither counts as required nor shows in the journal.
			if (ADeliveryPackage* Package = World->SpawnActorDeferred<ADeliveryPackage>(PackageClass, Transform, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
			{
				Package->bRequiredForRound = false;
				Package->FinishSpawning(Transform);
				++Spawned;
			}
		}
		return Say(FString::Printf(TEXT("%s 택배 %d개"), Found->Word, Spawned));
	}
	if (Is(TEXT("Cart")))
	{
		const FVector Forward = FlatForward(Controller, Courier);
		const float HalfHeight = Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		const ADeliveryHandCart* Cart = World->SpawnActor<ADeliveryHandCart>(ADeliveryHandCart::StaticClass(),
			Courier->GetActorLocation() + Forward * 180.0f - FVector(0.0f, 0.0f, HalfHeight - 2.0f), Forward.Rotation(), Parameters);
		return Say(Cart ? TEXT("손수레 하나") : TEXT("손수레를 놓을 자리가 없음"));
	}
	if (Is(TEXT("Truck")))
	{
		const ADeliveryTruck* Truck = FindTruck();
		if (!Truck)
		{
			return Say(TEXT("이 맵에 트럭이 없음"));
		}
		const FRotator Facing(0.0f, Truck->GetActorRotation().Yaw, 0.0f);
		FVector Spot = Truck->GetActorLocation() - Facing.Vector() * 850.0f;
		// Stand on the ground there.
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CheatTruckSpot), false, Courier);
		if (World->LineTraceSingleByChannel(Hit, Spot + FVector(0.0f, 0.0f, 400.0f), Spot - FVector(0.0f, 0.0f, 600.0f), ECC_Visibility, Params))
		{
			Spot.Z = Hit.ImpactPoint.Z;
		}
		Spot.Z += Courier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f;
		Courier->TeleportTo(Spot, Facing);
		Controller->ClientSetRotation(Facing);
		return Say(TEXT("트럭 뒤로 이동"));
	}
	if (Is(TEXT("Load")) || Is(TEXT("Dispatch")))
	{
		ADeliveryTruck* Truck = FindTruck();
		if (!Truck || !GameState || GameState->DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
		{
			return Say(TEXT("창고에서 출발 전에만 됨"));
		}
		const bool bOptionalToo = Is(TEXT("Load")) && !Words.IsEmpty() && Words[0].Equals(TEXT("all"), ESearchCase::IgnoreCase);
		int32 NoRoom = 0;
		const int32 Loaded = LoadTruck(World, Truck, bOptionalToo, NoRoom);
		if (Is(TEXT("Load")))
		{
			return Say(FString::Printf(TEXT("트럭에 %d개 실음%s"), Loaded, NoRoom > 0 ? *FString::Printf(TEXT(", 자리 없어 %d개 못 실음"), NoRoom) : TEXT("")));
		}
		int32 OnTruck = 0;
		for (const ADeliveryPackage* Package : Truck->CargoSlotPackages)
		{
			OnTruck += Package ? 1 : 0;
		}
		const bool bLeft = GameMode && GameMode->BeginDispatchFromTruck(Truck);
		return Say(bLeft ? FString::Printf(TEXT("출발 (트럭에 %d개, 방금 %d개 실음)"), OnTruck, Loaded) :FString(TEXT("출발 못 함 (필수 택배가 다 안 실림?)")));
	}
	if (Is(TEXT("EndRound")))
	{
		return Say(GameState && GameState->TryEndDeliveryRound() ? TEXT("라운드 끝") : TEXT("배달 중일 때만 됨"));
	}
	if (Is(TEXT("Return")))
	{
		if (!GameState || !GameMode || GameState->DeliveryPhase == EDeliveryRoundPhase::PreDispatch)
		{
			return Say(TEXT("이미 창고임"));
		}
		if (GameState->DeliveryPhase == EDeliveryRoundPhase::Delivering)
		{
			GameState->TryEndDeliveryRound();
		}
		return Say(GameMode->ReturnToWarehouse() ? TEXT("창고로 복귀") : TEXT("복귀 못 함"));
	}
	if (Is(TEXT("Power")))
	{
		int32 Circuits = 0;
		bool bOn = true;
		for (TActorIterator<APowerCircuit> It(World); It; ++It)
		{
			It->TogglePower();
			bOn = It->bPowerOn;
			++Circuits;
		}
		return Say(Circuits == 0 ? FString(TEXT("이 맵에 전기 회로가 없음")) : FString::Printf(TEXT("회로 %d개 %s"), Circuits, bOn ? TEXT("전기 켬") : TEXT("정전")));
	}
	if (Is(TEXT("Look")))
	{
		// 2026-12-21 (진우: check each courier anywhere). Same path as the wardrobe, so it is replicated and kept across maps.
		const int32 Count = Courier->GetCourierLookCount();
		UCourierStatsComponent* Stats = Courier->StatsComponent;
		if (!Stats || Count <= 1)
		{
			return Say(TEXT("바꿀 캐릭터가 없음"));
		}
		if (Courier->IsRagdolling())
		{
			return Say(TEXT("넘어져 있을 때는 못 바꿈"));
		}
		const int32 Current = FMath::Clamp(Stats->Upgrades.CourierLook, 0, Count - 1);
		int32 Wanted = (Current + 1) % Count;
		if (!Words.IsEmpty())
		{
			const FString& Word = Words[0];
			const TCHAR First = FChar::ToUpper(Word[0]);
			Wanted = Word.IsNumeric() ? FCString::Atoi(*Word) : (First >= TEXT('A') && First <= TEXT('Z') ? First - TEXT('A') : INDEX_NONE);
			if (Wanted < 0 || Wanted >= Count)
			{
				return Say(FString::Printf(TEXT("A~%c (또는 0~%d) 중 하나"), TCHAR(TEXT('A') + Count - 1), Count - 1));
			}
		}
		if (ADeliveryPackage* Held = Courier->GetHeldPackage())
		{
			// The new body starts a new anim instance; put the box down first instead of carrying it with the old pose.
			Courier->ForceReleasePackage(Held);
		}
		Stats->SetCourierLook(Wanted);
		const UCourierLookDefinition* Look = Courier->CourierLooks.IsValidIndex(Wanted) ? Courier->CourierLooks[Wanted].Get() : nullptr;
		return Say(FString::Printf(TEXT("캐릭터 %c%s"), TCHAR(TEXT('A') + Wanted),
			Look && !Look->DisplayName.IsEmpty() ? *FString::Printf(TEXT(" (%s)"), *Look->DisplayName.ToString()) : TEXT("")));
	}
	if (Is(TEXT("Debug")))
	{
		const FString What = Words.IsEmpty() ? FString(TEXT("rules")) : Words[0];
		if (What.Equals(TEXT("rating"), ESearchCase::IgnoreCase))
		{
			if (GameState)
			{
				GameState->bShowRatingDebug = !GameState->bShowRatingDebug;
				return Say(GameState->bShowRatingDebug ? TEXT("평점 디버그 켬") : TEXT("평점 디버그 끔"));
			}
			return;
		}
		const bool bImpact = What.Equals(TEXT("impact"), ESearchCase::IgnoreCase);
		if (!bImpact && !What.Equals(TEXT("rules"), ESearchCase::IgnoreCase))
		{
			return Say(TEXT("impact, rules, rating 중 하나"));
		}
		// One switch for every package now in the map: the first one decides on or off.
		TOptional<bool> bTurnOn;
		for (TActorIterator<ADeliveryPackage> It(World); It; ++It)
		{
			bool& Flag = bImpact ? It->bShowImpactDebug : It->bShowRuleStateDebug;
			if (!bTurnOn.IsSet())
			{
				bTurnOn = !Flag;
			}
			Flag = bTurnOn.GetValue();
		}
		return Say(FString::Printf(TEXT("택배 %s 디버그 %s"), bImpact ? TEXT("충격") : TEXT("규칙"), bTurnOn.Get(false) ? TEXT("켬") : TEXT("끔 (또는 택배 없음)")));
	}
	Say(FString::Printf(TEXT("모르는 치트 '%s' (WPHelp)"), *Command));
#endif
}
