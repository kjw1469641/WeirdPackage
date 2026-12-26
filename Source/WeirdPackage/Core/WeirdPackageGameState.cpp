// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageGameState.h"

#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackageGameMode.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "WeirdPackage/Gameplay/Neighborhood/MimicParcelBoxHazard.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirdPackageGameInstance.h"

AWeirdPackageGameState::AWeirdPackageGameState()
{
	bReplicates = true;
}

void AWeirdPackageGameState::BeginPlay()
{
	Super::BeginPlay();

	// Shop money lives in the GameInstance between maps; this GameState mirrors it.
	if (HasAuthority())
	{
		if (UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>())
		{
			int32 DebugMoney = 0;
			if (GameInstance->GetTeamMoney() == 0 && FParse::Value(FCommandLine::Get(), TEXT("WPShopMoney="), DebugMoney))
			{
				// Test aid: start the run with this much money.
				GameInstance->StoreTeamMoney(DebugMoney);
			}
			TeamMoney = GameInstance->GetTeamMoney();
			LastRoundEarnings = GameInstance->GetLastRoundEarnings();
			DeliveryDay = GameInstance->GetDeliveryRoundNumber();
			RunId = GameInstance->GetOrCreateRunId();
			int32 DebugDay = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("WPTvDay="), DebugDay) && DebugDay > 0)
			{
				// Test aid: the warehouse TV acts as on this day (1 = training tape, later = morning briefing).
				DeliveryDay = DebugDay;
			}
		}
	}

	// DEBUG: A repeating timer keeps the rating visible without adding a Tick dependency.
	if (bShowRatingDebug && !IsRunningDedicatedServer())
	{
		GetWorldTimerManager().SetTimer(
			RatingDebugTimerHandle,
			this,
			&AWeirdPackageGameState::DisplayRatingDebug,
			RatingDebugInterval,
			true,
			0.0f);
	}
}

void AWeirdPackageGameState::ChangeTeamRating(float Amount)
{
	AddRoundRatingDelta(Amount);
}

void AWeirdPackageGameState::AddRoundRatingDelta(float Amount)
{
	if (!HasAuthority() || bDeliveryFailed || !IsDeliveryPhaseActive())
	{
		return;
	}

	const float PreviousDelta = RoundRatingDelta;
	RoundRatingDelta += Amount;
	OnRoundRatingDeltaChanged.Broadcast(RoundRatingDelta, RoundRatingDelta - PreviousDelta);
}

void AWeirdPackageGameState::InitializeTeamRating(float NewTeamRating)
{
	NewTeamRating = FMath::Max(0.0f, NewTeamRating);
	if (!HasAuthority() || FMath::IsNearlyEqual(TeamRating, NewTeamRating))
	{
		return;
	}

	const float PreviousRating = TeamRating;
	TeamRating = NewTeamRating;
	OnTeamRatingChanged.Broadcast(TeamRating, TeamRating - PreviousRating);
	ForceNetUpdate();
}

void AWeirdPackageGameState::SetWarehouseReturnVoteState(
	int32 VoteCount,
	int32 TotalPlayerCount,
	int32 RequiredVoteCount,
	int32 CountdownSecondsRemaining,
	bool bCountdownActive)
{
	if (!HasAuthority())
	{
		return;
	}

	WarehouseReturnVoteState.VoteCount = VoteCount;
	WarehouseReturnVoteState.TotalPlayerCount = TotalPlayerCount;
	WarehouseReturnVoteState.RequiredVoteCount = RequiredVoteCount;
	WarehouseReturnVoteState.CountdownSecondsRemaining = CountdownSecondsRemaining;
	WarehouseReturnVoteState.bCountdownActive = bCountdownActive;
	OnWarehouseReturnVoteStateChanged.Broadcast();
	ForceNetUpdate();
}

void AWeirdPackageGameState::UnregisterDeliveredPackage(ADeliveryPackage* Package)
{
	if (!HasAuthority() || !Package || !IsDeliveryPhaseActive() || bDeliveryFailed || bDeliverySucceeded || !DeliveredPackages.Remove(Package))
	{
		return;
	}

	DeliveredPackageCount = DeliveredPackages.Num();
	OnDeliveryProgressChanged.Broadcast(DeliveredPackageCount, RequiredPackageCount);
}

bool AWeirdPackageGameState::TryEndDeliveryRound()
{
	if (!HasAuthority() || !IsDeliveryPhaseActive() || bDeliveryFailed || bDeliverySucceeded)
	{
		return false;
	}

	// Real parcel boxes hand over what they hold now; until the round ends nobody can tell real from mimic.
	for (TActorIterator<AMimicParcelBoxHazard> It(GetWorld()); It; ++It)
	{
		It->SettleStoredDeliveries();
	}

	const int32 MissingRequiredPackageCount = FMath::Max(RequiredPackageCount - DeliveredPackageCount, 0);
	if (MissingRequiredPackageCount > 0)
	{
		AddRoundRatingDelta(MissingRequiredPackagePenalty * MissingRequiredPackageCount);
	}

	SucceedDelivery();
	return true;
}

bool AWeirdPackageGameState::BeginDeliveryPhase()
{
	if (!HasAuthority() || bDeliveryFailed || bDeliverySucceeded || DeliveryPhase != EDeliveryRoundPhase::PreDispatch)
	{
		return false;
	}

	SetDeliveryPhase(EDeliveryRoundPhase::Delivering);
	return true;
}

void AWeirdPackageGameState::RegisterRequiredPackage(ADeliveryPackage* Package)
{
	if (!HasAuthority() || !Package || bDeliveryFailed || bDeliverySucceeded || RequiredPackages.Contains(Package))
	{
		return;
	}

	RequiredPackages.Add(Package);
	RequiredPackageCount = RequiredPackages.Num();
}

void AWeirdPackageGameState::RegisterPackageForManifest(ADeliveryPackage* Package)
{
	if (!HasAuthority() || !IsValid(Package))
	{
		return;
	}

	if (Package->DeliveryOrderId.IsNone())
	{
		Package->DeliveryOrderId = FName(*FString::Printf(TEXT("Package_%d"), Package->GetUniqueID()));
	}

	if (FindManifestEntry(Package))
	{
		return;
	}

	FDeliveryManifestEntry& NewEntry = DeliveryManifest.AddDefaulted_GetRef();
	NewEntry.OrderId = Package->DeliveryOrderId;
	NewEntry.RecipientName = Package->RecipientName;
	NewEntry.DisplayAddress = Package->DisplayAddress;
	NewEntry.ExteriorLabel = Package->PackageDefinition ? Package->PackageDefinition->ExteriorLabel : FText::GetEmpty();
	NewEntry.bRequired = Package->bRequiredForRound;
	NewEntry.HandlingRule = Package->PackageDefinition ? Package->PackageDefinition->HandlingRule : EPackageHandlingRule::Standard;
	NewEntry.RatingReward = Package->DeliveryRatingReward;
	NewEntry.bLoadedForDispatch = Package->bIsLoadedForDispatch;
	NewEntry.bDamaged = Package->bIsDamaged;
	NewEntry.bDestroyed = Package->bIsDetonated;
	NewEntry.bLost = Package->bIsLost;
	NotifyDeliveryManifestChanged();
}

void AWeirdPackageGameState::SetPackageLoadedForManifest(ADeliveryPackage* Package, bool bLoaded)
{
	if (!HasAuthority())
	{
		return;
	}

	if (FDeliveryManifestEntry* Entry = FindManifestEntry(Package))
	{
		if (Entry->bLoadedForDispatch != bLoaded)
		{
			Entry->bLoadedForDispatch = bLoaded;
			NotifyDeliveryManifestChanged();
		}
	}
}

void AWeirdPackageGameState::SetPackageDeliveredForManifest(ADeliveryPackage* Package, bool bDelivered)
{
	if (!HasAuthority())
	{
		return;
	}

	if (FDeliveryManifestEntry* Entry = FindManifestEntry(Package))
	{
		if (Entry->bDelivered != bDelivered)
		{
			Entry->bDelivered = bDelivered;
			NotifyDeliveryManifestChanged();
		}
	}
}

void AWeirdPackageGameState::SetPackageInParcelBoxForManifest(ADeliveryPackage* Package, bool bInParcelBox)
{
	if (!HasAuthority())
	{
		return;
	}

	if (FDeliveryManifestEntry* Entry = FindManifestEntry(Package))
	{
		if (Entry->bInParcelBox != bInParcelBox)
		{
			Entry->bInParcelBox = bInParcelBox;
			NotifyDeliveryManifestChanged();
		}
	}
}

void AWeirdPackageGameState::SetPackageDamagedForManifest(ADeliveryPackage* Package, bool bDamaged)
{
	if (!HasAuthority())
	{
		return;
	}

	if (FDeliveryManifestEntry* Entry = FindManifestEntry(Package))
	{
		if (Entry->bDamaged != bDamaged)
		{
			Entry->bDamaged = bDamaged;
			NotifyDeliveryManifestChanged();
		}
	}
}

void AWeirdPackageGameState::SetPackageDestroyedForManifest(ADeliveryPackage* Package, bool bDestroyed)
{
	if (!HasAuthority())
	{
		return;
	}

	if (FDeliveryManifestEntry* Entry = FindManifestEntry(Package))
	{
		if (Entry->bDestroyed != bDestroyed)
		{
			Entry->bDestroyed = bDestroyed;
			NotifyDeliveryManifestChanged();
		}
	}
}

void AWeirdPackageGameState::RegisterLostPackage(ADeliveryPackage* Package)
{
	if (!HasAuthority() || !IsValid(Package))
	{
		return;
	}

	if (FDeliveryManifestEntry* Entry = FindManifestEntry(Package))
	{
		if (Entry->bLost)
		{
			return;
		}

		Entry->bLost = true;
		Entry->bDelivered = false;
		if (Entry->bInTransit)
		{
			AddRoundRatingDelta(Package->LossRatingPenalty);
		}
		NotifyDeliveryManifestChanged();
	}
}

void AWeirdPackageGameState::ReportSpokenRecipientName(const FText& SpokenName, FVector SourceLocation, float BroadcastRadius)
{
	if (!HasAuthority() || !IsDeliveryPhaseActive() || SpokenName.IsEmptyOrWhitespace() || BroadcastRadius <= 0.0f || !GetWorld())
	{
		return;
	}

	for (TActorIterator<ADeliveryPackage> PackageIt(GetWorld()); PackageIt; ++PackageIt)
	{
		if (ADeliveryPackage* Package = *PackageIt)
		{
			Package->HearSpokenRecipientName(SpokenName, SourceLocation, BroadcastRadius);
		}
	}
}

void AWeirdPackageGameState::RegisterDeliveredPackage(ADeliveryPackage* Package)
{
	if (!HasAuthority() || !Package || !IsDeliveryPhaseActive() || bDeliveryFailed || bDeliverySucceeded || !RequiredPackages.Contains(Package) || DeliveredPackages.Contains(Package))
	{
		return;
	}

	DeliveredPackages.Add(Package);
	DeliveredPackageCount = DeliveredPackages.Num();
	OnDeliveryProgressChanged.Broadcast(DeliveredPackageCount, RequiredPackageCount);
}

void AWeirdPackageGameState::NotifyPlayerDowned(AWeirdPackageCharacter* DownedCharacter)
{
	if (IsValid(DownedCharacter))
	{
		CheckAllPlayersDowned();
	}
}

void AWeirdPackageGameState::CheckAllPlayersDowned()
{
	if (!HasAuthority() || bDeliveryFailed || bDeliverySucceeded || !IsDeliveryPhaseActive() || !GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	int32 PlayerCount = 0;
	int32 DownedCount = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		AWeirdPackageCharacter* PlayerCharacter = PlayerController ? Cast<AWeirdPackageCharacter>(PlayerController->GetPawn()) : nullptr;
		if (!IsValid(PlayerCharacter))
		{
			continue;
		}

		++PlayerCount;
		if (PlayerCharacter->HealthComponent && PlayerCharacter->HealthComponent->bIsDowned)
		{
			++DownedCount;
		}
	}

	if (PlayerCount > 0 && DownedCount >= PlayerCount)
	{
		FailDelivery();
	}
}

void AWeirdPackageGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWeirdPackageGameState, TeamRating);
	DOREPLIFETIME(AWeirdPackageGameState, RoundRatingDelta);
	DOREPLIFETIME(AWeirdPackageGameState, bDeliveryFailed);
	DOREPLIFETIME(AWeirdPackageGameState, RequiredPackageCount);
	DOREPLIFETIME(AWeirdPackageGameState, DeliveredPackageCount);
	DOREPLIFETIME(AWeirdPackageGameState, bDeliverySucceeded);
	DOREPLIFETIME(AWeirdPackageGameState, DeliveryPhase);
	DOREPLIFETIME(AWeirdPackageGameState, DeliveryManifest);
	DOREPLIFETIME(AWeirdPackageGameState, WarehouseReturnVoteState);
	DOREPLIFETIME(AWeirdPackageGameState, TeamMoney);
	DOREPLIFETIME(AWeirdPackageGameState, LastRoundEarnings);
	DOREPLIFETIME(AWeirdPackageGameState, LastRoundRatingChange);
	DOREPLIFETIME(AWeirdPackageGameState, DeliveryDay);
	DOREPLIFETIME(AWeirdPackageGameState, RunId);
}

void AWeirdPackageGameState::OnRep_RoundRatingDelta(float PreviousDelta)
{
	OnRoundRatingDeltaChanged.Broadcast(RoundRatingDelta, RoundRatingDelta - PreviousDelta);
}

void AWeirdPackageGameState::OnRep_TeamRating(float PreviousRating)
{
	OnTeamRatingChanged.Broadcast(TeamRating, TeamRating - PreviousRating);
}

void AWeirdPackageGameState::OnRep_DeliveryFailed()
{
	OnDeliveryFailed.Broadcast();
}

void AWeirdPackageGameState::OnRep_DeliveredPackageCount(int32 PreviousDeliveredPackageCount)
{
	OnDeliveryProgressChanged.Broadcast(DeliveredPackageCount, RequiredPackageCount);
}

void AWeirdPackageGameState::OnRep_DeliverySucceeded()
{
	OnDeliverySucceeded.Broadcast();
}

void AWeirdPackageGameState::OnRep_DeliveryPhase(EDeliveryRoundPhase PreviousPhase)
{
	OnDeliveryRoundPhaseChanged.Broadcast(PreviousPhase, DeliveryPhase);
}

void AWeirdPackageGameState::OnRep_DeliveryManifest()
{
	OnDeliveryManifestChanged.Broadcast();
}

void AWeirdPackageGameState::OnRep_WarehouseReturnVoteState()
{
	OnWarehouseReturnVoteStateChanged.Broadcast();
}

void AWeirdPackageGameState::FailDelivery()
{
	if (bDeliveryFailed)
	{
		return;
	}

	bDeliveryFailed = true;
	SetDeliveryPhase(EDeliveryRoundPhase::Resolved);
	OnDeliveryFailed.Broadcast();

	if (AWeirdPackageGameMode* DeliveryGameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>())
	{
		DeliveryGameMode->HandleDeliveryFailure(this);
	}
}

void AWeirdPackageGameState::SucceedDelivery()
{
	if (bDeliverySucceeded || bDeliveryFailed)
	{
		return;
	}

	CommitRoundRating();
	if (TeamRating <= MinTeamRating)
	{
		FailDelivery();
		return;
	}

	PayRoundEarnings();
	bDeliverySucceeded = true;
	SetDeliveryPhase(EDeliveryRoundPhase::Resolved);
	OnDeliverySucceeded.Broadcast();

	if (AWeirdPackageGameMode* DeliveryGameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>())
	{
		DeliveryGameMode->HandleDeliverySuccess(this);
	}
}

float AWeirdPackageGameState::GetRatingPayMultiplier() const
{
	return FMath::Clamp(TeamRating / FMath::Max(0.1f, RatingPayDivisor), RatingPayMultiplierMin, RatingPayMultiplierMax);
}

void AWeirdPackageGameState::PayRoundEarnings()
{
	if (!HasAuthority())
	{
		return;
	}
	float BasePay = 0.0f;
	for (const FDeliveryManifestEntry& Entry : DeliveryManifest)
	{
		if (!Entry.bDelivered)
		{
			continue;
		}
		const float Pay = Entry.bRequired ? RequiredDeliveryPay : OptionalDeliveryPay;
		BasePay += Entry.bDamaged ? Pay * DamagedDeliveryPayMultiplier : Pay;
	}
	LastRoundEarnings = FMath::RoundToInt(BasePay * GetRatingPayMultiplier());
	if (UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		GameInstance->StoreLastRoundEarnings(LastRoundEarnings);
	}
	AddTeamMoney(LastRoundEarnings);
}

bool AWeirdPackageGameState::TrySpendTeamMoney(int32 Amount)
{
	if (!HasAuthority() || Amount < 0 || TeamMoney < Amount)
	{
		return false;
	}
	AddTeamMoney(-Amount);
	return true;
}

void AWeirdPackageGameState::AddTeamMoney(int32 Amount)
{
	if (!HasAuthority() || Amount == 0)
	{
		return;
	}
	TeamMoney = FMath::Max(0, TeamMoney + Amount);
	if (UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		GameInstance->StoreTeamMoney(TeamMoney);
	}
	OnTeamMoneyChanged.Broadcast(TeamMoney);
	ForceNetUpdate();
}

void AWeirdPackageGameState::OnRep_TeamMoney()
{
	OnTeamMoneyChanged.Broadcast(TeamMoney);
}

void AWeirdPackageGameState::CommitRoundRating()
{
	if (!HasAuthority() || FMath::IsNearlyZero(RoundRatingDelta))
	{
		return;
	}

	const float PreviousRating = TeamRating;
	const float PreviousDelta = RoundRatingDelta;
	// Never below 0 (2026-12-21, 진우); the receipt shows the change that really happened ("3.0 -> 0.0 (-3.0)").
	TeamRating = FMath::Max(0.0f, TeamRating + RoundRatingDelta);
	LastRoundRatingChange = TeamRating - PreviousRating;
	RoundRatingDelta = 0.0f;
	OnTeamRatingChanged.Broadcast(TeamRating, TeamRating - PreviousRating);
	OnRoundRatingDeltaChanged.Broadcast(RoundRatingDelta, -PreviousDelta);
}

void AWeirdPackageGameState::SetDeliveryPhase(EDeliveryRoundPhase NewPhase)
{
	if (!HasAuthority() || DeliveryPhase == NewPhase)
	{
		return;
	}

	const EDeliveryRoundPhase PreviousPhase = DeliveryPhase;
	DeliveryPhase = NewPhase;
	if (DeliveryPhase == EDeliveryRoundPhase::Delivering)
	{
		for (FDeliveryManifestEntry& Entry : DeliveryManifest)
		{
			Entry.bInTransit = Entry.bLoadedForDispatch;
		}
		NotifyDeliveryManifestChanged();
	}
	OnDeliveryRoundPhaseChanged.Broadcast(PreviousPhase, DeliveryPhase);
}

FDeliveryManifestEntry* AWeirdPackageGameState::FindManifestEntry(const ADeliveryPackage* Package)
{
	if (!IsValid(Package))
	{
		return nullptr;
	}

	return DeliveryManifest.FindByPredicate([Package](const FDeliveryManifestEntry& Entry)
	{
		return Entry.OrderId == Package->DeliveryOrderId;
	});
}

void AWeirdPackageGameState::NotifyDeliveryManifestChanged()
{
	OnDeliveryManifestChanged.Broadcast();
}

void AWeirdPackageGameState::DisplayRatingDebug()
{
	if (!GEngine)
	{
		return;
	}

	const TCHAR* DeliveryState = bDeliveryFailed ? TEXT("FAILED") : (bDeliverySucceeded ? TEXT("SUCCEEDED") : (DeliveryPhase == EDeliveryRoundPhase::PreDispatch ? TEXT("LOADING") : TEXT("DELIVERING")));
	const FString DebugText = FString::Printf(
		TEXT("[DEBUG] Team Rating: %.1f | Pending: %+.1f | Packages: %d/%d | Delivery: %s"),
		TeamRating,
		RoundRatingDelta,
		DeliveredPackageCount,
		RequiredPackageCount,
		DeliveryState);
	GEngine->AddOnScreenDebugMessage(reinterpret_cast<uint64>(this), RatingDebugInterval + 0.1f, FColor::Cyan, DebugText);
}
