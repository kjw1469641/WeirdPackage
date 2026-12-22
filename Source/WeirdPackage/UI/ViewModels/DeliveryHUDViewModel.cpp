// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryHUDViewModel.h"

#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Core/KeyBindings.h"

#define LOCTEXT_NAMESPACE "DeliveryHUDViewModel"

void UDeliveryHUDViewModel::SetDataSources(AWeirdPackageGameState* InGameState, AWeirdPackageCharacter* InCharacter)
{
	ClearDataSources();

	GameStateSource = InGameState;
	CharacterSource = InCharacter;
	HealthSource = InCharacter ? InCharacter->HealthComponent : nullptr;

	if (GameStateSource)
	{
		GameStateSource->OnTeamRatingChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleTeamRatingChanged);
		GameStateSource->OnRoundRatingDeltaChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandlePendingRatingChanged);
		GameStateSource->OnDeliveryProgressChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryProgressChanged);
		GameStateSource->OnDeliverySucceeded.AddDynamic(this, &UDeliveryHUDViewModel::HandleDeliverySucceeded);
		GameStateSource->OnDeliveryFailed.AddDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryFailed);
		GameStateSource->OnWarehouseReturnVoteStateChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleWarehouseReturnVoteStateChanged);
		GameStateSource->OnDeliveryManifestChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryManifestChanged);
		GameStateSource->OnDeliveryRoundPhaseChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryPhaseChanged);

		UE_MVVM_SET_PROPERTY_VALUE(TeamRating, GameStateSource->TeamRating);
		UE_MVVM_SET_PROPERTY_VALUE(PendingRatingDelta, GameStateSource->RoundRatingDelta);
		UE_MVVM_SET_PROPERTY_VALUE(DeliveredPackageCount, GameStateSource->DeliveredPackageCount);
		UE_MVVM_SET_PROPERTY_VALUE(RequiredPackageCount, GameStateSource->RequiredPackageCount);
		UE_MVVM_SET_PROPERTY_VALUE(RoundResultVisibility, (GameStateSource->bDeliverySucceeded || GameStateSource->bDeliveryFailed) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		RefreshRoundResultText();
		RefreshWarehouseReturnVoteText();
		RefreshLoadingCounts();
	}

	if (HealthSource)
	{
		HealthSource->OnHealthChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleHealthChanged);
		HealthSource->OnDowned.AddDynamic(this, &UDeliveryHUDViewModel::HandlePlayerDowned);

		UE_MVVM_SET_PROPERTY_VALUE(CurrentHealth, HealthSource->CurrentHealth);
		UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, HealthSource->MaxHealth);
		UE_MVVM_SET_PROPERTY_VALUE(bIsDowned, HealthSource->bIsDowned);
	}

	if (CharacterSource)
	{
		CharacterSource->OnHeldPackageInspectionChanged.AddDynamic(this, &UDeliveryHUDViewModel::HandleHeldPackageInspectionChanged);
		SetInspectionPackage(CharacterSource->InspectedPackage, CharacterSource->IsInspectingHeldPackage());
	}

	RefreshRoundDisplayText();
	RefreshHealthDisplayText();
}

void UDeliveryHUDViewModel::ClearDataSources()
{
	if (GameStateSource)
	{
		GameStateSource->OnTeamRatingChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleTeamRatingChanged);
		GameStateSource->OnRoundRatingDeltaChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandlePendingRatingChanged);
		GameStateSource->OnDeliveryProgressChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryProgressChanged);
		GameStateSource->OnDeliverySucceeded.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleDeliverySucceeded);
		GameStateSource->OnDeliveryFailed.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryFailed);
		GameStateSource->OnWarehouseReturnVoteStateChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleWarehouseReturnVoteStateChanged);
		GameStateSource->OnDeliveryManifestChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryManifestChanged);
		GameStateSource->OnDeliveryRoundPhaseChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleDeliveryPhaseChanged);
	}

	if (HealthSource)
	{
		HealthSource->OnHealthChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleHealthChanged);
		HealthSource->OnDowned.RemoveDynamic(this, &UDeliveryHUDViewModel::HandlePlayerDowned);
	}

	if (CharacterSource)
	{
		CharacterSource->OnHeldPackageInspectionChanged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleHeldPackageInspectionChanged);
	}
	SetInspectionPackage(nullptr, false);

	GameStateSource = nullptr;
	CharacterSource = nullptr;
	HealthSource = nullptr;
}

void UDeliveryHUDViewModel::HandleTeamRatingChanged(float NewRating, float ChangeAmount)
{
	UE_MVVM_SET_PROPERTY_VALUE(TeamRating, NewRating);
	RefreshRoundDisplayText();
}

void UDeliveryHUDViewModel::HandlePendingRatingChanged(float NewDelta, float ChangeAmount)
{
	UE_MVVM_SET_PROPERTY_VALUE(PendingRatingDelta, NewDelta);
	RefreshRoundDisplayText();
}

void UDeliveryHUDViewModel::HandleDeliveryProgressChanged(int32 NewDeliveredCount, int32 NewRequiredCount)
{
	UE_MVVM_SET_PROPERTY_VALUE(DeliveredPackageCount, NewDeliveredCount);
	UE_MVVM_SET_PROPERTY_VALUE(RequiredPackageCount, NewRequiredCount);
	RefreshRoundDisplayText();
}

void UDeliveryHUDViewModel::HandleDeliverySucceeded()
{
	RefreshRoundResultText();
	UE_MVVM_SET_PROPERTY_VALUE(RoundResultVisibility, ESlateVisibility::Visible);
}

void UDeliveryHUDViewModel::HandleDeliveryFailed()
{
	RefreshRoundResultText();
	UE_MVVM_SET_PROPERTY_VALUE(RoundResultVisibility, ESlateVisibility::Visible);
}

void UDeliveryHUDViewModel::HandleWarehouseReturnVoteStateChanged()
{
	RefreshWarehouseReturnVoteText();
	RefreshRoundResultText();
}

void UDeliveryHUDViewModel::HandleDeliveryManifestChanged()
{
	RefreshLoadingCounts();
	RefreshRoundDisplayText();
	RefreshRoundResultText();
}

void UDeliveryHUDViewModel::HandleDeliveryPhaseChanged(EDeliveryRoundPhase PreviousPhase, EDeliveryRoundPhase NewPhase)
{
	RefreshLoadingCounts();
	RefreshRoundDisplayText();
}

void UDeliveryHUDViewModel::HandleHealthChanged(float NewHealth, float DamageAmount)
{
	UE_MVVM_SET_PROPERTY_VALUE(CurrentHealth, NewHealth);
	if (HealthSource)
	{
		// Health upgrades raise the maximum.
		UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, HealthSource->MaxHealth);
	}
	RefreshHealthDisplayText();
}

void UDeliveryHUDViewModel::HandlePlayerDowned()
{
	UE_MVVM_SET_PROPERTY_VALUE(bIsDowned, true);
}

void UDeliveryHUDViewModel::HandleHeldPackageInspectionChanged(ADeliveryPackage* Package, bool bIsInspecting)
{
	SetInspectionPackage(Package, bIsInspecting);
}

void UDeliveryHUDViewModel::HandleInspectedPackageDamaged(ADeliveryPackage* Package, float ImpactStrength)
{
	if (Package == InspectedPackageSource)
	{
		RefreshInspectionDisplay();
	}
}

void UDeliveryHUDViewModel::SetInspectionPackage(ADeliveryPackage* Package, bool bIsInspecting)
{
	if (InspectedPackageSource)
	{
		InspectedPackageSource->OnPackageDamaged.RemoveDynamic(this, &UDeliveryHUDViewModel::HandleInspectedPackageDamaged);
	}

	const bool bShowInspection = bIsInspecting && IsValid(Package);
	InspectedPackageSource = bShowInspection ? Package : nullptr;
	if (InspectedPackageSource)
	{
		InspectedPackageSource->OnPackageDamaged.AddUniqueDynamic(this, &UDeliveryHUDViewModel::HandleInspectedPackageDamaged);
	}

	UE_MVVM_SET_PROPERTY_VALUE(bIsInspectingPackage, bShowInspection);
	UE_MVVM_SET_PROPERTY_VALUE(InspectionCardVisibility, bShowInspection ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RefreshInspectionDisplay();
}

void UDeliveryHUDViewModel::RefreshInspectionDisplay()
{
	ADeliveryPackage* Package = InspectedPackageSource.Get();
	if (!IsValid(Package))
	{
		UE_MVVM_SET_PROPERTY_VALUE(InspectionRecipient, FText::GetEmpty());
		UE_MVVM_SET_PROPERTY_VALUE(InspectionAddress, FText::GetEmpty());
		UE_MVVM_SET_PROPERTY_VALUE(InspectionExteriorLabel, FText::GetEmpty());
		UE_MVVM_SET_PROPERTY_VALUE(InspectionExteriorLabelText, FText::GetEmpty());
		return;
	}

	UE_MVVM_SET_PROPERTY_VALUE(InspectionRecipient, Package->RecipientName);
	UE_MVVM_SET_PROPERTY_VALUE(InspectionAddress, Package->DisplayAddress);
	const FText ExteriorLabel = Package->PackageDefinition ? Package->PackageDefinition->ExteriorLabel : FText::GetEmpty();
	UE_MVVM_SET_PROPERTY_VALUE(InspectionExteriorLabel, ExteriorLabel);

	FText StatusText = LOCTEXT("InspectionStatusNormal", "정상");
	if (Package->bIsDamaged)
	{
		StatusText = LOCTEXT("InspectionStatusDamaged", "파손");
	}
	const FText OrderTypeText = Package->bRequiredForRound
		? LOCTEXT("InspectionRequiredOrder", "필수 배송")
		: LOCTEXT("InspectionOptionalOrder", "선택 배송");

	UE_MVVM_SET_PROPERTY_VALUE(InspectionExteriorLabelText, ExteriorLabel.IsEmpty()
		? FText::Format(LOCTEXT("InspectionOrderTypeAndStatusFormat", "구분: {0}\n상태: {1}"), OrderTypeText, StatusText)
		: FText::Format(LOCTEXT("InspectionOrderTypeLabelAndStatusFormat", "구분: {0}\n외부 표기: {1}\n상태: {2}"), OrderTypeText, ExteriorLabel, StatusText));
}

void UDeliveryHUDViewModel::RefreshRoundDisplayText()
{
	FNumberFormattingOptions RatingFormat;
	RatingFormat.SetMinimumFractionalDigits(1);
	RatingFormat.SetMaximumFractionalDigits(1);

	const FText RatingNumber = FText::AsNumber(TeamRating, &RatingFormat);
	const FText DeltaNumber = FText::AsNumber(FMath::Abs(PendingRatingDelta), &RatingFormat);
	const FText SignedDelta = PendingRatingDelta > 0.0f
		? FText::Format(LOCTEXT("PositiveDeltaFormat", "+{0}"), DeltaNumber)
		: PendingRatingDelta < 0.0f
			? FText::Format(LOCTEXT("NegativeDeltaFormat", "-{0}"), DeltaNumber)
			: DeltaNumber;

	UE_MVVM_SET_PROPERTY_VALUE(TeamRatingText, FText::Format(LOCTEXT("TeamRatingFormat", "팀 평점: {0}"), RatingNumber));
	UE_MVVM_SET_PROPERTY_VALUE(PendingRatingDeltaText, FText::Format(LOCTEXT("PendingRatingDeltaFormat", "이번 일정: {0}"), SignedDelta));
	if (GameStateSource && GameStateSource->DeliveryPhase == EDeliveryRoundPhase::PreDispatch)
	{
		UE_MVVM_SET_PROPERTY_VALUE(DeliveryProgressText, FText::Format(
			LOCTEXT("LoadingProgressFormat", "적재: 필수 {0} / {1}  |  전체 {2}"),
			FText::AsNumber(LoadedRequiredPackageCount),
			FText::AsNumber(RequiredPackageCount),
			FText::AsNumber(LoadedPackageCount)));
		return;
	}

	UE_MVVM_SET_PROPERTY_VALUE(DeliveryProgressText, FText::Format(
		LOCTEXT("DeliveryProgressFormat", "배달: {0} / {1}"),
		FText::AsNumber(DeliveredPackageCount),
		FText::AsNumber(RequiredPackageCount)));
}

void UDeliveryHUDViewModel::RefreshLoadingCounts()
{
	int32 NewLoadedPackageCount = 0;
	int32 NewLoadedRequiredPackageCount = 0;
	if (GameStateSource)
	{
		for (const FDeliveryManifestEntry& Entry : GameStateSource->DeliveryManifest)
		{
			if (!Entry.bLoadedForDispatch)
			{
				continue;
			}

			++NewLoadedPackageCount;
			NewLoadedRequiredPackageCount += Entry.bRequired ? 1 : 0;
		}
	}

	UE_MVVM_SET_PROPERTY_VALUE(LoadedPackageCount, NewLoadedPackageCount);
	UE_MVVM_SET_PROPERTY_VALUE(LoadedRequiredPackageCount, NewLoadedRequiredPackageCount);
}

void UDeliveryHUDViewModel::RefreshWarehouseReturnVoteText()
{
	if (!GameStateSource || GameStateSource->WarehouseReturnVoteState.TotalPlayerCount <= 0)
	{
		UE_MVVM_SET_PROPERTY_VALUE(WarehouseReturnVoteText, FText::GetEmpty());
		return;
	}

	const FWarehouseReturnVoteState& VoteState = GameStateSource->WarehouseReturnVoteState;
	if (VoteState.bCountdownActive)
	{
		UE_MVVM_SET_PROPERTY_VALUE(WarehouseReturnVoteText, FText::Format(
			LOCTEXT("WarehouseReturnCountdownFormat", "창고 복귀 찬성: {0}/{1}  |  {2}초 후 이동"),
			FText::AsNumber(VoteState.VoteCount),
			FText::AsNumber(VoteState.TotalPlayerCount),
			FText::AsNumber(VoteState.CountdownSecondsRemaining)));
		return;
	}

	UE_MVVM_SET_PROPERTY_VALUE(WarehouseReturnVoteText, FText::Format(
		LOCTEXT("WarehouseReturnVoteFormat", "창고 복귀 찬성: {0}/{1}  |  {2}명부터 카운트다운"),
		FText::AsNumber(VoteState.VoteCount),
		FText::AsNumber(VoteState.TotalPlayerCount),
		FText::AsNumber(VoteState.RequiredVoteCount)));
}

void UDeliveryHUDViewModel::RefreshRoundResultText()
{
	if (!GameStateSource || (!GameStateSource->bDeliverySucceeded && !GameStateSource->bDeliveryFailed))
	{
		UE_MVVM_SET_PROPERTY_VALUE(RoundResultText, FText::GetEmpty());
		UE_MVVM_SET_PROPERTY_VALUE(RoundResultBodyText, FText::GetEmpty());
		return;
	}

	int32 ActivePackageCount = 0;
	int32 DeliveredCount = 0;
	int32 DamagedCount = 0;
	int32 DestroyedCount = 0;
	int32 LostCount = 0;
	int32 UndeliveredCount = 0;
	int32 UndeliveredRequiredCount = 0;
	for (const FDeliveryManifestEntry& Entry : GameStateSource->DeliveryManifest)
	{
		if (!Entry.bInTransit)
		{
			continue;
		}

		++ActivePackageCount;
		DeliveredCount += Entry.bDelivered ? 1 : 0;
		DestroyedCount += Entry.bDestroyed ? 1 : 0;
		LostCount += Entry.bLost ? 1 : 0;
		DamagedCount += Entry.bDamaged && !Entry.bDestroyed && !Entry.bLost ? 1 : 0;
		// Not delivered for any reason (still out, destroyed or lost); the required ones cost rating.
		UndeliveredCount += Entry.bDelivered ? 0 : 1;
		UndeliveredRequiredCount += !Entry.bDelivered && Entry.bRequired ? 1 : 0;
	}

	FNumberFormattingOptions RatingFormat;
	RatingFormat.SetMinimumFractionalDigits(1);
	RatingFormat.SetMaximumFractionalDigits(1);
	// The verdict is the first line (the paper receipt shows it big); the failure reason goes on the rating line.
	const FText ResultTitle = GameStateSource->bDeliveryFailed
		? LOCTEXT("DetailedFailureResult2", "배달 실패 · 게임 오버")
		: LOCTEXT("DetailedSuccessResult", "배달 성공");

	// 2026-12-21 (진우): the result with the rating change, and how many were not delivered (or "미배달 없음").
	const float RatingChange = GameStateSource->LastRoundRatingChange;
	const FText ChangeNumber = FText::AsNumber(FMath::Abs(RatingChange), &RatingFormat);
	FText RatingLine = FText::Format(LOCTEXT("ResultRatingLine", "팀 평점 {0} → {1} ({2})"),
		FText::AsNumber(GameStateSource->TeamRating - RatingChange, &RatingFormat),
		FText::AsNumber(GameStateSource->TeamRating, &RatingFormat),
		RatingChange > 0.05f ? FText::Format(LOCTEXT("ResultRatingUp", "+{0}"), ChangeNumber)
			: RatingChange < -0.05f ? FText::Format(LOCTEXT("ResultRatingDown", "-{0}"), ChangeNumber)
			: LOCTEXT("ResultRatingSame", "변화 없음"));
	if (GameStateSource->bDeliveryFailed)
	{
		RatingLine = FText::Format(LOCTEXT("ResultRatingFailed", "{0}  ·  {1} 이하 실패"), RatingLine,
			FText::AsNumber(GameStateSource->MinTeamRating, &RatingFormat));
	}
	const FText UndeliveredLine = UndeliveredCount == 0
		? LOCTEXT("ResultNoUndelivered", "미배달 없음")
		: UndeliveredRequiredCount > 0
			? FText::Format(LOCTEXT("ResultUndeliveredRequired", "미배달 {0}개 (필수 {1}개)"), UndeliveredCount, UndeliveredRequiredCount)
			: FText::Format(LOCTEXT("ResultUndelivered", "미배달 {0}개 (모두 선택)"), UndeliveredCount);

	FText ResultBody = FText::Format(
		LOCTEXT("DetailedRoundResultFormat2", "{0}\n{1}\n배송 완료 {2}/{3}  |  파손 {4}  |  파괴 {5}  |  분실 {6}\n{7}"),
		ResultTitle,
		RatingLine,
		FText::AsNumber(DeliveredCount),
		FText::AsNumber(ActivePackageCount),
		FText::AsNumber(DamagedCount),
		FText::AsNumber(DestroyedCount),
		FText::AsNumber(LostCount),
		UndeliveredLine);
	if (GameStateSource->bDeliverySucceeded)
	{
		// Delivery pay (the shop money) of this round.
		FNumberFormattingOptions MultiplierFormat;
		MultiplierFormat.SetMinimumFractionalDigits(2);
		MultiplierFormat.SetMaximumFractionalDigits(2);
		ResultBody = FText::Format(LOCTEXT("RoundResultPayFormat", "{0}\n수당 +{1} (평점 x{2})  |  팀 지갑 {3}"),
			ResultBody,
			FText::AsNumber(GameStateSource->LastRoundEarnings),
			FText::AsNumber(GameStateSource->GetRatingPayMultiplier(), &MultiplierFormat),
			FText::AsNumber(GameStateSource->TeamMoney));
	}

	UE_MVVM_SET_PROPERTY_VALUE(RoundResultBodyText, ResultBody);
	// The HUD has no return button bound yet, so the vote prompt rides on the result text.
	RefreshWarehouseReturnVoteText();
	UE_MVVM_SET_PROPERTY_VALUE(RoundResultText, WarehouseReturnVoteText.IsEmpty()
		? ResultBody
		: WPKeyBindings::ReplaceKeyLabels(FText::Format(GameStateSource->bDeliveryFailed
			? LOCTEXT("RoundResultWithRestartVoteFormat", "{0}\n\n[Enter] 1라운드부터 다시 시작 찬성\n{1}")
			: LOCTEXT("RoundResultWithReturnVoteFormat", "{0}\n\n[Enter] 창고 복귀 찬성\n{1}"), ResultBody, WarehouseReturnVoteText)));
}

void UDeliveryHUDViewModel::RefreshHealthDisplayText()
{
	UE_MVVM_SET_PROPERTY_VALUE(HealthText, FText::Format(LOCTEXT("HealthFormat", "체력: {0} / {1}"), FText::AsNumber(FMath::RoundToInt(CurrentHealth)), FText::AsNumber(FMath::RoundToInt(MaxHealth))));
}

#undef LOCTEXT_NAMESPACE
