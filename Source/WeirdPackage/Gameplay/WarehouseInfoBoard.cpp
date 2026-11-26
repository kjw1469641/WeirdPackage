// Copyright Epic Games, Inc. All Rights Reserved.

#include "WarehouseInfoBoard.h"

#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Widget pixels per screen; the component is scaled so this many pixels span ScreenSize. */
	const FVector2D BoardDrawSize(1920.0f, 1080.0f);
}

AWarehouseInfoBoard::AWarehouseInfoBoard()
{
	PrimaryActorTick.bCanEverTick = false;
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
	Screen->SetWidgetClass(UWarehouseInfoBoardWidget::StaticClass());
	Screen->SetDrawSize(BoardDrawSize);
	Screen->SetPivot(FVector2D(0.5f, 0.5f));
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);

	Title = NSLOCTEXT("WarehouseBoard", "Title", "새벽 배송 안내 - 이상한 택배");
	const auto Section = [](const FText& Heading, const FText& Body)
	{
		FWarehouseBoardSection Result;
		Result.Heading = Heading;
		Result.Body = Body;
		return Result;
	};
	Sections = {
		Section(NSLOCTEXT("WarehouseBoard", "TutorialHeading", "튜토리얼: 첫 배송"),
		 NSLOCTEXT("WarehouseBoard", "TutorialBody",
			"1. 컨베이어 앞 상자를 [E]로 든다\n"
			"    빨강 = 필수, 파랑 = 선택\n"
			"2. 든 채로 아래를 보면 라벨이 보인다\n"
			"3. 트럭 선반을 보고 [E]로 꽂는다\n"
			"    필수 상자를 다 실어야 출발\n"
			"4. 셔터 옆 빨간 버튼 [E] = 출발\n"
			"5. 동네에서 라벨 주소에 상자를 둔다\n"
			"6. 종료 지점에서 라운드 끝\n"
			"    결과 화면 [Enter] = 창고 복귀")),
		Section(NSLOCTEXT("WarehouseBoard", "RulesHeading", "게임 방식"),
		 NSLOCTEXT("WarehouseBoard", "RulesBody",
			"팀 평점 3.0 시작, 1.0 이하면 실패\n"
			"필수를 못 배달하면 개당 -2\n"
			"선택 상자도 배달하면 평점 +")),
		Section(NSLOCTEXT("WarehouseBoard", "WeirdHeading", "이상한 택배 주의"),
		 NSLOCTEXT("WarehouseBoard", "WeirdBody",
			"탄산: 충격이 쌓이면 터짐\n"
			"유리: 바닥에 오래 두면 깨짐\n"
			"꽃: 어둡고 막힌 곳에서 웃자람\n"
			"거울: 비치면 가짜 상자가 생김\n"
			"인형: 이름을 들으면 깨어남")),
		Section(NSLOCTEXT("WarehouseBoard", "ControlsHeading", "조작"),
		 NSLOCTEXT("WarehouseBoard", "ControlsBody",
			"WASD 이동 · Shift 달리기 · Space 점프\n"
			"[E] 들기·놓기 · 좌클릭 던지기\n"
			"F 손전등 · J 일지")),
	};
}

void AWarehouseInfoBoard::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyBoard();
}

void AWarehouseInfoBoard::BeginPlay()
{
	Super::BeginPlay();
	ApplyBoard();
}

FWarehouseBoardLook AWarehouseInfoBoard::GetStyleLook(FLinearColor& OutFrameColor, float& OutBorder, float& OutDepth) const
{
	FWarehouseBoardLook StyleLook;
	switch (Style)
	{
	case EWarehouseBoardStyle::LedSign:
		OutFrameColor = FLinearColor(0.16f, 0.17f, 0.18f);
		OutBorder = 18.0f;
		OutDepth = 16.0f;
		StyleLook.Background = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
		StyleLook.TitleColor = FLinearColor(1.0f, 0.18f, 0.08f, 1.0f);
		StyleLook.HeadingColor = FLinearColor(1.0f, 0.55f, 0.06f, 1.0f);
		StyleLook.BodyColor = FLinearColor(1.0f, 0.74f, 0.25f, 1.0f);
		break;
	case EWarehouseBoardStyle::NoticeBoard:
		OutFrameColor = FLinearColor(0.32f, 0.2f, 0.1f);
		OutBorder = 12.0f;
		OutDepth = 4.0f;
		StyleLook.Background = FLinearColor(0.78f, 0.76f, 0.68f, 1.0f);
		StyleLook.TitleColor = FLinearColor(0.62f, 0.06f, 0.05f, 1.0f);
		StyleLook.HeadingColor = FLinearColor(0.06f, 0.16f, 0.4f, 1.0f);
		StyleLook.BodyColor = FLinearColor(0.08f, 0.08f, 0.1f, 1.0f);
		break;
	case EWarehouseBoardStyle::TV:
	default:
		OutFrameColor = FLinearColor(0.025f, 0.025f, 0.03f);
		OutBorder = 10.0f;
		OutDepth = 8.0f;
		break;
	}
	return StyleLook;
}

void AWarehouseInfoBoard::ApplyBoard()
{
	FLinearColor FrameColor;
	float Border = 10.0f;
	float Depth = 8.0f;
	const FWarehouseBoardLook StyleLook = GetStyleLook(FrameColor, Border, Depth);
	const FWarehouseBoardLook& UsedLook = bCustomLook ? Look : StyleLook;

	// Frame: a box behind the screen, Border cm wider all round; the screen sits 1 cm in front of it (+X).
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
			FrameMID->SetVectorParameterValue(TEXT("Color"), FrameColor);
		}
	}

	Screen->SetRelativeLocation(FVector(1.0f, 0.0f, 0.0f));
	Screen->SetDrawSize(BoardDrawSize);
	const float Scale = ScreenSize.X / BoardDrawSize.X;
	Screen->SetRelativeScale3D(FVector(1.0f, Scale, ScreenSize.Y / BoardDrawSize.Y));

	if (!Screen->GetUserWidgetObject() && GetWorld() && !IsRunningDedicatedServer())
	{
		Screen->InitWidget();
	}
	if (UWarehouseInfoBoardWidget* BoardWidget = Cast<UWarehouseInfoBoardWidget>(Screen->GetUserWidgetObject()))
	{
		BoardWidget->SetContent(Title, Sections, LeftColumnCount, UsedLook);
	}
}
