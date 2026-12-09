// Copyright Epic Games, Inc. All Rights Reserved.

#include "WarehouseTv.h"

#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Core/MainMenuGameMode.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/UI/WarehouseTvWidget.h"

#define LOCTEXT_NAMESPACE "WarehouseTv"

namespace
{
	const FVector2D TvDrawSize(1920.0f, 1080.0f);
	const TCHAR* const TvAssetDir = TEXT("/Game/UI/TvTutorial/");

	template <typename T>
	TSoftObjectPtr<T> TvAsset(const FString& Name)
	{
		return TSoftObjectPtr<T>(FSoftObjectPath(FString(TvAssetDir) + Name + TEXT(".") + Name));
	}

	bool IsSilent(TCHAR Letter)
	{
		return FChar::IsWhitespace(Letter) || FChar::IsPunct(Letter);
	}
}

AWarehouseTv::AWarehouseTv()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(SceneRoot);
	Frame->SetCollisionProfileName(TEXT("BlockAll"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Frame->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMaterial.Succeeded())
	{
		FrameMaterial = ShapeMaterial.Object;
	}

	Screen = CreateDefaultSubobject<UWidgetComponent>(TEXT("Screen"));
	Screen->SetupAttachment(SceneRoot);
	Screen->SetWidgetSpace(EWidgetSpace::World);
	Screen->SetWidgetClass(UWarehouseTvWidget::StaticClass());
	Screen->SetDrawSize(TvDrawSize);
	Screen->SetPivot(FVector2D(0.5f, 0.5f));
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);

	ScreenMaterial = TvAsset<UMaterialInterface>(TEXT("M_TvScreen"));
	BriefingBackground = TvAsset<UTexture2D>(TEXT("T_TvBackground"));
	ChiefPicture = TvAsset<UTexture2D>(TEXT("T_TvChief"));
	IdlePicture = TvAsset<UTexture2D>(TEXT("T_TvIdle"));
	BlipSound = TvAsset<USoundBase>(TEXT("SW_TvBlip"));

	// 「꿈결물류 신입 배송원 교육」 (STORY.md section 3). Keys in brackets show the player's own keys.
	const FText TapeLines[] = {
		LOCTEXT("Tape01", "꿈결물류 새벽배송부에 오신 걸 환영합니다! 저는 상자 반장입니다."),
		LOCTEXT("Tape02", "새벽동은 새벽 4시에 생겨서 해가 뜨면 사라져요. 그러니까 빨리빨리!"),
		LOCTEXT("Tape03", "컨베이어에서 상자가 나옵니다. 빨간 띠는 꼭! 파란 띠는 마음이 있으면!"),
		LOCTEXT("Tape04", "상자는 [E]로 들어요. 들고 아래를 보면 주소가 보입니다. 주소는 매일 바뀌어요. 저도 헷갈려요."),
		LOCTEXT("Tape05", "트럭 선반을 보고 [E]로 꽂아요. 빨간 띠를 다 실어야 출발할 수 있어요."),
		LOCTEXT("Tape06", "다 실었으면 셔터 옆 빨간 버튼! 누르면 새벽동으로 갑니다. 안전벨트는 없습니다."),
		LOCTEXT("Tape07", "새벽동 특산 택배는 성격이 있어요. 무슨 성격이냐고요? 그건… 겪어 보면 알아요!"),
		LOCTEXT("Tape08", "주민 만족도는 별 셋에서 시작해요. 별 하나가 되면… 새벽동이 우리를 잊어요. 하하! 하…"),
		LOCTEXT("Tape09", "잘 배달하면 새벽 수당! 만족도가 높을수록 두둑해요."),
		LOCTEXT("Tape10", "수당은 입구 옆 노란 단말기, 사내 매점에서 씁니다. 지갑은 팀에 하나!"),
		LOCTEXT("Tape11", "까먹었으면 [J] 업무 수첩! 저보다 똑똑합니다."),
		LOCTEXT("Tape12", "그럼 오늘도 안전 배송! 다치면… 회사는 모르는 일입니다! 뽀로롱!"),
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(TapeLines); ++Index)
	{
		FWarehouseTvSlide& Slide = Slides.AddDefaulted_GetRef();
		Slide.Picture = TvAsset<UTexture2D>(FString::Printf(TEXT("T_TvSlide_%02d"), Index + 1));
		Slide.Line = TapeLines[Index];
	}

	const auto Note = [](EPackageHandlingRule Rule, const FText& Name)
	{
		FWarehouseTvPackageNote Result;
		Result.Rule = Rule;
		Result.Name = Name;
		return Result;
	};
	// Plain names only: what each one does is for the couriers to find out.
	PackageNotes = {
		Note(EPackageHandlingRule::Carbonated, LOCTEXT("Carbonated", "탄산음료")),
		Note(EPackageHandlingRule::FragileGlass, LOCTEXT("Glass", "유리 공예품")),
		Note(EPackageHandlingRule::VentilationSensitiveFlowers, LOCTEXT("Flowers", "생화")),
		Note(EPackageHandlingRule::VintageMirror, LOCTEXT("Mirror", "골동품 거울")),
		Note(EPackageHandlingRule::RecipientNameToy, LOCTEXT("Toy", "봉제 인형")),
	};
	ShopNews = {
		LOCTEXT("News1", "매점에 완충재 들어왔어요. 뭐든 감싸 두면 마음이 편하죠."),
		LOCTEXT("News2", "밝은 손전등, 새벽동 골목에 강력 추천!"),
		LOCTEXT("News3", "회복 키트는 [H]! 아프면 참지 마세요."),
		LOCTEXT("News4", "유니폼 색은 해고돼도 남아요. 이건 약속드려요."),
		LOCTEXT("News5", "테이프는 깨진 마음은 못 붙여요. 상자만 돼요."),
	};
	Jokes = {
		LOCTEXT("Joke1", "어제 3번 주소에서 누가 인사했대요. 아무도 없었는데!"),
		LOCTEXT("Joke2", "새벽동 지도를 그려 봤는데 매일 틀려요. 지도가 문제예요."),
		LOCTEXT("Joke3", "저도 원래는 냉장고 상자였어요. 승진했죠."),
		LOCTEXT("Joke4", "해 뜨기 전에 돌아오세요. 해 뜨면… 아무튼 돌아오세요!"),
		LOCTEXT("Joke5", "주민분들이 별점을 꼼꼼히 주세요. 얼굴은 안 보여 주시고요."),
	};
}

void AWarehouseTv::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLayout();
}

void AWarehouseTv::ApplyLayout()
{
	// A black box 10 cm wider all round, the screen 1 cm in front of it (+X).
	const float Border = 10.0f;
	const float Depth = 8.0f;
	Frame->SetRelativeLocation(FVector(-Depth * 0.5f, 0.0f, 0.0f));
	Frame->SetRelativeScale3D(FVector(Depth, ScreenSize.X + Border * 2.0f, ScreenSize.Y + Border * 2.0f) / 100.0f);
	if (FrameMaterial)
	{
		UMaterialInstanceDynamic* FrameMID = Cast<UMaterialInstanceDynamic>(Frame->GetMaterial(0));
		if (!FrameMID || FrameMID->Parent != FrameMaterial)
		{
			FrameMID = Frame->CreateDynamicMaterialInstance(0, FrameMaterial);
		}
		if (FrameMID)
		{
			FrameMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.025f, 0.025f, 0.03f));
		}
	}
	Screen->SetRelativeLocation(FVector(1.0f, 0.0f, 0.0f));
	Screen->SetDrawSize(TvDrawSize);
	Screen->SetRelativeScale3D(FVector(1.0f, ScreenSize.X / TvDrawSize.X, ScreenSize.Y / TvDrawSize.Y));
	if (UMaterialInterface* Material = ScreenMaterial.LoadSynchronous())
	{
		Screen->SetMaterial(0, Material);
	}
	Screen->SetTintColorAndOpacity(FLinearColor(ScreenBrightness, ScreenBrightness, ScreenBrightness, 1.0f));
}

void AWarehouseTv::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	// Size trials (2026-12-08, 진우: "멀리서도 잘 보이게"): -WPTvScale=1.4 grows the screen, kept under the 5 m
	// warehouse ceiling; -WPTvSubtitle=64 sets the subtitle size.
	float TrialScale = 1.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("WPTvScale="), TrialScale) && TrialScale > 0.1f)
	{
		ScreenSize *= TrialScale;
		FVector Location = GetActorLocation();
		Location.Z = FMath::Min(Location.Z, 490.0f - ScreenSize.Y * 0.5f - 10.0f);
		SetActorLocation(Location);
	}
	FParse::Value(FCommandLine::Get(), TEXT("WPTvSubtitle="), SubtitleFontSize);
#endif
	ApplyLayout();
	if (IsRunningDedicatedServer())
	{
		SetActorTickEnabled(false);
		return;
	}
	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(400.0f);
	Attenuation->Attenuation.FalloffDistance = 1800.0f;
	Screen->InitWidget();
	if (UWarehouseTvWidget* Widget = GetTvWidget())
	{
		Widget->SetSubtitleSize(SubtitleFontSize);
	}
	GetWorldTimerManager().SetTimer(StartTimerHandle, this, &AWarehouseTv::TryStart, 0.25f, true, 0.1f);
}

UWarehouseTvWidget* AWarehouseTv::GetTvWidget() const
{
	return Screen ? Cast<UWarehouseTvWidget>(Screen->GetUserWidgetObject()) : nullptr;
}

void AWarehouseTv::TryStart()
{
	// The main menu map is a copy of the warehouse: there the TV only shows its idle picture.
	if (Cast<AMainMenuGameMode>(GetWorld()->GetAuthGameMode()))
	{
		GetWorldTimerManager().ClearTimer(StartTimerHandle);
		StartIdle();
		return;
	}
	// The day comes with the GameState (replicated); after a few seconds without it, act as day 1.
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const bool bKnown = GameState && GameState->DeliveryDay > 0;
	if (!bKnown && GetWorld()->GetTimeSeconds() < 6.0f)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(StartTimerHandle);
	Day = bKnown ? GameState->DeliveryDay : 1;
	bStarted = true;
	UE_LOG(LogTemp, Display, TEXT("[WarehouseTv] day %d: %s"), Day, Day <= 1 ? TEXT("training tape") : TEXT("morning briefing"));
	if (Day <= 1)
	{
		StartTape();
	}
	else
	{
		StartBriefing();
	}
}

void AWarehouseTv::StartIdle()
{
	// bStarted stays false and Lines empty: Tick does nothing, no voice.
	UWarehouseTvWidget* Widget = GetTvWidget();
	if (!Widget)
	{
		return;
	}
	Widget->ShowSlide(IdlePicture.LoadSynchronous());
	Widget->SetOsd(LOCTEXT("Idle", "■ 대기"), FLinearColor(0.75f, 0.78f, 0.82f), FText::FromString(TEXT("03:58 AM")));
	Widget->SetSubtitle(FText::GetEmpty(), FText::GetEmpty());
}

void AWarehouseTv::StartTape()
{
	bTapeMode = true;
	LoadedSlides.Reset();
	Lines.Reset();
	for (const FWarehouseTvSlide& Slide : Slides)
	{
		LoadedSlides.Add(Slide.Picture.LoadSynchronous());
		Lines.Add(Slide.Line);
	}
	StartLine(0);
}

void AWarehouseTv::StartBriefing()
{
	bTapeMode = false;
	FText Notes;
	BuildBriefing(Notes);
	if (UWarehouseTvWidget* Widget = GetTvWidget())
	{
		Widget->ShowBriefing(BriefingBackground.LoadSynchronous(), ChiefPicture.LoadSynchronous(),
			FText::Format(LOCTEXT("BriefingHeading", "새벽동 아침 조회 · {0}일차"), Day), WPKeyBindings::ReplaceKeyLabels(Notes));
	}
	StartLine(0);
}

void AWarehouseTv::BuildBriefing(FText& OutNotes)
{
	Lines.Reset();
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	FNumberFormattingOptions OneDecimal;
	OneDecimal.SetMinimumFractionalDigits(1);
	OneDecimal.SetMaximumFractionalDigits(1);
	const FText Rating = FText::AsNumber(GameState ? GameState->TeamRating : 3.0f, &OneDecimal);
	const int32 Earned = GameState ? GameState->LastRoundEarnings : 0;
	const int32 Money = GameState ? GameState->TeamMoney : 0;

	Lines.Add(FText::Format(LOCTEXT("Hello", "새벽동 아침 조회를 시작합니다! 오늘은 {0}일차예요."), Day));
	Lines.Add(Earned > 0
		? FText::Format(LOCTEXT("Yesterday", "어제 주민 만족도는 별 {0}개! 수당은 {1}원 나왔어요."), Rating, Earned)
		: FText::Format(LOCTEXT("YesterdayNone", "주민 만족도는 별 {0}개. 어제는 수당이 없었어요. 괜찮아요, 오늘이 있잖아요!"), Rating));

	// Today's weird packages, from the order book.
	TMap<EPackageHandlingRule, int32> Counts;
	if (GameState)
	{
		for (const FDeliveryManifestEntry& Entry : GameState->DeliveryManifest)
		{
			if (Entry.HandlingRule != EPackageHandlingRule::Standard)
			{
				Counts.FindOrAdd(Entry.HandlingRule) += 1;
			}
		}
	}
	// Autotest: every kind of weird package at once, the longest briefing ("-WPTvAllKinds").
	if (FParse::Param(FCommandLine::Get(), TEXT("WPTvAllKinds")))
	{
		for (const FWarehouseTvPackageNote& PackageNote : PackageNotes)
		{
			Counts.FindOrAdd(PackageNote.Rule) += 2;
		}
	}
	// Only kinds this player has seen act up this run get their name; the rest are "???", all counted together.
	const UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const int32 RunId = GameState ? GameState->RunId : 0;
	const bool bKnowAll = FParse::Param(FCommandLine::Get(), TEXT("WPTvKnownAll"));
	FString Caution;
	int32 Unknown = 0;
	for (const FWarehouseTvPackageNote& PackageNote : PackageNotes)
	{
		const int32* Count = Counts.Find(PackageNote.Rule);
		if (!Count)
		{
			continue;
		}
		if (!bKnowAll && (!GameInstance || GameInstance->GetWitnessedPackage(RunId, PackageNote.Rule) == 0))
		{
			Unknown += *Count;
			continue;
		}
		Lines.Add(FText::Format(LOCTEXT("Caution", "오늘의 주의: {0} {1}개!"), PackageNote.Name, *Count));
		// One running line (it wraps), so five kinds do not take five lines of the notes.
		Caution += (Caution.IsEmpty() ? TEXT("  ") : TEXT(" · "))
			+ FText::Format(LOCTEXT("CautionNote", "{0} ×{1}"), PackageNote.Name, *Count).ToString();
	}
	if (Unknown > 0)
	{
		Lines.Add(FText::Format(Caution.IsEmpty()
			? LOCTEXT("UnknownCaution", "오늘은 정체 모를 특산 택배가 {0}개 있어요. 뭐가 들었는지는… 저도 몰라요!")
			: LOCTEXT("UnknownCautionToo", "정체 모를 특산 택배도 {0}개 있어요. 뭐가 들었는지는… 저도 몰라요!"), Unknown));
		Caution += (Caution.IsEmpty() ? TEXT("  ") : TEXT(" · "))
			+ FText::Format(LOCTEXT("UnknownNote", "??? ×{0}"), Unknown).ToString();
	}
	if (Caution.IsEmpty())
	{
		Lines.Add(LOCTEXT("NoCaution", "오늘은 특산 택배가 없어요. 수상하네요."));
		Caution = LOCTEXT("NoCautionNote", "  없음 (수상함)").ToString();
	}
	const FText News = ShopNews.Num() > 0 ? ShopNews[Day % ShopNews.Num()] : FText::GetEmpty();
	if (!News.IsEmpty())
	{
		Lines.Add(News);
	}
	if (Jokes.Num() > 0)
	{
		Lines.Add(Jokes[Day % Jokes.Num()]);
	}
	Lines.Add(LOCTEXT("Bye", "그럼 오늘도 안전 배송! 뽀로롱!"));

	OutNotes = FText::Format(LOCTEXT("Notes",
		"어제 결과  ★{0} · 수당 +{1} · 팀 지갑 {2}\n오늘의 주의\n{3}\n매점 소식\n  {4}"),
		Rating, Earned, Money, FText::FromString(Caution), News);
}

void AWarehouseTv::StartLine(int32 Index)
{
	LineIndex = Index;
	LineTime = 0.0f;
	TypedLetters = 0;
	if (Lines.IsValidIndex(Index))
	{
		// Keys as the player set them, when the line starts.
		Lines[Index] = WPKeyBindings::ReplaceKeyLabels(Lines[Index]);
	}
	UWarehouseTvWidget* Widget = GetTvWidget();
	if (bTapeMode && Widget && LoadedSlides.IsValidIndex(Index))
	{
		Widget->ShowSlide(LoadedSlides[Index]);
	}
	if (Widget)
	{
		Widget->SetSubtitle(LOCTEXT("Speaker", "상자 반장:"), FText::GetEmpty());
	}
	UpdateOsd();
}

void AWarehouseTv::DebugShowLine(int32 Index)
{
	if (!bStarted || Lines.Num() == 0)
	{
		return;
	}
	StartLine(FMath::Clamp(Index, 0, Lines.Num() - 1));
	// The whole line at once, held as if just finished typing.
	const FString Text = Lines[LineIndex].ToString();
	LineTime = Text.Len() / FMath::Max(LettersPerSecond, 1.0f);
	TypedLetters = Text.Len();
	if (UWarehouseTvWidget* Widget = GetTvWidget())
	{
		Widget->SetSubtitle(LOCTEXT("Speaker", "상자 반장:"), Lines[LineIndex]);
	}
}

void AWarehouseTv::PlaySound(const TSoftObjectPtr<USoundBase>& Sound, float Pitch)
{
	if (USoundBase* Loaded = Sound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Loaded, Screen->GetComponentLocation(), SoundVolume, Pitch, 0.0f, Attenuation);
	}
}

void AWarehouseTv::UpdateOsd()
{
	UWarehouseTvWidget* Widget = GetTvWidget();
	if (!Widget)
	{
		return;
	}
	const int32 Minute = FMath::FloorToInt(TapeClock / 6.0f) % 60;
	if (bTapeMode)
	{
		Widget->SetOsd(LOCTEXT("Play", "▶ PLAY"), FLinearColor(0.94f, 0.96f, 1.0f),
			FText::FromString(FString::Printf(TEXT("04:%02d AM   %d/%d"), Minute, FMath::Max(LineIndex, 0) + 1, Lines.Num())));
	}
	else
	{
		Widget->SetOsd(LOCTEXT("Live", "● LIVE"), FLinearColor(1.0f, 0.25f, 0.2f),
			FText::FromString(FString::Printf(TEXT("04:%02d AM"), Minute)));
	}
}

void AWarehouseTv::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted || Lines.Num() == 0)
	{
		return;
	}
	TapeClock += DeltaSeconds;

	if (LineIndex < 0)
	{
		// Between two plays of the tape (or two briefings).
		LoopPause -= DeltaSeconds;
		if (LoopPause <= 0.0f)
		{
			if (bTapeMode)
			{
				StartLine(0);
			}
			else
			{
				StartBriefing();
			}
		}
		return;
	}

	LineTime += DeltaSeconds;
	const FString Text = Lines[LineIndex].ToString();
	const int32 Letters = FMath::Min(Text.Len(), FMath::FloorToInt(LineTime * LettersPerSecond));
	if (Letters > TypedLetters)
	{
		for (int32 Letter = TypedLetters; Letter < Letters; ++Letter)
		{
			// 상자 반장's voice: a blip every few letters, at a wobbling pitch.
			if (!IsSilent(Text[Letter]) && Letter % FMath::Max(LettersPerBlip, 1) == 0)
			{
				PlaySound(BlipSound, FMath::FRandRange(BlipPitchRange.X, BlipPitchRange.Y));
			}
		}
		TypedLetters = Letters;
		if (UWarehouseTvWidget* Widget = GetTvWidget())
		{
			Widget->SetSubtitle(LOCTEXT("Speaker", "상자 반장:"), FText::FromString(Text.Left(Letters)));
		}
	}
	UpdateOsd();

	const float LineSeconds = Text.Len() / FMath::Max(LettersPerSecond, 1.0f) + HoldSeconds;
	if (LineTime >= LineSeconds)
	{
		if (LineIndex + 1 < Lines.Num())
		{
			StartLine(LineIndex + 1);
		}
		else
		{
			LineIndex = -1;
			LoopPause = LoopPauseSeconds;
			if (UWarehouseTvWidget* Widget = GetTvWidget())
			{
				Widget->SetSubtitle(FText::GetEmpty(), FText::GetEmpty());
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
