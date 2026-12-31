# 작업 로그 / 남은 이슈

세션을 끝낼 때 **"현재 진행 중"**과 **"남은 이슈"**를 최신 상태로 고치고, 끝난 일은 "완료 기록"으로 옮긴다.
최신 항목이 위로 오게 쓴다.

---

## 1인칭 손을 매끈하게 (2026-12-31, Claude, 게임에 넣음, 빌드 없음, 자동 시험 통과, 진우 플레이 확인 전, 깃허브에 올림)
- 진우: "응, 다듬자", 사진을 보고 "이대로 넣어". 일지 `Docs/DevLog/2026-12-31_fp-hands.md`.
- 네 캐릭터의 `SK_Courier_<X>_FPArms`만 바꿨다(1만 8천~2만 정점). 팔 살 = 작업 파일의 `OLD_HighPoly` 원본, 소매 = 지금 로우폴리.
- **1인칭 팔은 이제 `scratch/ue_export/export_courier_fparms_smooth.py`로 만든다**(A는 `KEEP_RIG_NAME=1`) → `run_courier_smooth_fparms_editor.py`. 옛 `export_courier_fparms.py`를 다시 돌리면 각진 손으로 돌아간다.
- 이전 파일: 에셋 `.wp-claude/backup/fparms_1231/`, FBX `scratch/ue_export/_pre_fphands_1231/`.
- 화면 속도는 이전 팔과 같다(A, C에서 14.6~14.7ms). 걷기·달리기·던지기 중의 손은 안 봤다.
- 시험 도구: `scratch/fphands/check.ps1`(빈손, 상자 들기, 속도), `preview.ps1`(저장하지 않고 새 팔 미리 보기).

## 라운드별 동네: 매일 조금씩 꺼져 간다 (2026-12-31, Claude, 진우 허락으로 Claude가 빌드 1회(build40), 두 사람 자동 시험 통과, 진우 플레이 확인 전, 커밋 f1316a0)
- 진우가 고른 것: 시안 "B 꺼져 가는 동네", "조금씩 매일". 일지 `Docs/DevLog/2026-12-31_round-look.md`.
- `NeighborhoodGenerator`의 `Gloom`(0~1, 서버가 정해 복제) = (라운드 - `GloomStartRound` 2) / (`GloomFullRound` 9 - 2). 1이면 가로등 80% 꺼짐, 안개 0.07 → 0.17, 하늘빛 0.06 → 0.025, 켜진 창 10% → 2%. 값은 `Neighborhood|Round Look`.
- 꺼질 가로등은 칸·번호·시드의 해시 순서로 정해서 모든 컴퓨터가 같다. 현관등은 안 꺼진다.
- 안개와 하늘빛은 맵에 하나뿐이라 빌라 안에도 먹는다. 그래서 각자 화면에서 카메라가 빌라 상자(생성기 중심 ±150m, ±150m, ±60m) 안이면 맵 원래 값으로 돌린다(`UpdateGloomAir`, 0.05초마다).
- **손전등은 안 바꾼다** (진우: "손전등은 이전과 똑같이 작동 해야지?"). 바깥에서는 원래 약하다(6000, 25m). 9일차에는 켜도 길이 거의 안 보인다.
- 남은 것: 7일차부터 걸어 다닐 만한지 진우가 해 보기. 화면 속도는 안 쟀다(등이 줄기만 한다).
- 시험 도구: `.wp-claude/scratch/rounds/look.ps1`(빌드 없이 조명 시안), `days.ps1 -Days 2,3,5,7,9`(두 사람 비교와 사진). `-WPStartRound=9`로도 볼 수 있다.

## 깨진 상자의 모습과 소리 (2026-12-31, Claude, 진우 허락으로 Claude가 빌드 3회(build37~39), 게임에 넣음, 자동 시험 통과, 진우 플레이 확인 전, 커밋 9718f44)
- 진우가 고른 것: 모습 = "뚜껑이 터지고 찌그러지는데, 내용물은 따로 없이", "2 중간". 소리 = "상자 소리 + 내용물 조금". 일지 `Docs/DevLog/2026-12-31_break-looks.md`.
- **모형**: `SourceArt/package_box/build_package_box.py`(블렌더) → `run_package_box_editor.py` → `/Game/Packages/SM_PackageBox`, `SM_PackageBoxBroken`, `MI_PackageBox_*`. 택배 BP 7종의 `PackageMesh`가 `SM_PackageBox`다.
- **`SM_PackageBox`는 엔진 네모와 똑같이 256cm이고 상자 충돌 하나여야 한다**: 손잡이, 선반 자리, 완충재, 물리가 모두 이 크기를 잰다. 가져오기 스크립트가 검사한다.
- **코드** `DeliveryPackage`: `bIsDamaged`가 `OnRep_Damaged` → `RefreshDamageVisual`. 깨지면 `PackageMesh`를 숨기고 충돌 없는 `BrokenBox`를 보여 준다. `BrokenTopSide`는 깨질 때 위를 보던 면이고, 그 면이 뜯어진 뚜껑이 된다. 거울 가짜 상자도 깨진 상태를 베낀다.
- 창고(출발 전)에서는 상자가 안 깨지므로 출발할 때 깨진 상태를 넘기지 않는다.
- `M_WarehouseTile`: 줄눈 0인 재질에 10m마다 가는 선이 보이던 것을 `fix_warehouse_tile_hairline.py`로 고쳤다. `configure_warehouse_tile_material.py`는 이미 있는 재질에 돌리면 엔진이 죽는다(`delete_all_material_expressions`).
- **트럭 선반**: 꽂혀 있는 동안은 `SM_PackageBoxPressed`(뚜껑이 눌린 모습, 항상 위쪽이 뚜껑)를 보여 준다. 벌어진 모습은 트럭 옆면을 뚫고 나왔다(중심에서 47cm, 벽까지 약 30cm).
- **소리**: 진우가 고른 것 = 상자 "1 콰직", 서류 "1 파라락 한 번", 꽃 "1 화분만", 인형 "1 달그락". `SourceArt/sfx/make_breaks.py`(진짜 상자 녹음 Freesound 327992, 215476, CC0)가 `SW_PaperBreak`, `SW_FlowerBreak`, `SW_ToyBreak`를 만들고, `run_game_sounds_editor.py`가 가져와 각 `DA_Package_*`의 `DamageFeedback`에 넣는다. 2인 녹음으로 소리 설정 50%·0%가 먹는 것까지 쟀다. `run_game_sounds_editor.py`는 소리 67개를 모두 다시 저장하니, 돌린 뒤 안 바뀐 `Content/Audio` 파일은 git으로 되돌린다.
- 시험 도구: `.wp-claude/scratch/breaklook/boxshot.ps1`(2인, 깨짐·테이프·완충재), `final.ps1 -SkipImport`(소리 설정, 거울 가짜 상자, 탄산), `shelf2.ps1`(트럭 선반, 2인). 모두 창고 맵에서 `begin_delivery_phase`로 배달 중을 켜고 돈다. 이전 파일은 `.wp-claude/backup/box_1231/`.

## 캐릭터 조끼가 깎인 것 (2026-12-30, Claude, 게임에 넣음, 진우 플레이 확인 전, 커밋 9718f44)
- 진우: "캐릭터가 좀 이상해진 것 같기는 한데?", "3인칭으로 봤을 때 말한건데?" 일지 `Docs/DevLog/2026-12-30_courier-vest.md`.
- **원인**: 12-20 로우폴리의 `build_lp2.py` `vest_wrap`이 테두리에 걸친 칸을 버려서 앞섶·목둘레·아래 모서리가 최대 15cm 깎였다. A가 가장 심하고 B, C도 조금.
- **고친 파일**(12-20 파일은 그대로 둠): `courier_a/Courier_A1_AnimSet_v07_vest.blend`(13,657정점), `courier_b/Courier_B_AnimSet_v07_vest.blend`(17,897), `courier_c/Courier_C_AnimSet_v13_vest.blend`(14,553). 조끼만 바뀌었다. 도구 `scratch/courier_vest/vest_fix.py`(`<출력> <한 면 정점 수>`), 비교 그림 `vest_cmp.py`, `vest_pose.py`.
- 원본 겉면과의 거리는 평균 0.04~0.16cm, 최대 1.2cm.
- **게임에 넣음** (진우: "바꿔야지"): `run_courier_vest_import_editor.py`가 A·B·C의 몸 메시만 바꾼다. 뼈대·동작·재질·물리 에셋은 그대로이고, 전과 다르면 저장하지 않는다. FBX는 `scratch/ue_export/_vest_1230/`(`ue_export/<X>`의 몸 FBX도 같은 것으로 바꿔 둠). 바꾸기 전 에셋과 FBX는 `.wp-claude/backup/vest_1230/`.
- 확인: `-WPLookShot`으로 네 캐릭터 앞모습. D는 원래 이상 없음.
- 1인칭 손도 12-20부터 각지고 엄지가 묻혀 보였다. 12-31에 고쳤다(위 항목).

## 로딩 화면 (2026-12-30, Claude, 진우 허락으로 Claude가 빌드 5회(build32~36), 자동 시험 통과, 진우 플레이 확인 전, 커밋 9718f44)

- 진우가 고른 것: 맵 이동 = C 밤길 트럭, 게임 시작 = A 송장 바코드.
- 맵 이동: `UI/TravelLoadingScreen`(게임 인스턴스 서브시스템). `AWeirdPackagePlayerController::PreClientTravel`이나 `PreLoadMapWithContext`에서 켜지고, 새 맵이 다 준비되면 꺼진다(아래). 맵을 읽는 동안은 MoviePlayer가 같은 그림을 이어 그린다(PIE에서는 그동안 멈춰 보임). 미리 보기: `wp.LoadingScreen neighborhood|return|warehouse|menu|off`.
- **끄는 때** (진우: "맵 로딩 다 시키고 나서"): `UTravelLoadingScreenSubsystem::GetMissing`이 자기 캐릭터, 같이 온 동료(최대 10초), 잔디(`ANeighborhoodGenerator::IsFullyPlanted`), 셰이더와 에셋(에디터 빌드), 파이프라인, 텍스처(최대 5초), 고른 프레임 20개를 차례로 본다. 25초면 무조건 끈다. 그동안 이동과 시점 입력을 막는다. 무엇을 기다렸는지 로그 `[Loading] ... waiting for`에 남는다. 맵에 늦게 생기는 것이 늘면 여기에 더한다.
- 시작 바코드는 준비가 끝나면 `WeirdPackageStartup::FillBarcode`로 끝까지 찬 뒤 넘어간다.
- 게임 시작: 새 모듈 `WeirdPackageStartup`(PreLoadingScreen). 에셋을 못 읽는 때라 `Content/Slate/Loading/*.png`를 파일로 읽는다. 그 전의 작은 창은 `Content/Splash/Splash.bmp`.
- 그림: `SourceArt/loading_screen/`(만드는 법은 `build_loading_art.py` 머리말), 게임 에셋 `/Game/UI/Loading`은 `run_loading_textures_editor.py`.
- 시작 화면 뒤의 까만 틈: 엔진이 첫 프레임을 준비하는 동안 창이 비어 있어서, `UTravelLoadingScreenSubsystem::PaintStart`가 초기화 끝과 첫 프레임들에서 송장을 직접 그린다. 송장 그림 브러시는 두 화면이 함께 쓴다(하나가 사라지면 그림도 같이 풀림).
- 출발 기다리기 수정: `ProcessServerTravel`의 최소 4초를 실제 시계로 센다. 초당 2프레임일 때 23초로 세어 손님이 시간 초과로 끊겼다. 느린 상태로 다시 재현해 보지는 않았다.
- 확인: 두 사람이 동네 왕복(양쪽 화면 녹화, FAIL 0), 메뉴에서 창고로, 시작 화면에서 창고로(까만 틈 0). 메뉴로 나가는 화면은 기록만 확인.
- 화면 왼쪽 위에 잠깐 겹치는 "Preparing Shaders" 글씨는 에디터 실행 파일로 켤 때만 엔진이 쓰는 것이다.
- 일지 `Docs/DevLog/2026-12-30_loading-screen.md`.

## 출발할 때 참가자가 튕기던 것 (2026-12-30, Claude, 진우 허락으로 Claude가 빌드 2회(build30~31), 자동 시험 통과, 진우 플레이 확인 전, 커밋 9718f44)
- 진우가 고른 것: "출발할 때 끊김". 일지 `Docs/DevLog/2026-12-30_departure.md`.
- **원인**: 엔진은 맵 이동 전 `ServerTravelPause` 4초를 `DeltaSeconds`로 센다. 방장이나 참가자가 4초 넘게 멈추면 참가자가 이동을 시작하기 전에 접속이 닫힌다.
- **해결** `AWeirdPackageGameMode::ProcessServerTravel`: `NextSwitchCountdown`을 크게 잡아 두고, 참가자 접속(`CountGuestsStillHere`)이 모두 닫히면 0으로 만든다. 최소 4초(전과 같음), 최대 `GuestTravelWaitLimit` 20초. 한 프레임은 0.1초까지만 센다.
- 새로 맵을 옮기는 코드도 `ServerTravel`을 쓰면 그대로 적용된다.
- `wp.TravelWaitsForGuests 0`이면 엔진 방식으로 돌아간다(비교 시험용).
- **시험**: `.wp-claude/scratch/cart/stall.ps1 -Stall '-WPStallHost=8'` 또는 `'-WPStallGuest=10'`, `-New 0/1`(하나에 1~2분). 이전 소스 `.wp-claude/backup/travel/`.
- **남은 것**: 처음의 8.6초 멈춤이 왜 생겼는지는 모른다. 떨어진 컴퓨터끼리는 시험하지 않았다.

## 깨짐 등급 (2026-12-30, Claude, 진우 허락으로 Claude가 빌드 2회(build28~29), 자동 시험 통과, 진우 플레이 확인 전, 커밋 9718f44)
- 진우: "나머지 애들도 깨지는 구조 좀 정론화해줘. 깨지기 쉬운 애들은 더 빡세게." 일지 `Docs/DevLog/2026-12-30_fragility.md`.
- **등급** `EPackageFragility`(`UPackageDefinition::Fragility`, 기본 `Normal`). 보통 = 서류·꽃·인형, 깨지기 쉬움 = 유리·거울·탄산. 정의마다 있던 `DamageImpactSpeedThreshold`는 없앴다.
- **숫자**는 `DeliveryPackage.h` 한 곳: `NormalBreakSpeed` 800, `FragileBreakSpeed` 650, `FragileThrownBreakSpeed` 150(던진 뒤 `FragileThrownWindow` 3초, 다시 집으면 끝, 완충재를 감으면 안 씀).
- **`FragileBreakSpeed`를 600 아래로 내리지 말 것**: 손에서 놓기만 해도 최대 592다. 문 앞에 내려놓을 수 없게 된다.
- **`FragileThrownBreakSpeed`를 올리지 말 것**: 모서리로 떨어져 구르면 충격이 190~270뿐이라 300에서는 가끔 안 깨졌다.
- 새 상자 종류는 `configure_package_fragility.py`의 표에 등급을 적어야 스크립트가 통과한다. 거울의 `DamageFeedback`은 유리 깨지는 소리다.
- **남은 것**: 던진 탄산이 거의 늘 터지는 게 너무 센지. (서류·꽃·인형의 소리와 겉모습은 12-31에 넣었다.)
- 시험 도구: `.wp-claude/scratch/cart/fragtest.ps1`(약 3분). 이전 소스와 설정은 `.wp-claude/backup/fragility/`.

## 배달 판정 고치기 (2026-12-29, Claude, 진우 허락으로 Claude가 빌드 1회(build27), 자동 시험 통과, 진우 플레이 확인 전, 커밋 9718f44)
- 진우가 고른 것: "배달 판정 고치기". 일지 `Docs/DevLog/2026-12-29_delivery-check.md`.
- **원인**: 상자 위에 사람이 서면 안 움직여도 `GetPhysicsLinearVelocity`에 한 프레임치 중력이 남는다(작은 상자 60장 13, 30장 27 cm/s). 기준 25 cm/s를 못 넘어 배달이 안 쳐졌다.
- **해결**(`DeliveryDropoffZone::TryAcceptSettledPackages`): 속도 대신 자리로 본다. `RequiredSettleTime` 0.3초 동안 `MaximumSettleDrift` 3 cm 안에 있으면 배달. `MaximumAcceptanceSpeed`는 없앴다. **3 cm를 7 cm 넘게 키우지 말 것**: 위로 던진 상자가 꼭대기에서 쳐질 수 있다.
- 결과: 21가지 경우 모두 배달됨(전에는 30장에서 위에 선 경우 안 됨), 여러 판 시험 110개 통과(손수레 작업의 마지막 빌드 뒤 못 돌린 시험도 이걸로 확인).
- **서류 상자**(12-30, 진우: "덜 깨지게 바꾸기"): 파손 기준 300(기본값) → 800. 실측 24번 중 파손 22 → 4번. 기준은 그 뒤 등급으로 옮겼다(위 절).
- 시험 도구: `.wp-claude/scratch/cart/drop.ps1`(값), `dropshot.ps1`(사진). 이전 소스는 `.wp-claude/backup/dropoff/`. `-nullrhi` 편집기에서 `spawn_actor_from_class`는 죽는다. PIE에서 `EnableCheats` 뒤 `summon`을 쓴다.

## 손수레·매점 점검 (2026-12-27~28, Claude, 진우 허락으로 Claude가 빌드 8회(build19~26), 자동 시험 통과, 진우 플레이 확인 전, 커밋 9718f44)
- 진우가 고른 것: "손수레·매점 점검 (추천)". 일지 `Docs/DevLog/2026-12-27_hand-cart-shop.md`.
- **주문**: 안 연 상자와 배달 중인 주문은 `SaveShopOrders` → GameInstance `ShopOrderItems` → 창고에서 `RestoreShopOrders`. `ResetRun`이면 지워진다.
- **손수레 저장**: `SaveHandCarts`가 짐칸 안에 서 있는 손수레(`IsInCargoArea`)도 실은 것으로 센다.
- **미는 사람의 컴퓨터가 직접 움직인다**: `ADeliveryHandCart::UpdateLocalPush`, 위의 상자는 `ADeliveryPackage::SetLocalCartRide`. 방장과 160 cm 넘게 벌어지면 그 자리로 한 번 옮긴다.
- **상자 붙잡기**: `CargoGripRate` 60, `CargoGripAcceleration` 1600(`MaxPushAcceleration` 1100보다 커야 상자가 안 미끄러진다), `CargoGripTurnAcceleration` 40. 미는 동안 바퀴 마찰 0.01.
- **`PackageMesh`는 이제 복제 부품이 아니다**(`SetIsReplicated` 뺌). **이유**: 부품이 위치까지 보내서 `OnRep_ReplicatedMovement`에서 걸러도 참가자의 상자가 방장 자리로 되돌아갔다. 크기는 `ServerMeshScale`로 따로 보낸다. 다시 켜지 말 것.
- **직접 움직이는 상자에는 `Super::OnRep_ReplicatedMovement`를 부르지 않는다**. **이유**: 물리 복제의 목표가 남아 계속 당겨서, 든 상자가 등 뒤까지 튀었다. 자리만 옮긴다.
- 물리 몸은 붙기 전에 꺼야 한다: `OnRep_AttachmentReplication`(상자, 손수레 모두).
- 결과: 트럭 속 손수레 밀림 193 → 0 cm, 참가자가 든 상자 떨림(지연 왕복 0.12초) 16 → 2.4 cm.
- **안 한 확인**: 참가자 화면을 눈으로 보기, 인터넷으로 떨어진 두 컴퓨터, 3명 이상, 짐 실은 손수레로 계단 오르기(빈 손수레는 통과).
- **남은 것**: (출발할 때 참가자가 끊기던 것은 12-30에 고침, 맨 위 절.) 서류 상자가 배달될 때 파손으로 나오는 이유는 위 절.
- 맞는 자리에 놓은 상자가 가끔 배달로 안 쳐지던 문제는 2026-12-29에 고쳤다(위 절).
- 시험 도구: `.wp-claude/scratch/cart/cart.ps1 -Only 'diag' | 'carry' | 'sizes' | 'push,rounds'`(`$env:WP_LAG`, `$env:WP_FPS`). 이전 소스는 `.wp-claude/backup/cart_shop/`.

## 참가자 화면 점검 (2026-12-27, Claude, 진우 허락으로 Claude가 빌드 1회(build18), 2인 자동 비교 통과, 진우 플레이 확인 전, 커밋 완료)
- 방장과 참가자의 위치·모양·상태를 값으로 비교했다(화면 없이 2인 접속). 참가자 쪽에서만 생기는 문제 셋을 고쳤다. 일지 `Docs/DevLog/2026-12-27_guest-view.md`.
- **빌라 바닥 조각**(`VillaCorridorHazards`의 `SetFloorMobility`): 밟는 조각은 `Stationary`여야 한다. **이유**: 각 컴퓨터가 따로 만드는 조각이 `Movable`이면 엔진이 위치를 그 조각 기준으로 보내고, 참가자는 조각을 못 찾아 위치 보정을 버린다("ignoring server correction"). 앞으로 코드로 만드는 바닥도 같다. 갈라진 바닥은 보이는 조각(떨림, 충돌 없음)과 밟는 조각(안 보임)이 따로다.
- **1층 구멍 추락**: `PlayRagdoll(..., bPlaceBody=true)`로 자리를 함께 보낸 뒤 쓰러뜨린다. 전에는 참가자의 몸이 맵 아래로 끝없이 떨어졌다.
- **로봇 잔디깎이**: `LookRoot`와 `UpdateLook`이 참가자 화면에서만 위치 사이를 이어 준다. 판정은 방장.
- 결과: 버린 위치 보정 187 → 0번, 판자 다리 차이 139 → 11 cm, 잔디깎이가 멈춘 프레임 82 → 0%. 나머지 마당·빌라 방해 요소는 두 화면이 같았다.
- **안 한 확인**: 참가자 화면을 눈으로 보기(값으로만 비교), 인터넷으로 떨어진 두 컴퓨터, 3명 이상, 경비견(12-26에 따로 확인함).
- 시험 도구: `.wp-claude/scratch/guest/net.ps1 -Only 'mower,bridge,friend,villa,hole'`(항목: first, gates, box, traps, mower, sensor, gnomes, rain, number, bridge, friend, villa, hole). 이전 소스는 `.wp-claude/backup/guest_view/`.

## 동네 도착 직후 끊김 (2026-12-27, Claude, 진우 요청으로 Claude가 빌드 3회(build15~17), 자동 측정·사진 비교 완료, 진우 플레이 확인 전, 커밋 완료)
- 진우가 고른 것: "잔디와 속도 손보기". 잔디의 양·크기·색은 그대로. 일지 `Docs/DevLog/2026-12-27_grass-arrival.md`.
- 결과(1080p, 시드 1234): 도착 직후 가장 긴 프레임 8라운드 311 → 58 ms, 1라운드 188 → 54 ms. 평소 속도는 그대로(약 11~12 ms, 오차 1 ms 안).
- 구조(`NeighborhoodGenerator`): `RebuildGrass`가 `FNeighborhoodGrassJob`에 계획을 복사해 백그라운드에서 자리와 트리를 만든다. `AddNextGrassChunk`가 매 프레임 `UGrassInstancedStaticMeshComponent` 하나씩 등록한다(`Build.cs`에 `Foliage` 추가).
- 순서: 발밑(`GrassStarterRadius` 15 m)과 거리별 견본(`bSample`, `GrassSamples`) → `GrassSettleSeconds` 0.5초 조용하면(최대 `GrassSettleMaxSeconds` 3초) 견본을 지우고 나머지. **이유**: 셰이더가 준비될 때마다 엔진이 그 재질의 잔디를 전부 다시 만든다. 잔디 재질이나 거리 설정을 바꾸면 견본도 그 거리에 있는지 확인할 것.
- 잔디는 `Static`이라 움직이는 루트에 붙지 않고 따로 서 있다. 먼 층은 `MinDrawDistance`를 부품 중심에서 재므로 나누지 않는다.
- 없앤 것: `GrassFarMeshes`, `PendingGrass`, `AddNextGrassLayer`, `-WPGrassISM`.
- **안 한 확인**: 진우가 직접 플레이, 패키징한 게임에서의 속도.
- 재는 도구: `E:/unreal/.wp-claude/scratch/perf2/run.ps1 -Name x -Round 8`(약 3분) → `hitch.py x`, `frames.py x 1 5`, `analyze.py x`. Insights로 멈춘 프레임 열기는 `ex.rsp`, `ev.py`.

## HUD·메뉴 다듬기 (2026-12-27, Claude, 진우 요청으로 Claude가 빌드 2회, 화면 촬영·2인 자동 플레이 통과, 진우 플레이 확인 전, 커밋 완료)
- 진우가 고른 것: 색과 재질은 B, 배송표는 A 모양, 체력·도구는 C 모양, 메뉴는 "B 큰 제목만". "이대로 넣고 추후 세부적인건 차차 고치는걸로 하자". 일지 `Docs/DevLog/2026-12-27_ui-look.md`.
- 공용 조각은 `UI/PaperWidgetStyle.h/.cpp`. 새 화면은 `ScaledText`/`ScaledFont`(크기는 1080p **픽셀**, 최소 24, 설정의 글씨 크기를 따름), `Sheet`, `MenuRow`, `SlateScreen`을 쓴다. 옛 `Text()`는 포인트 단위이고 창고 TV와 간판만 쓴다(글씨 크기 설정을 따르면 안 됨).
- 새 설정 `TextSize`(0 보통, 1 크게 1.2배, 2 아주 크게 1.4배). 화면들은 크기가 바뀌면 스스로 다시 만든다. 사진용 `-WPTextSize=N`.
- 설정 창은 여섯 갈래(`ShowCategory(0~5)`). HUD는 `IsFullScreenMenuOpen()`이면 숨는다. 상자 테두리는 투명도를 따르지 않으니 `Visibility`나 브러시로 끈다.
- 그림: `SourceArt/ui_paper/build_ui_textures.py` → `Content/Python/run_ui_paper_textures_editor.py`(약 6분) → `/Game/UI/Paper`. C++가 경로로 불러오므로 **패키징할 때 쿠킹 목록에 `/Game/UI`를 넣어야 한다**(글꼴도 같음).
- 상호작용 테이프는 글씨 길이에 맞춰 늘어난다(`SetDrawAtDesiredSize`). 사진에는 안 찍혔다.
- **안 한 확인**: 마우스로 직접 누르기(설정 적용, 키 바꾸기), 도구 사용 알림, 기절 표시, 노란 안내 테이프.
- 남은 작은 것: 아주 큰 글씨에서 영수증이 배송표 모서리를 조금 가린다. 기울어진 도감 종이의 가는 줄이 끊겨 보인다. `ReplaceKeyLabels`는 두 키를 서로 맞바꾸면 안내 글의 키가 틀리게 나올 수 있다(예전부터, 도구 종이는 해당 없음).
- 사진 도구: `E:/unreal/.wp-claude/scratch/ui_shots.ps1 -Out <폴더> -Runs 'menu,pause,journal,loop' -Extra '-WPTextSize=2'`(전부 약 5분).

## 방해 요소 실제 같은 모습 (2026-12-26 시작, Claude, **마당 소품과 비구름 완료(커밋 완료), 대문·미로·감지 센서 완료(커밋 완료), 빌라 바닥 완료(커밋 완료), 경비견 완료(커밋 완료), 진우 플레이 확인 전**)
- 진우: "방해 요소들 실제같게 만들기." 묶음마다 시안 사진 → 진우가 고름 → 게임에 넣기. 순서: 마당 소품(완료) → 비구름과 비(완료) → 대문·생울타리 미로·감지 센서(완료, 전기 울타리는 뺌) → 빌라 바닥(완료) → 경비견(완료). 다섯 묶음이 모두 끝났다.
- 방식: Poly Haven(CC0) 자료와 블렌더로 만든 모형을 섞는다. 받은 자료 8개는 `E:/unreal/.wp-claude/downloads/polyhaven`(진우 허락). 아직 안 쓴 것: 젖은 바닥 표지판, 깨진 콘크리트, 철판, 칠 벗겨진 철, 낙엽.
- **마당 소품**: 진우가 고른 것은 택배함 A 헌 나무, 잔디깎이 B 녹슨 것, 톱니 덫, 등불 든 정원 인형.
  - 원본 `SourceArt/hazard_props/build_yard_props.py`(시안 `--shot`, 내보내기 `--export`), 가져오기 `Content/Python/run_yard_props_editor.py`(에디터 실행). 에셋 `/Game/Neighborhood/HazardProps`(재질 하나 `M_HazardProp` + `MI_Hazard_*`). 가져오기 완료.
  - 코드: `MimicParcelBoxHazard`, `RobotMowerHazard`, `HiddenTrapHazard`, `GardenGnome`이 기본 도형 대신 이 모형을 쓴다. 크기, 충돌, 규칙은 그대로다. 덫은 레벨별 풀물(`Camouflage`)이 재질 값으로 들어간다. 이제 안 쓰는 색 값과 인형의 `Head`/`Hat`, 택배함 `NumberPlate`는 지웠다.
  - 덫은 1.35배로 그린다(`HiddenTrapScale`, 밟는 범위 지름 70cm와 비슷). 사람을 문 동안에는 오른쪽 발목(`foot_R`)을 따라간다(`PlaceTrapParts`). 모양만이고 판정, 손잡이, 돕는 거리는 `YardLocation` 그대로다.
  - 빌드 성공, 혼자 하는 PIE에서 확인: 뚜껑 덜컥(5도), 택배 삼키기(35도), 인형 차기와 일어서기, 덫 물림(피해 10), 잔디깎이 이동. 2인 접속은 12-27에 값으로 확인함(덫에서 풀려나기, 잔디깎이에 치이기 포함). 규칙 코드는 바꾸지 않았다.
  - 알려진 점: 덫은 난이도에 따라 2~3.5cm 묻혀서, 돌길 위에서는 사슬이 점선처럼 조금만 보인다.
  - 사진 도구: `E:/unreal/.wp-claude/scratch/hazlook/shots.ps1 -Out <이름> -Parts props`.
- **비구름과 비**: 진우가 고른 것은 구름 A 낮게 깔린 비구름, 비는 사진만큼, 천둥 없음.
  - `DownpourHazard`가 공 뭉치와 막대 대신 `Cloud`(상자 안에서 구운 구름을 그리는 재질), `RainStreaks`·`RainSplashes`(재질이 움직이는 메시), `WetGround`·`WetShine`(데칼)을 쓴다. 모양은 `UpdateVisuals` 한 곳에서 바꾼다. 비 주기, 젖는 규칙, 소리는 그대로다. 새 값은 `GroundWetTime` 2.5초, `GroundDryTime` 7초.
  - 원본 `SourceArt/hazard_props/build_rain_assets.py`(시안은 `build_rain_cloud.py`), 가져오기 `Content/Python/run_rain_cloud_editor.py`. 에셋 `/Game/Neighborhood/RainCloud`. 색과 짙기는 재질 값으로 빌드 없이 바꾼다.
  - **재질을 다시 만들려면** 에디터를 끄고 `RainCloud/M_*.uasset`을 지운 뒤 돌린다. C++ 클래스가 시작할 때부터 붙잡은 재질은 비울 수 없어 에디터가 꺼진다(`!IsRooted()`). `configure_yard_props_assets.py`도 같은 방식이라 다시 돌리면 같은 일이 날 수 있다(확인 안 함).
  - 빌드 성공, 혼자 하는 PIE에서 확인: 상태 순서, 보이고 사라지는 시점, 종이 택배 젖음(비 1.0, 도로 0). GPU는 반투명 전체 약 0.5ms(한 집, 1120x632). 2인 접속은 12-27에 값으로 확인함. **안 한 확인**: 여러 집에 동시에 비가 올 때의 속도.
- **대문·미로·감지 센서**: 진우가 고른 것은 대문 A 흰 나무, 미로 B 제멋대로 자란 것, 등 없는 작은 센서. 경고판·경고등·전기 울타리는 뺐다("나 전기여! 손대면 뒤져 이 느낌이라").
  - 새 기반 클래스 `AYardGate`(`YardGate.h/.cpp`) = 평범한 여닫이 대문. `AElectricFenceHazard`(전기 대문, 이름은 라운드 데이터 때문에 그대로)와 `AFaultyGateHazard`(자동 대문)가 상속해서 셋의 겉모습이 똑같다. 상태는 서버의 `OpenSide`(0 닫힘, 1 도로 쪽, -1 마당 쪽) 하나이고, 여는 사람 반대쪽으로 열린다(미로 집은 항상 도로 쪽). 열리거나 움직이는 동안은 길을 막지 않는다.
  - 여는 법: E, 든 택배나 미는 손수레로 0.4초 밀기, 택배 던지기(초속 200cm 이상). 3.5m 안에 아무도 없이 4초가 지나면 저절로 닫힌다.
  - 전기 대문: 주기와 피해는 그대로. 흐르는 동안 닫힌 문에 닿거나 E로 만지면 감전, 든 택배를 문에 대고 있는 사람(`PushingCharacter`)은 몸이 닿아도 감전되지 않는다. 단서는 손잡이의 짧은 불꽃(`Spark`)과 작아진 웅웅 소리(`HumScale` 0.6).
  - 자동 대문: 다가가면 열림, 가끔 잠김(두드리면 열림), 쾅 닫힘은 그대로. 잠긴 동안은 택배로도 안 밀린다.
  - 평범한 대문: `NeighborhoodGenerator.OrdinaryGateChance` 0.4. 따로 만든 난수라 다른 배치는 바뀌지 않는다. 위험 요소 수에는 안 들어간다.
  - 미로: `Hedges`(상자)는 안 보이는 충돌로 남고 `HedgeLooks`(1m짜리 잎 모형 3종, 나나이트)가 보인다. 길 만드는 방식은 그대로.
  - 감지 센서: 전등을 없애고 문 옆에 `Sensor` 하나(`SensorPlace`, 문 위는 현관등에 묻혀서 옮김). 움직임을 보면 빨간 불이 켜지고 가짜 문이 나온다(규칙 그대로).
  - 원본 `SourceArt/hazard_props/build_yard_gates.py`(시안 `--shots`, 내보내기 `--export`), 가져오기 `Content/Python/run_yard_gates_editor.py`, 에셋 `/Game/Neighborhood/YardGates`. 확인 도구 `.wp-claude/scratch/hazlook/shots.ps1 -Parts gates`.
  - 빌드 성공, 혼자 하는 PIE에서 확인: 손으로 열기(양쪽), 저절로 닫힘, 막힘, 택배 밀기·던지기, 흐를 때 감전(피해 15)과 택배로 밀 때 무사, 조용할 때 열기, 잠김, 쾅 닫힘, 센서와 가짜 문. 2인 접속은 12-27에 값으로 확인함(잠긴 문 두드리기 포함). **안 한 확인**: 손수레로 밀기, 미로의 게임 속도(확인할 때 다른 게임이 그래픽카드를 쓰고 있어 재지 못함), 소리 크기.
- **빌라 바닥**: 진우가 고른 것은 갈라진 바닥 B(더 자연스럽게, 더 또렷하게), 무너진 바닥 A 콘크리트와 어둠, 젖은 바닥 A 천장에서 샌 웅덩이. 진우가 게임 사진을 보고 올리라고 함(플레이 확인 전).
  - `VillaCorridorHazards`가 막대와 색판 대신 `/Game/Villa/Floors` 모형을 쓴다(`BuildCrackedFloor`, `BuildHole`, `BuildWetFloor`, `AddPit`, `UpdateLeaks`). 구간 길이, 피해, 무너지는 시간은 그대로다. 갈라진 바닥은 충돌도 꺼진 모양이다(가운데 약 24cm).
  - 단계별 모습: `CrackDepthByLevel`(꺼진 깊이), `CrackOpenByLevel`(찢어진 정도, 3단계 0), `WetShownByLevel`(젖은 자국의 진하기). 표지판은 1·2단계, 천장 얼룩은 모든 단계.
  - 구멍 아래는 `SM_HolePit`이 어둡게 막아서 회색 배경이 안 보인다. 충돌이 없어 떨어지는 규칙은 그대로다.
  - 원본 `SourceArt/hazard_props/build_villa_floors.py`, 가져오기 `Content/Python/run_villa_floors_editor.py`(재질 5개가 다 있으면 그대로 둔다. 다시 만들려면 에디터를 끄고 `Floors/M_*.uasset`을 지운다).
  - 빌드 성공, 혼자 하는 PIE에서 확인: 갈라진 바닥 걷기와 무너짐, 1층 추락(사망)과 2층 추락(피해 40), 판자 건너기, 미끄러짐, 상자 놓기, 물방울과 물결. 2인 접속은 12-27에 값으로 확인함.
  - 사진 도구 `shots.ps1 -Parts floors`(구멍이 꼭 나오게 하려면 `-Level 3 -Extra '-WPVillaSeed=904547905'`).
- **경비견**: Fab 무료 [Realistic Labrador](https://www.fab.com/listings/8da333bc-5ebc-47c6-a6ab-aa711a8f36d3)(스탠다드 라이선스, 진우가 받음). **원본 파일(.blend, 원본 그림)은 커밋하지 않는다**(재배포 금지, `.uasset`은 됨). 페이지에 "AI로 생성됨: 예"라고 적혀 있어 출시할 때 스토어의 AI 사용 표시를 확인해야 한다.
  - 진우가 고른 것: 털과 목줄 "집마다 다르게"(A 노란 개·빨간 목줄, B 검은 개·쇠사슬, C 진흙투성이·밧줄), 평소 "서서 돌아다님", 개집 놓기.
  - `GuardDog`: 뿌리가 공 모양 충돌 `Body`이고 그 아래 `Dog`(0.75배)와 `Collar`(`Dog` 자세를 따라감). 상태는 서버의 `Mood`(서기, 냄새 맡기, 털기, 쫓기, 돌아가기), 털은 `Coat`(생성 시드와 집 번호로 정함). 둘 다 복제된다. 이제 땅 위에서만 움직이고(`StayOnGround`) 벽에 막히면 미끄러지거나 돌아간다(`Step`). 쫓는 속도·피해·물기 간격은 그대로, 돌아가는 속도 150 → 200.
  - 개집 `AGuardDogKennel`은 개가 서버에서 놓고 함께 지운다(`KennelPlace`: 집 벽에서 75, 현관 옆 390). 로봇 잔디깎이는 개가 있는 집에서 벽 쪽 140cm를 비켜 간다.
  - 동작은 `GuardDogAnimInstance`(C++만, 애님 블루프린트 없음): 보이는 속도(`ShownSpeed`)로 걷기·냄새·총총·달리기를 섞고, 짖기·물기·털기를 그 위에 튼다. 참가자 화면은 `UpdateLook`이 위치를 부드럽게 따라간다.
  - `BP_GuardDog`에 있던 공은 가져오기 스크립트가 지웠다.
  - 원본 `SourceArt/hazard_props/build_guard_dog.py`, 가져오기 `Content/Python/run_guard_dog_editor.py`(재질 `M_*` 3개가 있으면 그대로 둔다), 에셋 `/Game/Neighborhood/GuardDog`. 털 색은 `MI_Dog_*` 값으로 빌드 없이 바꾼다.
  - 빌드 성공. 혼자 하는 PIE: 돌아다니기, 바로 쫓기, 물기(1단계 피해 15, 약 2초마다), 개집 돌아가기, 집으로 돌아가기, 잔디깎이. 2인 접속(`-nullrhi`): 털·목줄 같음, 위치 차이 약 17cm, 짖기·물기 동작 전달. **안 한 확인**: 2·3단계, 짖는 소리와 입 모양 맞춤, 게임 속도.
  - 확인 도구 `.wp-claude/scratch/hazlook/`: `shots.ps1 -Parts dogs -Extra '-UseFixedTimeStep -FPS=24'`(먼저 `$env:WP_DOG='film'`), 2인은 `dognet.ps1`.

## 한 판 전체 점검 (2026-12-24, Claude, 진우 요청으로 Claude가 빌드, 2인 자동 시험 통과, 진우 플레이 확인 전, 커밋 완료)
- 새 시험 `-WPAutoTest -WPFullLoop`(`Core/WeirdPackageAutoTestLoop.cpp`, 실행 `Scripts/run_looptest.ps1`, `-Round 11`이면 뒤쪽 라운드부터. 그때 `round_number` FAIL은 시험이 1라운드 기준이라 정상). 약 4~5분, 결과는 `PASS`/`FAIL`.
  - 1판: 참가자가 선반에서 상자를 꺼내 문 앞에 내려놓음(순간이동은 서버, 들기·놓기·종료·투표는 진짜 RPC). 2판: 미배달로 게임 오버, 참가자 혼자 투표(카운트다운). 3판: 한 명 쓰러짐(계속) → 모두 쓰러짐(실패). 4판: 방장이 쓰러진 채 참가자가 나감. 그 뒤 참가자 다시 참가 → 방장이 메뉴로 → 방 다시 만들기.
  - 맵마다 양쪽이 실제로 걷는지, 입력·커서가 풀렸는지, 체력, 라운드·돈·평점을 본다. `SYNC` 줄은 양쪽을 눈으로 비교한다.
- 고친 것
  1. 서 있던 마지막 사람이 나가면 쓰러진 사람만 남아 판이 끝나지 않았다 → `AWeirdPackageGameState::CheckAllPlayersDowned`를 나갈 때도 부른다(`HandlePlayerLeft`, 다음 틱). 나간 사람이 투표 인원에 남던 것도 같이 고침.
  2. 방장이 나가거나 접속에 실패하면 참가자가 `GameDefaultMap`(창고)에 혼자 떨어졌다 → 메뉴로 보내고 이유를 보여 준다(`UWeirdPackageGameInstance::HandleMapLoaded`). 엔진이 기본 맵을 먼저 연 뒤 메뉴로 한 번 더 넘어간다.
  3. `DebugStartRound`가 11로 커밋돼 있었다(525fadb) → 0. 게임 오버 뒤에도 11라운드로 돌아갔다.
  4. 자동 시험의 트럭 운전: 새 창고 벽에 먼저 부딪혀 뛰어내리기가 시험되지 않았다 → 관성 주행 3초를 1초로.
- 진우 결정
  - 메뉴에서 '방 만들기'는 항상 1라운드부터 새로(`StartNewRun`). 유니폼 색과 고른 캐릭터는 남는다.
  - 창고에서는 맞아도 체력이 안 깎인다(넘어지기는 함). `AWeirdPackageGameMode::IsWarehouse`(WarehouseMap과 같은 맵). TestMap은 그대로 깎인다. `-WPCheatShot`의 창고 데미지 단계는 이제 0이 정상.
- 시험이 안 보는 것: (상점·손수레를 여러 판 이어서는 12-27에 추가함) 세 명 이상, 걸어서 배달하는 길, 화면 모양. 일지 `Docs/DevLog/2026-12-24_full-loop.md`.

## 바닥별 발소리 (2026-12-23, Claude, 진우 요청으로 Claude가 빌드 1회, PIE 2인 녹음·음량 확인 완료, 진우 플레이 확인 전, 커밋 완료)
- 진우가 고른 것: 창고 타일 1, 도로·골목·현관 앞길 3, 잔디 3, 트럭 짐칸·경사판 3, 무너진 바닥 판자 1. 빌라 복도는 카펫 그대로.
- 발이 땅에 닿을 때만 발밑으로 선을 쏴서(`UpdateFootstepSounds`, `ECC_Pawn`) 바닥을 찾는다. 남의 캐릭터는 `CurrentFloor`가 늘 맞지는 않아서 쓰지 않았다. 착지 소리도 바닥을 따른다.
- 바닥 구분은 `UGameSoundSet::FootstepOn`: ① 컴포넌트나 액터의 태그(`FloorRoad`, `FloorSteel`, `FloorWood`), ② 첫 번째 재질, ③ 둘 다 아니면 카펫(`Footstep`).
  - 태그는 코드에서 붙인다: 동네 `RoadMesh`·`AlleyMesh`·`PathMesh`, 트럭 액터, 무너진 바닥 판자.
  - 재질은 `DA_GameSounds`의 `FloorFootsteps`에 있다: 창고 `MI_WarehouseFloor`, 잔디 `WorldGridMaterial`(동네 맵의 땅). **동네 땅 재질을 바꾸면 `configure_game_sounds.py`의 `FLOORS`에도 넣어야 한다.** 안 넣으면 카펫 소리가 난다.
  - 새 바닥은 빌드 없이 `FloorFootsteps`에 줄을 더하고, 맵의 바닥에 같은 이름의 태그를 달거나 재질을 넣으면 된다.
- 만들기: `make_steps.py <발소리 wav> <방해 요소 wav> <폴더> <페이지.html> game` → `SourceArt/sfx/sounds`(이제 64개). 녹음은 `.wp-claude/sfx_samples/steps`(CC0), wav는 `.wp-claude/scratch/sfx/steps/w`.
- 시험: `.wp-claude/scratch/sfx/pie/go_floors.ps1`(창고·음량), `go_floors2.ps1`(동네). 녹음용 `au.Debug.PlayAllPIEAudio`는 부를 때마다 켜졌다 꺼지니 한 번만 부른다.
- 확인 안 한 것: 비 오는 날 젖은 소리는 없음, 상자나 가구 위는 카펫 소리. 일지 `Docs/DevLog/2026-12-23_floor-footsteps.md`.

## 효과음 2차: 방해 요소·트럭·비 (2026-12-23, Claude, 진우 요청으로 Claude가 빌드 2회, PIE 녹음·음량·2인 자동 테스트(창고) 완료, 진우 플레이 확인 전, 커밋 완료)
- 진우가 고른 13개를 넣었다(`SourceArt/sfx/make_hazards.py`의 `CHOSEN`). 천둥과 시동 소리는 진우가 뺐다. `DA_GameSounds`의 `Thunder` 칸은 비워 둔 채 남아 있다(채우면 구름이 몰려올 때 난다).
- 만들기: `make_hazards.py <wav 폴더> <폴더> <페이지.html> game` → `SourceArt/sfx/sounds`(이제 39개). 녹음 wav는 `.wp-claude/scratch/sfx/haz/w`, 원본은 `.wp-claude/sfx_samples/set2`. 가져오기는 `run_game_sounds_editor.py`. 다시 가져오면 안 바뀐 SW_ 에셋도 다시 저장되니 바뀌지 않은 것은 되돌린다.
- 반복음은 `UGameSoundSet::MakeLoop(주인, 칸, 부모, 위치)`로 만들고 부르는 쪽이 켜고 끈다. 전용 서버나 빈 칸이면 null.
- 자리(소리는 각 컴퓨터에서 낸다): 경비견 `UpdateVoice`·`MulticastBite`, 잔디깎이 BeginPlay·`MulticastMowerHit`, 대문 `UpdateHum`·`MulticastShock`, 바닥 `MulticastCreak`·`MulticastFloorCollapsed`, 트럭 `UpdateEngineSound`·`MulticastSetOccupantPresentation`·짐칸 단계, 비 `UpdateRainSound`.
- 크기·음 높이·간격은 `DA_GameSounds`에서 빌드 없이 바꾼다.
- 소리 기록: `-LogCmds="LogWPSound Verbose"`. 게임 안 녹음 시험: `.wp-claude/scratch/sfx/pie/go_haz.ps1`(규칙대로), `go_vol.ps1`(음량). 방해 요소는 `NeighborhoodGenerator.DebugForcedHazards`를 저장하지 않고 메모리에서만 채워 불러낸다.
- 짐칸 소리는 그 맵에서 누군가 한 번 운전한 뒤부터 난다(`bHasBeenDriven`). 맵이 열릴 때 트럭 짐칸이 스스로 열리는 소리를 없애려고(진우 요청).
- 확인 안 한 것: 참가자 쪽 방해 요소 소리는 에디터 2인에서만(따로 켠 게임 두 개로는 트럭만). 출처는 `Docs/ThirdPartyCredits.md`. 일지 `Docs/DevLog/2026-12-23_sound-effects.md`의 "2차".

## 상자 던져 맞히기 점검: 테스트 자리 문제 (2026-12-23, Claude, 진우 요청으로 Claude가 빌드 3회, 자동 테스트 통과, 커밋 완료)
- `throw_hit`이 12-09부터 0이던 원인: 게임이 아니라 테스트. `ContestSpot` (300, 400)에 새 창고의 컨베이어가 놓여 방장이 벨트 위에서 던졌다. 게임의 던져 맞히기는 정상(방장·참가자 양쪽, 던지는 쪽 A~D, 1.6~4.5m).
- `WeirdPackageAutoTest`: `ContestSpot`을 (0, -450)으로, 두 사람 높이가 20cm 넘게 다르면 `FAIL`, 안 맞으면 `FAIL`, 참가자가 던지는 `throw_back` 추가(클라이언트 단계 22), 상자 들기 시험 전에 방장을 (-650, -400)으로 떨어뜨림(68cm 옆에 있어 큰 상자가 걸려 놓쳤다).
- 창고 바닥에서 비어 있는 곳: x -700~800, y -340~-560(12-23 확인). **택배 구역은 x 175~625와 -925~-475, y -260~80**(상자 끝 -309).
- 창고 부분만 도는 짧은 테스트: `scratch/throwtest.ps1`(1분 반). 출발·빌라까지는 이번에 돌리지 않았다.
- 에디터 파이썬에서 참가자 쪽 함수를 부르면 서버 RPC가 전달되지 않고 그 자리에서 실행된다. 참가자 행동은 자동 테스트(게임 두 개)로 확인한다.
- 일지 `Docs/DevLog/2026-12-23_throw-hit.md`.


## 효과음 1차 (2026-12-23, Claude, 진우 요청으로 Claude가 빌드 3회, 녹음·2인 자동 테스트·PIE 녹음 시험 완료, 진우 플레이 확인 전, 커밋 완료)
- 소리는 모두 `UGameSoundSet::Play(this, &UGameSoundSet::칸, 위치)`로 낸다(그 컴퓨터에서만, 복제는 부르는 쪽 책임). 파일·볼륨은 `/Game/Audio/DA_GameSounds`에서 **빌드 없이** 바꾼다. GameInstance가 `GameSounds`로 들고 있다. 들리는 거리는 소리 에셋의 `SA_Near/Box/Loud/Far`.
- 만들기: `SourceArt/sfx/make_sfx.py`(Blender 파이썬, numpy). 게임용은 `make_sfx.py <폴더> <페이지.html> game 214` → `SourceArt/sfx/sounds` 26개. 가져오기는 `run_game_sounds_editor.py`(에디터 실행). 다시 돌려도 손으로 바꾼 볼륨은 남는다. 단, 유리·탄산 DA의 소리 칸은 다시 쓴다.
- 자리:
  - 발소리 `AWeirdPackageCharacter::UpdateFootstepSounds`(모든 화면, `UCourierAnimInstance::GaitCycles` 반 바퀴마다, `MinFootstepGap` 0.24초).
  - 상자 `ADeliveryPackage::MulticastImpactSound`(세기 0/1/2, 피해 기준 속도의 0.3·0.7배, 0.45초에 한 번, 더 세면 바로). 들기는 `TryClaim`/`OnRep_HoldingCharacter`, 선반은 `SetStoredInTruck`.
  - 정전 복도 `AVillaCorridorHazards::StartDarkSounds/UpdateDarkSounds`. 먼 소리는 각 컴퓨터가 따로 정한다.
  - 유리·탄산은 `DA_Package_*`의 기존 Feedback 칸(이전 DA는 `.wp-claude/backup/da_package_1223`).
- 상자 소리 확정: `BOX["214"]`(놓기·떨어뜨리기·부딪힘은 6차 1번 "묵직", 집기는 7차 4번 "턱"). 진우 취향: 통통 튀지 않고 한 번에 끝나기, '착착' 하는 종이 소리(1kHz 위) 없이 묵직하게. **시안을 확정받기 전에 게임에 넣지 않는다.**
- 진우가 정한 것: 카펫 발소리, 웅웅거림, 삐걱·쿵쿵쿵·쇠 우는 소리.
- 시험: `-LogCmds="LogWPSound Verbose"`(재생 기록, -nosound에서도 나옴), `-WPSoundRec=<초>`(정전 복도로 걸어 들어가며 `Saved/SoundRec`에 녹음, `-nosound` 없이), `-WPDistantGap=`(먼 소리 간격 배수). `scratch/sfx/check.ps1`, `rec.py`.
- 화면 없이 돌리면 엔진이 소리를 끈다(`UnfocusedVolumeMultiplier` 0). 녹음 시험만 1로 푼다.
- **에디터 플레이(2인) 녹음 시험 완료:** 전체 음량 설정이 새 소리에도 먹힌다(50% -6dB, 18.6% -14.7dB, 0% 무음). 유리·탄산 소리도 규칙대로 난다. 시험은 `scratch/sfx/pie/go.ps1`(에디터 파이썬으로 PIE를 켜고 녹음, 설정 ini는 복사본, 빌드 필요 없음), 크기 `measure.py`, 녹음 속 소리 찾기 `find*.py`.
  - 화면 없이 PIE를 돌리면 플레이 창이 모두 음소거된다 → `au.Debug.PlayAllPIEAudio`. 무음 구간은 녹음에서 빠진다. 유리·탄산 규칙은 배달 중에만 돈다(`BeginDeliveryPhase`).
- 소리를 추가하면 이 시험으로 설정이 먹는지 꼭 확인한다(진우 요청).
- **유리·탄산 소리 교체 완료 (진우 확정):** 실제 녹음(CC0)으로 다시 만들었다. `SourceArt/sfx/make_real.py <녹음 폴더> <폴더> <페이지.html> game` → `SW_GlassWarn/GlassBreak/SodaWarn/SodaBoom.wav`(확정본은 `CHOSEN`). 녹음 원본은 저장소 밖 `E:\unreal\.wp-claude\sfx_samples`. `make_sfx.py game`은 이제 이 네 개를 만들지 않는다. 이전 소리는 `.wp-claude/backup/audio_gs_1223`.
  - PIE 2인 녹음: 네 소리 모두 실제 규칙으로 나고, 18.6%에서 -14.6dB, 0%에서 무음(`pie/go_gs.ps1`, `find3.py`).
  - 유리 녹음(OpenGameArt "glass break")의 CC0 표시는 페이지에서 확인했다(12-23). 출처는 `Docs/ThirdPartyCredits.md`.
  - 탄산 경고음은 압력 단계가 **올라갈 때만** 난다(진우 결정). `NotifyCarbonatedPressureStateChanged(PreviousState)`, 클라이언트는 `OnRep`의 이전 값으로 판단. 위험→경고→안정으로 내려갈 때 방장·참가자 모두 조용한 것을 PIE 녹음으로 확인(`pie/go_decay.ps1`). BP 이벤트와 델리게이트는 내려갈 때도 그대로 불린다.
- 남은 것: 직접 플레이로 크기·느낌, 바닥별 발소리, 방해 요소·트럭·비 소리.
- 따로 발견했던 `throw_hit` 실패는 해결했다(위 항목).
- 일지 `Docs/DevLog/2026-12-23_sound-effects.md`.

## 정전 복도를 어둠으로 채움 (2026-12-23, Claude, 진우 요청으로 Claude가 빌드, 자동 촬영 완료, PIE 미확인, 커밋 d9538fa)
- 진우: 밖에서 보면 검어서 반대편이 안 보이고, 안에서는 짧은 손전등 빛만 보여야 한다(공포게임처럼).
- `AVillaCorridorHazards::BuildDarkness`(각 화면에서 로컬로 만듦):
  - 복도 크기 큐브에 `/Game/Villa/Materials/M_VillaDarkness`(`configure_villa_darkness_material.py`)를 씌운다. 시선이 큐브 안을 지난 거리로 까매진다(`BlackoutClearDistance` 120, `BlackoutDarkDistance` 450).
  - 양 끝에서 3m 안쪽(`BlackoutBounceStopDepth`)에 숨은 검은 판을 둔다. 반사광(Lumen)만 막고 그림자는 안 만든다. 처음에는 입구에서 그림자로 막았는데 바닥·벽에 줄이 생겨 진우가 고치라고 했다. 옆 등의 직접 빛은 약 2.7m에서 저절로 사라진다.
  - 정전 복도의 구멍(FloorTrap·CollapsedFloor) 아래에는 검은 상자(충돌 없음)를 단다. 없으면 바깥 회색 배경이 비친다. 불 켜진 복도의 구멍은 그대로다.
- 거리 4.5m/6.5m는 진우가 나중에 정한다. **`BlackoutDarkDistance`는 가장 짧은 복도(600)보다 짧아야 한다.** 650으로 찍으니 6m 복도 반대편 등불이 밖에서 보였다.
- 시험: `-WPDarkClear=`, `-WPDarkFar=`, `-WPDarkCurtain=`, `-WPFlashlight=`, `-WPVillaDeadOnly`, `-WPVillaDeadHole`(구멍 넣기, 시드 777에서 확인). **게임 렌더 두 개를 동시에 돌리면 메모리 부족으로 꺼진다. 하나씩 돌린다.**
- 시드를 고정해도 빌라 모양이 실행마다 달라질 때가 있다(주문 수가 달라서로 보임, 확인 안 함).
- 남은 것: PIE(덫·구멍과 겹칠 때 피할 만한지, 멀티에서 남의 손전등).
- 일지 `Docs/DevLog/2026-12-22_villa-lighting.md`.

## 빌라 조명 구조 개편 (2026-12-22, Claude, 진우 요청으로 Claude가 빌드, 자동 촬영 완료, PIE 미확인, 커밋 d9538fa)
- 11-16에 정해 둔 개편이다(아래 "PIE 피드백 반영 2차"). 맵 조명(동네·빌라·창고)은 11-25에 이미 적용돼 있었다. 688줄의 "남은 것: 실제 맵 조명 적용"은 지난 기록이다.
- 발견: 빌라 메시가 그림자를 안 만들었다(`SetCastShadow(false)`). 그래서 11-16의 "정전 옆 등 그림자 켜기"는 효과가 없었고, 정전은 노출 -1.5 후처리로만 어두웠다.
- 고침(`AVillaModule`):
  - 등과 벽·바닥·천장·계단에 그림자를 켰다(`bCeilingLightShadows`).
  - 600cm마다 등을 하나 둔다(`CeilingLightSpacing`, 최대 `MaxCeilingLights` 6, 게임 중에만 `ExtraCeilingLights`).
  - 반경은 칸 안쪽이다(`CeilingLightRadiusScale` 1.15). 40m 밖의 등은 끈다(`CeilingLightMaxDrawDistance`).
  - 정전(`AVillaCorridorHazards`)은 `GetCeilingLights()`를 모두 끄기만 한다.
- 시험: `-WPVillaLightsOld`(옛 조명), `-WPVillaSeed=`(+`-WPNeighborhoodSeed=`, 동네가 빌라에 영향), `-WPVillaBlackout`, `-WPVillaLightScale=`, `-WPVillaLightRadius=`, `-WPVillaLightShot`. 실행은 `scratch/villa_light/run.ps1`.
- 결과(시드 4242, 37모듈, 등 35→73개 모두 그림자):
  - 정전 복도 벽 밝기는 19.8→20.2로 후처리 없이도 같다.
  - 홀은 40→80으로 다른 곳만큼 밝아졌다.
  - GPU는 늘지 않았다(평균 33.9→27.4ms, 오프스크린이라 흔들림 큼).
- 남은 것: PIE(돌아다닐 때 프레임·그림자), 비교가 끝나면 옛 조명 코드 삭제, `L_Villa`에는 노출 고정 박스가 없음.
- 일지 `Docs/DevLog/2026-12-22_villa-lighting.md`.

## 캐릭터별 1인칭 카메라 높이 (2026-12-21, Claude, 진우 요청으로 Claude가 빌드, 자동 테스트 완료, PIE 미확인, 커밋 d9538fa)
- 눈 높이(Blender, `Eye_Dark` 가운데, 발에서): A 141.2, B 130.6, C 128.5, D 136.7cm. A의 카메라는 154cm(캡슐 +64)로 눈보다 13cm 위다. 다른 캐릭터도 같은 13cm 위로 맞췄다. 카메라는 B 143, C 141, D 149cm가 됐다.
- `UCourierLookDefinition::CameraHeightOffset`(B −10.6, C −12.7, D −4.5, `configure_courier_look_camera.py` SUCCESS)을 추가했다. `ApplyCourierLook`가 카메라 상대 위치와 `BaseEyeHeight`를 옮긴다. 시험 인자는 `-WPCameraHeight=`, 조사 스크립트는 `audit_courier_camera.py`다.
- 든 상자도 카메라를 따라 내려가서 들기가 좋아졌다. 3인칭 걷기 손 거리는 B 12.7→10.2, C 18.8→14.4, D 24.3→20.4cm이고, 팔 늘어남 최대는 1.30 이하 그대로다.
- 빌드: Git Bash 백그라운드에서 Build.bat이 `git status` 단계에서 두 번 멈췄다(exit 127). PowerShell로 돌리니 됐다.
- 남은 것: 카메라 앞뒤 위치는 A 그대로(캡슐 가운데)다. 직접 플레이 확인 전이다.
- 일지 `Docs/DevLog/2026-12-21_courier-camera-height.md`.

## 라운드 결과 영수증 + 캐릭터 바꾸기 치트 (2026-12-21, Claude, 진우 요청으로 Claude가 빌드 2회, 자동 테스트 완료, PIE 미확인, 커밋 d9538fa)
- 영수증(진우: 성공/실패와 평점 오르내림, 미배달 개수 또는 "미배달 없음"):
  - 판정 줄을 30pt로 키웠고 실패는 빨강(`UDeliveryPaperHUDWidget::ReceiptVerdict`).
  - 평점 줄은 `팀 평점 A → B (±C)`다. 실패면 "1.0 이하 실패"를 붙인다.
  - 미배달 줄은 "미배달 없음" / "미배달 N개 (필수 M개)" / "(모두 선택)" 중 하나다.
  - 새 필드 `AWeirdPackageGameState::LastRoundRatingChange`(복제, `CommitRoundRating`에서 기록). 글은 `UDeliveryHUDViewModel::RefreshRoundResultText`가 만든다.
  - 확인: `scratch/result_shot.ps1`(2인 자동 테스트, 클라이언트 촬영)로 성공 "3.0 → 5.8 (+2.8), 미배달 없음", `cheat_shot.ps1`로 실패 "2.5 → -7.5 (-10.0), 미배달 5개 (필수 5개)"를 봤다.
- 캐릭터 바꾸기: 창고 입구 옷장(12-15)은 창고에만 있다. 그래서 어느 맵에서나 되는 `WPLook [A~D|0~3]`(비우면 다음)를 만들었다. 옷장과 같은 `SetCourierLook`을 쓴다. 들고 있던 상자는 내려놓고, 넘어져 있으면 안 된다. `-WPCheatShot` 멀티(클라이언트 입력)에서 B·D·C·A 순서로 바뀌는 것과 잘못된 값 거절을 확인했다. `Docs/치트.md`에도 추가했다.
- 평점 0 바닥(12-22, 진우 "0에서 멈추기", Claude 빌드): `CommitRoundRating`·`InitializeTeamRating`에서 `Max(0, …)`. `LastRoundRatingChange`는 실제 바뀐 양이다. 치트 테스트로 "2.5 → 0.0 (-2.5)", 도장 0.0을 확인했다.
- 일지 `Docs/DevLog/2026-12-21_round-result.md`.

## C 들기 손 거리 고침 + 캐릭터별 몸 앞면 (2026-12-21, Claude, 진우 요청으로 Claude가 빌드, 게임 확인 완료, 커밋 6e914d2)
- 원인: 상자가 몸에 박히지 않게 하는 몸 앞면 표(`BodyFrontProfile`)가 C++에 A1 것(배 40cm) 하나뿐이었다. 그래서 B·C·D도 상자를 A 배 앞까지 밀어 들었다. 게다가 C는 팔이 28cm(A 62)인데 상자를 A 높이에, 손잡이는 상자 옆면 가운데에 잡았다.
- 고침(C++): `UCourierLookDefinition`에 `CarryGripPullBack`(손잡이를 몸 쪽으로), `CarryHoldDrop`(상자 낮춤), `BodyFrontProfile`(비면 A 것). `ADeliveryPackage::GetHandGripWorldTransforms`에 `PullBack` 인자를 넣었다. 손 IK·손 닿는 거리·테스트 측정은 `AWeirdPackageCharacter::GetCarryGripWorldTransforms` 하나로 통일했다. 시험용 인자 `-WPCarryGripBack= -WPCarryHoldDrop= -WPCarryReach= -WPCarryPivot= -WPCarryA1Front`.
- 데이터: `Content/Python/data/courier_body_front.json`(Blender로 잰 A·B·C·D 몸 앞면, `scratch/carry/body_front.py`, `make_profiles.py`). `configure_courier_look_carry.py`가 B·C·D DA에 넣는다. C 값: 손 닿는 거리 34, 회전 중심 30, 당김 16, 낮춤 32(진우가 시안 2를 고름). SUCCESS. 이전 DA는 `E:\unreal\.wp-claude\backup\look_1221`.
- 확인(쇼케이스 4명, 3인칭 들고 걷기 손~손잡이): A 11→10, B 19→11, C 31→14, D 20→15cm. 1인칭 걷기: A 12, B 16, C 28, D 18.
- 팔 늘어남 측정(진우 "팔은 많이 늘어나는거야?"): 쇼케이스 결과에 `arm_stretch`(위팔+아래팔 길이 / 원래 길이)를 넣었고, 시험용 `-WPArmStretch=`(3인칭 상한)도 만들었다. 다시 빌드했다. 들고 걸을 때 실제 비율은 3인칭 A 1.05, B 1.17, C 1.38, D 1.47배, 1인칭 A 1.22, B 1.44, C 1.99, D 1.89배다. C 상한을 2.3에서 1.6으로 낮추면 실제 1.29배에 손 거리 17→18cm, 1.3이면 1.15배에 22cm, 1.0이면 26cm다. 3인칭은 상자가 아래팔을 가려서 거의 티가 안 난다.
- 3인칭 팔 늘림 1.3배 이하(진우: 1인칭은 플레이어가 모르니 괜찮고, 다른 플레이어가 보는 3인칭만 1.3배 이하로): `MaxArmStretch`를 C 2.3→1.6, D 1.9→1.4로 낮췄다(`configure_courier_look_carry.py`, SUCCESS). 1인칭 한도는 그대로다. 결과: C 실제 최대 1.30배, 걷기 손 거리 19cm. D 1.25배, 24cm. D를 1.6으로 하면 1.37배라 기준을 넘었다. 1.4는 옆에서 봐도 차이가 거의 없어서 진우가 골랐다.
- 남은 것: C 1인칭 28cm(1인칭 팔은 2배 늘어남), C 잡은 직후 서 있을 때 39cm.
- 일지 `Docs/DevLog/2026-12-21_courier-carry-hands.md`.

## 넘어질 때 바닥 잠김 고침 (2026-12-20, Claude, 진우 요청으로 Claude가 빌드, 게임 확인 완료, 커밋 e9b549d)
- 원인: 네 캐릭터 뼈대 맨 위 뼈(B·C·D `root`, A `A1_Rig`)에 100배 크기가 있다. 엔진 `PerformBlendPhysicsBones`가 그 크기로 두 번 나눠서, 래그돌 중 보이는 몸이 물리 몸체보다 골반 높이만큼 발 쪽으로 밀려 그려졌다(바닥 아래로 들어가 보임, 일어날 때도 그 자세에서 시작). 물리 몸체 자체는 바닥 위였다.
- 고침: 맨 위 뼈에 충돌 없는 작은 몸체(구 3cm, 1kg)를 골반에 완전 고정(`UCourierEditorTools::AddRagdollRootAnchor`, `configure_courier_ragdoll_root_anchor.py`). PA 4개 적용, 이전은 `E:\unreal\.wp-claude\backup\pa_1220`. PA 생성 스크립트 두 개도 끝에 붙인다.
- 확인: `-WPRagdollProbe`(골반 뼈·몸체 높이 기록) + 쇼케이스 4명. 뼈-몸체 차이 0.1~0.2cm(전 45~62cm), 누운 몸·일어나기 모두 바닥 위. 쇼케이스 카메라는 벽에 막히면 다른 쪽에서 찍는다.
- 메시가 몸체 밖으로 나오는 정도는 최대 3~4cm라 몸체 크기는 원인이 아니었다(`scratch/sink/body_fit.py`).
- 남은 것: 근본은 뼈대 크기 100(특히 A1은 애니 때문에 그대로 둠). 들기 손 거리 C 31cm(12-20 새 메시 이후, 별개).
- 일지 `Docs/DevLog/2026-12-20_ragdoll-sinking.md`.

## A·B·C 로우폴리 2차: fix본 D와 부위별로 같게 (2026-12-20, Claude, A·B·C·D 언리얼 반영, 커밋 안 함)
- 진우: "너 맘대로 하지말고 내가 보여준 FIX본처럼 해야지", "파츠별로 나눠서 보고 파츠별로 똑같이 만들어야지".
  - 그래서 아래 1차 결과(정점 합치기 삼각형)는 버렸다.
- C 시범: `scratch/courier_c/Courier_C_AnimSet_v11_fixstyle.blend`(14,117정점). 스크립트는 `scratch/lp_abc/build_lp2.py`와 `prim.py`.
- 부위별 방식(fix본 D와 같은 형태):
  - 조끼: 위경도 격자를 바깥 면에 덮고 두께.
  - 몸·머리·팔·밑창·신발 상판: 큐브 구 격자를 원본에 맞춤.
  - 다리: 열린 원통.
  - 눈: 큐브 구 4×4×4(fix본 D와 같음), 눈 자체의 축에 맞춤(`prim.fit_oriented`).
  - 모자 정수리: 한 겹 반구에 칼선 판.
  - 주머니·덮개·명찰: 원래 격자를 성기게 + 두께, 뒤는 열림.
  - 끈·챙·깃: 원래 격자를 성기게 + 두께.
  - 소매: 한 장짜리 면 QF + 두께.
  - 양말: 원래 그물.
- 부위별 비교 도구: `scratch/lp_abc/part_render.py`(부위만 떼어 렌더하고 정점 수·열림·조각 수를 출력). 비교 사진은 `scratch/lp_abc/parts/sheet1.png`, `sheet2.png`.
- 신발 윗면 극점(선이 한 점으로 모임)은 잘못이라는 진우 지적(fix본 D도 같음): C는 큐브 구 격자로 고쳤다. D는 `scratch/courier_d/Courier_D_AnimSet_v05.blend`(`lp_abc/d_shoes.py`, 한 짝 892정점, Smooth by Angle 뺌)로 고쳤다. **언리얼의 D는 아직 v04.**
- A·B도 같은 방식으로 만들었다(진우: "지금 아주 좋아. 그 뒤에 A랑 B도 같은 방식으로").
  - 결과 파일: `scratch/courier_a/Courier_A1_AnimSet_v05_fixstyle.blend` 13,125, `scratch/courier_b/Courier_B_AnimSet_v05_fixstyle.blend` 17,437.
  - 소매·소매 끝단은 A의 원래 그물을 쓴다(B는 A와 같은 메시, 같은 번호 정점 위치). 조끼는 A도 감싸기 방식이다.
  - 일지는 `Docs/DevLog/2026-12-20_courier-abc-fixstyle.md`.
- 눈 극점도 진우 지적("신발 윗 부분 말했던 그거처럼 그것도 고쳐야지"): A·B·C 눈을 UV 구에서 큐브 구로 바꿨다. D 눈은 원래 극점이 없어서 그대로 뒀다.
  - **최신 파일: A `courier_a/Courier_A1_AnimSet_v06_fixstyle.blend`, B `courier_b/Courier_B_AnimSet_v06_fixstyle.blend`, C `courier_c/Courier_C_AnimSet_v12_fixstyle.blend`, D `courier_d/Courier_D_AnimSet_v05.blend`.** 정점 수는 그대로다.
- **언리얼 반영 (진우 "언리얼에 넣어")**: B v06·C v12·D v05를 내보내고 가져왔다(B 17,437 / C 14,117 / D 12,134). looks·carry 스크립트도 다시 돌렸고 모두 SUCCESS다.
  - 백업: 이전 FBX는 `scratch/ue_export/_pre_1220`, 이전 언리얼 에셋(CourierB·C·D·Looks, git에 없음)은 `E:\unreal\.wp-claude\backup\content_1220`, 이전 쇼케이스는 `scratch/showcase/_pre_1220`.
  - 게임 쇼케이스: 걷기·달리기·들기는 정상이고 손 거리도 이전과 비슷하다. 던지기·넘어짐 구간은 카메라가 벽에 가려 검다(이전과 같음).
  - 넘어진 뒤 골반이 바닥 아래로 내려간다(B -25, C -14, D -22cm). C도 이번 실행에서 내려갔다.
- **A도 반영 (진우 "A도 해줘")**: 뼈대와 애니는 그대로 두고 메시만 바꿨다.
  - 대상: `CourierA1/V03/SK_Courier_A1`(13,125정점, 키 167.8cm), `V03/FP/SK_Courier_A1_FPArms`.
  - 스크립트: `run_courier_a1_lowpoly_import_editor.py`. 재질 슬롯과 `PA_Courier_A1`을 유지한다.
  - 내보내기는 `KEEP_RIG_NAME=1`로 한다(언리얼 A1 뼈대 맨 위에 `A1_Rig` 뼈가 있어서). 출력은 `scratch/ue_export/A`.
  - 백업: `backup/content_1220/CourierA1_V03`.
  - 쇼케이스는 모두 정상이고, 손 거리도 이전과 같다.
  - 조사용 읽기 스크립트 `audit_courier_a1_refpose.py`도 추가했다.
- 남은 것: 커밋은 진우가 "올려줘"라고 할 때. 새 파일은 `run_courier_a1_lowpoly_import_editor.py`와 `audit_courier_a1_refpose.py`. 바뀐 에셋은 CourierA1 V03 메시 2개, CourierB·C·D·Looks 폴더(아직 git에 없음), `BP_DeliveryCharacter`, `DeliveryTestMap`(looks 스크립트).

## A·B·C 로우폴리 (2026-12-20, Claude, Blender까지만, 커밋 안 함) — 1차, 진우가 반려함
- 진우 지시: "면으로 하는걸로 하고 해줘". D처럼 면 색 방식이고, 단추와 리벳은 뺐다. 일지는 `Docs/DevLog/2026-12-20_courier-abc-lowpoly.md`.
- 결과 파일과 정점 수:
  - `scratch/courier_a/Courier_A1_AnimSet_v04_lp.blend` 17,020
  - `scratch/courier_b/Courier_B_AnimSet_v04_lp.blend` 16,835
  - `scratch/courier_c/Courier_C_AnimSet_v10_lp.blend` 16,798
  - 원본은 각각 19만, 66만, 35만이다. 가중치는 넣었고, 옛 메시는 숨긴 컬렉션 `OLD_HighPoly`에 있다.
- 스크립트: `scratch/lp_abc/build_lp.py`(부위별 QuadriFlow / 정점 합치기 / 모자는 A의 원래 그물 / 다리는 그대로, 원본 노멀 옮김), `render.py`.
- 다음 단계(진우 확인 후 언리얼):
  - B·C: `export_courier_fbx.py` → `run_courier_bcd_import_editor.py`(COURIERS=B,C) → `configure_courier_looks.py`와 `configure_courier_look_carry.py`.
  - A: 게임 기본 캐릭터(A1)라 가져오는 경로가 다르다. 기존 A1 스켈레톤과 애니에 메시만 바꿔야 한다. 따로 확인한다.
- 정리할 것: 실수로 생긴 빈 폴더 `C:\r`(렌더 경로를 상대 경로로 줬음). 안전 검사 때문에 지우지 못했다. 진우가 지우면 된다.

## D 면 색 vs UV 성능 측정 (2026-12-19, Claude, 커밋 안 함)
- 진우 방향: 예전 원본은 잊고 fix본 기준. 찰흙 느낌. UV를 쓰더라도 디테일은 지금 상태에서 새로 고른다. A·B·C도 같은 방식으로 맞출 예정이고, 방식은 이 측정 결과를 보고 정한다.
- 테스트 장소: `/Game/Perf/`(테스트 전용). 맵은 `L_Perf_{face,uv}_{4,20,100}`과 `L_Perf_base_0`이다.
  - UV 메시 `SK_Courier_D_UV`, 재질 `M_Perf_D_Atlas`.
  - 설정은 `Content/Python/run_perf_courier_setup_editor.py`. 측정은 `scratch/perf/run_perf.ps1`과 `summarize.py`.
- 결과: 4명은 차이 없음(0.1ms 이내). 100명은 프레임 10.1 대 7.3ms, 그리기 호출 1,985 대 484. 원인은 재질 6개 대 1개(렌더 스레드)이고, GPU는 거의 같다. 일지는 `Docs/DevLog/2026-12-19_courier-d-perf.md`.
- 겪은 것:
  - `-csvCaptureFrames` 인자는 게임을 바로 종료시킨다(코드 3). 콘솔 명령 `csvprofile frames=N`을 쓴다.
  - CSV 파일은 기록 중에도 존재한다. 로그의 "Capture Ended"를 기다린 뒤 복사한다.
  - 면 메시는 피직스 에셋이 있어서, 충돌을 켠 채로 재면 게임 스레드가 불공정하게 높게 나온다.
- **진우 결정 (2026-12-19): 면 색으로 간다.** A·B·C도 D처럼 fix 방식 로우폴리 + 면 색으로 맞출 예정이다.
- 진우가 이 측정을 한 이유는 풀(잔디)이 아직 무거워서, 줄일 수 있는 건 다 줄이려는 것이었다. 풀은 나중에 전체적으로 손본다. 그때 `scratch/perf/run_perf.ps1` 측정 방식을 재활용할 수 있다.

## D 면 색 vs UV 비교 (2026-12-19, Claude, 비교만)
- `scratch/courier_d/Courier_D_AnimSet_v04_uv.blend`(`dfix/build_d_uv.py`): 2048 아틀라스에 색·노멀(고폴리에서)·염색 마스크를 구웠다. 문서는 `Docs/DevLog/2026-12-19_courier-d-uv-vs-face.md`.
- UV 색만 쓰면 면 색과 같아 보인다. 노멀맵을 넣으면 주름·주머니 디테일이 돌아오는데, 빼기로 한 조끼 주름도 같이 돌아오고 굽기 얼룩이 조금 있다.
- 수치: GPU 정점 15,150 대 16,993, 재질 6 대 1, 텍스처 0 대 약 11MB.
- 추천은 면 색 유지다. 진우 결정 대기.
- 바닥 잠김은 진우가 직접 확인한다. 확인할 때 같이 말하기로 했다(메모리 `remind-ragdoll-sinking`).

## D 로우폴리 v01 (2026-12-19, Claude, 리깅 전)
- `scratch/courier_d/Courier_D_LowPoly_v01.blend`(보이는 정점 13,201)를 `scratch/dfix/build_lowpoly.py`로 만들었다. fix 파일을 바탕으로 했고, fix 파일 자체는 그대로다. 일지는 `Docs/DevLog/2026-12-19_courier-d-lowpoly.md`.
- 색은 면마다 재질 슬롯으로 칠했다(진우와 정함: UV 대신). 슬롯은 원본의 가장 가까운 면에서 가져왔다.
- 모자는 fix 것을 쓰고, 앞 크림 판은 칼선 3개로 경계를 곧게 했다.
- 신발 상판은 원본 기본 그물을 표면에 붙여 2,820이 됐다. 오른쪽 커프스 겹침은 숨겼다.
- 파츠 이름은 `D_LP_*`이고 변환값을 적용했다. 숨긴 원본 파츠는 가중치를 옮길 원본이라 남겨 두었다.
- 2차 수정:
  - 신발 상판에서 `Smooth by Angle`을 뺐다. 바닥 쪽으로 말린 곳이 딱딱한 선으로 보였기 때문이다.
  - 모자 흰 판이 뒤 끝까지 이어지게 했다(진우).
- **리깅·게임 완료:**
  - `scratch/courier_d/Courier_D_AnimSet_v04.blend`(`build_d_v04.py`): v03 뼈대와 애니에 로우폴리 16개를 넣었다. 가중치는 원본 표면에서 위치 비율대로 옮겼다(최대 4뼈). 옛 파츠는 `OLD_HighPoly`로 뺐다.
  - D 원본 블렌드는 이제 v04다. 다시 내보낼 때 이 파일을 쓴다.
  - 언리얼 D를 다시 가져왔다(13,170 정점, FBX 1MB, 키 170.8cm). DA와 들기 값도 다시 넣었다.
  - 쇼케이스에서 걷기·들기·던지기·넘어지기가 정상이다. 이전 D FBX는 `ue_export/_lite_1219/D`에 있다.
  - 남은 것: 일어날 때 바닥 잠김(기존). A·B·C도 같은 방식으로 할지는 진우가 정한다.

## D 경량화본 비교 (2026-12-19, Claude, 조사만)
- 진우가 외부에 맡긴 `E:\ETC\Courier_D_AnimSet_v03_fix.blend`를 원본(30.2만)·내 게임용(9.7만)과 비교했다. 문서는 `Docs/DevLog/2026-12-19_courier-d-fix-compare.md`, 도구는 `scratch/dfix/`.
- fix는 손으로 다시 짠 로우폴리다(보이는 메시 1.7만, 새 파츠 9,752). 그물이 깔끔하고 모양 오차는 대부분 1cm 아래다.
- 게임에 바로 쓸 수는 없다:
  - 뼈대가 지워졌고 새 파츠에는 가중치와 재질이 없다.
  - UV는 기본 큐브 UV가 늘어난 것이라 쓸 수 없다.
  - 변환값이 적용되지 않았고, 이름은 기본 이름(`Cube.00x`)이다.
  - 신발 상판은 원본을 적용한 메시라 아직 무겁고, 오른쪽 커프스가 두 겹이다.
  - 모자가 2.7cm 올라갔고 챙이 평판이 됐다. 단추와 리벳은 삭제됐다.

## B·C·D 게임 연결 (2026-12-15, Claude, 빌드·게임 확인 완료, 커밋 안 함)
진우: 창고에서 직접 고르기, 1인칭 팔은 캐릭터마다. 빌드는 "너가 해줘"라고 해서 Claude가 했다.
- C++:
  - 새 `Player/CourierLookDefinition.h`(`UCourierLookDefinition`: 메시, 1인칭 팔, 어깨 위치, 클립, 걷기·달리기 클립 속도).
  - `FCourierUpgradeState::CourierLook`(복제·맵 이동 유지, `ResetRun`에도 남음).
  - `AWeirdPackageCharacter::CourierLooks`/`ApplyCourierLook`/`GetCourierLook`: 메시를 바꾸면 애니 인스턴스가 새로 시작하고, `UCourierAnimInstance::ApplyLookClips`가 그 캐릭터 클립을 읽는다(같은 뼈대일 때만).
  - `UCourierStatsComponent::SetCourierLook`(서버). 새 `Gameplay/Shop/CourierWardrobe.h/.cpp`([E] 누를 때마다 A1→B→C→D 순서로 바뀜).
  - 자동 테스트 `-WPLookShot`(단독 실행: 네 캐릭터를 차례로 입고 파랗게 염색, 정면과 1인칭 촬영, `scratch/fpshots/look_N_*`).
- 에셋 (완료):
  - 물리 에셋 `Courier<X>/PA_Courier_<X>`(`configure_courier_bcd_physics.py`, 몸체 18~20개).
  - 1인칭 팔 `Courier<X>/FP/SK_Courier_<X>_FPArms`(`scratch/ue_export/export_courier_fparms.py` → `run_courier_bcd_fparms_editor.py`).
  - 둘 다 `run_courier_bcd_import_editor.py`가 가져온 뒤 자동으로 다시 만든다.
- 빌드 뒤 `configure_courier_looks.py`(SUCCESS)로 다음을 만들었다:
  - `CourierLooks/DA_CourierLook_<X>` 4개와 `BP_DeliveryCharacter.CourierLooks`
  - 창고 입구 벽(-1470, -640)의 옷장 `CW_Wardrobe`와 안내판 `CW_Sign`(`WH_*`가 아니라서 창고 재구성 스크립트가 지우지 않는다)
- `-game -WPLookShot`으로 확인했다. 네 캐릭터 모두 메시·애니·1인칭 팔·물리 에셋이 바뀌고 염색도 다시 입혀졌다. 일지는 `Docs/DevLog/2026-12-15_couriers-in-game.md`.
- 게임 테스트(`Docs/DevLog/2026-12-15_couriers-test.md`, Claude가 빌드 2회 더 함): 호스트+클라이언트 쇼케이스로 A1·B·C·D가 걷기·달리기·들기·던지기·넘어지기·일어나기를 끝까지 했다. 복제도 확인했다.
  - 들기: 팔이 짧아(어깨~손목 B 45, C 28, D 35cm, A1 62cm) 손이 손잡이에서 25~45cm 떨어져 있었다.
    - 데이터 에셋에 `CarryReach`/`CarryReachPivotForward`/`MaxArmStretch`/`FirstPersonArmStretch`를 추가하고, 늘어나는 한도를 B 1.5/2.4, C 2.3/3.0, D 1.9/2.8배로 정했다(`configure_courier_look_carry.py`).
    - 3인칭 거리는 15/23/19cm가 됐다(A1 9). 1인칭 B는 들 때 손이 화면에 거의 안 보인다.
  - 래그돌: B 머리 캡슐 반지름을 1.25배로 넓혔다(`configure_courier_bcd_physics.py` `HEAD_WIDEN`).
    - **남은 문제**: B·D가 일어나는 순간 바닥 아래로 잠긴다. 누워 있는 동안은 바닥 위다.
    - 의심: `EndCourierRagdoll`의 스냅샷 + `RecoverBlend`(로컬 공간 섞기). A1에만 루트와 골반 사이에 `a1_rig` 뼈가 있다.
  - 도구: `-WPCourierLook=N`, 쇼케이스 끝의 던지기·넘어뜨리기, `scratch/run_look_tests.ps1`, `scratch/pick_sheet.ps1`. ffmpeg는 `E:\unreal\.wp-claude\tools\ffmpeg\...\bin\ffmpeg.exe`에 있다.
- 잰 값: 걷기/달리기 발 속도 B 127/308, C 105/259, D 120/295 cm/s(클립당 한 걸음). 클립 속도는 A1처럼 1.75배/1.5배로 정했다. 어깨(언리얼 메시 공간)는 B (0,16.1,97.9), C (-1.7,28.8,95), D (2.1,36,106)이고 A1은 (0,32,119.5)다.
- 아직 안 맞춘 것: 카메라 높이, 들기 거리, 손 IK 값 등 A1 기준 수치(캐릭터마다 다를 수 있음). → 들기는 12-21, 카메라 높이도 12-21에 맞춤.

## B·C·D 유니폼 염색 재질 (2026-12-15, Claude, 커밋 안 함)
- B·C·D 슬롯이 이제 A1 재질(`CourierA1/V03/<슬롯>`, 색은 `Param`)을 쓴다. 몸만 `Courier<X>/MI_<X>_BodyColor`(부모 A1 몸 재질, 원래 몸 색)다. 매점 염색(`ApplyShopLook`, 슬롯 `CUSTOM_UniformColor`에 `Param`)이 네 캐릭터 모두 먹는 것을 에디터에서 확인했다. 일지는 `Docs/DevLog/2026-12-15_courier-uniform-dye.md`.
- `Content/Python/configure_courier_bcd_materials.py`가 한다. `run_courier_bcd_import_editor.py`가 가져온 뒤 자동으로 부르니, 다시 가져와도 유지된다. 색이 원래와 같은지 다시 읽어 확인하고, 틀리면 저장하지 않는다.
- 주의(UE Python): 재질에 없는 파라미터를 `get_material_instance_vector_parameter_value`로 물으면 오류 없이 검정을 준다. `get_vector_parameter_names`로 먼저 확인할 것.
- 조사용(읽기 전용) `audit_courier_uniform.py`, `audit_courier_uniform_a1.py`. 커맨드릿이 DONE 뒤에 안 끝나면 직접 멈춘다.
- 게임 안 확인은 아직이다(플레이어가 A1 고정). 남은 B·C·D 일: 게임 연결, 물리 에셋, 1인칭 팔.

## B·C·D 점검 + 발표 자료 (2026-12-10, Claude, 커밋 안 함)
- 발표용 기능 정리: `Docs/발표_기능정리.md` (기능별 요점 + 코드 위치 `파일:줄 함수`). 줄 번호는 12-10 기준.
- B·C·D 점검(`Content/Python/audit_couriers.py`, 로그 `Saved/Logs/AuditCouriers.log`. 커맨드릿이 끝나고도 종료 안 해서 직접 멈춤):
  - 뼈 이름은 A1과 같다(`a1_rig`만 없음, 코드에서 안 씀). 애니 28개씩, 게임이 쓰는 동작은 다 있다.
  - 정점 B 66만, C 35만, D 30만. 재질은 FBX 기본이라 유니폼 색 `Param`이 없다. 물리 에셋과 1인칭 팔이 없다. 메시·애니 경로가 A1로 고정(`CourierAnimInstance.cpp:494~512`, `WeirdPackageCharacter.cpp:74`).
- "팔 올리면 옷 찢어짐"은 **미리보기 조명 탓**이었다(`Docs/DevLog/2026-12-10_courier-vest-check.md`). 내민 팔의 그림자가 아래가 검은 하늘 때문에 새까맣게 나왔다. 무조명·창고 맵에서는 멀쩡하다. 고친 것 없음.
  - 확인 도구 `scratch/vest_fix/ue_check.py`(A1 같이 세우기, 무조명, `UEC_CMDS`, `UEC_MAP`), `render_pose.py`(Blender, `RP_CULL=1`).
- **정점 줄이기 완료**(`Docs/DevLog/2026-12-10_courier-lite.md`). B 66만→9.4만, C 35만→12만, D 30만→9.7만. `SK_Courier_B.uasset` 150MB→22MB(전에는 GitHub 100MB 한도를 넘었다).
  - `scratch/ue_export/export_courier_fbx.py`가 이제 `courier_lite.py`를 불러 메시를 줄인 뒤 내보낸다. 기본값은 `LITE_BUDGET=4000`이고 0이면 원본 그대로 내보낸다. 서브디비전 단계를 낮추고, Un-Subdivide와 Collapse를 쓴다. 1만 이하 부품은 그대로 둔다. 가중치는 유지된다. 메시를 내보낸 뒤에는 모디파이어를 끈다(안 끄면 애니 굽기가 끝나지 않음).
  - 다시 가져와서 SUCCESS가 나왔다. 원본 FBX는 `scratch/ue_export/_full_1210/`에 있다. 남은 흠은 C가 팔을 접을 때 어깨 안쪽의 작은 주름이다(게임 거리에서는 안 보임).
  - 주의: 이 캐릭터들은 블렌더에서 앞이 +X, 좌우가 Y다.

## 캐릭터 B·C·D 언리얼 가져오기 (2026-12-10, Claude, 커밋 안 함)
- 블렌더 원본: `E:/unreal/.wp-claude/scratch/courier_b|c|d/` (B 애니 v03, C 애니 v09, D 모델 v47·애니 v03). 과정은 `Docs/DevLog/2026-12-06_courier-c.md`, `2026-12-09_courier-b-check.md`, `2026-12-09_courier-d.md`, `2026-12-10_couriers-unreal.md`.
- 내보내기 `scratch/ue_export/export_courier_fbx.py` → `run_courier_bcd_import_editor.py`(에디터 실행, `COURIERS=B,C,D`로 골라 다시 가져오기) → `/Game/Character/Courier<X>/SK_Courier_<X>` + `Anims/AN_<X>_<클립>` 28개씩.
- 모두 A1과 같은 뼈 이름 21개, 기본 자세 T 포즈, 앞 +X, 키 168cm. 캐릭터마다 자기 뼈대.
- 확인용 렌더 `run_courier_bcd_preview_editor.py`(-ExecCmds="py ..."). 주의: 시뮬레이트 중 `load_asset`은 None을 준다(미리 불러둘 것). 캡처한 프레임에 바로 저장하면 이전 그림이 나온다(몇 프레임 기다릴 것). `run_courier_preview_editor.py`(A1)에도 같은 문제가 있다.
- 남은 것: 게임 연결(플레이어는 아직 A1, `UCourierAnimInstance`가 A1 클립 사용), 물리 에셋, D 겨드랑이 어두운 곳 확인. (면 수 줄이기 12-10, 유니폼 염색 재질 12-15 완료)

## 트럭 ↔ 배달 루프 연결 (2026-11-04 시작, ③-6까지 2026-11-10에 끝남. 전체 흐름 PIE 확인은 진우)

사용자 그림: 차고지(창고)에서 트럭 선반에 택배를 싣고 출발 → **배송 맵**(시드 생성 동네: 빌라 1 + 주택 여러 채)에서 트럭과 함께 시작 → 트럭 몰고 다니며 배달 → 트럭 시작 지점 = 차고지 복귀 지점 = 종료 존 + 복귀 투표.
- 빌라: 같은 맵 안에 외부/내부(크기 다름)를 두고 지금처럼 입구 포털로 연결.
- 주택: 현관 앞 배달 존. 앞마당에 정원 미로, 경비견 등 방해 요소를 시드로.
- 단계: ① 차고지 출발을 트럭 슬롯 기준으로(`TruckCargoZone` 대체) ② 배송 맵에 트럭 + 슬롯 복원 ③ 배송 맵 생성기 ④ 종료 존/투표를 시작 지점에. **①②를 이번에 함.**

### ①② 한 것 (**빌드 대기**, PIE 미확인, 커밋 안 함)
- 맵 정리 (`fix_replace_truck_cargo_zone.py`, 에디터 실행): DeliveryTestMap·TestMap의 `BP_TruckCargoZone` 액터 제거, DeliveryTestMap에 트럭 배치 (-370, -1660, 0) yaw 0 (예전 존 자리 바닥, 위치는 사용자가 조정 필요할 수 있음), `BP_TruckCargoZone` 에셋 삭제.
- `TruckCargoZone.h/.cpp` 삭제.
- `ADeliveryTruck`: `LoadedPackageCount`/`LoadedRequiredPackageCount`(리플리케이트) + `OnCargoLoadChanged`, `AreRequiredPackagesLoaded`, `TryBeginDelivery`, `BuildLoadedPackageSnapshots`(슬롯 번호 포함). 슬롯에 넣고 뺄 때 PreDispatch 단계에서만 `SetLoadedForDispatch` + 매니페스트 갱신.
- `FDispatchPackageSnapshot::CargoSlotIndex` 추가. `RelativeToTruck`은 이제 트럭 액터 기준(슬롯 복원 실패 시 대비).
- `DeliveryDispatchTerminal`: `CargoZone` → `CargoTruck`(비우면 레벨의 첫 트럭 자동 사용).
- GameMode: `BeginDispatchFromCargo` → `BeginDispatchFromTruck`. 배송 맵 복원 시 `FindOrSpawnDeliveryTruck`(맵에 트럭이 있으면 앵커로 옮기고, 없으면 `DeliveryTruckClass`=BP_DeliveryTruck을 앵커에 생성) → 택배를 생성해 원래 슬롯에 `StorePackageInCargoSlot`.
- CLAUDE.md 게임 루프 설명 갱신.

- 사용자 빌드 완료. 점검(에디터 스크립트): GameMode `DeliveryTruckClass` = BP_DeliveryTruck, DeliveryMap = L_Villa, WarehouseMap = DeliveryTestMap 확인.
- `fix_truck_dispatch_placement.py`: L_Villa 도착 앵커 z 120 → -30(바닥, 예전 존 중심 높이였음). DeliveryTestMap 출발 터미널이 트럭 차체 안(-661,-1658)에 있어서 운전석 쪽 뒷바퀴 옆 (-660, -1900, 6)으로 이동. 두 맵 모두 트럭+펼친 경사로 영역에 걸리는 물체 없음(박스 겹침 검사).

- 사용자 PIE 확인 (2026-11-05): 창고 → 출발 → 빌라 도착, 트럭/슬롯 복원 모두 정상.
- 수정 (**빌드 대기**): 상자를 든 채 빌라 입구를 못 쓰던 문제. 원인은 캐릭터가 들고 있을 때 상호작용 대상을 아예 안 찾고 E = 내려놓기였던 것(포탈 자체는 `TeleportWithHeldPackage`로 들고 이동 지원). `IInteractable::CanInteractWhileCarrying`(기본 false) 추가, `AVillaEntrancePortal`만 true. 들고 있을 땐 이 값이 true인 대상만 포커스(시선 트레이스에서 든 상자 제외), E 우선순위: 선반 슬롯 > 들고 쓸 수 있는 대상 > 내려놓기. 서버 `ServerInteractWithActor`도 같은 조건 검사.
- 실제 배송 맵이 생기면: `BP_DeliveryGameMode`의 `DeliveryMap`만 바꾸고, 새 맵에 `DeliveryTruckArrivalAnchor`(바닥 높이, 트럭+경사로 공간)와 종료 존을 두면 된다.

- ①② 사용자 PIE 확인 완료, 커밋 `bd45e48` 푸시 (2026-11-05).

### 빌라 절차적 생성 점검 (2026-11-05, 코드 읽기 + 에디터에서 시드 1~100 생성)
- 결과: **100/100 성공**, 모듈 28~40개(평균 32), 층 2~3, 배달 존 23~27개(실주소 6 + 가짜 호수). 내부는 x=200000에 생성되고 범위 약 232m × 279m, 높이 ~12.5m. 맵의 다른 물체와 겹침 없음.
- 정의값(DA_VillaGeneration_Default): 모듈 28~40, 메인 경로 12~18, 층 2~3, 이상 모듈 1~3, 재시도 30, 반경 18000. 입구 모듈 1종(Lobby), 확장 10, 계단 3, 이상 2, 주소 6.
- 발견한 점 (치명적 버그 없음):
  1. 시드가 라운드와 무관 (`bUseRandomSeed` → `FMath::Rand()`). 같은 라운드 재현 불가, 동네 생성기와 시드 공유 안 됨.
  2. 생성 실패 시 대체 수단 없음 (빌라가 통째로 비고 배달 불가). 테스트에선 0회.
  3. 메인 경로에서 고른 연결부 하나에 배치 실패하면 같은 모듈의 다른 출구를 시도하지 않고 시도 전체를 버림 (재시도 낭비, 성공률엔 지금 문제없음).
  4. 내부 입구 포탈과 외부 포탈이 맵에 손으로 배치·연결됨 (내부 포탈 = 생성기 원점). 입구 모듈이 1종이라 지금은 맞지만, 동네 생성기에서는 생성기가 포탈 쌍을 직접 만들어야 함.
  5. 겹침 검사가 회전된 박스의 AABB라 45° 같은 비직각 모듈이 있으면 실제보다 크게 잡힘 (안전 쪽 오차).
  6. 층 번호를 Z/층높이 반올림으로 계산 → 반층 높이 모듈이 있으면 호수 층이 어긋날 수 있음.
  7. 규모: 빌라 하나가 축구장 여러 개 크기. 동네에 주택들과 함께 넣으면 배달 시간 배분 고려 필요(디자인 판단).

### ③ 동네 생성기 — 설계 확정 (2026-11-05)
- 라운드가 진행될수록 동네와 빌라가 커지고 이상한 것이 많아진다(상한 있음). 주택은 초반 1~2채에서 늘어남. 모든 주택/호수가 배달지는 아님. 빌라는 1채 고정.
- 도로: 큰 길 + 골목 끝 집 + T자/꺾임/교차로 등 섞어서. 골목은 좁아서 트럭 못 들어감.
- 앞마당: 입구를 작게 하거나 투명벽으로 트럭 차단, 현관 앞 배달 존.
- 방해 요소 8종: 경비견, 국지성 폭우(종이·전자기기 불리 → 상자 재질 속성 필요), 자동 대문 오류, 인체감지등, 정원 장식물(안 볼 때 움직임), 미로, 가짜 택배함(넣으면 먹힘), 바뀌는 문패. (스프링클러·도로 방해는 제외)
- 주문은 지금처럼 라운드 정의에서, 주소를 빌라 호수와 주택 번지에 섞어 배정. 건물은 블록아웃으로 시작, 메시는 나중에 교체.
- 순서: 1 난이도 표 + 라운드 시드 → 2 도로 격자 생성기 + 시작 지점 → 3 주택 필지 → 4 빌라 필지(포탈 자동 생성) → 5 방해 요소 → 6 `L_Neighborhood` + GameMode 교체.

### ③-1 난이도 표 + 라운드 시드 (**빌드 대기**)
- `Core/Data/DeliveryWorldBand.h`: `EYardHazardType`(8종), `FYardHazardWeight`, `FDeliveryWorldBand`(주택 수, 도로 칸 수, 골목 확률, 빌라 모듈/층/이상 모듈, 방해 요소 총수·집당 최대·가중치).
- `UDeliveryRoundDefinition::WorldBands` + `FindWorldBand(round)` (구간 밖이면 MinimumRoundNumber가 가장 큰 구간 = 상한).
- `UWeirdPackageGameInstance::GetOrCreateRoundWorldSeed()`: 라운드당 시드, 맵 이동해도 유지, `AdvanceDeliveryRoundNumber`에서 초기화.
- `AVillaLayoutGenerator`: 시드 = HashCombine(라운드 시드, 빌라 salt). 생성은 `ActiveDefinition`(라운드 구간을 적용한 복사본) → 실패 시 원래 정의 → `FallbackSeedCount`(3)개 다른 시드. (빌라 점검 1·2번 해결)
- 빌드 후 실행: `configure_delivery_world_bands.py`(커맨드릿) → DA_Round_Test에 기본 구간 3개(R1-2 / R3-5 / R6+). **완료 (2026-11-05, 사용자 빌드 후).**
- 라운드 시드는 고정 시드가 아니다: 라운드마다 무작위로 만들어 그 라운드 동안(창고→배송 맵) 유지하고, 창고 복귀 시 라운드 번호가 넘어가면서 새로 만든다.
- 남은 확인: PIE 1라운드에서 빌라가 작게(모듈 12~16, 1~2층) 나오는지. 로그 `Villa generation succeeded: ... Modules=`. → 사용자 확인: 작게 나옴.

### 빌라 호수 정리 (**빌드 대기**, 2026-11-05)
- 문제: 모듈 11종이 `bCanHostDelivery`라 교차로·코너·이상 모듈까지 모든 모듈에 호수가 붙었다(주문 6 + 나머지 전부 가짜, 1라운드 11개 / 큰 빌라 23~27개). 위치도 모듈 중앙 한쪽 벽 근처 바닥이라 문과 무관했다.
- 수정:
  - `AVillaModule::DoorSlots`(벽 안쪽 면, X = 복도 쪽) + `DoorPanelsMesh`(호수 받은 문만 갈색 판) + `GetDoorZoneRelativeTransform`(문 앞 70cm, 주소 텍스트가 복도를 보게 -90°). `bCanHostDelivery`/`DeliveryMarker`는 더 이상 생성기가 안 씀(레거시).
  - 생성기: 문 단위 배정 `FVillaModulePlacement::Doors`(`FVillaDoorAssignment`). 주문 주소는 창고 라벨의 층(304호→3층)과 같은 층 문에, 가짜는 `UVillaGenerationDefinition::MaxDecoyDoors`(기본 3)개까지 실제 층 번호로. 배달 존은 문마다 하나.
  - GameInstance가 라벨 호수 숫자 보관(`FindRoundDisplayUnitNumber`). 창고 라벨 층 범위를 라운드 구간의 `MaximumVillaFloors`로 제한, 빌라는 라벨 최고층까지 최소 층수를 올림.
- 빌드 후 실행: `configure_villa_door_slots.py`(커맨드릿) → CorridorShort(1×2), CorridorLong(2×2), WideHall(2×2), AnomalyLong(2×2) 문 자리. **완료.**
- 에디터 검사(시드 40개씩): 작은 빌라(모듈 12~16, 1~2층)와 기본(28~40, 2~3층) 모두 40/40 성공, 빌라당 문 9개(주문 6 + 가짜 3), 배달 존 9개. 문 자리 부족으로 실패한 경우 없음. (에디터 월드엔 GameInstance가 없어서 라벨 층 맞추기는 PIE에서 확인)
- 확인할 것: 문짝 위치/크기, 호수 텍스트 방향(거꾸로 보이면 `GetDoorZoneRelativeTransform`의 -90을 +90으로), 주문 상자 라벨 층과 실제 층이 맞는지, 호수 개수(주문 수 + 최대 3).
- 남은 것(주소 배정 구조 때): 가짜 문 개수를 라운드 구간으로, 주문 수에 맞춰 빌라 배달지 수 조정.
- 사용자 PIE 확인: 괜찮음. 문 메시는 나중에 구해서 `DoorPanelsMesh` 메시만 교체 예정. 마주 보는 문은 그대로 두기로(배달 존끼리 4m 이상 떨어짐).
- 추가 (빌드 완료, 시드 40×2 검사: 성공 100%, 문 9개, 400cm 미만 쌍 0, 최소 간격 420 = 층 차이): 같은 층 문끼리 최소 간격 `UVillaGenerationDefinition::MinDoorSpacing`(400cm). 주문 문은 라벨 층 우선, 간격은 그다음(못 지키면 양보), 가짜 문은 간격 못 지키면 안 만듦.

### ③-2 도로 격자 생성기 (빌드·맵 생성·검증 완료, **PIE 미확인**, 2026-11-05)
- 사용자: 동네 생성기를 다 만든 뒤 한 번에 커밋/푸시.
- `Gameplay/Neighborhood/NeighborhoodGenerator.h/.cpp` (`ANeighborhoodGenerator`): 칸 24m 격자. 시작 광장 (0,0)(= 생성기 원점, 트럭 앵커·종료 존을 맵에 둠)에서 +X로 큰 길 → 무작위로 꺾임(`TurnChance`), 큰 길 칸마다 옆길(`SideRoadChance`, T자·양쪽이면 십자) → 옆길 일부는 골목(라운드 구간 `AlleyChance`, 폭 5m, 입구에 볼라드 3개 = 사람만 통과). 새 도로 칸은 출발 칸 외 다른 도로와 붙지 않아서 나란한 도로가 없고 트리 구조, 양옆에 필지 자리가 남음.
- 도로 칸 수 = 라운드 구간 `MinimumRoadCells~MaximumRoadCells`(+광장). 시드 = HashCombine(라운드 시드, 동네 salt). 구간이 없으면 Fallback 값.
- `LotSlots`(서버): 도로 옆 빈 칸, 바라보는 방향, 골목 여부, 막다른 길 끝 여부 → ③-3 주택에 사용.
- 리플리케이션: `RoadCells`만 복제, 각 머신이 ISM(도로/골목/볼라드, 충돌 BlockAll)을 직접 만듦. 에디터 버튼 `PreviewInEditor`.
- `configure_neighborhood_map.py` 실행 완료 → `/Game/Maps/L_Neighborhood`(바닥 800m, 해·하늘, 플레이어 시작, 생성기·앵커·종료 존·트럭, GameMode BP_DeliveryGameMode). 에디터 미리보기는 시드 1.
- `verify_neighborhood_roads.py`(읽기 전용, 시드 1~40): 오류 0(링크 대칭, 광장에서 전부 도달, 필지가 도로 위에 없음). 평균 도로 7.6칸, 골목 0.8, 교차로 0.95, 막다른 길 2.1, 필지 13.4. 골목 있는 시드 21/40.
- 참고: 큰 길이 꺾여서 광장 뒤(-X) 쪽으로 가는 경우가 있음(시드 7). 광장 바로 옆 칸도 필지 후보. 문제 되면 ③-3에서 걸러냄.

### 캐릭터 CourierA1 검토 + 애니 다듬기 (에셋 생성·빌드 완료, 커밋 안 함, 2026-11-19)
- 진우: 게임 풍은 **드림코어**로 갈 예정. 빌라 리미널 복도, 이상한 택배, 동네 방해와 잘 맞는다. 캐릭터 색과 질감(진한 주황, 가죽 갈색)은 나중에 파스텔이나 장난감 느낌으로 조정하면 좋다. 포스트 프로세스(블룸, 안개)는 나중에.
- 모델 `Content/Character/CourierA1/V03/SK_Courier_A1`:
  - 키 168cm. 정점 19만 개에 LOD 1개라 무겁다(이 스타일은 2~3만이면 충분). 물리 에셋 없음.
  - 조끼 가장자리에 지글거림이 있다(면 겹침 의심).
  - 본 22개(Blender, A1_Rig 배율 100, 미터 단위). 손가락은 엄지만, 목 없음.
  - `CourierA1/` 바로 아래 복사본은 90도 돌아가 있고 머티리얼이 비어 있다. V03이 맞는 것(정리 대상, 진우 확인 후).
  - 아직 git에 안 올라가 있다(untracked).
- 원본 애니 측정: 걷기 0.8초에 발 보폭 14cm(맞는 이동 속도 35cm/s), 대기는 숨쉬기 0.5cm 정도.
- **새 애니(원본은 그대로)**, `configure_courier_anim_polish.py`:
  - `AN_A1_Walk_Bouncy`: 다리 스윙 2.5배, 팔 1.6배, 상체 2배. 매 프레임 낮은 발이 땅에 닿도록 루트 높이를 다시 계산한다(이게 자연스러운 바운스가 된다). 상체 추가 바운스 1.5cm, 좌우 흔들림 2cm, 팔 7° 벌림.
    - 결과: 발 보폭 34cm, 발 접지 고정, 골반 3.5cm·머리 4.8cm 위아래. **재생 속도 1일 때 맞는 이동 속도 84cm/s** → 걷기 300이면 재생 속도 약 3.6, 달리기 500이면 약 6이다(달리기는 별도 애니가 나음).
  - `AN_A1_Idle_Soft`: 숨쉬기·흔들림 3배, 상체 0.8cm 둥둥, 팔 7° 벌림.
- 이동 속도: 진우 선택 "중간" → `WalkSpeed` 500→300, `SprintSpeed` 800→500(C++ 기본값, BP는 덮어쓰지 않음).
  - 영향: 경비견 추격 280이 걷기 300과 거의 같아졌다. 밸런스는 PIE에서 보기.
- 렌더 확인: `run_courier_preview_editor.py`. `-ExecCmds="py ..."`로 실행해야 한다(`-ExecutePythonScript`는 스크립트가 끝나면 바로 종료). Simulate로 애니를 평가해서 `scratch/courier_preview`에 PNG를 남긴다.
- **캐릭터에 붙임**(진우 "붙여줘"):
  - `Player/CourierAnimInstance.h/.cpp` `UCourierAnimInstance`: 애님 BP 없이 C++로 만든 그래프(트럭 방식). 대기 플레이어 + 걷기 플레이어 → TwoWayBlend.
    - 알파 = 속도 / `FullWalkSpeed`(60).
    - 걷기 재생 속도 = max(속도, 84) / `WalkClipSpeed`(84), 최대 `MaxWalkPlayRate` 7.
    - 트럭에 붙어 있을 때(탑승)는 속도 0으로 본다.
    - 기본 애니는 `AN_A1_Idle_Soft`와 `AN_A1_Walk_Bouncy`(ConstructorHelpers로 지정).
  - `configure_courier_character.py` 실행 완료(SUCCESS). `BP_DeliveryCharacter`의 Mesh 설정:
    - 메시 V03, AnimClass `CourierAnimInstance`, 위치 (0,0,-90), yaw 0(+X를 봄).
    - `OwnerNoSee`(1인칭 카메라가 큰 머리 안에 있음), `CastHiddenShadow`(자기 그림자는 보임).
  - 자동 테스트: 서버에서 본 클라이언트 캐릭터와 클라이언트 자신 모두 애님 `courier`, 걸을 때 속도 300. 나머지 항목도 전부 통과.
- **애니 세트 전체**(진우: "프로토타입이지만 완성도 있게, 잘 나오면 그냥 쓴다"):
  - 생성 스크립트: `configure_courier_anim_set.py`, 공용 함수는 `courier_anim_lib.py`(FK, 컴포넌트 공간 회전, 키 보간, 발 접지, 쓰기).
  - 새 에셋 8개(V03 폴더):
    - `AN_A1_Run`: 0.8초 반복. 상체 12° 숙임, 팔꿈치 70° 굽혀 흔들기, 바운스 3cm. 재생 속도 1일 때 99cm/s.
    - `AN_A1_CarryPose`: 팔을 앞으로 뻗은 자세. 쇄골 아래에만 레이어로 얹는다.
    - `AN_A1_Fall`: 공중에서 팔다리를 허우적댄다(반복).
    - `AN_A1_Throw`: 머리 위로 들었다가 앞으로 민다.
    - `AN_A1_Interact`: 오른손을 뻗어 누른다.
    - `AN_A1_Hit`: 뒤로 젖히며 팔을 벌렸다가 돌아온다.
    - `AN_A1_Stumble`: 미끄러져 엉덩방아를 찧고 일어난다(전신).
    - `AN_A1_Downed`: 누워서 숨쉰다(반복).
  - `UCourierAnimInstance` C++ 그래프:
    - 대기, 걷기, 달리기(330~470 사이 블렌드) → 낙하(0.15초 이상 공중) → 들기 팔(쇄골 레이어) → 상체 액션(spine 레이어) → 전신 액션 → 쓰러짐 → 양손 TwoBoneIK(상자 그립).
    - 손 IK: `bAllowStretching`, `MaxArmStretch` 2.0(고무팔). 대형 상자는 어깨에서 약 110cm라 늘이지 않으면 50cm 모자란다. 지금은 손목이 그립에서 약 22cm.
    - 왼쪽(+Y)에 있는 그립을 왼손에 준다.
  - 액션 트리거: `AWeirdPackageCharacter::PlayCourierAction` → `MulticastPlayCourierAction`(Unreliable, 연출만).
    - 던지기: `ThrowHeldPackage`.
    - 상호작용: `ServerInteractWithActor` 성공(트럭 탑승은 제외), 슬롯에 꽂기.
    - 피격: `TakeDamage`에서 실제 데미지가 들어가고 아직 쓰러지지 않았을 때.
    - 넘어짐: `VillaCorridorHazards`의 미끄러짐과 붕괴 낙하.
  - 자동 테스트 확인:
    - 서버가 본 클라이언트의 들기·IK 가중치가 1.
    - 던지기 후 LastAction이 Throw. 서버가 보낸 Stumble이 클라이언트에 도착.
    - 나머지 항목도 전부 통과.
    - 헤드리스에서는 뼈가 갱신되지 않아서 테스트가 `AlwaysTickPoseAndRefreshBones`를 강제한다.
  - 렌더 시트: `Docs/Claude/images/courier_anim_set.png`. 시퀀스만 찍은 것이라 IK는 반영되지 않았다.
  - 아직 없는 것: 회전 제자리 애니, 손가락. 캡슐 반경 34는 몸 폭(약 40)보다 조금 좁다.
- **2차 (2026-11-19, 진우 피드백 반영, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)**:
  - **중형·대형 상자는 밑받침 들기**(진우 그림: 손이 상자 밑면 몸쪽 모서리 아래). 고무팔은 끔(`MaxArmStretch` 1.0).
    - `ADeliveryPackage::IsHeldFromBelow()`(중형 이상, `bHoldLargerSizesFromBelow`). 그립은 밑면 몸쪽 모서리에서 `UnderGripInset` 4cm 안, `UnderGripDrop` 3cm 아래, 손 간격 반폭 `UnderGripHalfSpacing` 26cm.
    - 밑받침 상자는 `UnderHoldPullIn` 14cm 더 가까이 든다(대형 상자 중심이 몸에서 108cm → 94cm). 몸과 겹치지 않음(벽 테스트 몸 겹침 0).
    - 새 애니 `AN_A1_CarryUnder`(팔꿈치 굽히고 손바닥 위). 엄지 방향으로 손바닥이 위인지 검증해 회전 부호를 고른다(+80°).
    - 애님: `CarryStyle` 블렌드(옆 잡기 ↔ 밑받침), 팔꿈치 폴 타깃도 `Left/RightUnderElbowTarget`으로 보간.
    - 테스트: 정면 볼 때 손-그립 0~1cm, 걸을 때 1~3cm, 위로 25° 0cm. 아래로 35° 보면 27cm 모자랐다(상자가 시선 따라 앞아래로 내려가서).
    - 그래서(진우: "상자 덜 내려가게") 밑받침 상자는 시선을 수평 아래 `UnderHoldMaxLookDown` 10°까지만 따라간다(`GetCarryAimRotation`). 위로는 제한 없음. 아래 35°에서도 손-그립 0~2cm.
  - **넘어짐 = 래그돌 → 원래 자세로 복귀**(진우: 넘어지는 방식이 매번 달라서 애니 하나로는 안 됨).
    - 물리 에셋 `PA_Courier_A1`(18바디). 엔진 기본 생성값(최소 뼈 크기 20)은 이 리그가 미터 단위라 바디 2개만 만들어서, 에디터 전용 C++ `UCourierEditorTools::CreateRagdollPhysicsAsset`을 추가했다(Build.cs에 에디터 빌드에서만 UnrealEd, PhysicsUtilities). 스크립트 `configure_courier_physics_asset.py`.
    - `AWeirdPackageCharacter::StartCourierRagdoll`: Stumble 액션이 오면 각 머신에서 연출로만 래그돌(`StumbleRagdollTime` 1.4초). 메시는 WorldStatic/WorldDynamic에만 막힌다(플레이어, 상자, 트럭과는 무시). 캡슐과 게임플레이는 그대로(함정 쪽 기절 처리가 이미 있음).
    - 끝나면 포즈 스냅샷을 찍고 메시를 캡슐에 되붙인 뒤, 애님의 `RecoverBlend`(PoseSnapshot 노드)로 `RagdollRecoverBlendTime` 0.5초 동안 원래 자세로 블렌드한다.
    - 평소에는 메시 충돌을 끈다(`BeginPlay`). 물리 에셋이 생기기 전과 똑같이 캡슐만 충돌한다.
    - 물리 에셋이 없거나 `bRagdollOnStumble`이 false면 예전 `AN_A1_Stumble` 클립을 쓴다.
    - 테스트: 서버에서 클라이언트 몸이 래그돌(simulating=1) → 2.6초 뒤 시뮬 꺼짐, 캡슐에 붙음, 상대 위치 (0,0,-90) 복원.
  - **점프와 착지**: `AN_A1_Jump`(도약 0~0.12초 → 공중 자세 0.3초부터, 마지막 프레임 유지), `AN_A1_Land`(무릎 굽혀 착지 후 복귀, 발 고정).
    - 그래프: 지면 → `Air`(점프 클립 ↔ 0.8초 넘게 떨어지면 허우적 `Fall`) → `LandBlend` → 들기 팔 → ...
    - 위로 150cm/s 이상으로 뜨면 점프로 보고 도약부터 재생. 그냥 떨어지면 0.15초 뒤 공중 자세(0.3초 지점)부터.
    - 0.2초 이상 떴다 내리면 착지. 세기는 낙하 속도 700에서 최대, 움직이면서 내리면 0.45배.
    - 점프 입력은 원래 BP(`IA_Jump`)에 있다. 점프 높이 약 90cm(BP `JumpZVelocity`).
    - 테스트: 호스트 점프 1, 착지 1(서버), 클라이언트에서 본 호스트도 점프 1, 착지 1.
  - 렌더 시트: `Docs/Claude/images/courier_anim_jump.png`(시퀀스만, IK 없음). 다리가 짧아서 착지 무릎 굽힘은 잘 안 보인다.
- **3차 (2026-11-19, 진우 PIE 피드백, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)**: 2차 중 밑받침 들기는 아래로 대체.
  - **진우 PIE 피드백**: 작은 상자는 위·아래를 볼 때 손이 상자에서 떨어진다. 중·대형은 팔꿈치와 잡는 위치가 이상하다(사람은 옆면을 잡는다). 미끄러짐이 안 일어나고, 추락은 아래층에 갑자기 나타나며, 사망하면 공중에 누워 대기 애니가 나온다. 하차 시 래그돌도 없다. 걷기·달리기가 "뽈뽈뽈" 어색하고 8방향이 없다. 던지기는 상자가 먼저 나가고 애니가 따로 논다. 피격·점프·상호작용은 괜찮다.
  - **중·대형 = 낮은 옆잡기**: `ADeliveryPackage::UsesLowSideGrip()`(`bLowSideGripForLargerSizes`, 이전 `IsHeldFromBelow`/`Under*` 대체).
    - 그립 위치: 옆면 바깥 `LowGripOutset` 3cm, 바닥 위 `LowGripHeight` 9cm(최대 높이의 30%). 앞면에서 깊이 40%만큼 뒤로 들어가되 최대 `LowGripMaxDepth` 12cm.
    - 상자를 `LowHoldPullIn` 18cm 당겨 든다.
    - 24cm로 하면 그립이 어깨에서 74cm라 팔(62cm)이 닿지 않았다. 12cm면 58cm다.
    - 팔은 `AN_A1_CarryLow`(팔꿈치 바깥, 아래팔 앞으로)를 쓰고, 팔꿈치 폴은 `Left/RightLowElbowTarget` (-15, ±85, 75)이다.
    - 테스트(대형): 정면 손-그립 0.1cm, 위 25° 0~0.2cm, 아래 35° 0.4~0.8cm. 달리기 시작 0.3초 동안은 상자 물리가 늦게 따라와서 20~40cm 벌어진다.
  - **들고 있을 때 시선 제한**: 모든 상자에 적용한다(`GetCarryAimRotation`). 위 `CarryMaxLookUp` 8°, 아래 `CarryMaxLookDown` 30°, 중·대형은 `LowGripMaxLookDown` 10°. 작은 상자를 위로 볼 때 손이 안 닿던 문제 수정.
  - **래그돌 연결**:
    - `AWeirdPackageCharacter::PlayRagdoll(Duration, Velocity)`(서버) → `MulticastPlayRagdoll`(Reliable, 서버 위치 포함). 순간이동 복제보다 RPC가 먼저 오면 몸을 서버 위치로 옮긴 뒤 래그돌한다.
    - 쓰러짐(사망): `HandlePlayerDowned`에서 계속 래그돌(Duration 0, 일어나지 않음). 공중에서 쓰러지면 착지(`Landed`)할 때까지 이동을 멈추지 않는다. 예전에는 `DisableMovement` 때문에 공중에 떠 있었다. `OnRep_Downed`가 체력 리셋 때도 불리므로 bIsDowned를 확인한다.
    - 달리는 트럭에서 하차: `ApplyUnsafeExit`에서 데미지 뒤 `PlayRagdoll(ImpactRagdollTime 2초, 발사 속도)`. 탑승 숨김 해제 RPC보다 먼저 오면 몸이 땅을 뚫으므로, 클라이언트에서 충돌을 직접 켠다.
    - 빌라 붕괴 추락: 아래층 천장 밑(최대 `VillaFallArrivalHeight` 230cm, 천장을 트레이스해서 낮춤)에 나타나고, 아래로 `VillaFallRagdollSpeed` 450의 래그돌로 떨어진다. 이전에는 160cm 위에 서 있는 채로 나타났다.
    - 미끄러짐: `SlipSpeedByLevel`이 680/600/480으로 달리기(500)보다 커서 점프 착지 때만 미끄러졌다. 430/380/270으로 바꿔서 1단계부터 달리면 미끄러지고, 3단계는 걸어도 미끄러진다. 미끄러질 때 래그돌이 기절 시간 +0.3초 동안 이어진다.
  - **던지기 = 애니에 맞춰 상자가 움직임**:
    - `ThrowHeldPackage`는 이제 와인드업만 시작한다.
    - 들기 목표점에 오프셋이 더해진다: 0.18초 동안 머리 위 뒤로 (-28, 0, 48), 이어서 0.30초까지 앞으로 (22, 0, 22). 큰 상자는 0.5~1배만 움직인다.
    - 0.30초(`ThrowReleaseTime`)에 `ReleaseThrow`가 손을 놓는다. 속도는 이전과 같다(캐릭터 속도 + 던지기 임펄스. 휘두르는 속도는 더하지 않음).
    - 테스트: 와인드업 중 상자 상승 50~52cm, 던진 뒤 Throw 액션 확인.
  - **걷기·달리기 8방향 새로 만듦**: `configure_courier_anim_locomotion.py`.
    - 원인: 예전 걷기 클립은 재생 속도 1일 때 84cm/s만 이동했다. 그래서 300에서는 3.6배, 500에서는 5배로 빨리 재생돼 발이 종종거렸다.
    - 다리는 26cm(허벅지 14, 종아리 12)이고, 다리 IK로 발을 이동 방향 반대로 정확히 땅 속도만큼 미끄럼 없이 움직인다.
    - 걸음마다 짧게 떠오르는 통통 걸음이다: 착지 때 몸이 눌리고 공중에서 떠오른다. 몸이 디딘 발 쪽으로 쏠리고 기울며, 골반이 비틀리고 팔이 반대로 흔들린다.
    - 클립: `AN_A1_Walk8_*` / `AN_A1_Run8_*`(F, FL, L, BL, B, BR, R, FR). 16개 모두 60fps, 0.433초(초당 약 4.6걸음).
    - 걷기는 300cm/s, 보폭 31cm, 골반 5cm 낮춤이다. 달리기는 500cm/s, 보폭 39cm, 9cm 낮춤이며, 상체를 더 숙이고 팔을 굽혀 흔든다.
    - 검증: 16개 모두 지면 속도가 목표와 같다(498~500). 발이 땅을 뚫지 않는다.
    - 애님: 이동 방향(메시 기준 각도)의 양옆 두 클립을 블렌드한다(`WalkDirA/B`, `RunDirA/B`). 모든 클립을 공유 시계 `LocoTime` 하나로 직접 돌려서 박자가 어긋나지 않는다.
    - 재생 속도 = 속도 ÷ (300↔500 보간)이고, 범위는 `MinPlayRate` 0.45 ~ `MaxPlayRate` 1.6이다. 상태 `MoveDirection`.
    - `WalkClipSpeed` 300, `RunClipSpeed` 500. 예전 `WalkAnimation`/`RunAnimation`은 `WalkAnimations`/`RunAnimations`(8개 배열)로 바뀌었다.
  - 렌더 시트: `Docs/Claude/images/courier_loco8.png`(시퀀스만).
  - 기타:
    - `courier_anim_lib.write`와 locomotion 스크립트는 기존 에셋을 지우지 않고 덮어쓴다. C++가 참조하는 에셋은 삭제가 실패해서 패키지가 깨질 수 있었다.
    - Python의 `get_num_frames`/`get_anim_pose_at_frame`는 60fps 클립에서 프레임 수를 절반(30fps 기준)으로 센다. 그래서 시간 기반(`get_anim_pose_at_time`)으로 읽는다.
  - 남은 것:
    - PIE 확인: 래그돌 모양, 8방향 블렌드, 던지기 타이밍, 옆잡기 팔꿈치.
    - 걷기 300은 다리 26cm에 비해 빠르다. 그래서 걷기도 작게 뛰는 걸음이다. 더 차분한 걸음을 원하면 이동 속도를 낮춰야 한다(디자인 결정).
    - 래그돌 물리 에셋 관절 제한은 자동 생성 그대로다.
- **4차 (2026-11-19, 진우 PIE 피드백, 빌드·자동 테스트 통과(대형·소형 각각), PIE 미확인, 커밋 안 함)**:
  - 진우 피드백:
    - 달릴 때 팔이 너무 벌어진다(걷기·달리기는 이전보다 훨씬 낫다).
    - 작은 상자 각도 제한은 되돌린다. 진짜 문제는 아래를 볼 때는 상자 윗부분을, 위를 볼 때는 중간~아래를 잡는 것이다.
    - 래그돌 복귀 시간은 유동적으로, 무게감을 더 준다.
    - 하차 래그돌이 끝나면 캐릭터가 내린 자리로 되돌아간다.
    - 자기 팔은 보여야 한다(1인칭).
  - 달리기 팔 벌림: `arm_out` 12 → -7, `flap` 10 → 2. 걷기는 9 → 2, 6 → 3.
  - **들기 손 위치**:
    - 시선 각도 제한(`CarryMaxLookUp/Down`)은 없앴다. 중·대형의 아래 10°(`LowGripMaxLookDown`)만 남겼다.
    - `KeepHoldPointInReach`: 그립이 어깨에서 `CarryReach` 62cm 안에 들도록 들기 지점을 어깨 앞 `CarryReachPivotForward` 45cm 지점(어깨 높이) 쪽으로 당긴다. 어깨 중심으로 당기면 배에 밀려서 다시 멀어졌다. 어깨 위치는 메시 공간 `CarryShoulderOffset` (0, ±32, 119.5).
    - 애님: 손 IK 목표를 어깨 방향으로 `HandPalmOffset` 6cm 당긴다. 손목이 아니라 손바닥이 그립에 닿는다. 그래서 테스트의 hand_gap 6 = 딱 맞음.
    - 테스트: 대형 정면·위 25°·아래 35° 모두 6.0~6.1. 소형 정면 6.1, 위 6.0, 아래 8.7(손바닥 2.7cm 모자람).
  - **래그돌 재작업**:
    - 지속 시간은 최소 시간(넘어짐 `StumbleRagdollTime` 0.8, 충격 `ImpactRagdollTime` 1.0)이다. 그 뒤 골반이 `RagdollRestSpeed` 40cm/s 아래로 `RagdollRestHold` 0.3초 있으면 일어난다. 최대는 `RagdollMaxTime` 5초.
    - 몸 주인(로컬 조종 머신)이 판단해서 `ServerRequestEndRagdoll` → `MulticastEndRagdoll`로 모두 같이 일어난다. 서버는 최대+1.5초에 강제로 끝낸다.
    - 캡슐이 몸을 따라간다:
      - 래그돌 동안 이동 모드는 Flying, `MaxFlySpeed` 0이라 입력으로 못 움직인다.
      - 주인이 매 틱 골반 XY와 그 아래 바닥 + 캡슐 반높이로 캡슐을 옮긴다(스윕).
      - 서버는 0.3초 뒤 원격 주인의 위치를 받아들인다(`bIgnoreClientMovementErrorChecksAndCorrection`, `bServerAcceptClientAuthoritativePosition`). 바로 받으면 순간이동 전 이동 패킷이 섞일 수 있다.
      - 끝나면 Falling으로 돌아간다.
      - 하차 후 몸이 굴러간 곳에서 일어난다. 테스트: 래그돌 중 골반-캡슐 8~21cm, 끝난 뒤 메시 상대 위치 복원.
    - 무게감: 래그돌 중 중력 `RagdollGravityScale` 1.8배(바디마다 추가 힘), 감쇠 선형 0.2·각 2.0, 시작 튕김 `RagdollKick` 150 → 60.
    - 쓰러짐(사망)도 같은 방식이다(캡슐이 몸을 따라감, 일어나지 않음). `PlayCourierAction(Stumble)`도 물리 에셋이 있으면 `PlayRagdoll`로 간다.
  - **1인칭 팔**: `FirstPersonArms`(스켈레탈 메시, 몸 메시에 붙음).
    - 같은 메시를 `SetLeaderPoseComponent`로 몸 포즈를 그대로 따르게 해서 IK와 던지기가 반영된다.
    - `OnlyOwnerSee`, 그림자 없음, 래그돌 중에는 숨긴다.
    - 머티리얼 `V03/FP/M_FP_<슬롯>` 6개(`configure_courier_fp_arms.py`): 원본 복사 + Masked + 팔 마스크.
      - 기준 포즈가 T포즈라서, 기준 포즈 위치가 |Y| > 38, 100 < Z < 150인 정점만 보인다.
      - PreSkinnedPosition은 버텍스 셰이더 전용이라 Custom → VertexInterpolator로 넘긴다.
      - 파이썬에서는 이 노드를 못 만들어서 C++ `UCourierEditorTools::AddFirstPersonArmMask`를 추가했다.
    - 하나라도 없으면 팔 컴포넌트를 숨긴다.
    - 렌더 확인: 팔·소매만 보임(`Docs/Claude/images/courier_fp_arms.png`).
    - 몸에 붙어 있어서 카메라 피치는 따라가지 않는다(가만히 서 있으면 팔이 옆에 내려가 있어 잘 안 보이고, 들기·던지기·상호작용 때 보임).
  - 던지기 와인드업 오프셋 (-28, 0, 48) → (-8, 0, 55): 작은 상자가 뒤로 가다가 몸에 막혔다. 상승: 소형 25cm, 대형 42cm.
  - 자동 테스트: `Scripts/run_autotest.ps1 -CarrySize S|M|L`(기본 L, `-WPCarrySize=`).
  - 남은 것:
    - PIE에서 1인칭 팔이 화면에 어떻게 보이는지 확인. 카메라에 붙은 팔이 필요하면 피치 따라가기를 추가한다.
    - 래그돌 무게감 수치.
    - 하차 래그돌 실제 확인(테스트의 하차는 정지 상태).
- **5차 (2026-11-19, 진우 PIE 피드백, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)**:
  - 진우 피드백:
    - 1인칭 팔 안쪽(잘린 단면)이 보인다. 일반 FPS처럼 해도 좋다.
    - 래그돌은 좋아졌지만 중력이 너무 세서 거의 안 날아간다.
    - 던진 상자에 맞으면 튕겨 나가게(래그돌 + 데미지, 트롤링).
    - 손전등이 모자 챙 밑이라 걸을 때 가려졌다 말았다 한다.
    - 위아래를 볼 때 몸이 전혀 안 움직인다.
  - **1인칭 팔 = 카메라에 붙은 뷰모델**:
    - `FirstPersonArms`를 카메라에 붙였다. 어깨가 카메라 기준 `FirstPersonShoulderOffset` (-8, 0, -28)에 온다(뒤·아래). 잘린 단면은 카메라 뒤(니어 평면 밖)라서 화면에 안 나온다.
    - 리더 포즈 대신 자체 AnimInstance(같은 `UCourierAnimInstance`)를 쓴다. 자기가 FP 팔인지는 `GetSkelMeshComponent() == Character->FirstPersonArms`로 안다.
    - FP 모드:
      - 그립 IK를 자기 컴포넌트 공간에서 계산한다(`GetHeldPackageHandIKTargetsInSpace`).
      - 팔 늘어남 `FirstPersonArmStretch` 1.8. 어깨가 화면 밖이라 안 보인다.
      - 빈손이면 준비 자세다: 카메라 기준 손목 `FirstPersonReadyHand` (42, ∓22, -30), 걸을 때 `FirstPersonBob` 1.5cm. 액션(던지기·누르기) 중에는 풀린다.
      - 시선 따라 상체 숙임은 끈다.
    - 로컬 조종 중이고 래그돌이 아니고 숨김(트럭)이 아닐 때만 틱·표시한다.
    - 테스트(클라): 들기 중 손-그립 6.0(손바닥 오프셋 = 딱 맞음), 빈손 손 위치가 정확히 (42, ±22, -30).
  - **래그돌 무게 중간값**: 중력 1.8 → 1.35배, 튕김 60 → 100.
  - **던진 상자 맞으면 넘어짐**:
    - `ADeliveryPackage::MarkThrownBy`(`ReleaseThrow`에서 호출). `ThrownHitWindow` 2초 안에 던진 사람이 아닌 플레이어를 `ThrownHitMinSpeed` 300 이상으로 맞히면, 데미지(소·중·대 8/14/20)와 상자 진행 방향 `ThrownHitKnockback` 450 + 위 `ThrownHitLift` 250의 래그돌이다. 한 번만 맞는다.
    - 창고에서도 된다(평점 판정보다 앞에서 처리).
    - `PlayRagdoll`은 들고 있던 상자를 놓게 한다.
    - 테스트: 호스트가 160cm 앞 클라이언트에게 던짐 → 래그돌 1, 데미지 8(작은 상자).
  - **손전등**: 카메라 기준 (15, 0, -8) → `FlashlightOffset` (42, 0, -10). 모자 챙 앞으로 뺐다.
  - **위아래 시선에 상체 따라가기**:
    - 컴포넌트 공간 `FAnimNode_ModifyBone` 3개(spine, chest, head, 가산 회전). 손 IK 전에 적용한다.
    - 시선 피치(`GetBaseAimRotation`, 원격은 복제된 피치)를 `AimPitchShare` (0.2, 0.3, 0.35)로 나눈다. 최대 `MaxAimPitch` 70°. 다운이면 끈다. 상태 `AimPitchWeight`.
  - 래그돌 견고성: 이미 래그돌인데 200cm 넘게 떨어진 곳에서 새 래그돌이 오면(미끄러진 채 구멍에 빠져 이동됨) 먼저 일으켜 세우고 새 위치에서 다시 시작한다. 그러지 않으면 캡슐이 옛 몸을 따라가 순간이동이 사라진다.
    - 주의: 래그돌 중 서버가 다른 방법으로 순간이동시키면(포털 등) 클라 위치가 우선이라 사라질 수 있다.
  - 테스트 순서 수정: 넘어짐을 순간이동 뒤에 보낸다(게임과 같은 순서).
  - 남은 것:
    - PIE 확인: 1인칭 팔 모양·위치(특히 큰 상자는 손이 화면 양 끝 ±49), 손전등, 상체 숙임 정도, 던져 맞히기.
    - 작은 상자 와인드업 상승은 테스트에서 11~25cm로 들쭉날쭉하다(뒤로 걷다 180° 돌며 던지는 장면이라 신뢰도 낮음). 대형은 42~44cm.
- **6차 (2026-11-19, 진우 PIE 피드백, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)**:
  - 진우 피드백:
    - 1인칭 팔이 너무 크고 가깝다.
    - 상자를 들고 위를 보면 다른 사람에게는 상자를 머리 위로 든 것처럼 보인다.
    - 상자를 들고 아래를 보면 얼굴이 상자에 가까워서, 걸을 때 얼굴과 모자가 상자를 파고든다.
    - 걷기·달리기가 아직 이상하다(다른 것을 참고해도 된다).
    - 5.9 AnimGen과 Kimodo는 나중에 검토한다.
  - **걷기·달리기 = Epic 마네킹 모캡 리타깃**:
    - 원본: 엔진 템플릿 `TemplateResources/High/Characters/Content/Mannequins`(맨손 8방향 걷기·조깅)를 `Content/Characters/Mannequins`에 복사했다. 리타깃 원본일 뿐이라 `.gitignore`에 넣었다(126MB). 결과 애니는 원본을 참조하지 않는다.
    - `configure_courier_retarget_locomotion.py`: 슬레이트가 필요해서 `UnrealEditor.exe ... -ExecutePythonScript=... -RenderOffscreen`으로 실행한다. 끝나면 스스로 종료하고, 종료 시 크래시 코드가 나도 결과는 저장된다.
      - `IK_Manny`: 자동 체인 + FBIK.
      - `IK_Courier`: Spine, Head, 쇄골, 팔, 다리 체인 + 발 목표.
      - 리타기터 `RTG_Manny_To_Courier`: 기본 op 스택, 체인 이름 매핑.
      - 마네킹은 +Y, 택배원은 +X를 봐서, 원본 리타깃 자세의 pelvis를 -90° 돌린 뒤 정렬한다. 안 돌리면 팔이 뒤틀리고 몸이 옆을 본다.
      - 일괄 리타깃 → `V03/Retarget/AN_A1_MWalk_*`, `AN_A1_MJog_*`.
    - `configure_courier_bake_mocap.py`(리타깃 직후 한 번만. 다시 굽기 전에는 리타깃부터 다시 돌린다):
      - 단위: 리타깃 결과는 A1_Rig 배율 1에 root·pelvis 이동이 cm다. 원래 규칙(배율 100, m)으로 바꾼다. 안 바꾸면 대기와 블렌드할 때 몸이 찌그러진다.
      - 제자리: 루트 모션이 A1_Rig에 있어서 A1_Rig 이동은 0으로, root는 수평을 고정한다.
      - 왼발 착지가 0이 되도록 루프를 돌린다.
      - 옆 기울기: 둥근 몸에 매핑되며 생긴 평균 옆 기울기를 85% 없앤다(남는 값은 1° 안).
    - 속도: 재생 속도 1일 때 걷기 141, 조깅 282cm/s. 게임 속도 300/500에서 2.1배·1.8배라 짧은 다리로 종종 걷는 느낌이다. `MaxPlayRate` 2.4.
    - 클립당 걸음 주기(발 궤적 주기로 측정): 걷기 앞쪽 5방향 2, 뒤쪽 3방향 3. 조깅은 모두 3. 애님은 주기 단위 시계 `LocoCycles`(0~6)로 모든 클립을 같은 주기 위치에 놓는다(`WalkCycles`/`RunCycles`).
    - 예전 절차 클립(`AN_A1_Walk8_*`, `AN_A1_Run8_*`)은 남아 있다(쓰지 않음).
    - 렌더: `Docs/Claude/images/courier_mocap.png`. 옆에서 보면 자연스럽다. 옆걸음은 엉덩이가 진행 방향으로 돈다(사람 모캡 그대로).
  - **1인칭 팔**: 어깨 위치 (-8, 0, -28) → `FirstPersonShoulderOffset` (-20, 0, -40). 빈손 준비 자세 (42, ∓22, -30) → (52, ∓24, -27). 테스트: 들기 손-그립 6.0, 빈손 손 위치 (46.5, ±24.6, -28)(팔 늘림 한계).
  - **들고 위 보기**: 상자는 시선 피치의 `CarryLookUpFollow` 35%만, 최대 `CarryMaxRaise` 15°까지 올라간다(아래는 그대로). 들고 있는 동안 허리·가슴은 시선의 `CarryAimBodyScale` 30%만 따라간다.
  - **들고 아래 보기**: 머리는 아래로 60%만 숙인다. 손이 닿는 지점(어깨 앞) `CarryReachPivotForward` 45 → 55, 높이 `CarryReachPivotUp` -10. 상자가 얼굴과 모자 챙에서 떨어진다.
  - 테스트(대형): 정면·위 25°·아래 35° 손-그립 모두 6(손바닥 딱 맞음). 나머지 항목 전부 통과.
  - 남은 것: PIE 확인(걷기·달리기 느낌, 방향 전환 블렌드, 1인칭 팔 크기, 상자 위아래). 5.9 AnimGen과 Kimodo는 진우가 나중에 검토한다.
- **7차 (2026-11-19, 진우 피드백: 6차 결과 대부분 반려, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)**:
  - 진우: 모캡 리타깃 걷기를 확인 없이 넣은 것, 상자 높이를 제한한 것, 1인칭 팔이 그대로인 것이 반려됐다. **"참고"는 가져다 넣으라는 뜻이 아니다. 모르면 먼저 묻는다.**
  - 되돌림:
    - 걷기·달리기를 6차 이전 절차 클립 `AN_A1_Walk8_*`/`AN_A1_Run8_*`로 되돌렸다. `WalkCycles`/`RunCycles`는 모두 1, ClipSpeed 300/500, `MaxPlayRate` 1.6.
    - 상자 들기 높이 제한(`CarryLookUpFollow`/`CarryMaxRaise`)을 없앴다.
  - 진우 결정에 따라 모캡 리타깃 파일을 전부 지웠다: `Content/Characters/Mannequins`, `V03/Retarget`, retarget·bake 스크립트, `.gitignore` 줄.
  - **높이 든 상자에 손 붙이기**(진우 선택: 두 팔을 위로 뻗어 받치고, 안 닿으면 상자를 몸 쪽으로):
    - `KeepHoldPointInReach`: 어깨 위치는 실제 뼈(`upperarm_L/R`)를 쓴다(상체가 시선 따라 기우는 것 반영).
    - 당기는 기준점: 어깨보다 위면 `CarryReachPivotForwardHigh`(15). 단 캡슐 간격(반경 + 상자 크기 + 여유) 이상.
    - 당기기와 캡슐 간격(`KeepHoldPointClearOfBody`)을 번갈아 적용한다. 예전에는 당긴 뒤 서버가 다시 밀어내서 손이 11cm 모자랐다.
    - 팔은 그립이 안 닿을 때만 최대 10% 늘어난다(`MaxArmStretch` 1.1, 진우 선택).
    - 테스트(위 60°): 대형은 상자 중심 188cm 높이에서 손바닥 딱 맞음. 소형은 손바닥 1.4cm 차이.
    - **한계**: 소형은 자기 캡슐 간격(64cm) 때문에 위를 봐도 어깨 높이에 머문다. 머리 위로 들려면 "들고 있는 상자가 자기 캡슐과 충돌하지 않게"가 필요하다(진우가 이번에는 고르지 않음).
  - **1인칭 팔 = 몸 메시를 잘라 만든 전용 메시**(진우: 몸 메시를 잘라 쓰면 된다):
    - FBX 내보내기는 에디터 실행이 필요하다(커맨드릿은 크래시).
    - `blender_courier_fp_arms.py`(D:\Blender): 팔 뼈 가중치 50% 이상인 정점만 남긴다(소매 포함, 19.1만 → 4.2만). 잘린 구멍 1024개 엣지를 메운다.
    - `run_courier_fp_arms_import_editor.py`: `V03/FP/SK_Courier_A1_FPArms`(몸 스켈레톤, 슬롯 2개 = 몸 머티리얼).
    - `FirstPersonArms`는 이 메시(`FirstPersonArmsMesh`)를 쓴다. 마스크 머티리얼 방식(`M_FP_*`, `configure_courier_fp_arms.py`, `AddFirstPersonArmMask`)은 더 이상 안 쓴다(파일은 남아 있음).
    - 렌더로 잘린 끝이 막힌 것을 확인했다. 1인칭 화면 자체는 아직 확인 못 했다.
  - **새 걸음 미리보기(게임에 적용 안 함)**: `configure_courier_anim_waddle.py` → `V03/Preview/AN_A1_Waddle_*`, `AN_A1_Scurry_*`.
    - 진우가 승인한 방향이다(짧은 다리 캐릭터 게임 참고): 걷기는 항상 한 발이 땅에 있고, 다리는 거의 편다. 걸음마다 좌우로 뒤뚱하고, 팔은 짧게 흔든다. 달리기는 앞으로 숙이고 팔꿈치를 굽히며, 짧게 뜬다.
    - 자연 속도: 뒤뚱 걷기는 0.433초 주기(초당 4.6걸음)에 97cm/s, 달리기는 0.367초 주기(5.5걸음)에 208cm/s.
    - 게임 속도 300/500에 맞추는 방법(빨리 재생 / 발 미끄럼 / 이동 속도 낮춤)은 진우 결정 대기.
    - 렌더: `Docs/Claude/images/courier_waddle_preview.png`.
  - 테스트: 클라이언트 3단계에 위 60° 보기와 `DEBUG_UP` 로그(목표점·어깨·그립·손 위치)를 추가했다.
- **8차 (2026-11-20, 빌드·자동 테스트 통과, 1인칭은 렌더 스크린샷으로 확인, PIE 미확인, 커밋 안 함)**:
  - **팔꿈치 굽힌 팔**(진우 그림: 배 높이에 팔꿈치, 거기서 굽힘):
    - `configure_courier_anim_arms.py` → `AN_A1_Idle_Bent`(Idle_Soft + 아래팔 -55°, 위팔 살짝 뒤·안쪽). 팔꿈치 위치는 그대로(배 옆)이고 손이 19cm 앞으로 나온다.
    - 대기 애니를 이것으로 바꿨다. 걷기·달리기도 같은 굽힘이다(뒤뚱 걷기 -55°, 달리기 -85°).
  - **새 걸음 적용**(진우: 발 미끄럼 어느 정도 허용):
    - 걷기 `Preview/AN_A1_Waddle_*`, 달리기 `Preview/AN_A1_Scurry_*`.
    - `WalkClipSpeed` 170, `RunClipSpeed` 310, `MaxPlayRate` 2.0. 300/500에서 1.8배·1.6배로 재생되고, 발이 걷기 약 130cm/s, 달리기 약 165cm/s 미끄러진다.
    - 클립당 1주기. 예전 `Walk8`/`Run8`는 남아 있다(안 씀).
  - **상자 맞은 래그돌이 굴러간 자리에서 일어나게**:
    - 주인이 캡슐을 옮길 때 WorldStatic(벽·바닥)에만 막히게 스윕한다. 예전에는 맞힌 상자나 다른 물체에 막혀 캡슐이 맞은 자리에 남았다.
    - 다른 화면의 래그돌 사본은 복제된 캡슐 쪽으로 당긴다(`RagdollSyncSlack` 10cm, `RagdollSyncStrength` 60).
    - 테스트: 캡슐이 300~500cm 따라감. 서버 화면 사본과 캡슐 차이는 일어날 때 34~57cm(예전에는 캡슐이 따라가지 않음).
  - **1인칭 팔(Big Walk 참고)**:
    - 진우 허락으로 AssetRipper(GitHub, E:\unreal\.wp-claude\tools)를 받아 Big Walk를 참고용으로 추출했다. 1인칭 팔은 가는 굽은 관이 화면 아래 모서리에서 올라오고 끝에 둥근 손이 달린 형태다. 추출물(7.3GB)은 확인 뒤 지웠다.
    - 우리 팔은 카메라 바로 앞이라 굵어 보였다. `FirstPersonArmsScale` 0.75로 작게 하고, 어깨 `FirstPersonShoulderOffset` (-26, 0, -34)로 뒤·아래에 둔다. 빈손 준비 자세 손목은 (36, ∓25, -19). 상자를 들 때는 1인칭에서만 손을 상자 옆면 위로 `FirstPersonGripRaise` 12cm 올린다.
    - **안 보이던 원인**: 팔 메시 바운드가 T포즈 기준이라 팔을 앞으로 굽히면 바운드가 카메라 뒤로 가서 통째로 컬링됐다. `SetBoundsScale(6)`.
    - 자동 테스트 `-RenderClient`: 클라이언트가 오프스크린 렌더하고 1인칭 스크린샷을 찍는다(`scratch/fpshots`: 정면·아래 35°·위 25°로 들기, 빈손). `Docs/Claude/images/courier_fp_view.png`.
    - 결과: 빈손일 때 화면 아래 양 모서리에 손이 보인다. 아래를 보며 들 때 팔이 모서리에서 상자 옆면을 잡는다. 정면이나 위를 보며 들 때는 상자가 화면 아래에 있어서 손이 화면 밖이다(진우 결정 대기).
- **9차 (2026-11-20, 빌드·자동 테스트 통과, 1인칭은 렌더 스크린샷으로 확인, PIE 미확인, 커밋 안 함)**:
  - **팔을 몸 쪽으로**(진우: 아래팔이 몸 바깥으로 나가 있으면 늘 힘을 주는 자세라 이상하다):
    - 위팔을 몸에 더 붙였다(-6°). 아래팔은 덜 굽히고(-40°) 배 쪽으로 32° 돌렸다. 손이 배 옆(중심에서 42cm)에 늘어진다.
    - 대기 `AN_A1_Idle_Bent`, 뒤뚱 걷기(안쪽 32°), 달리기(-80°, 안쪽 35°)에 모두 적용했다.
  - **손이 상자를 파고드는 것**: 손 IK 목표를 상자 옆면 바깥으로 `HandSurfaceOffset` 4.5cm(손 두께 절반) 민다(두 그립 가운데에서 바깥 방향, 1인칭은 배율 보정). 렌더로 1인칭 손이 옆면에 붙는 것을 확인했다. 진우가 말한 소켓 부착은 쓰지 않았다.
  - **1인칭 손 떨림**, 원인 셋:
    - (1) 1인칭 팔에도 걷기 애니(몸 흔들림·팔 흔들기)가 1.8배로 들어갔다 → 1인칭 팔은 대기 자세만 쓴다(`Ground.Alpha` 0).
    - (2) 빈손 흔들림이 걸음 박자(초당 약 8번)에 묶여 있었다 → 따로 느린 흔들림(`FirstPersonBobRate` 걷기 1.8·달리기 2.4회/초, 1.2cm).
    - (3) 들기 지점 계산에 애니로 흔들리는 실제 어깨 뼈를 썼다 → 고정 어깨(`CarryShoulderOffset`)로 되돌렸다.
    - 테스트 `fp_hand_shake_walking`(걸으며 들 때 카메라 기준 손 이동/프레임): 소형 평균 1.36 → 0.40cm, 최대 6.9 → 1.6cm.
  - **남은 문제(진우 결정 대기)**: 클라이언트 화면에서 들고 있는 상자 자체가 프레임마다 평균 4cm, 최대 21cm 튄다. 서버 물리를 네트워크로 받아서 생긴다. 대형은 손이 상자를 따라가서 손도 떨린다(평균 2cm).
    - 클라이언트 화면에서만 상자를 자기 목표점으로 부드럽게 보여주는 방법을 시도했지만, 몸 겹침 15~28프레임, 트럭 밀림 증가, 보관 상자 위치 이상이 생겨서 되돌렸다.
  - 레그돌 동기화: 다른 화면 사본과 캡슐 차이는 일어날 때 56~81cm로 여전히 남는다.
  - 테스트: 걸을 때 손과 상자의 화면 흔들림 측정을 추가했다.
- **10차 (2026-11-20, 상자 튐 수정, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)**:
  - 측정(테스트 `fp_carry_predicted`/`fp_hand_shake_walking`)으로 원인을 차례로 확인했다.
    - (1) 클라이언트 쪽 상자는 중력이 켜져 있었다. 서버는 들 때 중력을 끄지만 이 설정은 복제되지 않는다. 그래서 처졌다가 네트워크 위치로 튀는 것을 반복했다.
    - (2) 물리 복제가 마지막 서버 상태 쪽으로 계속 당겼다.
    - (3) 걷는 동안 상자가 들기 지점보다 조금 뒤처지고, 캐릭터 캡슐이 매 프레임 자기 상자에 부딪혔다. 이게 카메라(시야) 자체를 흔들었다(카메라 속도 변화 159cm/s/프레임).
  - **클라이언트 들기 예측**:
    - `ADeliveryPackage::Begin/EndLocalCarryPrediction`: 들고 있는 사람의 클라이언트에서 상자를 시뮬레이션하고 중력을 끈다. 물리 복제 목표(`IPhysicsReplication::RemoveReplicatedTarget`)를 지운다.
    - `OnRep_ReplicatedMovement`: 서버 위치와 `LocalCarryMaxError` 50cm 넘게 다를 때만 적용한다.
    - 캐릭터 `UpdateCarryPrediction`: 클라이언트도 서버와 같은 `DriveHeldPackage`로 자기 목표점을 따라간다. 끊김 판정(놓침)은 서버만 한다.
    - 던지기 와인드업(0.3초) 동안은 예측을 멈추고 서버 움직임을 보여준다.
  - **걸을 때 몸과 상자 간격**: `HeldPackageClearancePerSpeed` 0.03, 300에서 +9cm. 서 있을 때는 5cm 그대로다(고정 15cm는 손이 안 닿아 대형 상자가 30cm 처졌다).
  - 시도했다가 되돌린 것: 캡슐이 자기 상자를 무시하게 했더니 카메라 흔들림은 0이 됐지만, 몸이 상자를 밀어 트럭이 62~98cm 밀리고 몸 겹침이 생겼다.
  - 결과(프레임 시간이 고른 실행): 카메라 흔들림 159 → 0, 상자 흔들림(jerk) 5.2 → 1.1cm, 손 이동 평균 소형 0.05·대형 0.28cm/프레임.
    - 프레임 시간이 16~30ms로 들쭉날쭉한 실행에서는 상자 jerk가 4.3까지 올라간다. 프레임 끊김이 있을 때는 아직 조금 떨린다.
  - 테스트 수정:
    - 던지기를 180° 돌자마자 하던 것을, 돌고 걸은 뒤 멈춰서 던지게 바꿨다. 예전 와인드업 높이 측정이 이 때문에 낮게 나왔다. 수정 후 대형 34~35cm, 소형 47~55cm(서버·클라 일치).
    - 서버 쪽 와인드업 측정(`srv_throw_windup`, `SRV_THROW`)을 추가했다.
  - 한 번 대형 테스트에서 배송 1/2(한 상자 미배송)가 나왔는데 로그가 덮어써져서 원인을 확인하지 못했다. 이후 실행은 모두 2/2다.
- **11차 (2026-11-20, 빌드·자동 테스트, 렌더 확인, PIE 미확인, 커밋 안 함)**:
  - **팔이 몸통 모양을 따라가게**(진우: 팔이 몸에 너무 붙어 일부가 배 안으로 들어간다):
    - `blender_courier_body_profile.py`: 팔이 아닌 정점으로 2cm 높이마다 몸 단면 윤곽(36방향 반지름)을 잰다 → `scratch/body_profile.json`. 배 높이(61cm)에서 옆 43cm·앞 37cm로, 어깨 관절(32cm)보다 배가 더 나와 있다.
    - `courier_anim_lib.keep_arms_outside`: 위팔 중간~팔꿈치를 윤곽 + 3cm 밖으로 둔다(위팔을 바깥으로, 최대 22°). 그다음 아래팔·손을 윤곽 + 4cm 밖으로 둔다(아래팔을 바깥으로, 최대 40°). 어깨 바로 아래는 원래 몸에 붙는 부분이라 검사하지 않는다.
    - 대기(`configure_courier_anim_arms.py`)와 걷기·달리기(waddle 스크립트, 매 프레임)에 적용했다. 대기 남은 겹침은 0.1cm.
    - 시행착오: 위팔부터 크게 돌리면 팔이 날개처럼 벌어졌다. 아래팔만 돌리면 팔꿈치 쪽은 못 고치고 손이 몸 뒤로 갔다.
  - **레그돌 왔다 갔다/빙빙 도는 문제**:
    - 측정을 추가했다(`throw_hit_motion`: 다른 화면 사본의 방향 반전과 최대 회전, `cli_own_ragdoll_motion`: 주인 화면).
    - 회전은 양쪽 모두 470~480°/s였다. 둥근 몸이 공처럼 구르는 물리 자체가 원인이다. 방향 반전은 다른 화면에서만 있었다(동기화 당김에 감쇠가 없었음).
    - 수정: `RagdollAngularDamping` 2 → 8, 맞았을 때 날림 450/250 → 350/150. 동기화 당김에 감쇠 항(임계 감쇠)을 넣었다.
    - 결과: 회전 471 → 219(다른 화면), 481 → 323(주인), 일어날 때 차이 36~72 → 22cm.
  - **1인칭 상자 들기**: 팔을 더 작고 가늘게 했다(`FirstPersonArmsScale` 0.75 → 0.6, 어깨 (-30, 0, -32)). Big Walk 들기 참고는 아직 안 했다(추출본을 지워서 다시 받아야 함).
  - 테스트 배송 1/2: 빌라 102호 존 안에 놓인 유리 상자가 28cm/s로 계속 움직여 미배송이 됐다. 배송 단계는 서버가 상자를 직접 옮기는 부분이라 이번 캐릭터 변경과는 무관해 보인다. 원인은 미확인이다.
- **12차 (2026-11-20, Big Walk 1인칭 팔 배치 참고, 빌드·자동 테스트·스크린샷 확인, PIE 미확인, 커밋 안 함)**:
  - Big Walk 재추출로 확인한 것(`PlayerCharacter` 계층, 코드는 IL2CPP라 이름만 남음). 추출물은 확인 뒤 지웠다.
    - 1인칭 어깨(`localLeftArmOrigin`)는 카메라 높이 60cm 기준 옆 31cm·아래 21cm·앞 3cm다. 팔이 화면 양쪽 가장자리에서 들어온다.
    - 팔은 어깨→팔꿈치 조절점→손을 잇는 곡선 관(굵기 12cm), 손은 12cm 공이다.
    - 든 물건은 카메라 높이의 잡는 지점 가이드(`grasperGuide`)에 관절로 붙고, 양손은 물건이 정한 좌우 잡는 지점으로 간다.
    - 팔을 화면 공간으로 일부 고정하고(`ScreenSpacize`), 흔들림을 주고, 벽·몸에 파고들면 물러나게 한다(`retraction`).
  - 진우 선택 "배치만 Big Walk식"(팔 메시는 그대로):
    - `FirstPersonShoulderOffset` (2, 0, -15), `FirstPersonArmsScale` 0.7 → 어깨가 카메라 옆 22cm·아래 15cm, 같은 깊이다.
    - 빈손 손목 (34, ∓24, -20).
    - 빈손은 카메라에서 손까지 구(`FirstPersonHandRadius` 7cm)로 벽(WorldStatic)을 검사해서, 막히면 그 앞으로 물러난다.
  - 스크린샷: 팔이 화면 양옆에서 들어와 상자 옆면을 잡는다. 빈손은 아래 양 모서리. `Docs/Claude/images/courier_fp_view.png`.
- **13차 (2026-11-20, 1인칭 상자 잡기 위치, 빌드·자동 테스트·렌더 스크린샷 확인, PIE 미확인, 커밋 안 함)**:
  - 진우: 1인칭에서 상자를 잡으면 손이 상자 안으로 들어가 보인다 → (뷰모델 방식 적용 후) "저게 잡고 있는 거야?".
  - 원인: 1인칭 팔도 3인칭 그립(소형은 옆면 한가운데, 중·대형은 옆면 아래쪽)을 썼다. 카메라는 두 손 사이 위에 있어서, 그 위치의 손은 상자 윗면에 가려진다(실제 침투는 0cm). 팔이 짧아(0.7배, 안 늘이면 약 25cm) 그립까지 닿지도 않았다.
  - 시도하고 버린 것:
    - 그립 12cm 올림: 손이 윗면 위로 올라가 윗면에 박혀 보였다.
    - 엔진 1인칭 렌더링(`FirstPersonPrimitiveType` + `FirstPersonScale`)으로 팔을 월드 위에 그리기: 0.2는 근접 클립에 걸려 손끝만 남았다. 0.5는 손이 상자 앞에 떠 보여서 잡는 모습이 아니었다(진우 지적). 코드는 남기고 `FirstPersonArmsDepthScale` 1(끔). BP 값도 1(`configure_fp_arms_depth.py`).
    - 어깨를 그립 방향으로 당기기: 손은 닿았지만 팔 메시의 잘린 어깨 단면이 화면에 들어왔다.
  - 지금 방식:
    - 1인칭 그립(`AWeirdPackageCharacter::GetFirstPersonGripWorldTransforms` → `ADeliveryPackage::GetTopSideGripWorldTransforms`): 옆면에서 윗면 5cm 아래(`FirstPersonGripTopInset`), 앞면에서 10cm 뒤(`FirstPersonGripNearInset`, 최대 절반), 카메라보다 25cm 이상 아래(`FirstPersonGripBelowEye`, 큰 상자는 윗면이 눈보다 높다). 1인칭은 낮게 끌어안는 팔꿈치 자세를 쓰지 않는다.
    - 1인칭 어깨 당김(`UpdateFirstPersonCarryPull`): 카메라 공간에서 앞·아래로 옮길 후보 중, 두 어깨가 화면 아래나 옆 가장자리보다 14cm(`FirstPersonShoulderScreenMargin`) 밖에 남는 것만 고른다. 그중 두 그립이 36cm(`FirstPersonCarryReach`) 안에 드는 가장 작은 이동을 쓰고, 12/s로 따라간다.
    - `FirstPersonGripRaise`(애님 인스턴스)는 지웠다.
  - 결과(렌더 클라이언트):
    - 소형: 팔이 상자 양옆을 따라 올라가 옆면 윗부분을 잡는다. 손과 그립 거리 5.8~5.9cm(손 두께 오프셋). 침투 0cm. 어깨 화면 밖.
    - 대형: 아래 35°에서 팔이 화면 양옆에서 들어와 앞쪽 모서리 쪽 옆면을 잡는다. 거리 5.8cm, 침투 0cm, 어깨 화면 밖. 정면에서는 상자가 화면을 덮어 손이 안 보인다(전에 괜찮다고 함).
    - 걸을 때 손 흔들림 평균 0.71~0.73cm/프레임, 벽 관통 0, 배달 2/2.
  - 중간 실행에서 두 번 실패가 있었다: 잡기가 클라이언트에 복제되지 않음(저장 이동 96개 한도 경고), 걷다가 트럭에 부딪혀 상자를 놓침. 재실행에서는 통과했다. 원인은 미확인이다.
  - 테스트 추가: `fp_arms_carry_down35`, `shoulder_on_screen`(어깨가 화면 안이면 1). `hand_to_grip`은 1인칭 그립 기준이다.
  - 진우 2차 피드백("아직 손이 들어간다", "위를 보는데 상자가 안 올라간다, 되돌려"):
    - 손가락이 윗면 위로 걸쳐서 `FirstPersonGripTopInset` 5 → 12. 테스트(소형, 아래 35°)에서 손목이 옆면에 붙고 윗면을 넘지 않았다. 상자 재질이 반투명이라 옆면 손이 상자 너머로 비쳐 보인다.
    - 위 보기: `KeepHoldPointInReach`의 기준점이 머리 위에서도 캡슐 간격 이상이던 것을 몸통 높이에만 적용하게 되돌렸다. 대형은 189cm까지 올라간다. 소형은 119 → 131cm까지만 올라갔다. 옆면 한가운데 그립으로는 머리 위에서 팔이 닿지 않기 때문이다.
    - 그래서 소형도 상자가 어깨보다 10cm(`CarryOverheadLowGripAbove`) 넘게 높으면 옆면 아래 그립(받치는 자세)을 쓴다(`IsCarryingLowSideGrip`, `GetHandGripWorldTransforms`의 `bForceLowSideGrip`). 빌드 후 테스트: 소형 위 25° 상자 높이 131 → 172cm, 손과 아래 그립 거리 약 7cm(손 두께 오프셋). 3인칭 화면은 아직 못 봤다.
    - 걷기 흔들림이 0.71 → 2.6~3.9로 커진 것: 걷기 측정 구간(0.5~2.5초)이 위 보기 다음 상자가 내려오는 시간(약 1초)과 겹쳤다. 위 보기에서 상자가 더 높아지면서 하강이 커졌다. 측정 구간을 1.5~3.5초로 옮겼다. 빌드 후 소형 0.71, 대형 0.66cm/프레임(전과 같음). 벽 관통 0, 상자 유지, 배달 2/2(소형·대형).
    - 소형 실행에서 걷다 트럭에 부딪혀 상자를 놓친 뒤 테스트 코드가 null 상자를 읽어 크래시했다(`WeirdPackageAutoTest.cpp` 걷기 단계). null 검사를 넣었다. 상자를 놓치는 것 자체는 전에도 가끔 있었다(원인 미확인).
    - 그 전 소형 실행의 유리 택배 파손(배달 1/2)은 다음 실행들에서는 재현되지 않았다(대형 2/2).
- **14차 (2026-11-21, 들기 사진 18장과 그 피드백, 빌드 전, 커밋 안 함)**:
  - 사진: `run_autotest.ps1 -RenderServer`(호스트도 렌더)로 호스트 카메라가 클라이언트를 찍는다(`tp_carry_{down35,level,up25}_{S|M|L}`). 1인칭은 `fp_carry_*_{S|M|L}`. 결과는 `Saved/CarryShots/`(크기별 모음 `sheet_*.png`). 서버까지 렌더하면 걷기 단계에서 상자를 2~3초 만에 놓쳤다(6/6, 렌더 안 할 때는 0). 원인 미확인.
  - 진우 피드백: 1인칭 중·대형은 팔이 상자 안으로 들어간다(어깨를 벌려 볼 것). 소형은 보는 각도에 따라 잡는 위치가 달라진다(같게). 정면과 위를 볼 때 팔 위치가 같다. 중·대형은 정면에서 팔이 이상하다.
  - 원인: 들고 있는 상자가 자기 캡슐(반경 34)과 부딪히지 않게 상자 중심을 몸에서 65cm 이상 떼어 뒀다. 팔(62cm)이 늘 끝까지 뻗은 상태라 위를 봐도 팔을 들 여유가 없었다. 몸 단면(`body_profile.json`)으로 보면 배는 앞으로 40cm, 가슴(120~145)은 22~26cm다.
  - 변경(진우가 고르기 전에 질문이 끊겨 추천안으로 진행):
    - 들고 있는 상자와 **그 사람 캡슐만** 충돌 안 함(`UpdateHeldPackageBodyIgnore`: 모든 축이 자유인 물리 제약의 충돌 끄기 + 서로 스윕 무시). 다른 플레이어·벽과는 그대로.
    - `KeepHoldPointClearOfBody`: 캡슐 원통 대신 몸 앞면 높이별 표(`BodyFrontProfile`, 모자 챙은 제외)로 상자 높이 구간의 앞면을 피한다. 가슴 높이에서 상자가 몸에 붙을 수 있다.
    - 소형 머리 위 아래 그립 전환(`CarryOverheadLowGripAbove`)을 없앴다. 그립은 각도와 상관없이 같다.
    - 중·대형 낮은 그립: `LowGripHeight` 9 → 28, `LowGripMaxHeightFraction` 0.3 → 0.35(손이 아래 모서리 → 옆면 1/3 높이).
    - 1인칭 어깨 벌림(`LeftShoulderSpread`/`RightShoulderSpread`, 쇄골 이동): 상자 폭의 절반 - 어깨 - `FirstPersonShoulderSpreadInset`(6), 최대 `FirstPersonMaxShoulderSpread`(32, 메시 cm).
    - 테스트 몸 겹침 검사는 자기 자신을 뺀다.
  - 결과(빌드는 진우 지시로 내가 함, 사진 18장 `Saved/CarryShots/`):
    - 소형: 세 각도 모두 옆면 가운데를 잡는다. 위 25°에서 팔이 위로 기울고 상자가 올라간다(위 60° 상자 149cm, 전 172cm였지만 그립이 바뀌었었다).
    - 중형: 아래·정면은 옆면 1/3 높이, 위 25°는 팔을 들어 얼굴 앞 위로 든다(위 60° 178cm). 1인칭 아래 35°에서 팔이 상자 옆면 바깥을 따라온다.
    - 대형: 정면에서 손이 옆면 아래쪽 1/3, 위 25°에서 팔을 머리 위로 뻗는다(위 60° 185cm). 1인칭 정면·위는 상자가 화면을 덮는다(전과 같음).
    - 1인칭 침투 0, 어깨 화면 밖, 서버까지 렌더해도 걷다가 상자를 놓치지 않았다(자기 캡슐과의 충돌이 원인이었던 것으로 보임).
    - **새 문제**: 트럭에 대고 계속 걸으면 상자가 몸 안으로 들어온다(벽 테스트 끝 `box_from_pawn` 소형 18.7, 중형 5.7cm). 자기 캡슐이 더 이상 상자를 막지 않아서다. 걷기 흔들림 1.2~1.4(전 0.66~0.71, 서버 렌더 조건이라 직접 비교는 아님).
    - 3인칭 촬영은 상자가 손에 자리 잡은 뒤에 찍는다(들어 올리는 중에 찍힌 적 있음).
    - 중형 재실행에서 배달 1/2: 테스트가 존에 옮겨 놓은 탄산 상자가 아직 미끄러지는 중(v=9)이었다. 들기와 무관해 보인다.
- **15차 (2026-11-22, 1인칭 어깨 고정, 레그돌, 대기 팔, 빌드·자동 테스트·사진 확인, PIE 미확인, 커밋 안 함)**:
  - 진우: 1인칭 어깨를 더 넓히고 카메라에 고정할 것(보는 각도에 따라 어깨 사이가 달라짐, Big Walk처럼). 던진 상자에 맞으면 던진 방향으로 날아가야 하는데 거의 안 날아감. 달리는 트럭에서 내리면 안 구름. 대기 자세 어깨를 살짝만 내릴 것.
  - 1인칭 어깨: 13차의 어깨 당김(`UpdateFirstPersonCarryPull`, 각도마다 어깨를 앞·아래로 옮김)과 상자 폭에 따른 어깨 벌림이 원인이었다. 둘 다 없애고 `FirstPersonShoulderSpread` 25(메시 cm, 늘 고정)로 바꿨다. 어깨는 모든 각도에서 카메라 기준 (3, ±39.9, -12)이다. 당김이 없어 아래 35°에서 손이 그립보다 4~6cm 모자란다(`hand_to_grip` 10~12, 손 두께 포함).
  - 던져 맞힘: 방향을 맞은 뒤 튕긴 상자 속도 대신 던진 방향(`ThrownDirection`, `MarkThrownBy`)으로, 날림 350/150 → 600/220. 테스트: 383~431cm, 던진 방향 일치 0.96~1.00(전 158cm).
  - 레그돌 구르기: `RagdollAngularDamping` 8 → 3(11차에 빙빙 돌아서 올렸던 값, 2와 8 사이), 땅으로 250cm/s 넘게 날리면 진행 방향으로 앞구르기 회전(`RagdollTumblePerSpeed` 0.008). 테스트(트럭 약 400cm/s에서 하차로 바꿈): 320~363cm 이동, 회전 최대 460~551°/s.
  - 대기 팔: 컴포넌트 공간 가산 회전으로 위팔을 6° 몸 쪽으로(`IdleArmLower`, 서 있고 빈손일 때만, 3인칭만). 사진 `tp_idle_*`.
  - 테스트: 트럭 하차 단계가 브레이크 없이 굴러가는 중에 내린다(`cli_exit_ragdoll`). 호스트 렌더 시 대기 사진.
  - 사진: `Saved/CarryShots/`. 걷기 흔들림 0.64~1.93, 배달 3/3 실행 모두 2/2.
- **16차 (2026-11-23, 벽에 대고 걸으면 상자가 몸 안으로 파고듦, 새 계정 첫 작업, 빌드·자동 테스트·사진 확인, PIE 미확인, 커밋 안 함)**:
  - 진우가 방식 "앞으로 못 가게"를 골랐다(자기 몸 충돌 되살리기·상자 놓침은 안 고름).
  - 새 이동 컴포넌트 `UCourierMovementComponent`(캐릭터 생성자 `SetDefaultSubobjectClass`): 상자가 눌려 있고(`bHeldPackagePressing`) 몸 앞면 2cm(`HeldPackageBodyStopGap`) 안까지 밀려오면 그 방향 입력·속도를 뺀다. 그 방향 45° 안 입력은 완전 정지(`BlockedFullStopCos` 0.7, 처음엔 성분만 빼서 소형이 트럭을 따라 초속 2m로 미끄러졌다).
  - 캐릭터: `GetHeldPackageBodyDepth`, `IsHeldPackageBlockingWalk`, `bStopWalkingIntoHeldBox`(명령줄 `-WPNoCarryBodyStop`이면 끔).
  - 테스트: `RESULT wall_body_depth`(클라), `srv_wall_body_depth`(서버, 눌린 동안만), 사진 `fp_wall`·`tp_wall`, `run_autotest.ps1 -Extra`.
  - 결과(끔 → 켬): 벽 끝 깊이 소형 17.8 → -1.3, 중형 63.1 → -0.5, 대형 켬 -2.0cm. 눌린 채 서버 최대 56.2 → 0.0, 72.7 → 3.8, 대형 7.9cm. 관통 0, 상자 유지, 배송 모두 2/2.
  - 클라 `wall_body_depth max`(23~34)는 벽 단계 시작 0.15초에 위 보기 단계의 상자가 내려오는 중 값이다(`pressing=0`). 벽과 무관.
  - 개발 일지: `Docs/DevLog/2026-11-23_wall-box-into-body.md`(전후 사진 3장).
- **17차 (2026-11-24, 걷기 흔들림 50%, 1인칭 어깨 30, 트럭 하차 구르기, 빌드 5번·자동 테스트·영상 확인, PIE 미확인, 커밋 안 함)**:
  - 걷기·달리기: `configure_courier_anim_waddle.py`의 `BODY_MOTION` 0.5(좌우 기울기·옆 쏠림·비틀기·위아래 출렁임). 진우가 미리보기 동영상(지금/50/30%)으로 50%를 골랐다. `V03/Preview/AN_A1_Waddle_*`·`Scurry_*` 16개 재생성, 발 오차 최대 0.2cm. 미리보기 `V03/PreviewCalm50`·`PreviewCalm30`(앞만). 렌더 `run_courier_gait_frames_editor.py`.
  - 1인칭 어깨: `FirstPersonShoulderSpread` 25 → 30(카메라 기준 ±39.9 → ±43.4).
  - 트럭 하차 구르기: `PlayRagdoll(..., bRollAlongGround)`(트럭 하차만 true, 상자 맞음은 15차 그대로). `UpdateRagdollRoll`: 떨어질 때 땅 방향 속도로 굴러가며 땅에 처음 닿은 뒤로 270cm/s² 감속, 땅에서 몸 진행 속도·회전을 맞춤, 벽(WorldStatic·WorldDynamic만, 골반 25cm 위에서) 만나면 멈춤. `bRagdollKeepsRolling`(`-WPNoRagdollRoll`).
  - 결과: 400cm/s 안팎 하차 이동 213~253 → 498~526cm, 구르기 1.4~1.5초, 클라·서버 종료 시각 차 0.1~0.15초.
  - 시행착오 4번(트럭에 맞는 벽 검사, 바닥을 못 찾음, 바닥 판 옆면을 벽으로 봄, 회전·공중 때문에 7.5~10m)은 DevLog에.
  - 테스트: `cli_exit_ragdoll`에 트럭 속도·시간·구르기 끝, 호스트 하차 영상 `rag_exit_###`. 테스트 트럭 하차 속도가 133~454로 들쭉날쭉(정해진 시간만 가속), 두 번은 300 미만이라 레그돌이 안 났다.
  - ffmpeg: `E:\unreal\.wp-claude\tools\ffmpeg\extract\ffmpeg-9.1-essentials_build\bin\ffmpeg.exe`(진우 승인).
  - 개발 일지: `Docs/DevLog/2026-11-24_gait-sway-ragdoll.md`.
  - 진우(결과 영상 보고): "훨씬 낫긴 하다 … 여기까지만 해 놓고 넘어가자." (17차 결과는 커밋 `5f0b032`로 푸시)
- **18차 (2026-11-24, 1인칭 손 재측정·대형 상자 손 위치, 빌드·자동 테스트·기본값 확인, PIE 미확인, 커밋 안 함)**:
  - "손 4~6cm 모자람"은 `hand_to_grip`(손목~그립, 오프셋 섞임) 탓이었다. 손바닥~상자 면 1.2~5.0cm로 진우가 그대로 두기로 했다.
  - 대형 "팔이 상자로 들어감": 팔은 상자 밖(1.5cm 이상)이고, 화면보다 넓은 상자 옆면을 잡은 손이 화면 끝에서 잘려 보였다. 어깨 40·46, 앞면 잡기(반려, 코드 삭제)를 거쳐 대형만 `FirstPersonGripBelowEyeBySize` Z 60(v2b)으로 정했다.
  - 크기별 1인칭 그립 `FirstPersonGripTopInsetBySize`·`NearInsetBySize`·`BelowEyeBySize`, 테스트 인자 `-WPFpSpread/Top/Near/Below=`, 측정 `fp_hand_off_box`·`fp_arm_in_box`·`fp_hand_screen`.
  - **미룸(진우)**: 화면에서 손목 부근이 상자와 겹쳐 보이는 것. 상자 크기·모양이 정해진 뒤 다시 한다.
  - 개발 일지: `Docs/DevLog/2026-11-24_fp-hands-large-box.md`.
- **19차 (2026-11-24, 테스트 트럭 하차 속도, 빌드·자동 테스트 4회, 커밋 안 함)**: 주행 단계를 1.5초 가속에서 480cm/s까지 가속(`DriveTargetSpeed`, 8초 넘으면 FAIL)으로, 하차 전 400 미만이면 다시 가속(`ExitTargetSpeed`)으로 바꿨다. 4회 모두 1.6초에 480 도달, 418~443cm/s에서 내림, 레그돌 4/4, 배송 2/2. 개발 일지 `Docs/DevLog/2026-11-24_test-truck-speed.md`.
- **20차 (2026-11-24, 3인칭 들기 사진 카메라, 진우 지시로 Claude가 빌드 2회, 커밋 안 함)**: "왼쪽 뒤에서 찍힘"은 버그가 아니었다(로그상 보는 방향·몸통·메시·상자 방향 모두 같음, 70°가 거의 옆). 기준을 보는 방향으로 바꾸고 방향 로그(`SRV shot facing`)와 `-WPTpYaw=`를 넣었다. 35°는 상자가 얼굴·손을 가려 진우가 70°로 되돌리게 했다(되돌림은 다음 빌드부터). 개발 일지 `Docs/DevLog/2026-11-24_tp-shot-camera.md`.
- **21차 (2026-11-24, body_profile 이동, 커밋 안 함)**: `body_profile.json`을 scratch에서 `Content/Python/data/`로 복사(SHA-1 같음), `courier_anim_lib.load_body_profile` 기본 경로를 거기로. `verify_body_profile.py`로 새 경로·대기 팔 몸 밖(0.00cm) 확인. 개발 일지 `Docs/DevLog/2026-11-24_body-profile-move.md`.
- **22차 (2026-11-24, 동시 집기 테스트, 진우 지시로 Claude가 빌드 2회, 커밋 안 함)**: 2라운드(클라 먼저)를 늘 호스트가 이기던 원인은 시합 직전 넘어짐 레그돌로 클라가 약 2m 굴러가 집기 한도(225cm) 밖 270cm에 있던 것(`CONTEST_CHECK` 진단 로그로 확인). 일어선 뒤 제자리로 되돌림(`bContestRespot`), 시합 일정 +2초(서버·클라), 판정 `first_asker_wins` 추가. 2회 모두 2라운드 클라 승. 개발 일지 `Docs/DevLog/2026-11-24_contest-grab-test.md`.
- **23차 (2026-11-24, 빌라 호수·층 규칙, 진우 지시로 Claude가 빌드, DA 수정, 커밋 안 함)**: 진우 결정 "기본 일치 + 가끔 어긋남, 어느 층이든". `FDeliveryWorldBand`·`UVillaGenerationDefinition`에 `MisplacedUnitChance`, `AssignDeliveryAddresses`에서 주문마다 확률로 다른 층 문(0이면 난수 안 씀, 예전과 동일). `DA_Round_Test` 구간 0/0.15/0.30…(`configure_misplaced_unit_chance.py`). 검증 `verify_villa_misplaced_units.py`: 0→0/270, 0.3→67/270, 1→270/270, 디코이 0, 결정론 0; 기존 determinism 60/0, door_capacity 실패 0. 실제 경로는 `-WPStartRound=5`(GameMode 명령줄, 새로 추가) 자동 테스트 2회로 확인: 마지막 배치 기준 4/9, 0/8 다른 층(합 24%), 배송 4/4·3/3, 복귀 후 라운드 6. 커밋 `a223ebc` 푸시. 개발 일지 `Docs/DevLog/2026-11-24_villa-unit-floor-rule.md`.
- **24차 (2026-11-24, PIE 미확인 항목 정리, 문서만)**: `Docs/Claude/PIE_CHECKLIST.md`. 진우 확인이 기록된 것은 빼고 영역별(캐릭터·빌라·동네·뒤쪽 라운드·2인)로 묶음. **발견: 걷기·달리기 300/500으로 바꾼 뒤 방해 값을 다시 맞추지 않음**. 잔디깎이 400/540/660(달리기보다 빠름), 바닥 함정 520~600cm(점프로 못 넘을 수 있음), 경비견 280/340. 고칠지는 PIE 뒤 진우 결정.
- **25차 (2026-11-24, 바닥 함정 길이, 진우 지시로 Claude가 빌드, 커밋 안 함)**: 진우 "바닥 함정 길이만, 나머지 둘(잔디깎이·경비견)은 괜찮아". 점프 0.86초(420/중력 1), 넘는 구멍 걸어서 약 325·달려서 약 500cm(`audit_jump_and_trap_lengths.py`). `FloorTrapLengthByLevel` 520/560/600 → 340/365/395. `verify_villa_hazards.py` `JUMP_REACH` 780 → 500, `WALK_JUMP_REACH` 325 추가. BP·맵 2곳 새 값 확인, 방해 검증 오류 0. 개발 일지 `Docs/DevLog/2026-11-24_floor-trap-length.md`.
- **26차 (2026-11-24, 진우 PIE 피드백 1, 빌드 3회(Claude 1·진우 2), 커밋 안 함)**: 걸음 좌우 기울기만 50%(`ROLL_SHARE`, 클립 16개 재생성). 팔 내림 `IdleArmLower` 6 → -4(음수가 몸 쪽, 6은 실제로 바깥이었음), 대기·걷기·달리기 모두(들기·1인칭 제외). 남이 든 택배 잡기 표시 제거(`UpdatePackageFocus`). 들기 힘: 따라오기 15→40, 속도 1500→4000, 가속 6000→60000, 회전 12→30/80→600, 목표 전송 30→60Hz(닿을 때 힘 제한 그대로). 빠른 회전 지연 199→14~31cm(서버 196→8~51). 구르기 몸통만 구동은 진우 반려 → 몸 전체로 되돌림. 테스트: `carry_flick`, `-WPOldCarryDrive`, `-WPIdleArm=`. 개발 일지 `Docs/DevLog/2026-11-24_pie-feedback-1.md`. 상자 맞음 구르기 적용 여부, 경사·계단 구르기, 테스트 트럭 속도 고정은 미정으로 남김. 이어서 팔 -4° 게임 속 영상용 `-WPAnimShowcase`(자동 테스트, 호스트가 1/4 속도로 촬영, 상자는 클라이언트가 돌아와 멈추면 앞에 놓음)와 `scratch/run_showcase.ps1` 추가. 3번 찍어 대기·걷기·달리기·들고 걷기·들고 달리기 영상 완성(빌드는 진우 2회). 커밋 6d6523a.
- **27차 (2026-11-25, 빠른 회전 때 상자가 나중에 혼자 돎, 빌드 3회(Claude), 커밋 안 함)**: 진우 PIE "상자 자체가 돌아버린다"(잡기 표시는 "안 뜬다. 좋다"). 원인: 회전 구동 속도 상한 720°/s라 빠른 휘두르기에 방향이 뒤처지고 멈춘 뒤 따라잡음. `HeldPackageRotationRate` 30→60, 회전 속도 상한 4π→12π. 대형 2회: 멈춘 뒤 남는 각도 3~12°→0°. 몸 회전 속도 미리 더하기(+다듬기)는 더 나빠서 버림(코드 지움). 테스트: `carry_flick`이 목표 방향 기준 `max_turn_behind`, `turn_left_at_stop`, 서버 `max_turn_behind`; `-WPCarryTurnRate=`, `-WPFlickFrames`(호스트 1/4 속도, 1인칭 0.1초마다). 개발 일지 `2026-11-25_carry-flick-turn.md`. PIE로 볼 것: 실제 마우스 느낌, 벽에 대고 돌릴 때 뻣뻣함, 2인 서버 쪽 어긋남.
- **28차 (2026-11-25, 드림코어 룩 조사, 코드 변경 없음)**: 진우 "이제 맵 때깔 좀 맞추자… 드림코어 느낌 보고 학습해봐". Steam 게임 7개(Dreamcore, Rabbit Hole, POOLS, Millennium Dream 등)와 YouTube 영상 2개를 보고 `Docs/Claude/DREAMCORE_LOOK.md`에 정리(정의, 빛·색·공간·소품·효과, 작품별 메모, 맵별 후보). 다음: 지금 맵 기준 사진 → 룩 미리보기 2~3개 → 진우 선택. 진우 요청: **선택지를 줄 때는 사진을 몇 장씩 붙여서**. 결정: 밖은 B(바랜 파스텔)지만 새벽 어둠 + 주황 가로등·안개, 실내(빌라·창고)는 D(형광등·타일·꽃무늬 벽지·긴 복도), 눈·문구 가끔. 추가 결정:
  - 동네는 미국식 교외(똑같은 집 반복)
  - 짙은 안개
  - 형광등: 빌라는 노르스름하고 오래된 빛, 창고는 하얗고 차가운 빛
  - 항상 같은 새벽(시간 흐름 없음)

  라운드별 변화와 빌라 겉모습은 미정.

  미리보기 1차(진우 "미리보기부터"): `Content/Python/run_look_preview_editor.py` 추가(실행 래퍼 `scratch/run_look_preview.ps1`, 저장 없음).
  - 동네: 해를 지평선 아래로, 하늘빛 0.06, 짙은 볼류메트릭 안개 0.15, 도로 칸마다 주황 가로등, 수동 EV 2.
  - 빌라: 노르스름한 등(×3, 반경 ×1.6), 실내는 하늘빛 0·안개 거의 0, 색 보정, 임시 단색 벽·붉은 카펫.

  사진은 `Saved/CarryShots/look/`와 개발 일지에 있다. 창고는 벽이 없어서 미리보기를 못 했고, 파스텔 집색도 아직이다.

  미리보기 2차(진우 선택: EV 2, 안개 0.3 + 빛 번짐 크게, 집 H2, 빌라 V2):
  - `NeighborhoodGenerator`
    - 집: 박공 상자집(큐브 45° 박공 + 지붕판 2장), 파스텔 5색(칸 해시로 고름), 창 7개, 60%는 창 하나가 켜짐.
    - 빌라 겉: 최소 6층 콘크리트 타워, 같은 창 반복, 층마다 턱, 켜진 창 8%.
    - 새 컴포넌트: `HouseWallVariantMeshes`, `WindowMesh`, `LitWindowMesh`, `WindowTrimMesh`, `VillaLedgeMesh`.
  - `M_NeighborhoodEmissive` 머티리얼 생성.
  - 현관등은 미리보기에만 있다. 빌드는 진우 2회.
  - 남은 것: 실제 맵 조명 적용(가로등·안개·PPV·현관등), 빌라 실내 재질, 창고 실내, 라운드별 변화.

  미리보기 3차(진우 요청 6가지):
  - 집: 크림·세이지 벽, 산호 지붕, 작은 어두운 창, 흰 길.
  - 빌라 타워: 2200×2000, 앞 900, 최소 60층.
  - 창 불빛: 모든 창이 무작위로 켜지고 꺼짐(`M_NeighborhoodWindow`, `UpdateWindowLights`, 평균 10%, 집당 최대 2, 타워 최대 12%, 8~40초, 서버 시간 기준).
  - 흰 피켓 울타리와 뾰족 아치 대문. 막는 판정은 `FenceCollisionMesh`.
  - 초원 `MeadowMesh`.
  - 가로등 미리보기 값: 머리 50cd, 퍼짐 넓게.
  - 빌드 오류 C4458(`Owner`)을 고쳐서 진우가 다시 빌드했다.

  PIE로 볼 것: 울타리 판정, 대문 통과, 60층 타워 프레임.

  미리보기 4차:
  - 반영: 풀(블렌더 풀 포기, `M_NeighborhoodGrass`, HISM 1.2m 간격), 울타리 180, 흰 아치 대문(번지판 매달기, `GetHousePlateLocation` 맞춤), 가로등 380cd, 안개 3가지 비교.
  - 진우 결정: 안개 3(옅게), 대문·울타리 OK, 풀은 Fab 무료 Cozy Nature(ATRV Studio)의 풀만.
  - 진우가 할 일: Fab 라이브러리 추가 → 프로젝트에 넣기.
  - 그다음 나: 풀 메시를 `GrassClumpMeshes`에 연결(생성기는 최대 3종을 섞어 심도록 이미 고쳤음, 빌드 전).
  - 고친 것: 대문 밖 길 위 풀(빌드 전).

  미리보기 5~9차 (풀):
  - Cozy Nature 풀 연결(`GrassClumpMeshes`). 노란 끝은 MID로 초록(팩 원본은 그대로).
  - 먼 풀: 바닥 텍스처 방식은 진우가 반려("이런 방식 말고") → 두 겹 풀로.
    - 가까운 풀: 60m까지.
    - 먼 풀: 55~250m, 마지막 LOD 고정, `MinDrawDistance`.
  - 진우 선택 **C**: 파스텔 초록, 0.45~0.7배, 28cm / 먼 풀 1.1~1.6배, 90cm.
  - 사양(렌더 클라이언트 720p 3070Ti): 풀 없음 9.0ms → C 9.2ms(평균).
    - 끊김은 도착 직후 다시 심기 때문이다(0.4~1.4초).
    - 고침: 배치 해시와 0.5초 지연 한 번 심기(빌드 전).
  - 옵션: 자동 테스트 `-WPGrassPerf`, `-WPNoGrass`, `-WPGrassSpacing=` 등. 측정 스크립트 `scratch/run_grass_perf.ps1`.
  - 쓰지 않는 `M_NeighborhoodMeadow` 삭제.
  - 커밋 전에 할 일: `Docs/ThirdPartyCredits.md`에 Cozy Nature(ATRV Studio, Fab 무료) 추가. (했음, 커밋 0f2a19b)

  맵 적용(진우 "좋아, 맵에 적용", 커밋 0f2a19b 뒤):
  - 생성기 가로등·현관등(`bNightLights`, 끄는 옵션 `-WPNoNightLights`, `-WPNoLampGlow`, `-WPLampGlowRadius=`).
  - 빌라 천장등(색, ×3, ×1.6)과 실내 단색(`bInteriorColors`).
  - 맵 `L_Neighborhood` 새벽 조명·안개·PPV(`configure_neighborhood_dawn_look.py`).
  - 사양: 다 켜고 10.5ms(풀만 9.2ms). 측정 스크립트 `scratch/run_light_perf.ps1`.
  - 커밋 cc29ded 푸시(맵, VillaModule 실내색, 조명 옵션).
  - 남은 것: 라운드별 변화, 빌라 겉모습(타워) 안쪽 입구 연결 확인, PIE로 실제 플레이 느낌.

  창고 실내(진우가 사진 보고 **B 바랜 사무 창고** → "그대로 맵에 적용", 개발 일지 `2026-11-25_warehouse-interior.md`):
  - 새 머티리얼 `M_WarehouseTile`(월드 좌표 타일·줄눈·체크, `configure_warehouse_tile_material.py`).
  - 미리보기 `run_warehouse_preview_editor.py` + `scratch/run_warehouse_preview.ps1`(후보 A/B/C, `map`이면 저장된 맵을 찍음).
  - 맵 `DeliveryTestMap`(`configure_warehouse_interior.py`, `WH_*` 액터, 다시 돌리면 새로 지음):
    - 26×32m, 천장 5m. 연두 징두리 140cm + 진녹 띠, 하늘빛 흰 벽, 60cm 천장 타일.
    - 매립등 63개 + 막대 조명(220cd, 그림자 없음, 무버블). 트럭 앞 셔터.
    - 기존 `Floor`는 체크 머티리얼로 바꿈. 해·하늘빛 0. `WH_PostProcess` 수동 노출 -1.
    - MI 8개는 `/Game/Warehouse/Materials/`.
  - 코드 변경 없음(빌드 필요 없음). 커밋 안 함.
  - 체크무늬 버그(마스크 R·G 기본 켜짐) 고침, 머티리얼만 다시 만듦. 진우 요청으로 눈높이 18곳 사진(`t01`~`t18`)을 찍어 보냄.
  - PIE로 볼 것: 벽·천장 충돌, 손전등, 조명 사양.
  - 2차(2026-11-26, 진우 요청 7가지, 개발 일지 "2차 수정"):
    - 출발 셔터를 키우고 옆에 버튼을 달았다(터미널을 옮김). 맞은편 벽에 들어온 문, 그 앞으로 PlayerStart를 옮겼다.
    - +y 벽에서 나오는 컨베이어 2대와 필수(빨강, Warehouse_01~12)·선택(파랑, 13~24) 구역을 만들었다.
    - 등을 63 → 32로 줄였다. 테스트 존 4개와 놓인 캐릭터를 지웠다.
    - 코드: `EPackageSpawnArea`, `ADeliveryPackageSpawnPoint::SpawnArea`, GameMode 구역별 스폰. **빌드 전**이고, 빌드 뒤 `configure_warehouse_interior.py`를 다시 돌려야 구역 값이 들어간다.
    - 트럭 그림자: 노멀 문제. 블렌더 `fix_box_shading`과 UE LOD `recompute_normals` 끄기로 해결하고 재임포트했다.
    - 주의: `configure_round_definition.py`는 창고 스폰 지점이 없으면 옛 위치에 새로 만든다(지금은 01~18이 다 있어서 안 만듦).
    - 빌드 뒤: 구역 값 넣음, 2인 자동 테스트 통과(출발·배달 2/2·복귀). 필수 상자가 뒷줄부터 나오는 정렬 버그(FName 숫자 꼬리) 고침(빌드·확인 완료: 필수는 01·02, 선택은 13부터).
    - 나중에 할 것(진우 2026-11-26): ② 상점을 만든다(위치·파는 것·화폐는 아직 안 정함).
    - ① 튜토리얼 전광판(2026-11-26): `AWarehouseInfoBoard` + `UWarehouseInfoBoardWidget`(코드로 만든 UMG, Build.cs에 Slate·SlateCore 추가). 진우 선택: TV 모양, 셔터 벽(1094, -400, 290). 맵에 배치, 빌드 뒤 사진으로 확인함. 진우: "지금 저 TV 내용 바꾸긴 해야 하는데 일단 한 번 올리고 이후에 바꾸자" → **문구 바꾸기 남음**. 문구는 인스턴스 Details(Title, Sections)에서 고칠 수 있다.

  게임 중 HUD: 송장 종이(2026-11-26, 개발 일지 `2026-11-26_paper-hud.md`):
  - 진우가 목업 A VHS·B 송장·C PDA 중 B를 골랐다.
  - `UDeliveryPaperHUDWidget`(코드로 만든 UMG): 오늘의 배송 쪽지와 평점 도장, 체력 쪽지, 송장 라벨, 결과 영수증.
  - `UInteractionPromptWidget`: WBP 없이 쓰면 노란 테이프.
  - BP 전환은 `configure_paper_hud.py`가 한다. 옛 WBP_DeliveryHUD와 WBP_PackageInteractionPrompt는 남겨 두었다.
  - 글꼴 Noto Sans KR·나눔펜(`/Game/UI/Fonts`, OFL, 크레딧·Docs/Licenses).
  - 디버그 화면 출력 3개의 기본값을 false로 바꿨다(진우 결정).
  - 자동 테스트 옵션: `-WPShotUI`(UI 포함 스크린샷), `run_autotest.ps1 -Cmds`(콘솔 명령). 배달 맵 도착·결과 스크린샷 추가.
  - 실제 게임이 미리보기 캡처보다 약 3스톱 밝다. 창고 노출을 -4로 바꿨다. **동네도 실제 게임 밝기 확인 필요.**
  - 빌드 뒤 확인: 디버그 끄기, 도장, 스티커, 배달 맵 스크린샷. 영수증 중복 줄은 `RoundResultBodyText`로 고침(빌드·확인 완료).
  - 동네 노출: 진우가 -2를 골라서 거리 EV 2 → 0, 빌라 실내 3 → 1(`configure_neighborhood_dawn_look.py`). `-WPExposureSweep`은 시야·타이밍 문제로 아직 못 씀.
  - 커밋 85eef47 푸시.

  메인 메뉴(2026-11-26, 개발 일지 `2026-11-26_main-menu.md`):
  - **시작 맵**: 진우 요청으로 `GameDefaultMap`을 다시 창고(DeliveryTestMap)로 돌렸다. 메인 메뉴는 "메뉴로 나가기"나 L_MainMenu를 직접 열어서 쓴다.
  - 진우 결정: 접속은 일단 IP(나중에 Steam), 창고가 로비, 모양은 A 클립보드 지시서.
  - 코드: `AMainMenuGameMode`, `AMainMenuPlayerController`(-WPMenuShot, -WPMenuAction=host|join:주소), `UMainMenuWidget`.
  - 게임 인스턴스가 접속 실패 이유를 받아 둔다. Build.cs에 Sockets를 더했다.
  - 맵 `L_MainMenu`(`configure_main_menu_map.py`, 창고 복사본 + MenuCamera). `GameDefaultMap` = L_MainMenu.
  - 두 프로세스로 방 만들기 → 참가 127.0.0.1 → Join succeeded를 확인했다.
  - 정렬·어둡게 띠·예시 문구·포커스 다듬기(빌드·사진 확인 완료).
  - 설정·일시정지(진우 "싹 다 만들어줘"):
    - `UWeirdPackageGameUserSettings`: 밝기, FOV, 음량, 감도, Y 반전, 닉네임. DefaultEngine.ini에 등록했다.
    - `USettingsPanelWidget`(Slate, 메뉴와 일시정지가 같이 씀), `UPauseMenuWidget`(Esc, 에디터에서는 P).
    - 메뉴로 나가기와 게임 종료를 넣었다. 방 만들기와 참가에 `?Name=`을 붙인다.
    - 사진으로 확인했다. 메뉴 나가기는 종료 코드 0, 자동 테스트(일시정지 포함)는 통과했다.
    - 닉네임: 참가자는 엔진이 `GetNickname()`(컴퓨터 ID)으로 덮어써서 `UWeirdPackageLocalPlayer`를 만들었다(LocalPlayerClassName). 빌드 뒤 참가자가 Courier01로 들어오는 것을 확인했다.
    - 남은 것: 키 바꾸기, 실제 마우스로 눌러 보기, 적용한 값이 실제로 바뀌는지.
  - 남은 것: 실패 메시지 화면 확인, 패키징 쿡 목록, 외부 접속 포트 포워딩(나중에 Steam).
  - 커밋 c6c587d 푸시.

  배송 일지·마감 확인 창(2026-11-26, 개발 일지 `2026-11-26_paper-journal.md`):
  - 진우가 A 클립보드 장부를 골랐다.
  - `UDeliveryJournalWidget`·`UDeliveryJournalEntryWidget`·`UDeliveryRoundEndConfirmationWidget`가 WBP 없이 코드로 그린다.
  - 공용 부품은 `PaperWidgetStyle.h`에 있다.
  - BP 전환은 `configure_paper_journal.py`가 한다.
  - `-WPJournalShot`으로 찍었고, 자동 테스트도 통과했다. 커밋 9f2ce20 푸시.
  - **진우(2026-11-26): 지금까지 만든 UI(HUD, 메뉴, 설정, 일시정지, 일지)는 프로토타입이다. 나중에 다시 손본다.**

  상점 1단계(2026-11-27, 설계 `Docs/Claude/SHOP_DESIGN.md`, 개발 일지 `2026-11-27_shop.md`):
  - 진우(2026-11-27): "이후에 고쳐야 한다는거 알고만 있고. 일단 올려줘." PIE 확인 전에 올렸다. 아래 남은 것은 나중에 고친다.
  - 정한 것
    - 배송 수당이 팀 지갑으로 들어간다. 필수 100, 선택 70이고, 파손된 택배는 ×0.5, 여기에 평점÷3(0.5~1.6배)을 곱한다.
    - 창고 카탈로그에서 주문하면 상자로 나오고, 연 사람에게 적용된다.
    - 라운드를 넘어 남고, 게임 오버면 초기화된다.
    - 진우: "수치를 이후에 바꿀 수 있다는거 알아두고". 수치는 DA, GameState, 컴포넌트 기본값에 있다.
  - 만든 것
    - 스태미나(달리기, 점프), `UCourierStatsComponent`, `FCourierUpgradeState`.
    - GameInstance 저장(플레이어 고유 ID별), `Heal`·`SetMaxHealth`, [H] 회복 키트.
    - `TeamMoney`와 `PayRoundEarnings`, 영수증의 수당 줄.
    - `AShopCatalogTerminal`, `AShopItemBox`, `UShopCatalogWidget`, `UShopItemDefinition`(DA 4개, `/Game/Shop`).
    - 창고 입구 벽의 상점 코너(`build_shop`).
    - HUD의 스태미나 칸, 키트 수, 팀 지갑.
  - 빌드: 진우가 "Claude가 빌드해"라고 해서 Claude가 했다.
  - 확인: `-WPShopShot -WPShopMoney=2000` 2인 자동 테스트를 통과했다.
    - 주문, 상자, 적용, 맵 이동 뒤 유지, 수당 정산이 모두 맞았다.
  - 남은 것
    - PIE에서 직접 확인: 단말기 [E], 마우스 주문, 상자 열기, 스태미나 바닥, [H] 회복.
    - ~~단말기와 상자 모양은 임시다.~~ → 12-09 자판기·플라스틱 통.
    - 2단계 품목: 손수레, 완충재, 테이프, 밝은 손전등, 평점 보험, 주소 스티커, 꾸미기.
    - ~~L_MainMenu(창고 복사본)에는 상점 코너가 없다.~~ → 12-02에 들어감.

  상점 2단계(2026-11-27, 개발 일지 `2026-11-27_shop.md` 2차, PIE 전에 진우 요청으로 올림):
  - 진우가 고른 것
    - 도구(손수레 빼고)와 꾸미기.
    - 소모품은 "도구 칸 + 키"로 쓴다.
  - 만든 것
    - 완충재: `ApplyCushion`, 충격 ×0.5, 출발 스냅샷에 실어 배송 맵에서도 남는다.
    - 테이프: `RepairDamage`, 감점 환불, 매니페스트 파손 해제.
    - 도구 칸: [1]/[2]로 고르고 [G]로 쓴다. HUD 셋째 줄에 보인다.
    - 밝은 손전등: `ApplyShopLook`.
    - 유니폼 색: 카탈로그 6색, `CUSTOM_UniformColor`, `ResetRun` 뒤에도 남는다.
    - 품목 DA는 모두 8개다.
  - 빌드는 진우가 했다(2회).
  - 확인: 2인 자동 테스트를 통과했다(주문, 적용, 손전등 8400, 유니폼 노랑, 완충재 유지, 테이프 수리).
  - 남은 것
    - PIE에서 [1]/[2]/[G] 직접 써 보기와 색 버튼 마우스 클릭.
    - 유니폼 색이 고른 색보다 옅다(재질이 흰색과 섞는 듯).
    - ~~카탈로그 8줄은 스크롤해야 다 보인다.~~ → 12-09 탭 세 개(진우 선택).
    - 완충재를 감은 상자의 겉모습이 그대로다.
    - 손수레는 나중에 따로 한다.

  키 바꾸기(2026-12-01, 개발 일지 `2026-12-01_key-rebinding.md`, PIE 전에 진우 요청으로 올림):
  - 만든 것
    - `WPKeyBindings`에 15개 키(IMC 10개, 컨트롤러 5개). Esc·P는 고정.
    - `GameUserSettings::KeyOverrides`에 저장한다.
    - `IMC_Player` 복사본을 `UWeirdPackageLocalPlayer`가 들고 있다.
    - 컨트롤러는 `AnyKey`로 받고 입력을 먹지 않는다.
    - 화면 표시는 `ReplaceKeyLabels`로 바꾼다.
    - 설정 창에 키 줄과 맞바꾸기를 넣었다.
  - 빌드는 진우가 했다.
  - 확인: `-WPPauseShot -WPKeyTest` 2인 자동 테스트. 매핑 R·Ctrl, 안내 문구 [R]·[K], 맵 이동 뒤에도 적용, 기존 흐름 통과.
  - 주의
    - 엔진이 종료할 때 GameUserSettings를 저장해서 테스트 키가 `Saved/Config/WindowsEditor/GameUserSettings.ini`에 남았다. 그 줄은 지웠다.
    - 테스트가 키를 되돌리는 코드(일시정지 사진 6단계)는 12-01 TV 작업 빌드에 들어갔다(그 뒤로 `-WPKeyTest`를 실제로 돌려 보지는 않았다).
  - 남은 것: PIE에서 직접 바꿔 보기(맞바꾸기, Esc 취소, 바꾼 키로 실제 조작).

  TV 안내판 다시 쓰기(2026-12-01, 개발 일지 `2026-12-01_tv-board-pages.md`):
  - 쪽 구성: 1쪽 첫 배송·평점과 수당, 2쪽 이상한 택배·조작, 3쪽 창고 상점·도구.
  - `Pages`와 `PageSeconds` 15초로 넘긴다. 제목 옆에 1/3을 붙인다. 키는 괄호로 적어서 바뀐 키로 보인다.
  - 글자는 소제목 52, 본문 42다.
  - 빌드는 진우가 했다(3회).
  - 확인: `-WPBoardShot`으로 세 쪽을 게임 화면으로 찍었고, 줄 끊김도 없앴다.
  - 남은 것: PIE에서 넘김 보기, 바뀐 키 표시 보기.
  - 진우는 이걸 보고 "가독성이 별로"라며 스토리로 설명하자고 했다. 아래 스토리 TV로 바꿨다. 창고에는 이제 `AWarehouseTv`가 있고, `AWarehouseInfoBoard`(세 쪽)는 코드에만 남아 있다.

  스토리와 창고 TV(2026-12-01, `Docs/Claude/STORY.md`, 개발 일지 `2026-12-01_story-tv.md`, 진우: "나중에 다듬기로 하고" 올림):
  - 진우가 정한 것
    - 바탕은 새벽에만 있는 동네(새벽동), 분위기는 코믹 위주.
    - 첫날 TV는 소리 있는 발표식 튜토리얼, 둘째 날부터는 아침 조회. 자리마다 안내문, 일지에 업무 수첩.
    - 발표는 A VHS 교육 테이프, 목소리는 뽀로롱. 초안은 "이대로 진행".
  - 만든 것
    - `AWarehouseTv`와 `UWarehouseTvWidget`: 첫날 12장 교육 영상(타자 자막, 뽀로롱·띵동·징글), 2일차부터 조회.
    - GameState `DeliveryDay`와 `-WPTvDay`, 매니페스트 `HandlingRule`.
    - 그림과 소리 원본은 `SourceArt/tv_tutorial`이다. `make_tv_tutorial_art.py`로 만들고 `render_tv_tutorial_art.ps1`로 찍는다.
    - 가져오기는 `configure_tv_tutorial_assets.py`를 `run_tv_tutorial_assets_editor.py`(에디터 실행)로 돌린다. `/Game/UI/TvTutorial`에 텍스처 14, 소리 3, `M_TvScreen`(발광, `ScreenGain` 3)이 들어간다. 이 스크립트는 커맨드릿에서 Slate assert로 멈춘다.
  - 빌드는 진우가 했다(3회).
  - 확인
    - `-WPTvShot`으로 교육 영상 1·4·7·12장을, `-WPTvDay=2`로 조회 화면을 게임 화면으로 찍었다.
    - 밝기는 흰 글자 134 → 194.
  - 남은 것
    - ~~다음 단계: 자리마다 안내문, 일지 업무 수첩~~ → 아래에서 했다.
    - PIE에서 소리 듣기(자동 테스트는 -nosound).
    - 조회 메모에 특산 택배가 두 종류 이상이면 매점 소식 줄이 잘린다.
    - 메인 메뉴 맵 TV.

  안내문과 업무 수첩(2026-12-01 저녁, 개발 일지 `2026-12-01_story-tv.md` 2차, 커밋함):
  - 만든 것
    - `AWarehouseSign`과 `UWarehouseSignWidget`: 종이 판, 색 띠, 큰 줄과 작은 줄, 기둥 선택, `M_TvScreen` 사용.
    - 창고 `build_signs`가 6개를 놓는다. 밝기는 `SIGN_BRIGHTNESS` 2.4로 스크립트에서 정한다.
    - 일지 탭은 배송 장부, 업무 수첩(열 때 바뀐 키로 다시 만듦), 특산 택배 도감이다. `SelectTab`.
  - 빌드는 진우가 했다. 한 번은 반영이 안 됐고, 한 번은 C2248과 LOCTEXT_NAMESPACE 위치 때문에 실패해서 고쳤다.
  - 확인: `-WPSignShot`으로 안내문 6개, `-WPJournalShot`으로 수첩과 도감 탭을 게임 화면으로 찍었다.
  - 남은 것 (진우: "올려주고 나중에 고치자. 저 안내문이랑 뭐 싹 다." → 스토리·TV·안내문·수첩을 나중에 한꺼번에 다듬는다)
    - PIE에서 탭 누르기와 안내문 읽히는 거리 확인.
    - 안내문 작은 줄이 작다.
    - TV 소리 크기와 느낌, 조회 메모 매점 소식 줄 잘림, 메인 메뉴 맵 TV.
  - **다듬기 1 (2026-12-02, 개발 일지 `2026-12-02_polish.md`, 커밋 안 함)**: 안내문을 한 단어로(필수 택배, 선택 택배, 트럭 선반, 출발 버튼, 매점, 출입문), 작은 줄 없앰. 트럭 선반은 트럭 뒤 창고 벽(X0, 300×96). `bFirstDayOnly`: 매점·출입문·트럭 선반은 2일차부터 숨김. `TextScale`·`LineScale` 추가. `-WPSignShot`은 5 m 눈높이 사진도 찍음.

### 다듬기 모음 (2026-12-02~, 진우: 하나씩 하면서 바꿀 수 있음)
- 2 조회 메모 잘림: 한 줄 목록 + ScaleBox(줄이기만), 5종도 안 줄고 다 들어감, `-WPTvAllKinds` (커밋 안 함).
- 2-1 특산 택배 힌트 줄이기 (진우: "힌트가 많어", 빌드·자동 테스트 완료, PIE 미확인, 커밋 안 함)
  - 각자 이상 현상을 직접 봐야(들고 있거나 15 m·시야 60°·안 가림, 8초 안에 돌아봐도 됨) 알게 된다. 기록은 각 컴퓨터 GameInstance `WitnessedPackages`, 판 번호 `RunId`(GameState 복제, ResetRun에서 새로)가 바뀌면 잊는다.
  - 알게 된 뒤에도 이름만: 탄산음료, 유리 공예품, 생화, 골동품 거울, 봉제 인형. 모르는 건 조회 `??? ×N`(한데 묶음), 도감 회색 `???`. 도감엔 "본 것: …"만.
  - 교육 테이프 7번 대사와 슬라이드(물음표 상자 5개), 매점 소식 1번도 바꿈. 테스트: `-WPWitnessShot`(-WPAutoTest 없이, `scratch/witness_shot.ps1`), `-WPTvKnownAll`.
  - 상자 라벨(`ExteriorLabel`)도 물건 이름만으로 맞춤(`configure_package_labels.py`, DA 5개). "통풍 필요", "파손 주의" 등 삭제.
- 3 메인 메뉴 맵 (빌드·촬영 완료, 커밋 안 함): `configure_main_menu_map.py` 재실행으로 지금 창고 복사(옛 안내판 없어짐). 메뉴에선 TV가 `StartIdle()` 대기 그림 `T_TvIdle`만(소리 없음, 진우: "대기 화면").
- 4 TV 소리 (빌드·진우 PIE 확인 완료, 커밋 안 함): 띵동·징글 삭제(뽁뽁만), `SoundVolume` 0.4, 설정 전체 음량을 모든 오디오 장치에(PIE는 월드마다 장치가 따로라 안 먹었음).
- 5 유니폼 색 옅음 (에셋·사진 확인 완료, PIE 미확인, 커밋 안 함): 매점 6색이 sRGB 숫자인데 선형으로 들어가 옅었음. `configure_shop_items.py`가 `UNIFORM_COLORS_SRGB`를 선형으로 바꿔 저장(`DA_Shop_UniformColor`만 바뀜). 노랑은 그대로(진우: "6색 바로잡기만"). 테스트 `-WPUniformShot`.
- 6 완충재 표시 (빌드·자동 테스트 완료, PIE·멀티 미확인, 커밋 안 함): 진우 "b로 가자" → 모서리 보호대 8개 + 흰 띠. `SM_CushionPad` 하나를 `ADeliveryPackage::RefreshCushionVisual`이 크기 맞춰 붙임(`OnRep_Cushioned`, BeginPlay, ApplyCushion). 에셋 `/Game/Shop/Cushion`, `run_cushion_assets_editor.py`. 테스트 `-WPCushionShot`(단독).
- 7 손수레 안내 글 (빌드·자동 테스트 사진 완료, PIE 미확인, 커밋 안 함): 진우 "A 아래 가운데" → 미는 동안 안내 위젯을 카메라에 붙여 화면 높이 `CartPromptScreenHeight` 0.86에. 테스트 `scratch/cart_shot.ps1`.
  - **발견**: `-WPCartShot`에서 수레가 트럭 경사로를 못 올라 짐칸 고정 실패(2번 연속, 12-02엔 통과). 원인 미확인. 서버 쪽 문제라 안내 글 변경과 무관.
- 8 손수레 계단·경사로 (12-09 완료, 자동 테스트 통과, PIE 미확인, 커밋 안 함, 개발 일지 `2026-12-02_polish.md` 10절)
  - 고친 것: `ADeliveryHandCart::DrivePushed` 앞쪽 바닥 샘플(`LookAhead`)과 진행 방향 샘플, `MaxStepUp` 45, 벽 안에서 시작한 트레이스 무시. 급히 돌 때 수레가 빙 돌아옴(`SwingYaw`, `SwingRate` 150°/s, 진우 선택). 도는 동안은 걸림 판정 안 함.
  - 결과: 트럭 경사로, 반 꺾인 계단, 곧은 계단(12-09, `-WPStartRound=6`로 여러 층 빌라, `cart_stair.ps1`의 `$StairExtra`) 왕복 통과. `cart_shot.ps1` 회귀 통과(짐칸 고정, 출발, 도착).
  - 진우 결정(12-09): 계단에서 놓은 수레가 12 m 미끄러지는 것은 "그대로 둘게".
- 9 콘솔 치트 `WP…` 15개 (Claude 빌드, 단독·멀티 자동 테스트 완료, PIE 미확인, 커밋 안 함, 개발 일지 `2026-12-08_cheats.md`)
  - `UWeirdPackageCheatManager`. 클라이언트 → `ServerRunCheat` → 서버 `RunOnServer`, 답은 `ClientCheatMessage`가 오른쪽 위에 직접 그림(`UDebugDrawService`). 비Shipping만.
  - `WPRating`은 GameInstance에도 저장(안 하면 출발 때 되돌아감).
  - 테스트 `-WPCheatShot`, `scratch/cheat_shot.ps1` (`$Multi = $true`면 리슨 서버 + 클라이언트).
  - 사용법 문서 `Docs/치트.md` (예시, 자주 쓰는 조합).
- 10 창고 TV 멀리서 보이게 (Claude 빌드, 자동 테스트 사진 완료, PIE 미확인, 커밋 안 함, 개발 일지 `2026-12-02_polish.md` 8·9절)
  - 진우 "A 1.4배"로 키웠다가 같은 날 되돌림(진우: "크기 문제는 아닌 것 같아"). `ScreenSize` 480×270, `SubtitleFontSize` 64 (C++ 기본값, 창고·메인 메뉴 맵 둘 다). 높이 z 290.
  - **진짜 원인**: 위젯 렌더 타깃에 밉맵이 없어 멀리서 픽셀을 건너뛰어 글씨가 깨짐. `M_TvScreen`에 커스텀 노드(`FootprintAverage`)를 넣어 화면 픽셀 하나가 덮는 그림 픽셀을 최대 10×10번 평균 냄. 간판(`AWarehouseSign`)도 같은 머티리얼이라 같이 나아짐.
  - 머티리얼: `configure_tv_tutorial_assets.py`의 `make_screen_material`, 머티리얼만 다시 만들 땐 `fix_tv_screen_filter.py`(커맨드릿). 커맨드릿에선 셰이더 통계가 0이라 게임에서 확인함. 이전 에셋 백업 `E:\unreal\.wp-claude\scratch\backup\M_TvScreen.before_filter.uasset`.
  - 자막: "상자 반장:"을 위 한 줄로, 상자 좌우 여백 60. 조회 메모 칸 아래 여백 330.
  - 시험 인자 `-WPTvScale=`, `-WPTvSubtitle=`, `-WPTvDistances`(단독, 5·12·24.5 m 사진 후 종료). `scratch/tv_size.ps1`, `tv_sheet.ps1`.
- 11 배달 동네 풀 최적화 (Claude 빌드, 자동 측정·사진 완료, PIE 미확인, 커밋 안 함, 개발 일지 `2026-12-09_grass-perf.md`)
  - 진우: "풀을 지울 수는 없거든… 다른 방법으로 최적화". 원인: Lumen HWRT 장면에 풀 86만 포기 → 5% 프레임 49 ms 튐.
  - `ANeighborhoodGenerator::bGrassInLumenScene` false(레이 트레이싱·거리장·Lumen 제외), `GrassWindDistance` 3000(먼 풀은 WPO 끔), `ApplyGrassRenderCost`. 풀 자리 고르기 `ParallelFor`(심기 380 → 210 ms).
  - 결과 1080p: 평균 11.3 → 8.5~9.4 ms, 느린 5% 48.6 → 11~12.5 ms (풀 없음 7.9 / 8.9).
  - 시험 인자 `-WPGrassOld`, `-WPGrassLumen`, `-WPGrassWind=`, `-WPNeighborhoodSeed=`, `-WPPerfShot`, `-WPPerfDump`. 결과 줄 `cli_delivery_threads`. `Build.cs`에 RenderCore, RHI 추가. 스크립트 `scratch/grass_perf2.ps1`, 조사 `audit_grass_cost.py`.
  - 추가(진우 "최적화 더 할 수 있나?"): 측정 속 ~400 ms 멈춤은 자동 테스트 스크린샷 프레임(`HITCH` 로그로 확인, 실제 플레이엔 없음).
  - ISM 시험 `-WPGrassISM`(풀 배열 타입은 `UInstancedStaticMeshComponent`로 바꿈, 기본은 여전히 HISM): 렌더 스레드 약 -1 ms지만 가까운 풀이 짧고 납작해 보여서 채택 안 함. 원인은 바람, GPU LOD, 먼 풀 층이 아님(미해결).
  - 풀 층을 한 프레임에 하나씩 넣기(`PendingGrass`, `AddNextGrassLayer`, `GrassAddTimer`, 진우 빌드, 측정 완료): 가장 긴 프레임 약 210 → 65 ms(층마다 33~55 ms, 4프레임). **넣는 함수의 시간만 잰 값이라 틀렸다. 12-27 "동네 도착 직후 끊김"에서 다시 고쳤다.**
  - 동네 맵 풀 외 비용 조사(12-09 완료, 바꾼 것 없음): 조용한 상태에서 base 8.5~9.7 ms, SW Lumen 10.5(더 느림), VRS 끔 9.7, 볼류메트릭 안개 끔 10.4, 빛번짐 끔 8.1, 밤 조명 끔 8.2. 모두 같은 설정 반복 차(약 1 ms) 안이라 모습 바꿀 이유 없음. 남은 렉은 PIE 탓일 가능성(개발 일지 `2026-12-09_grass-perf.md`).
    - 클라이언트만 트레이스: `$ClientExtra = "-trace=cpu,gpu,frame -statnamedevents -tracefile=…"`(서버와 같은 인자면 서버가 파일을 먼저 잡음). 분석은 `UnrealInsights.exe -OpenTraceFile=… -NoUI -AutoQuit -ExecOnAnalysisCompleteCmd="@=export.rsp"`, `TimingInsights.ExportTimerStatistics file.csv -threads=RenderThread* -startTime= -endTime= -sortBy=TotalInclusiveTime`. 측정 구간은 트레이스 시작(로그 열린 시각)부터 도착+4~12초.
    - 트레이스에서 본 것(경합 상태라 비율만): 렌더 스레드는 가시성 작업 대기(InitViews), RDG 임시 리소스 할당(매 프레임 텍스처 생성 약 13개), Lumen 장면 갱신, 프리미티브 갱신 순. GPU는 Lumen(스크린 프로브, 장면 갱신), VRS(ContrastAdaptiveShading 약 0.75 ms), 볼류메트릭 안개 순.
- 12 들고 걸을 때 상자가 손에서 앞으로 빠짐 (진우 빌드 2회, 쇼케이스 측정·영상·회귀 테스트 완료, PIE 미확인, 커밋 안 함, 개발 일지 `2026-12-09_carry-hands.md`)
  - 진우: "들고 걷거나 뛸 때 상자가 몸에서 더 멀어지면서 손에서 떨어져서 보임. 뛸 때 더 심해짐." + 벽 문제(A).
  - 벽 문제는 11-23 16차에 이미 고쳐져 있었음(HANDOFF 6절 1번이 낡았음). 회귀 확인: 벽 끝 깊이 -2.2~2.0 cm, 관통 0. 서버 `srv_wall_body_depth` 최대값은 예전 설정에서도 3.8~52.3 cm로 튐(서버 14.4초 부근, 멈춘 상태, 원인 미확인, 이번 변경과 무관).
  - 고친 것: `HeldPackageClearancePerSpeed` 0.03 → 0(BP는 C++ 기본값 그대로, `audit_carry_values.py`). `bAnimateCarryAfterPhysics`: 들고(수레 포함) 있는 동안 몸 메시·1인칭 팔 틱을 `TG_PostPhysics`로(`MeshDefaultTickGroup` 복원).
  - 결과(3인칭 손-그립 평균): 뛰기 18.4 → 10.1 cm(서 있기 약 10 cm가 기본), 상자-몸 뛰기 94 → 77 cm. 1인칭 뛰기 18.6 → 11.4 cm.
  - 시험 인자 `-WPCarrySpeedClear=`, `-WPCarryAnimEarly`. 측정 `RESULT showcase_tp_hands`·`showcase_fp_hands`(`-WPAnimShowcase`, `scratch/run_showcase.ps1`). 쇼케이스 카메라는 들고 뛰는 구간에서 벽에 가려 캐릭터를 놓침.
- 13 매점 남은 것 (진우 빌드 3회, 자동 테스트·사진 완료, PIE 미확인, 커밋 안 함, 개발 일지 `2026-12-09_shop-props.md`)
  - 진우가 시안 사진을 보고 고름: 단말기 C 택배 자판기, 주문 상자 C 플라스틱 통. 블렌더 `SourceArt/shop_props/build_shop_props.py`(`--variant`, `--export`), 가져오기 `run_shop_props_assets_editor.py` → `/Game/Shop/Props`(`SM_ShopVendingMachine`, `SM_ShopTote`, `MI_Shop_*`).
  - C++: `AShopCatalogTerminal` 몸체 자판기(-70), 통 나오는 곳 (70,0,-40). `AShopItemBox` 통 메시, `ToteBody` 슬롯 `TileColor`. 맵 정리 `fix_shop_corner.py`(창고·메인 메뉴, 초록 판 삭제·재질 덮어쓰기 해제), `build_shop`도 고침.
  - 카탈로그: 한 화면에 9줄을 넣었더니 진우가 "너무 다닥다닥" → 넉넉하게(이름 22, 설명 16, 여백 11, 판 1160×1000) 되돌리고 A 스크롤 / B 탭 사진 비교 → 진우 **B 탭**(업그레이드 / 도구 · 소모품 / 꾸미기, `TabOf`·`FillRows`·`MakeTabBar`). `-WPCatalogStyle=A`, `-WPCatalogTab=`.
  - 메인 메뉴 맵 매점 코너는 12-02에 이미 들어가 있었음.
  - 테스트 `-WPShopShot`에 `shop_corner`·`shop_totes` 사진. `scratch/shop_shot.ps1`.
- 남은 순서: 없음. 커밋은 진우가 "올려줘" 할 때.

### 손수레 (빌드·에셋·자동 테스트 완료, **PIE 미확인**, 커밋함, 2026-12-02)
- 개발 일지 `Docs/DevLog/2026-12-02_hand-cart.md`. 진우가 정한 것: 물리 수레, 매점에서 사기, 트럭에 직접 싣기, 계단은 접지 않고 알아서, 색 A(사진처럼), 동네에 두고 오거나 잃어버리면 소실.
- 모델: `SourceArt/hand_cart/build_hand_cart.py`(블렌더, `--render --variant A|B`로 시안 렌더). 출력 폴더는 gitignore. 가져오기는 `run_hand_cart_assets_editor.py` → `/Game/Vehicles/HandCart`(SM 3개, MI 6개).
- 코드
  - `ADeliveryHandCart`: 서버가 미는 사람 앞으로 끌고 감(바닥 높이 3곳 중 최고), 판 붙잡기(`GripCargo`), 짐칸 고정(`DockInTruck`, 트럭 `IsInCargoArea`), 바퀴 연출.
  - 캐릭터 `PushedCart`(복제): [E] 놓기, 속도 ×0.9, 손 IK는 손잡이(애님 인스턴스도 들기 자세).
  - 놓으면 그 속도로 굴러가다 `CoastDeceleration` 160 cm/s²로 멈춤(`UpdateCoasting`). 밀어 보내기([좌클릭])는 진우 요청으로 없앰(12-02).
  - GameMode `SaveHandCarts`/`SpawnStoredHandCarts`, GameInstance `TruckHandCarts`/`WarehouseHandCarts`(ResetRun에서 비움).
  - 매점: `EShopItemEffect::HandCart`, `DA_Shop_HandCart` 300원 최대 2, 상자 열면 수레, 주문 때 팀 수 검사. 창고 매점 목록 9개.
  - Build.cs에 PhysicsCore 추가.
- 자동 테스트 `-WPCartShot`(AutoTest 시나리오는 끔): 밀기·돌기(상자 2개 유지), 걷다 놓기(약 1.6 m 굴러가 멈춤), 경사로로 짐칸 고정, 출발 → 동네 트럭에 복원까지 통과.
- 남은 것
  - 멈추는 빠르기 PIE에서 조절.
  - (끝남) 빌라 계단은 12-09에 통과, "손수레 놓기" 안내는 아래로 옮김.
  - (끝남) 미는 사람 화면에서 늦게 따라오던 것은 12-27에 고침.

### 2인 멀티 자동 테스트 (빌드·실행 완료, 커밋 안 함, 2026-11-18)
- **실행 방법**: `Scripts/run_autotest.ps1`. 에디터를 끄고 실행한다. 창 없는 리슨 서버(DeliveryTestMap, 포트 7787)와 클라이언트 프로세스를 띄우고, 로그는 `Saved/Logs/AutoTest_Server.log`, `AutoTest_Client.log`에 남는다. 결과 줄은 `[WPAutoTest]`이고 `RESULT`, `FAIL`로 찾는다. 한 번에 약 2분 걸린다.
- 코드는 `Core/WeirdPackageAutoTest.h/.cpp` `UWeirdPackageAutoTestSubsystem`(TickableWorldSubsystem). 명령줄에 `-WPAutoTest`가 있고 Game 월드일 때만 생긴다(PIE와 일반 플레이에는 없음). 캐릭터 RPC를 쓰려고 `AWeirdPackageCharacter`에 friend를 걸었다.
- 시나리오:
  1. 서버: 스폰 겹침 검사 → 클라이언트 앞에 대형 상자를 놓는다.
  2. 클라이언트: 실제 RPC로 집기 → 4초 정지 측정 → 트럭 옆면으로 7초 걸어가기 → 던지기.
  3. 서버가 클라이언트를 짐칸에 넣고 상자를 하나 놓는다. 클라이언트가 슬롯에 꽂기 → 빼기 → 다시 꽂기를 한다.
  4. 서버가 나머지를 싣고 출발한다(서버 트래블).
  5. 동네: 도착 낙하 검사, 빌라 모듈·존 지문을 서버와 클라이언트에서 비교, 클라이언트를 빌라로 옮겨 존 리플리케이션 확인, 택배를 맞는 존에 놓기 → 라운드 종료 → 복귀 투표 → 창고 2라운드 → 종료.
- 마지막 실행 결과(9회차):
  - 스폰 겹침 0. 들고 정지할 때 처짐과 떨림 0. 벽(트럭) 관통 0. 몸과 겹침 0. 슬롯 꽂기와 빼기 정상.
  - 빌라 지문(모듈 crc) 서버와 클라이언트 일치. 도착 낙하 없음. 배달 2/2와 평점이 양쪽 같음. 복귀 후 평점과 라운드 2 유지.
  - 빌라 결정론 스크립트: 60 시드 불일치 0.
- 테스트로 찾아서 고친 것:
  1. `MoveSpawnedPackageClear`가 모든 상자에서 실패했다(11-17 수정이 동작하지 않았음). 원인 1: 오브젝트 타입 오버랩이 트리거·볼륨까지 걸렸다 → 상자 채널 기준 `OverlapBlockingTestByChannel`로 바꿈. 원인 2: 창고 바닥(Floor_0)이 WorldStatic이 아니라 바닥 찾기 트레이스가 실패했다 → 채널 트레이스로 바꿈. 실패할 때는 막는 컴포넌트 이름을 로그에 남긴다. 스폰 방식도 AlwaysSpawn으로 바꿔 엔진의 FindTeleportSpot 경고를 없앴다.
  2. 일지 항목 보상 텍스트 `{0:+0.0;-0.0;0.0}`는 FText 문법이 아니어서 경고가 나고 숫자가 그대로 나왔다 → 부호를 직접 붙이는 방식으로 바꿈(`DeliveryJournalEntryWidget`).
  3. 대형 상자(질량 167kg)는 힘 한도 때문에 걸으면 2m 뒤처져서 1초 만에 놓쳤다 → 한도는 **무엇엔가 닿아 있을 때만** 적용한다(상자 범위 +4cm 오버랩 검사). 허공에서는 크기와 상관없이 같은 가속으로 따라온다.
  4. 걷는 캐릭터가 물리 물체를 미는 힘이 엔진 기본값 7500N이라(질량 무관) 트럭을 1.3m 밀었다 → `PushForceFactor` 150000(1500N).
  5. 아무도 안 탄 트럭은 브레이크가 전혀 안 걸려 있었다(Chaos는 컨트롤러가 없으면 입력을 건너뜀. 주차는 운전자가 내린 뒤에만 했음) → BeginPlay에서 `ApplyUnoccupiedBrake`. 주차 상태에서도 타이어가 옆으로 미끄러져서 `ParkedLinearDamping`, `ParkedAngularDamping`(80)을 주차 중에만 건다. 탈 때 원래대로 돌리고, 바퀴가 땅에 닿아 있을 때만 주차한다.
- 추가(11-18 오후):
  - **운전 중 W를 떼면 브레이크가 걸리던 것**(진우 PIE): 11-03에 넣은 `IdleBrakeInput`(=`CoastingBrakeInput` 0.15)이 운전 중에도 걸려 있었다 → `ApplyCoastingBrake(bOccupied)`: 운전자가 있으면 0(관성 주행), 빈 트럭만 0.15로 세운 뒤 주차한다(PossessedBy, PawnClientRestart, ApplyUnoccupiedBrake, BeginPlay).
  - 자동 테스트에 두 가지를 추가했다.
    - **동시 집기**: 서버가 호스트와 클라이언트의 집기 요청을 같은 프레임에 처리한다. 순서는 양쪽 다 해 봤다.
    - **운전**: 클라이언트가 실제 RPC로 타서 W 1.5초 → 3초 손 떼기 → 브레이크 → 하차 → 8초 뒤 주차 확인.
  - 결과: 동시 집기는 두 라운드 모두 정확히 한 명만 들고(먼저 요청한 쪽), 클라이언트 화면에도 같게 보였다. W를 떼면 451→407cm/s(초당 15cm/s 감속, 관성 주행). 하차 후 정지, 주차 감쇠 적용, 속도 0.
  - 참고: 빠른 속도(7m/s)로 내렸더니 빈 트럭이 창고 바닥 끝(x≈3800)을 넘어 떨어진 적이 있다. 창고 맵에 바깥 벽이 없다.
- 남은 것(진우 결정 또는 확인):
  - 대형 상자를 들고 트럭 옆면을 4초 동안 계속 밀면 트럭이 약 15cm 밀린다(처음 128cm → 77 → 35 → 15). **진우 결정: 15cm는 괜찮음, 그대로 둔다** (주차 중 고정은 안 함).
  - 걸을 때 클라이언트 쪽 상자가 ±3cm 흔들린다(1차 측정, 서버 물리 리플리케이션). 눈으로 봐야 한다.
  - 상자 질량: 소형 약 24kg, 대형 167kg(크기³). 물리 들기라 질량이 체감에 영향을 준다.
  - 4회차에 배달 하나가 안 받아진 적이 있다(이후 5회 연속 정상). 테스트가 상자를 존에 떨어뜨린 위치 문제로 보이지만 확정은 아니다.

### PIE 피드백 3차 (빌드, **PIE 미확인**, 커밋 안 함, 2026-11-17)
- 진우 PIE 3차: 택배 크기·디버그 라운드·덫 도와주기 OK. 정전 복도는 조명 개편 때. 반복 방지는 지금까진 문제 없음(횟수 더 필요). 탄산 대형 충격은 나중에.
- **들고 있는 상자가 트럭을 밀어냄** (원인: 매 프레임 순간이동하는 운동학 물체라 무한 질량으로 밀었음). 중간에 QueryOnly + 수동 밀기를 거쳤다가, 진우 결정으로 **물리 들기**로 바꿈:
  - 들고 있는 상자는 계속 물리 시뮬레이션. 서버 `DriveHeldPackage`가 매 틱 힘으로 hold 지점까지 끌어당긴다. 속도 목표는 거리×`HeldPackageFollowRate`(15)+캐릭터 속도이고, 가속 한도는 `HeldPackageMaxAcceleration` 6000이다. 무엇엔가 닿아 있을 때만 `HeldPackageMaxForce`/질량(150000=1500N)으로 더 줄인다(11-18 수정). 회전도 같은 방식이다(`HeldPackageRotationRate`, `HeldPackageMaxAngularAcceleration`).
  - 벽에 막히고, 바닥 상자를 물리로 밀고, 폰(들고 있는 사람 포함)과 서로 막는다. 겹치지 않는 별개 객체다.
  - 들고 있는 동안 중력은 끄고 `CanCharacterStepUpOn`=No다. 클라이언트도 `ADeliveryPackage::OnRep_HoldingCharacter`로 똑같이 맞춘다.
  - 처음 들 때 hold 지점이 비어 있으면 바로 옮기고, 막혀 있으면 힘으로 끌어온다.
  - `KeepHoldPointClearOfBody`: hold 지점이 캡슐 안에 들어가지 않게 한다. 기준은 반경 + 상자 깊이 + `HeldPackageBodyClearance`.
  - 걸림: 눈에서 상자까지의 거리가 hold 지점 거리 + `HeldPackageBreakDistance`(100)보다 멀어지면 손에서 놓친다. 든 지 0.5초 안에는 적용하지 않는다.
  - 놓으면 손에 있던 운동량을 유지한다.
  - 진우 결정: 들고 있을 때 부딪힌 것도 충격(탄산 압력, 파손)으로 센다. `OnPackageHit`이 시뮬레이션 중이면 그대로 처리한다.
  - 트럭 바퀴 서스펜션 트레이스가 PhysicsBody를 무시한다(`ADeliveryTruck::BeginPlay`, `SetWheelTraceResponseToChannel`). 상자가 바퀴 밑에 들어가도 트럭이 들리지 않는다. 바퀴는 상자를 타고 넘지 않고 차체 충돌만 남는다.
  - 나중에 캐릭터 손을 붙일 때는 손 IK가 상자의 실제 위치를 잡는다(`GetHeldPackageHandIKTargets`).
  - PIE 결과(진우): 괜찮지만 조금 이상하다. **캐릭터와 애니메이션이 들어와서 손에 달 때 같이 다시 조정한다** (보류).
- **창고 스폰 겹침**: 큰 상자는 BeginPlay에서 메시 피벗 기준으로 커져서 이웃 상자·바닥과 겹침. → `AWeirdPackageGameMode::MoveSpawnedPackageClear`: 스폰 직후 겹치면 바닥에 내려놓고, 그래도 겹치면 주변 8방향 3바퀴(상자 폭+15 간격)에서 같은 바닥 높이의 빈 자리로 옮김. 못 찾으면 로그 경고.
- **빌라 한 층에 20x·40x 호가 같이 나옴**: 로그 "Villa: no free door on floor N". 메인 경로가 중간 층을 계단 몇 개로 지나가서 그 층에 문이 없으면 라벨 층 대신 아무 층 문에 붙였음. → 생성기:
  - 곁가지를 키울 때 라벨에 나온 층마다 (주문 수 + `LabelFloorSpareDoors` 2)만큼 문 칸이 찰 때까지 그 층 소켓에서 먼저 키움(계단 제외). 모듈 수는 `LabelFloorExtraModules`(8)까지 넘길 수 있음. 남는 소켓 정리 때도 모자란 층 소켓은 안 버림.
  - `AssignDeliveryAddresses`: 엄격 패스(`bRequireDecoyMajority`)에선 라벨 층에 문이 없으면 그 시도를 실패시키고 다른 레이아웃을 시도. 마지막 패스만 다른 층 허용(경고 로그).
  - 라벨이 없는 에디터 검증·단독 빌라 실행은 결과가 전과 같음(랜덤 소비 동일).

### 택배 크기 소·중·대 (빌드·DA 완료, **PIE 미확인**, 커밋 안 함, 2026-11-16)
- 진우 결정:
  - 큰 상자도 트럭 선반 한 칸에 들어간다. 넣을 때 작은 상자는 그냥 미끄러져 들어가고, 큰 상자는 작아지면서 들어간다. 꺼내면 커지면서 나온다.
  - 혼자 든다. 시야는 가리되 느려지지 않는다.
  - 소·중·대 3단계.
  - Codex는 DeliveryPackage·Character 작업을 끝냈다(수정 허락).
- `EPackageSize`(PackageDefinition.h). 규칙·재질과 따로 **주문마다** 정한다(큰 탄산, 큰 유리 등 가능).
- `ADeliveryPackage`:
  - `PackageSize`(복제), `BaseMeshScale`(소형 스케일, 복제).
  - 크기 배율: 중형 1.4, 대형 1.9. 질량은 부피에 따라 저절로 커진다. 던지기 속도는 `GetThrowScale`(중형 `MediumThrowScale` 0.7, 대형 `LargeThrowScale` 0.45)을 곱한다 (진우: 클수록 덜 날아가게).
  - BeginPlay(서버)에서 기본 스케일을 기억하고 전체 크기로 키운다.
  - 들기: `GetEffectiveCarryDistanceOffset`은 커진 반 깊이만큼 더 앞에 든다. `GetEffectiveCarryDownOffset`은 중형 10, 대형 38cm 더 높이 든다(대형은 시야 가운데를 가림). Character의 `GetEffectiveCarryOffsets`가 이 함수들을 쓴다.
  - 애니메이션(서버, 0.3초, 타이머): `StartCargoInsertAnimation`(선반 기준으로 위치 이동 + 스케일 축소), `StartCargoExitAnimation`(스케일만 복원). 클라이언트는 부착·컴포넌트 스케일 복제로 본다.
- `ADeliveryTruck`:
  - `StorePackageInCargoSlot(..., bAnimate=true)`: 들고 있던 자리에서 붙인 뒤 미끄러져 들어간다.
  - `RemovePackageFromCargo`: 꺼내면 커진다.
  - `GetCargoSlotMeshTransform`(받는 인자가 Package로 바뀜): 슬롯 미리보기와 자리를 항상 소형 스케일로 잡는다.
  - 스냅샷에 `PackageSize`, 기본 스케일 저장. 빌라 복원은 애니메이션 없이 바로 꽂고, 슬롯이 없으면 전체 크기로 둔다.
- 주문: `AWeirdPackageGameMode::AssignPackageSizes`(라운드 월드 시드). `FDeliveryContractBand::MediumPackageShare/LargePackageShare`. 크기는 보상 평점에 영향이 없다 (진우 결정, 배율 프로퍼티는 제거).
- DA(`configure_package_sizes.py`, 값은 `configure_round_definition.PACKAGE_SIZE_SHARES`): R1-2 0/0, R3-4 20%/0, R5-6 30%/10%, R7-8 35%/20%, R9-10 35%/30%, R11+ 30%/40% (중형/대형). 백업 `E:\unreal\.wp-claude\scratch\backup_package_sizes_20261116\`.
- PIE 확인할 것:
  - 대형 들기 시야(카메라에 박히지 않는지, 너무 가리는지)
  - 넣기·빼기 애니메이션(멀티 클라이언트 포함)
  - 창고 스폰 지점에서 큰 상자끼리 겹치지 않는지
  - 배송 구역·택배함에 대형이 들어가는지
  - 대형 질량 때문에 탄산 충격 판정이 달라지는지
- 테스트: TestMap에 놓인 택배의 `PackageSize`를 Large로 바꾸거나, `DebugStartRound` 5 이상.

### 맵 분석 1번 묶음 (빌드·에셋·검증 완료, **PIE 미확인**, 커밋 안 함, 2026-11-16)
- 정리 문서: `Docs/Claude/MapAnalysis_적용후보.md`. 진우: 1번 묶음에서 "곁가지 끝 정리"만 빼고 진행. 2번(설계 판단)은 "좋긴 하다", 아직 미정.
- 연결 금지(`AVillaLayoutGenerator::bDisallowStairAfterStair`, `bDisallowAnomalyAfterAnomaly`): `TryPlaceModule`이 부모 기준으로 후보를 거른다. 메인 경로가 계단을 강제해야 할 만큼 슬롯이 빠듯하면(`bForceStair`) 계단 연속을 허용한다(층 도달이 우선).
- 빌라당 개수(`AVillaModule::MaxPerVilla`, 0=무제한): StairGrand 1.
- 깊이 가중치(`AVillaModule::ShallowWeightScale/DeepWeightScale`, 생성기 `DepthWeightFullDepth` 12): CorridorExtraLong·CrossJunction 0.5→1.5. 이상 모듈 확률 22%에 `AnomalyChanceDepthScale`(0.4→1.6)을 곱한다(메인·곁가지 둘 다).
- 메인 경로 되돌리기(`BacktrackConsecutiveLimit` 5, `BacktrackTotalLimit` 20): 출구가 다 막히면 마지막 메인 모듈을 빼고 부모가 남은 출구를 시도한다.
- 디버그 모듈 강제(`DebugForcedModules`, 비워 둘 것): 최소 깊이를 만족하는 첫 자리에 한 번 넣는다(메인 → 곁가지). 라운드 잠금 무시. 못 넣으면 로그 경고.
- 빌라 방해 배치(`PlaceCorridorHazards`):
  - 입구에서 `HazardSafeDepth`(3) 모듈 안쪽 복도에는 안 놓는다.
  - 같은 종류끼리 `MinSameHazardSpacing`(1500cm) 이상 띄운다.
  - 깊은 복도일수록 `DeepHazardPreference`(3배)까지 먼저 고른다(가중 셔플).
  - 가장 깊은 1/3 복도는 방해 세기 +`DeepHazardLevelBonus`(1, 최대 3). 복도마다 세기가 다르다(`Configure`에 복도 레벨).
- 방해 종류 반복 방지(R.E.P.O. 적 반복 패널티): `UWeirdPackageGameInstance::RecordRoundHazards`/`GetHazardRepeatScale`. 지난 라운드 등장 2점, 전전 라운드 1점, 가중치 × max(0.1, 1 − 0.3×점수 − 0.1×이번 판 중복). 마당(`NeighborhoodGenerator::PlaceHazards`)과 빌라 둘 다, 그룹 "Yard"/"Villa". 같은 라운드를 다시 생성하면 기록을 덮어쓴다. `ResetRun`에서 초기화.
- 에셋: `Content/Python/configure_villa_module_rules.py`(SUCCESS).
- 검증: `verify_villa_determinism.py`(새로 만듦, 같은 시드 두 번 생성 비교) 60개 불일치 0. door_capacity 실패 0, 계획 실패 4→0. hazards 오류 0, 방해 전부 배치.
- 커맨드릿 검증은 GameInstance 기록이 없어서 반복 방지가 실제로 동작하는지는 PIE로 여러 라운드를 돌려 봐야 한다.

### 빌라 메인 경로 실패 줄이기 + 600 격자 + 루프 (빌드·에셋·검증 완료, **PIE 미확인**, 커밋 안 함, 2026-11-16)
- 참고 자료: `E:\SteamLibrary\steamapps\common\REPO\_MapAnalysis\` (리썰 컴퍼니 DunGen / R.E.P.O. 생성 분석, 먼저 `README_코드용_읽는법.md`). 우리 생성기는 DunGen 방식(소켓 + 상자 겹침 검사, 메인 경로 → 곁가지)과 같은 구조.
- 원인: 메인 경로가 계단(최소 깊이 2)이나 이상 모듈(최소 깊이 2)을 뽑았는데 못 놓으면 그 시도 전체를 버렸다. 깊이 1에서 자주 일어나서 12번 재시도가 다 실패하고 라운드 크기 대신 기본 크기·다른 시드로 넘어가는 일이 생겼다.
- 수정(`BuildLayoutPlan`): 계단·이상 모듈이 안 들어가면 일반 모듈로 대신 잇고, 그래도 안 되면 같은 모듈의 다른 출구를 시도한 뒤에 실패한다.
- 결과: verify_villa_door_capacity 계획 실패 47 → 6, verify_villa_hazards 85 → 69(남은 건 대부분 테스트용 기본 정의의 가짜 문 수 부족). 두 검증 모두 오류 0.
- 같은 모듈 연속 금지: `TryPlaceModule`이 부모와 같은 클래스를 맨 뒤로 미룬다(다른 후보가 다 실패할 때만 사용).
- 루프: `BuildLayoutPlan` 끝에서 서로 다른 모듈의 빈 출구가 같은 자리에서 마주 보고 크기·타입이 같으면 `LoopConnectionChance`(0.75) 확률로 둘 다 연다. `FVillaModulePlacement::LoopExitConnectorIndices`에 기록, `ValidateLayout`은 이 출구를 자식 없이 열린 것으로 보지 않는다. 생성 로그에 `Loops=N`.
  - 이것만으로는 거의 안 생겼다(360개 중 1개). 진우가 **격자 치수 방식**을 골랐다.
- **600 격자 (`Content/Python/configure_villa_grid_modules.py`, 에셋 수정, PIE 미확인)**: 600 너비 소켓은 칸 변 가운데, 1200 너비 소켓은 두 칸 사이 선에 오게 모든 모듈 소켓을 맞췄다. 수정 전 에셋 백업: `E:\unreal\.wp-claude\scratch\backup_villa_modules_20261116\`.
  - 길이: CorridorShort 700→600, CorridorLong 1100→1200, WideHall 800→1200, AnomalyLong 1600→1800, StairGrand 1500→1800, StairHalfTurn 1100→1200, Transition 둘 500→600.
  - 1200 너비 방에 600 입구로 들어가는 모듈은 입구를 한쪽으로(Entry Y -300): T/Y/Cross 교차로(2x2칸 방, 옆 출구는 X 900), Transition600To1200, StairHalfTurn(원래 그랬음). Transition1200To600 출구 Y -300, AnomalySplit 출구 X 300/900.
  - 문 위치: Short 300, Long 300/900, WideHall 300/900, AnomalyLong 600/1200.
- **루프 다리 (`BuildLayoutPlan`)**: 같은 높이의 빈 출구 두 개를 평평한 복도·코너 1~`MaxLoopBridgeModules`(6)개로 잇는 깊이 우선 탐색(짧은 다리부터). 트리 경로로 `MinLoopTreeDistance`(5) 이상 떨어진 쌍만, 빌라당 `MaxLoopsPerVilla`(3)개까지. 다리 모듈은 곁가지(bMainPath false)로 들어가고 문·방해도 받을 수 있다. 그 뒤 정확히 맞닿은 출구 연결(위)이 이어서 돈다.
  - 결과: 문 개수 검증 280개 중 149개 빌라에 루프(총 210개), 실패 0, 문 수용량 그대로. 방해 검증 80개 중 45개, 오류 0.
  - `verify_villa_generation.py`(초기 커밋 스크립트)는 배달 6개를 기대해서 원래부터 실패한다(지금 9개). 이번 변경과 무관.
- 검증(두 변경 후): door_capacity 실패 0, hazards 오류 0.
- 아직 안 한 것: 메인 경로 한 칸 되돌리기(백트래킹), 곁가지 끝 복도 잘라내기.

### 디버그 시작 라운드 (빌드 완료, **PIE 미확인**, 커밋 안 함, 2026-11-16)
- `AWeirdPackageGameMode::DebugStartRound`(BP_DeliveryGameMode 클래스 기본값, Delivery|Debug). 2 이상이면 세션 첫 맵에서 그 라운드로 시작(`UWeirdPackageGameInstance::ApplyDebugStartRound`, 한 판에 한 번, 화면에 "DEBUG: round N start"). 실패 후 다시 시작해도 그 라운드부터. **평소엔 0.**
- InitGame에서 주문·주소 준비 전에 적용되므로 주문 수, 동네·빌라 크기, 방해, R5 잠금 모듈이 전부 그 라운드 기준. L_Villa 등 다른 맵을 바로 켜도 같은 GameMode면 적용.

### PIE 피드백 반영 2차 (빌드·에셋·검증 오류 0, **PIE 미확인**, 커밋 안 함, 2026-11-16)
- 진우 PIE 2차: 나머지는 OK. 정전 복도는 손전등을 켜도 거의 안 보임(노출 -4가 너무 셈), 긴 복도+정전이면 일부만 어두움, 반층 설계 변경, 덫 진행도 안 보임·도와주기 안 됨.
- **덫**: 원인은 상호작용 거리를 방해 액터 위치(마당 중심)에서 재서 서버가 거부했고, 프롬프트도 마당 중심 위에 떴음. 덫마다 복제되는 `AHiddenTrapHandle`(덫 위치, 걸렸을 때만 조준 박스 충돌)을 서버가 스폰. 프롬프트에 진행도 %, 머리 위 진행 막대(주황). 덫에 걸린 사람은 남을 못 도움. 방해 액터는 더 이상 IInteractable이 아님.
- **정전**: 정전 모듈에 빛이 닿는 이웃 천장등만 그림자를 켜서 벽에서 막히게 함(긴 복도 양 끝이 밝던 원인). 노출 보정 -4 → -1.5. 조명 구조 개편은 여전히 다듬기 때.
- **반층 = 층 하나**(진우 설계): 높이를 반 층 단위(`LevelIndex`, 짝수 = 정층, 홀수 = 반층)로 셈. `BP_VillaModule_SplitLevel`을 반 층(210)만 오르는 계단 한 줄(600cm, 문 없음)로 바꿈 → 그 위에 복도들이 이어져 반층 전체가 생김. 반층 문 번호 = 아래층(1.5층이면 1xx) → "10x호"면 1층과 1.5층을 다 뒤져야 함.
  - 메인 경로: 층을 올라갈 때 `HalfFloorChance`(0.5) 확률로 반 계단 → 반층에서 최소 `MinHalfFloorMainModules`(4) 모듈 머문 뒤 반 계단으로 다음 층. 반층에서는 정계단 금지(층 사이에 또 걸리므로). 가지는 정층에서 반 계단으로 막다른 반층을 만들 수 있음.
  - 추락: 바로 아래 높이(반층 포함)에 착지, 1.5층에서 떨어지면 1층.
  - 실행 완료: `configure_villa_long_and_split_modules.py` SUCCESS, `verify_villa_hazards` errors 0(반층 문은 전부 아래층 번호), `verify_villa_door_capacity` failures 0. 20시드당 반 계단 26~34개, 반층 모듈 54~104개(반 계단 하나당 평균 2~3모듈, 가지 쪽 막다른 반층은 짧음).

### PIE 피드백 반영 1차 (빌드·검증 오류 0, **PIE 미확인**, 커밋 안 함, 2026-11-16)
- 진우 PIE 결과: 라운드 난이도·평점 게임 오버·택배함 OK. 아래는 문제 보고에 대한 수정.
- 잔디깎이 속도 140/200/260 → 400/540/660 (`ARobotMowerHazard::SpeedByLevel`). 진우: 초반은 걸어서 피할 수 있게, 이후엔 달려야만 도망칠 정도(걷기 500, 달리기 800). 마당이 커질 예정이라 마당 크기는 고려 안 함.
- 감전 대문 경고가 안 느껴짐 → 경첩 기둥 위 신호등(`SignalLamp` + `SignalLight`): 꺼짐 흐린 초록, 경고 주황 깜빡임 + 빛, 통전 빨강 + 빛. 경고 중 전선 주황 깜빡임. 경고 시간 1.2/0.7/0.35 → 2.0/1.4/0.9초.
- 정전 복도가 밝음 → 원인: 모듈 천장등이 그림자를 안 써서 옆 모듈 빛이 벽을 뚫음 + 자동 노출. 정전 복도 안에 로컬 `UPostProcessComponent`(박스 범위, 노출 보정 `BlackoutExposureBias` -4, 블렌드 150).
- 미끄러운 바닥에서 뛰면 제자리에 멈춤 → 멈춤(`DisableMovement`) 대신 미끄러짐: 달리던 방향으로 1.15배 살짝 튕긴 뒤 마찰 0.15·가속 120(거의 조종 불가)으로 미끄러짐, 끝나고 0.8초 면역. 이동 값은 서버·클라 모두 OnRep에서 바꾸고 복원.
- 추락 위치가 같은 곳 → 아래층 모듈을 넓이 비례로 고름(원래도 랜덤이었음, 1층이 좁으면 비슷한 곳 나올 수 있음).
- 구멍 길이(생성기 `FloorTrapLengthByLevel` 520/560/600 = 달려서 점프해야 넘음, `CollapsedFloorLengthByLevel` 900/940/980 = 720을 끝에서 점프로 넘었다는 보고). **캐릭터·이동 속도 정해지면 다시 조정.** 검증 스크립트 점프 한계 780.
- 디버그로 무너진 바닥이 안 나올 때가 있음 → 원인: 긴 복도(R5부터)가 아니면 문 없는 긴 구간이 없음. `DebugForcedVillaHazards`를 먼저 배치하고, 못 놓으면 화면에 주황 메시지. `bDebugUnlockRoundGatedModules`(테스트용, 긴 복도·반층을 1라운드부터).
- 반층을 못 봄 → R5 잠금 때문(L_Villa도 R1 구간이 적용됨). 위 디버그 옵션이나 디버그 시작 라운드로 확인.
- 긴 복도 문이 많음 → 문 자리 300/700/2100 → 300/2100(양쪽 벽, 4개).
- L_Villa의 "53□"/"99□□" 문패 → 창고 라벨 없이 빌라만 켜면 주문 문 문패가 에셋 주소 글자(한글은 문패 폰트에 없음)였음. 이제 그 층의 호수 번호를 붙임(라벨 없을 땐 방 번호 범위 20까지).
- 검증: `verify_villa_hazards` 오류 0, `verify_villa_door_capacity` 전 구간 40/40.
- 진우 PIE 후 (2026-11-16): 전체적으로 나쁘지 않지만 **나중에 방해 전부 다듬기**. 다듬을 것 중 가장 큰 건 **정전 복도**.
  - 정전 복도는 **빌라 조명 구조 자체를 바꾸기로**(전체 다듬기 때): 천장등 그림자 켜고 감쇠 반경을 모듈 안으로, 빌라 전체 노출 고정 PPV, 긴 모듈은 등 여러 개, 정전은 등만 끄게 단순화(지금의 `BlackoutExposureBias` 후처리 제거). 그림자 조명 비용 → 먼 등 컬링, 40모듈 빌라 프레임 확인.

### 빌라 내부 방해 + 긴 복도·반층 (빌드·시드 검증 오류 0, **PIE 미확인**, 커밋 안 함, 2026-11-15)
- 진우 결정: 구멍에 떨어지면 **아래층이 있으면 아래층 아무 곳으로**(큰 데미지, 들고 있던 택배도 같이 떨어져 파손될 수도 안 될 수도), **아래층이 없으면 사망**. 정전은 복구 없음. 반층은 별도 복도 모듈. 빌라 방해 R3부터, 긴 복도·겹침 R5부터.
- `AVillaCorridorHazards`(`Gameplay/Villa/`): 복도 하나에 쌓인 방해 전부(`FVillaHazardEntry`: 종류, 구간 StartX/Length, 판자 Y/폭, 붕괴 여부). 서버가 복도마다 하나 스폰(복제), 각 머신이 자기 로컬 모듈을 고침(`AVillaLayoutGenerator::FindSpawnedModule`, 모듈이 늦게 생겨도 Tick에서 적용). 구멍이 있으면 모듈 바닥을 숨기고 구간별 바닥 조각으로 다시 깜.
  - 정전(Blackout): 천장등 끔 + 서버에 어둡고 밀폐된 `PackageEnvironmentVolume`(꽃 규칙). 복구 없음.
  - 미끄러운 바닥(SlipperyFloor): 길이 300/400/500, 속도 680/600/480 넘거나 점프 착지하면 미끄러짐 → 택배 놓침(진행 방향으로 날아감), 데미지 5/8/10, 1.0/1.4/1.8초 못 움직임(복제 목록 + OnRep으로 `DisableMovement`). 노란 표지판은 1·2단계만.
  - 바닥 함정(FloorTrap): 길이 170/190/210(점프로 넘을 수 있음), 금 간 판. 위에 서 있으면 삐걱(흔들림 + BP 이벤트), 1.2/0.8/0.5초 누적되면 무너짐. 금은 단계별로 줄고 흐려짐.
  - 무너진 바닥(CollapsedFloor): 길이 720/760/800(전력 질주 점프 약 690보다 김) + 판자 하나(폭 34/28/22).
  - 추락: 구멍 아래로 내려가면 아래층(FloorIndex-1)의 평평한 모듈 아무 곳(그 모듈 구멍 피함) 위로 순간이동, 데미지 40/50/60, 들고 있던 택배는 손에서 떨어지며 아래로 200~900 속도(충격 파손은 운). 1층이면 택배 분실 + 사망(구멍 옆으로 옮긴 뒤 치명 데미지). 구멍에 떨어진 택배만도 같은 규칙.
- 배치(`AVillaLayoutGenerator::PlaceCorridorHazards`, 시드 고정): 입구 아닌 평평한 직선 복도만. 구멍은 복도 끝 120·번호 문 구역(문 폭/2+110) 피함, 구간끼리 안 겹침. 한 복도에 같은 종류 하나, 상한 `MaximumVillaHazardsPerCorridor`. 겹침 허용이면 절반은 이미 방해 있는 복도(긴 것 먼저)에 쌓음. 안 맞는 종류는 다른 종류로 대체. 테스트용 `DebugForcedVillaHazards`, 밴드 없을 때 `FallbackMin/MaxVillaHazards`.
- 구간(`FDeliveryWorldBand` Min/MaxVillaHazards, PerCorridor, `VillaHazardWeights`): R1-2 0 · R3-4 1-2/1(정전·미끄럼·함정) · R5-6 2-3/2(+무너진 바닥 0.5) · R7-8 3-4/2 · R9-10 4-5/3 · R11+ 5-6/4. 끝없는 성장 2라운드마다 +1(최대 12).
- 새 모듈(`configure_villa_long_and_split_modules.py`, R5부터 `RoundGatedModules`):
  - `BP_VillaModule_CorridorExtraLong` 2400cm, 문 300/700/2100 양쪽(가운데를 방해용으로 비움), 가중치 0.35(0.6이면 40모듈 5층 생성이 40번 중 1번 실패).
  - `BP_VillaModule_SplitLevel`(반층): `EVillaStairStyle::SplitLevel` 반 층 오르막 500 → 평평한 복도 1000(문 750/1250 양쪽, `FVillaDoorSlot::bHalfFloor`) → 반 층 오르막. 반층 문은 아래층·위층 번호 둘 다 가능(주문 문은 라벨 층 우선, 가짜 문은 랜덤). 계단 풀, 가중치 0.3. 반층 위에는 아직 방해 안 붙음(평평한 복도만 대상).
- 검증: `verify_villa_hazards.py`(신규, 시드 20×4구간: 오류 0, 전부 배치, 한 복도 최대 3, 4는 아직 안 나옴), `verify_villa_door_capacity.py` 전 구간 40/40. 에디터 검증은 라운드가 없어서 새 모듈이 R3 크기에도 섞여 나옴(게임에선 R5부터).
- PIE 확인: `BP_VillaLayoutGenerator`의 `DebugForcedVillaHazards`로 종류별 확인. 특히 바닥 조각 이음새, 판자 위 걷기(캡슐이 미끄러지지 않는지), 아래층 착지 위치, 1층 사망 처리, 클라이언트에서 정전·바닥 모양 일치, 반층 계단 경사.
- 백업: `E:\unreal\.wp-claude\scratch\backup_decoy\`(DA_Round_Test, DA_VillaGeneration_Default 이전 버전).

### 플레이어 위협 방해 3종 (빌드·시드 40 검증 오류 0, **PIE 미확인**, 커밋 안 함, 2026-11-15)
- 진우가 고른 것: 동네 = 숨은 덫(혼자도 풀 수 있지만 오래), 폭주 잔디깎이, 감전 대문/울타리. 빌라 내부(다음 작업) = 0.5층(1.5층에 1xx·2xx호 문이 같이), 긴 복도, 정전 복도, 바닥 함정(금·소리 → 무너짐, 점프로 건널 크기), 무너진 바닥(얇은 판자 하나로만 건넘), 미끄러운 바닥. **중반부터 한 복도에 여러 방해(최대 3, 가능하면 4)**.
- 공통: `AYardHazard::HitPlayer`(데미지 + 들고 있던 택배 놓침 + 날림), `FindHeldPackage`. 캐릭터·택배 파일은 Codex 작업 중이라 안 건드림.
- `AHiddenTrapHazard`(HiddenTrap): 앞마당에 덫 2/3/4개(60%는 대문~현관 길 위, 현관 앞 220·울타리 60 비움, 간격 130). 밟으면 데미지 10/15/20 + 택배 놓침 + 제자리 고정(`DisableMovement`, 모든 머신에서 OnRep으로). 상호작용으로 탈출: 본인 6/9/12번, 동료 2번. 풀린 덫은 닫힌 채 남음. 세기별로 더 묻히고(0/2/3.5cm) 풀색에 가까워짐.
- `ARobotMowerHazard`(RobotMower): 앞마당(집 벽~앞 울타리) 안을 직진하다 가장자리에서 무작위로 튕김. 속도 140/200/260, 추격 거리 없음/300/600. 닿으면 데미지 10/15/20 + 택배 놓침 + 날림, 바닥 택배는 날려 보냄(떨어질 때 충격 파손 가능). 맞힌 뒤 0.8초 멈추고 반대로. 위치 복제.
- `AElectricFenceHazard`(ElectricFence): 대문 자리에 수동 대문(상호작용 열기/닫기, 4초 뒤 자동으로 닫힘, 사람 있으면 안 닫힘) + 앞 울타리 전선. 꺼짐 5/3.5/2.5초 → 경고(전선 깜빡임) 1.2/0.7/0.35초 → 통전 2.5/3.5/4.5초, 세기별 불규칙 0/±20/±40%. 통전 중 앞 울타리·대문에 닿거나 대문을 조작하면 감전 15/20/25 + 택배 놓침 + 날림. 감전 시 전선 번쩍.
- 같이 못 나오는 조합 추가: 미로 + 덫/잔디깎이, 고장 난 대문 + 감전 대문. 구간: 덫 R3부터, 잔디깎이·감전 대문 R5부터(R5-6 가중치 0.75, 이후 1).
- PIE 확인: 생성기 `DebugForcedHazards`에 HiddenTrap / RobotMower / ElectricFence 넣고 확인. 덫 고정이 클라이언트에서도 되는지, 탈출 %, 잔디깎이 움직임이 클라이언트에서 끊기지 않는지, 감전 범위(울타리에 붙으면 감전, 대문 가운데로 지나가면 안전).
- 전자제품 택배 감전 고장은 안 넣음(택배 파일을 건드려야 해서). 소리는 BP 이벤트만(On Trap Sprung, On Mower Hit, On Charge Changed, On Shock).

### 평점 실패 = 게임 오버 (빌드 완료, **PIE 미확인**, 커밋 안 함, 2026-11-15)
- 버그: 라운드 끝 평점 ≤ 1.0이면 실패 판정은 됐지만, 복귀 투표 후 `ReturnToWarehouse`가 낮은 평점을 저장하고 라운드를 올려서 음수 평점으로 계속 진행됨.
- 수정: 실패한 라운드에서 복귀하면 `UWeirdPackageGameInstance::ResetRun()`(평점 기본값 3.0, 1라운드, 새 시드). 결과 화면은 "배달 실패 · 게임 오버 (평점 1.0 이하)", 투표 문구는 "[Enter] 1라운드부터 다시 시작 찬성".
- 평점은 여전히 라운드 끝에만 반영(라운드 중 즉시 실패 아님).

### 택배함 진짜/가짜 (빌드 완료, **PIE 미확인**, 커밋 안 함, 2026-11-15)
- 진우 결정: 진짜 택배함도 나온다. 진짜에 넣으면 배달 인정, 주소가 틀려도 뱉지 않고 언제든 다시 꺼낼 수 있다. 가짜 티는 세기 단계별로 줄이고 쉽게 구별 못 하게.
- `AMimicParcelBoxHazard` 하나로 진짜/가짜(`bIsMimic`, 복제). 생성된 상자는 서버에서 `FakeChanceByLevel`(0.6/0.55/0.5)로 정함. 맵에 손으로 둔 상자는 `bIsMimic` 값 그대로(기본 가짜).
- 둘 다 똑같이 위에 둔 택배를 넣고(먹고), 상호작용하면 전부 꺼내 줌(프롬프트 "택배함에서 꺼내기"). 가짜만 `RecoverWindow`가 지나면 소화(분실).
- 배달 인정은 **라운드 끝**(`TryEndDeliveryRound` → `SettleStoredDeliveries`): 진짜 상자 안의 그 집 주소 택배만 `MarkDelivered` + 평점·진행·매니페스트. 넣자마자 HUD가 바뀌면 가짜를 바로 알아채니까. 일지에는 "택배함 보관"(`FDeliveryManifestEntry::bInParcelBox`, `SetPackageInParcelBoxForManifest`). 가짜 집(주소 없음)의 진짜 상자는 보관만.
- 티(세기 1/2/3): 가짜 뚜껑이 플레이어 근처에서 들썩임 거리 350/150/없음(`ReactDistanceByLevel`), 가짜 뚜껑이 살짝 덜 닫힘 4°/2.5°/1.2°(`LidGapByLevel`), 바람 들썩임(진짜·가짜 모두) 없음/약 7초/약 5초(`WindRattleIntervalByLevel`).
- PIE 확인할 것: 진짜 상자에 넣고 라운드 끝 → 배달 완료, 가짜는 소화 → 분실, 일지 "택배함 보관", 꺼내기, 클라이언트에서 뚜껑 틈·바람 들썩임. 진짜/가짜 확인용 디버그 표시는 없음(필요하면 `bShowRuleStateDebug`처럼 추가).

### 라운드 난이도 1단계 (빌드·DA·빌라 검사 완료, **PIE 미확인**, 커밋 안 함, 2026-11-13)
- 진우 방향: 끝이 없는 게임(실패로만 끝남, 몇 라운드 버티나). 주문 상한 = 트럭 선반 18칸. 중반에 18개까지 채우되 필수 비율 낮게, 후반엔 필수 비율만 계속 올림. 맵·빌라·주택·방해도 라운드마다 늘어남. 같은 종류 택배 반복 OK.
- 주문 구간 `FDeliveryContractBand` = 총 주문 수(`MinimumOrders`/`MaximumOrders`) + `MandatoryShare`. `UDeliveryRoundDefinition::MaximumOrdersPerRound`(18).
- 구간 6개(주문·월드 경계 같음): R1-2 주문 3-4/50% · R3-4 6-8/40% · R5-6 10-12/30% · R7-8 14-16/25% · R9-10 18/25% · R11+ 18/30%. 방해 세기 1,1,2,2,2,3. 방해 등장: R1 쉬운 4종, R3 대문·감지등, R5 폭우·미로.
- 끝없는 성장 `FDeliveryEndlessGrowth`(DA `EndlessGrowth`, 마지막 구간 이후): 필수 비율 라운드당 +5%(최대 100%), 주택 2라운드마다 +1(최대 12, 도로 +2칸/집, 최대 30), 방해 2라운드마다 +1(최대 12, 집당 최대 3), 빌라 모듈 라운드당 +2(최대 40), 층 3라운드마다 +1(최대 5). `ResolveWorldBand`/`ResolveContractBand`가 계산(`FindWorldBand` 대체).
- 빌라 상한 근거: `verify_villa_door_capacity.py`(읽기 전용, 구간별 빌라 주소 상한 + 가짜 문 과반, 시드 40) → R1~R15·40모듈 5층 전부 40/40. 48모듈 5층은 10/40, 44모듈은 4/40 실패(레이아웃이 일찍 멈춤) → 끝없는 성장 상한 40모듈/5층. 주택 부지는 `verify_neighborhood_lot_capacity.py`로 구간별 최대 집 수 40/40 확인. 더 큰 빌라·10층은 모듈 추가(엘리베이터 등) 후.
- 방해 세기: `AYardHazard::HazardLevel`(복제) + `ApplyHazardLevel`, 각 방해 `*ByLevel`(`FYardHazardLevelValue` 1/2/3). 경비견 추격속도·물기 데미지·쿨다운, 폭우 맑음/비 시간, 대문 잠김/쾅 확률, 감지등 꺼짐 지연, 장식물 인형 수(1-3, 집 세 번째 자리 추가)·속도, 미로 열 7/9/11, 택배함 먹는 시간·되찾을 시간, 문패 간격·가짜 확률. 손으로 배치한 방해는 기존 값.
- 가짜 배송지(진우 결정): 배송지가 아닌 집·문이 배송지보다 **항상 많아야** 한다. 가짜 집도 배송지 집과 똑같이 생기고 방해도 붙는다. 주문에 안 쓰는 주소 슬롯은 문·주택이 되지 않고(주문 선택을 라운드 시드로 고정, `BuildOrdersForCurrentRound`/`MakeBaseDefinition`), 가짜는 따로 보장한다:
  - 주택: 배송지 집 ≤ (집 수 - 1) / 2. 빌라가 못 받는 주소(`FDeliveryWorldBand::MaximumVillaAddresses`)는 주택으로 먼저 간다.
  - 빌라: 가짜 문 ≥ 주문 문 + `MinDecoyDoorsOverAddresses`(1). 못 넣으면 레이아웃을 다시 만들고, 모든 계획이 실패할 때만 가짜가 적은 빌라를 받는다.
  - 방해: 배송지 집 우선 배치를 없애고 모든 집에 고르게(`PlaceHazards`).
  - 한 주소에 택배 여러 개: `FDeliveryContractBand::MaximumPackagesPerAddress`. R1-6은 1, R7+는 2. 주소 수용량(빌라 상한 + (최소 집 수 - 1) / 2)을 넘는 만큼만(+랜덤 0~2) 같은 주소로 묶는다. 같은 주소는 같은 수령인. 주소가 모자라면 묶기 전에 집·빌라를 키운다(진우 방향).
  - 구간 집 수/도로: (3,4)/6-8, (5,6)/10-13, (7,8)/14-17 ×2, (8,9)/16-20 ×2, 끝없는 성장 집 최대 12. 빌라 주소 상한 3, 6, 9, 9, 10, 10.
- 에셋: `configure_round_definition.py`(주문 슬롯 18, 이름 30, 택배 상한: 탄산·유리·서류 무제한, 꽃 4, 거울 3, 인형 2, 빌라 주소 18, 호수 층 최대 10(빌라 층으로 다시 제한)), `configure_delivery_world_bands.py`, `fix_warehouse_spawn_grid.py`(창고 스폰 07-18을 01-06 아래 2줄×6칸, y -1060/-1200, 130 간격. **임시 배치**: 창고 맵을 제대로 만들 때 다시 놓기). 실행 전 에셋 백업 `E:\unreal\.wp-claude\scratch\backup_difficulty\`.
- PIE 확인할 것: 창고 스폰 07-18 위치(벽·트럭과 안 겹치는지), R1 주문 3-4개, 라벨 주소와 빌라 문/주택이 맞는지. 라운드 번호 바꿔 보기는 아직 방법 없음. **나중에 할 것: 디버그 시작 라운드 설정**(R7+ 주소 묶기·같은 수령인, 집 7~9채, 빌라 40모듈은 게임 안에서 아직 못 봄).
- 안 한 것: 처음 나오는 방해를 그 라운드에 단독으로 붙이기(초안 3번), 평점 재조정. 다음 단계: ~~택배함 진짜/가짜~~(위 섹션), 플레이어 위협 방해 + 빌라 내부 방해(나중에 같이 정하기로).

### 멀티 점검 준비 (빌드 완료, **2인 PIE 미확인**, 커밋 안 함, 2026-11-13)
- 점검표: `Docs/Claude/MULTI_TEST.md` (준비, 창고→동네→복귀 단계별, 방해 8종 클라 기준 확인, 결과 기록 표).
- PIE 설정: `Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini` → Listen Server, 2명, 창 1280×720 (로컬 설정, git 아님).
- 클라 전용 문제 6건 수정(자세한 건 MULTI_TEST.md): 선반 택배 OnRep, 먹힌 택배·탑승 캐릭터 `bAlwaysRelevant`, 원격 시야 `AYardHazard::GetPlayerView`, `RestartCurrentRound` ServerTravel, 방해 넷 컬 500m, `PackageDefinition` 복제.

### 마당 방해 ⑧ 정원 미로 (빌드·시드 40 검증 오류 0, PIE 확인됨, 커밋 안 함, 2026-11-13)
- PIE(진우, 2026-11-13): 괜찮음. 캐릭터 크기가 더 작아질 수 있어서 칸·통로·높이 같은 세부 수치는 캐릭터가 들어온 뒤 조정.
- `AHedgeMazeHazard`(`Gameplay/Neighborhood/HedgeMazeHazard.h/.cpp`): 포치 끝(집 앞 벽+`PorchDepth` 200)~앞 울타리 안쪽, 울타리 폭 전체에 `Rows` 3 × `Columns` 11 칸(약 2m) 미로.
  - 산울타리: 큐브 ISM, 높이 `HedgeHeight` 220(눈높이 위, 던지면 넘어감 — 진우: 던지기 허용), 두께 50, BlockAll, 내비 영향 없음.
  - 입구 = 대문 앞 가운데 칸, 출구 = 포치 앞 가운데 칸. 깊이 우선 백트래킹이라 길은 정확히 하나.
  - 시드 = HashCombine(생성기 `GenerationSeed`, HouseIndex) → 라운드마다 새 미로, 집마다 다름, 라운드 중엔 고정. 시드만 복제하고 각 머신이 같은 벽(충돌 포함)을 만듦.
  - 서버 로그 `[HedgeMaze] house N seed S: 3x11, H hedges, route R cells`. BP `On Maze Built`(나중에 진짜 산울타리 메시).
- 생성기: 미로 집은 대문 안쪽 돌길을 안 깖(바깥 부분만). `PlaceHazards`에 같은 마당 금지 쌍: 미로+정원 장식물, 미로+경비견(디버그 강제 목록은 무시). `HazardClasses`에 `HedgeMaze` 기본 등록.
- `verify_neighborhood_roads.py`에 금지 쌍 검사 추가.
- 확장 아이디어(진우, 나중에): 라운드가 진행될수록 미로가 커지게(`Rows`/`Columns`를 대역별로). 라운드 중 미로 변경은 안 함.

### 마당 방해 ⑦ 국지성 폭우 (빌드·에셋 검증 완료, PIE 확인됨, 커밋 안 함, 2026-11-12)
- PIE(진우, 2026-11-13): 작동 OK. 구름 생김새(납작한 구 격자)는 나중에 다듬을 때 바꾸기로.
- `ADownpourHazard`(`Gameplay/Neighborhood/DownpourHazard.h/.cpp`): 앞마당(집 앞 벽~울타리) 위 `CloudHeight` 600에 구름(구 ISM 격자), 비 올 때 빗줄기(실린더 ISM, 로컬 연출).
  - 주기(서버, 복제 `RainState`): 맑음 `DryDuration` 6 → 예고 `GatheringDuration` 2(구름 점점 어두워짐) → 비 `RainDuration` 8. 시작 지점은 랜덤.
  - 비 올 때 `ExposureCheckInterval` 0.1초마다: 비 구역 안 + 위로 트레이스(Visibility, 택배·드는 사람 무시)가 구름 높이까지 안 막힌 물에 약한 택배에 `AddRainExposure`. 들고 있어도 젖음. 지붕 처마(40cm) 밑은 안 젖음.
  - BP `On Rain State Changed(State)` — 소리/나이아가라는 여기서.
- 택배 재질: `UPackageDefinition::Material`(`EPackageMaterial` Standard/Paper/Electronics) + `WetWarningTime`/`WetDamageTime`.
  - `ADeliveryPackage`: `IsWaterSensitive`, `AddRainExposure`, 복제 `Wetness`(0~1, 안 마름)/`bWetWarningTriggered`/`bSoaked`. 다 젖으면 `DamagePackage`(평점·매니페스트 파손 기존대로).
  - BP `On Wetness Changed`, `On Wet Warning Effect(Material)`, `On Soaked Effect(Material)`, 델리게이트 `OnWetnessChanged`. 디버그 메시지(지직거림/흐물흐물/합선/망가짐).
- 에셋(`configure_package_materials.py`, 검증 후 저장): 장난감 = Electronics(2초/4초). 새 `DA_Package_Documents`("서류 · 도서", Standard, Paper, 3초/6초) + `BP_Package_Documents`(BP_DeliveryPackage 복제). `DA_Round_Test` 풀에 추가(필수 2.5, 선택 2.5, 티어 1, R1부터, 라운드당 2, 보상 ×1.1). `configure_round_definition.py`도 같이 갱신.
- 생성기 `HazardClasses`에 `Downpour → ADownpourHazard` 기본 등록(L_Neighborhood 인스턴스에서도 확인). 가중치는 기존 대역 설정(R3+)에 이미 있음.
- 종이 라벨 번짐은 보류(진우 승인한 초안에서 뺌).

### 마당 방해 ⑥ 정원 장식물(난쟁이 인형) (빌드 완료, PIE 확인됨, 커밋 안 함, 2026-11-12)
- `Gameplay/Neighborhood/GardenOrnamentHazard.h/.cpp` `AGardenOrnamentHazard`(서버 두뇌) + `GardenGnome.h/.cpp` `AGardenGnome`
  (복제 몸체, 이동 복제, 원기둥 몸통·구 머리·원뿔 모자, BlockAll, IInteractable "난쟁이 인형 차기").
  - 서버 BeginPlay에서 `GnomeHomes`(집 앞벽 기준 마당 좌표, 기본 2개: (450, 380), (650, -420))에 인형 스폰. EndPlay에서 제거.
  - `WatchDistance`(2500) 안 플레이어가 시야 반각 `LookHalfAngle`(40°) 안에 두고 가리는 벽이 없으면(Visibility 트레이스) 그 인형은 정지.
    끌던 택배도 수평 속도 0.
  - 안 볼 때: 마당 바닥의 멈춘 택배(안 들림·배달/분실/삼킴/적재 아님, 은닉처 근처 아님)에 다가가 75cm 안이면 끌기 시작.
    `StashPoint`(앞벽 기준 (-400, 880), 집 옆)까지 끌고 감. 택배는 물리 그대로 인형 뒤 50cm로 속도를 줘서 끌림(분실 아님).
    집을 가로지르면 앞쪽 모서리를 돌아서 감(`RouteTo`).
  - 끌 택배가 없으면 `BlockPoint`(앞벽 기준 (130, 0), 배달 존 앞)에 나란히 모여 막음.
  - 차기: 즉시 집(시작 자리)으로 복귀, 끌던 택배 놓음. 플레이어가 택배를 집으면 인형은 놓음.
  - BP 이벤트(인형): On Moving Changed(움직임 시작/정지, 긁는 소리용), On Kicked.
- 생성기 `HazardClasses`에 `GardenOrnament → AGardenOrnamentHazard` 기본 등록. 가중치: 모든 구간(R1-2 포함)에 있음.
- 1차 PIE 피드백(진우) → 수정(빌드 완료, PIE 확인됨):
  - 시야: 원뿔 40° → 카메라 프러스텀(카메라 매니저 가로 FOV, `AssumedAspectRatio` 16:9, `ViewMarginDegrees` 6°). 발·몸통·모자 끝 3점 중 하나라도 화면 안 + 벽에 안 가리면 정지.
  - 차기: 집으로 순간이동 → 물리로 날아감(차는 사람 반대쪽 `KickSpeed` 750 + 위 `KickUpSpeed` 450, 회전). 복제 `bKnocked`(클라도 물리 켬).
    `KickRestTime`(0.6초) 멈추거나 `KickMaxAirTime`(5초) 지나면 착지 자리에서 다시 섬. BP `On Kicked(Kicker)` — 캐릭터 차기 애니는 몽타주가 생기면 여기서 연결.
  - 활성 트리거: 플레이어가 대문에서 `ActivationDistance`(1500) 안에 처음 들어오기 전엔 안 움직임(`bActivated`).
  - 배달 완료된 택배는 일부러 안 건드림(배달 판정 되돌리기 없음).

### 마당 방해 ⑤ 인체감지등 (문 숨김 방식으로 수정·빌드 완료, PIE 확인됨, 커밋 안 함, 2026-11-11)
- 2~4번 방해(문패·택배함·대문)는 커밋 `c2ec3db`로 푸시됨. 1차 빌드 실패: 람다가 static `CubeMesh`를 캡처 → 캡처 제거.
- `Gameplay/Neighborhood/MotionLightHazard.h/.cpp` `AMotionLightHazard`(AYardHazard), C++ 블록아웃:
  - 서버 BeginPlay에서 집 앞벽 가운데(마당 X = `HouseFrontOffset`)로 이동. 현관 위 등(LampHousing) + 스포트라이트(그림자 끔).
  - 마당 안 + 등에서 `DetectDistance`(800) 안의 플레이어가 `MoveSpeedThreshold`(20) 넘게 움직이면 켜짐.
    감시 대상 전원이 `OffDelay`(3초) 동안 멈춰 있으면 꺼짐. 복제 `bLightOn`.
  - 켜짐: 진짜 문 패널을 숨김(생성기 `SetHouseDoorHidden`, ISM 인스턴스 축소, 재생성 때도 유지; 처음엔 벽색 덮개였으나 튀어나와 어색해서 교체), 앞벽에 가짜 문 + 계단(`FakeDoor`/`FakeStep`, 진짜 문에서 `FakeDoorOffset` 350, 번지 홀짝으로 좌우).
    꺼짐: 덮개·가짜 문 숨김. 배달 존은 진짜 문 그대로. 색은 생성기 HouseWallColor/HouseDoorColor/PathColor.
  - 문 크기·현관 높이는 생성기 cpp 상수와 맞춰 둔 값(`DoorSize` 120×220, `PorchHeight` 15) — 생성기 값을 바꾸면 같이 바꿀 것.
  - BP 이벤트 On Light Switched(켜짐).
- 생성기 `HazardClasses`에 `MotionLight → AMotionLightHazard` 기본 등록. 가중치 R3+ 구간에만 있음 → 테스트는 `DebugForcedHazards`.

### 마당 방해 ④ 고장 난 자동 대문 (빌드 완료, PIE 확인됨, 커밋 안 함, 2026-11-11)
- `Gameplay/Neighborhood/FaultyGateHazard.h/.cpp` `AFaultyGateHazard`(AYardHazard + IInteractable), C++ 블록아웃 미닫이 패널 + 상태등:
  - 서버 BeginPlay에서 대문 틈(마당 X = 울타리선)으로 이동. 패널은 울타리선 14cm 안쪽에서 +Y로 미끄러져 울타리 뒤로 열림. 폭은 생성기 `GateWidth`.
  - 대문 중심에서 `OpenDistance`(200)+반폭 안(양쪽)에 플레이어가 오면 열림. `LockChance`(0.25)로 대신 `LockDuration`(4초) 잠김 → 끝나면 재굴림 없이 열림.
  - 아무도 없으면 `CloseDelay`(1.5초) 뒤 닫힘. 열려 있는 동안 `SlamCheckInterval`(3초)마다 `SlamChance`(0.15)로 쾅 닫힘:
    길목의 택배(안 들린 것)에 `SlamPackageSpeed`(600) 충격, 플레이어는 `SlamPlayerSpeed`(500)로 밀려남(각자 있던 쪽으로).
  - 닫힌 뒤 `ReopenDelay`(2초) 동안 반응 안 함. 닫힌 대문은 두드리기(상호작용)로 즉시 열림(잠김 포함).
  - 상태등: 초록 열림 / 빨강 잠김 / 어두운 노랑 닫힘. 복제 `bOpen`/`bLocked`, 쾅은 `MulticastSlam`.
  - BP 이벤트: On Gate State Changed(열림, 잠김) / On Gate Slammed. 경비견 깨우기 연동은 보류.
- 생성기 `HazardClasses`에 `FaultyGate → AFaultyGateHazard` 기본 등록. 가중치: R3+ 구간에만 있음(R1-2에는 없음).
- 확인할 것: 다가가면 열리는지, 잠김·두드리기, 쾅 닫힐 때 밀려나는지, 문패 판(번지판)과 안 겹치는지, 클라이언트 패널 위치.
- 1차 빌드 실패: 두 방해 cpp에서 `IsValid(Package->HoldingCharacter)`가 불완전 타입 → `WeirdPackageCharacter.h` include 추가
  (가짜 택배함은 지난번 unity 빌드에서 우연히 통과했던 것).
- 테스트 도구: 생성기 `DebugForcedHazards`(배열, 인스턴스에서 편집). 비어 있지 않으면 구간 대신 정확히 이 방해들을 주문 있는 집부터
  하나씩 배치. 클래스 없는 종류는 건너뜀. **평소엔 비워 둘 것.** (2026-11-11 맵에 FaultyGate가 저장돼 있던 것을 `fix_neighborhood_debug_hazards.py`로 비움, 확인 스크립트 `audit_neighborhood_debug_hazards.py`)

### 마당 방해 ③ 가짜 택배함 (빌드 완료, PIE 확인됨, 커밋 안 함, 2026-11-11)
- `Gameplay/Neighborhood/MimicParcelBoxHazard.h/.cpp` `AMimicParcelBoxHazard`(AYardHazard + IInteractable), C++ 블록아웃(상자·경첩 뚜껑·파란 번호판):
  - 서버 BeginPlay에서 현관 옆으로 이동: 마당 좌표 (집 앞벽 + 60, 215), 도로 쪽을 봄(`PlacementFromHouseFront`). 집 배달 존(±100)과 안 겹침.
  - 상자 위 `SwallowZone`에 택배가 `RestingSpeed`(30) 이하로 `SwallowDelay`(1.5초) 머물면 삼킴(들고 있는 택배는 제외).
  - 삼킨 뒤 `RecoverWindow`(5초) 안에 상호작용(두드리기, 들고 있어도 가능)하면 앞으로 뱉음(`SpitVelocity`). 지나면 `MarkLost`(기존 분실 감점·매니페스트).
  - 플레이어가 `ReactDistance`(350) 안이면 뚜껑이 들썩임(복제 `bPlayerNearby`, 로컬 애니). 삼킬/뱉을 때 뚜껑 꽉 닫힘(`MulticastChomp`).
  - BP 이벤트: On Player Nearby Changed / On Package Swallowed / On Packages Spat Out / On Package Digested / On Hit Empty.
- `ADeliveryPackage`: `SwallowedBy`(복제) + `Swallow`/`ReleaseFromSwallow`/`IsSwallowed`. 삼켜지면 숨김·충돌/물리 끔·시간 규칙 정지·집기 불가.
- 생성기 `HazardClasses`에 `MimicParcelBox → AMimicParcelBoxHazard` 기본 등록(BP 없음). 구간 가중치는 이미 있음(R1-2: 개 1 / 문패 0.5 / 택배함 0.5).
- 확인할 것: 택배를 상자 위에 두면 1.5초 뒤 먹는지, 5초 안에 두드리면 뱉는지, 지나면 분실 처리(평점)되는지, 뚜껑 들썩임, 클라이언트에서도 숨김/복귀가 맞는지.

### 마당 방해 ② 바뀌는 문패 (빌드·시드 40 검증 오류 0, PIE 확인됨, 커밋 안 함, 2026-11-10)
- 순서(진우 승인): 바뀌는 문패 → 가짜 택배함 → 자동 대문 → 인체감지등 → 정원 장식물 → 폭우(택배 재질 속성 필요) → 미로.
- `Gameplay/Neighborhood/ShiftingHouseNumberHazard.h/.cpp` `AShiftingHouseNumberHazard`(AYardHazard, 비주얼 없음, `bAlwaysRelevant`):
  - 서버가 `DisplayedNumber`(복제)를 정함. 시작 시 `FakeChance`(0.6)로 가짜 번호.
  - 플레이어가 `RevealDistance`(600) 안에서 판을 보면(시야 반각 `LookHalfAngle` 25°) 진짜 번호로 복귀.
  - `ShiftInterval`(4초)마다, `WatchDistance`(4000) 안에서 아무도 판을 안 볼 때만 다시 굴림(진짜/가짜).
  - 가짜 번호: `OtherHouseNumberChance`(0.5)로 동네 다른 집 번호를 빌려 옴(다른 진짜 주소와 겹칠 수 있음), 아니면 빈 번호. 빌라 번지·자기 번호는 제외.
  - BP 이벤트 `On Displayed Number Changed(번호, 가짜 여부)`. EndPlay에서 원래 번호로 되돌림.
- 생성기: `SetHousePlateNumber(집 인덱스, 번호)`(로컬, 0이면 원래 번호, 판 재생성 때도 유지), `GetHousePlateLocation`, `HousePlateTexts`.
  `HazardClasses`에 `ShiftingHouseNumber → AShiftingHouseNumberHazard` 기본 등록(BP 없음).
- 구간 가중치는 이미 들어 있음(R1-2: 개 1.0 / 문패 0.5 → 방해가 나오면 1/3 확률로 문패).
- 확인할 것: 도로에서 가짜 번호가 보이는지, 가까이 가서 보면 진짜로 바뀌는지, 보고 있는 동안은 안 바뀌는지, 클라이언트도 같은 번호인지.

### 번지·호수 명패 (빌드·PIE 확인 완료, 커밋 `ef78b3f`, 2026-11-10)
- 배경: TextRender 기본 폰트(RobotoDistanceField)에 한글이 없어 "번지/호/빌라"가 깨짐. 한글 오프라인 폰트를 만들어 봤으나
  기본 텍스트 머티리얼이 디스턴스 필드용이라 일반 페이지(RGB 전부 흰색)는 글자가 꽉 찬 사각형으로 나옴. 진우 결정으로 폰트 방식은 버리고
  **명패 위에 숫자만** 적는 방식으로 변경(폰트 에셋·스크립트 삭제).
  - 참고: 다시 한글 오프라인 폰트가 필요하면 `alpha_only`(→ TC_DistanceFieldFont, 알파를 G8에 복제)로 만들어야 기본 머티리얼에서 보임.
- 주소 체계: `BuildRoundHouseAddresses`가 빌라 번지(`RoundVillaNumber`)를 먼저 뽑고, 빌라 호수 라벨을 "{번지}번지 {호}호"로 바꿈
  (`UWeirdPackageGameInstance::MakeVillaUnitAddress`, 번지 없으면 "{호}호"). 미끼 문/미사용 라벨도 같은 형식.
- 빌라 문 명패: `ADeliveryDropoffZone`에 `PlateLabel`(복제)·`PlateFrame`/`PlateFace`(큐브) 추가. 검정 판 + 금색 테두리 + 금색 숫자("207"),
  텍스트 크기에 맞춰 판 크기 조절. `ConfigureDeliveryAddress(Id, Display, PlateLabel)` 세 번째 인자 추가, `SetAddressPlateVisible`.
  `FVillaDoorAssignment::UnitNumber` 추가.
- 번지판(다른 모양): 주택 대문 판과 빌라 캐노피 위에 파란 판 + 흰 테두리 + 흰 숫자(`AddressPlateMesh`/`AddressPlateFrameMesh`).
  `ANeighborhoodGenerator::VillaNumber`(복제)는 라운드 값 우선, 없으면 빈 번호. "빌라" 한글 간판은 제거. 주택 배달 존은 명패 숨김.
- 1차 PIE(진우): 라벨·번지판·호수판 모두 정상. 단 호수판이 문에서 70cm 떨어져 떠 있었음(배달 존 중심 위치).
  → `ADeliveryDropoffZone::SetPlateSurfaceOffset`(복제)로 텍스트·판을 문 쪽으로 당김. 빌라 생성기가
  `DoorZoneDistance - AVillaModule::DoorPanelThickness(6) - PlateDepth(2.6) - 0.3`만큼 당겨 문 패널 표면에 붙임. PIE 확인됨.
- 번지판 판(파랑·흰 테두리)이 안 보이고 숫자만 떠 있던 버그: `AddressPlateMesh`/`AddressPlateFrameMesh`에 큐브 메시를 안 넣었음 → 생성자 큐브 목록에 추가. PIE 확인됨.
- 조사 스크립트: `audit_villa_door_surfaces.py`(모듈별 문 슬롯·DoorZoneDistance 출력).

### 동네 생성기 커밋 `e3c7c8c` 푸시 (2026-11-10)
- 입력 모드 복원·질량 경고 수정: 사용자 PIE 확인 완료(경고 없음, 복귀 후 정상 입력).
- 남은 것: ~~한글 폰트~~(명패 방식으로 해결), 마당 방해 나머지 7종, 결과 화면 복귀 버튼(WBP), 빌라 문 메시.

### 전체 루프 PIE 결과 (2026-11-10, 사용자)
- 출발 → 동네 도착 → 배달까지 대체로 됨.
- 주소 안 뜨는 "기본 택배상자": `DeliveryTestMap`에 손으로 놓인 `BP_DeliveryPackage` 2개(주문이 아님 → 수령인/주소 빈칸, Address_A, **필수**). 배달 못 해서 미배달 페널티(-2×2)로 평점이 깎임. (`audit_warehouse_packages.py`로 확인. TestMap에도 FragileGlass 1개.) → 처리 방법 사용자 결정 대기.
- 복귀 안 됨: 평점과 무관. 결과 화면에 복귀 투표 버튼이 연결된 위젯이 없었음(`RequestReturnToWarehouse`를 부르는 BP 없음, `WarehouseReturnVoteText`도 미바인딩). 수정(**빌드 대기**): 결과 화면에서 Enter = 복귀 찬성(`PlayerController::SetupInputComponent`), 결과 텍스트 아래에 "[Enter] 창고 복귀 찬성 + 투표 현황"을 붙임. 나중에 WBP에 버튼을 달면 같은 함수 사용.
- 사용자: 테스트 상자 2개 직접 삭제. Enter 복귀 확인됨("나머지는 다 잘 돼").
- 수정(**빌드 대기**): 창고로 돌아오면 결과 화면의 UI 입력 모드/커서가 남던 문제 → `PlayerController::BeginPlay`(로컬)에서 `FInputModeGameOnly` + 커서 숨김. 들고 있는 상자(물리 꺼짐)의 Hit에서 `GetMass` 경고 → 물리 시뮬 중이 아니면 충격 처리 건너뜀(임펄스 0이라 동작 변화 없음).
- 빌라 시드: L_Neighborhood 빌라 생성기 인스턴스가 `bUseRandomSeed=false`(항상 1337) → `fix_neighborhood_villa_seed.py`로 켬.

### ③-6 배송 맵 전환 (완료, 2026-11-10)
- `configure_neighborhood_delivery_map.py`: `BP_DeliveryGameMode.DeliveryMap` = `L_Neighborhood`(창고 맵 그대로). L_Neighborhood의 라운드 종료 존을 트럭 옆 (-200,-450,100)으로 이동(트럭 뒤 경사로 자리였음). 복귀 투표는 기존 종료 존 그대로.
- 확인할 것: 창고에서 출발 → 동네에 트럭 도착·슬롯 복원 → 주택(번지)/빌라(호) 배달 → 종료 존 → 창고 복귀.
- 이걸로 동네 생성기 6단계 끝. 사용자: 다 만든 뒤 한 번에 커밋/푸시.

### ③-5 마당 방해 프레임워크 + 경비견 (빌드·검증 완료, PIE 확인됨, 2026-11-06)
- 검증(시드 40, 폴백 1~2개): 오류 0, 평균 방해 1.48개(집당 1, 중복 없음). 실제 스폰은 게임 월드에서만이라 PIE 확인 필요.
- `Gameplay/Neighborhood/YardHazard.h/.cpp` `AYardHazard`(추상): 생성기가 지연 스폰 → `ConfigureForYard`(종류, 집 번호/인덱스, 마당 프레임(X=도로 쪽), 마당 반 크기, 집 앞벽 위치, 주소) → 스폰 완료. `IsInsideYard`, `YardToWorld`, BP 이벤트 `On Yard Hazard Placed`. 손으로 배치한 경우 `HasYard()` false.
- `AGuardDog` 부모를 `AYardHazard`로 변경(BP_GuardDog 그대로). 마당 개는 울타리 안(+50cm) 플레이어만 쫓고, 없으면 제자리로 돌아감(`ReturnSpeed`). 손 배치 개는 예전처럼 `DetectionRadius`.
- 생성기 `PlaceHazards`: 개수 = 구간 `Min/MaximumYardHazards`(폴백 1~2), 집당 최대 `MaximumHazardsPerHouse`, 가중치 `HazardWeights` 중 `HazardClasses`에 클래스가 있는 종류만. 주문 있는 집부터 한 바퀴씩, 같은 집에 같은 종류 중복 없음. `HazardClasses` 기본값은 GuardDog → `/Game/testBP/BP_GuardDog`. 스폰 위치는 앞마당 보도 옆(두 번째는 반대편). 게임 월드 서버에서만 스폰.
- 나머지 7종(폭우, 고장 대문, 센서등, 정원 장식, 산울타리 미로, 미믹 택배함, 번지 바뀜)은 클래스만 추가하면 됨.

### ③-4 빌라 필지 (빌드·맵 배치·검증 완료, **PIE 미확인**, 2026-11-06)
- `configure_neighborhood_villa.py` 실행 완료: L_Neighborhood에 "Villa Layout Generator (interior)" (200000,0,0). 검증 시드 40개 오류 0, 빌라가 골목에 놓인 경우 0. 포털은 게임 월드에서만 생겨서 PIE로 확인 필요.
- `NeighborhoodGenerator::PlaceVillaLot`(주택보다 먼저): 트럭이 갈 수 있는 도로 옆, 막다른 길 아닌 필지 우선(없으면 도로 옆 아무 곳, 그래도 없으면 아무 필지). 광장 옆 제외. 주택은 그 칸을 피함.
- 외관 블록아웃: 16×14m, 높이 = 층수×4.2m+0.6m (층수 = 구간 `MaximumVillaFloors`, 없으면 3), 지붕, 입구 캐노피, 현관, 넓은 보도, "빌라" 간판(한글 폰트 문제 동일). 담장 없음.
- 포털 자동 생성(게임 월드 서버): 외부 문 = 외관 앞(포털 -X가 도로 쪽), 내부 문 = 맵의 `AVillaLayoutGenerator` 원점 +110 (L_Villa와 같은 배치). `SpawnActorDeferred`로 짝을 지정한 뒤 스폰. 클래스 기본값은 `/Game/Villa/BP_VillaEntrancePortal`.
- 빌라 내부는 기존 생성기 그대로(구간·시드·폴백). 동네 맵에서는 주택 주소를 빼고 문을 만듦(③-3).
- 빌드 후: `configure_neighborhood_villa.py`로 L_Neighborhood에 `BP_VillaLayoutGenerator`를 (200000,0,0)에 배치 → `verify_neighborhood_roads.py`(빌라 필지 검사 추가).

### ③-3 주택 필지 (빌드·검증 완료, **PIE 미확인**, 2026-11-05)
- 검증(시드 1~40, 에디터 폴백 2~4채): 오류 0, 평균 주택 3.0채, 골목 주택 0.65채.
- 사용자 PIE: 모양 "나쁘지 않음". 미끼 집 거절은 아직 안 봄.
- **나중에 고칠 것**: TextRender 기본 폰트에 한글이 없어 "번지"가 네모로 깨짐(대문 판, 배달 존 텍스트 모두). 한글 폰트(Font 에셋, 오프라인 캐시)를 만들어 텍스트 머티리얼/폰트를 지정해야 함.
- 주소 분배(창고, `GameMode::PrepareRoundDisplayAddresses`): 라운드 시드로 주택 수(구간 `Min/MaximumHouseCount`) 결정 → 주문 주소 풀의 `HouseAddressShare`(구간, 기본 0.5)만큼을 주택 주소로(주택 수 이하, 빌라는 최소 1개 유지). 빌라 주소는 "302호", 주택 주소는 "12번지"(`GameInstance::BuildRoundHouseAddresses`, 번호 1~99 중복 없음).
- 빌라: 맵에 `NeighborhoodGenerator`가 있으면 주택 주소를 빼고 문을 만든다(`MakeBaseDefinition`, 폴백 계획도 같은 정의 사용). L_Villa 단독 맵에서는 주택 주소도 빌라 문에 붙음(임시, ⑥에서 맵 교체).
- 생성기 `PlaceHouses`: 주택 수 = 창고에서 정한 값(없으면 구간/폴백 2~4). 필지 우선순위: 골목 막다른 끝 → 도로 막다른 끝 → 나머지(광장 옆 필지 제외). 주문 주소는 무작위 집에, 나머지 집은 다른 번지의 디코이.
- 블록아웃(필지 로컬, X=도로 쪽): 집 10×9×6m(앞벽이 필지 중심에서 3m), 지붕, 문, 현관 2×3m, 현관→도로 보도, 울타리 높이 1.3m(필지 안쪽 0.6m), 앞 대문 폭 2.2m(트럭 못 들어감), 대문 기둥 2.6m + 번지 판(텍스트). 마당 잔디는 충돌 없음.
- 배달 존: 게임 월드 서버에서만 집마다 하나(디코이는 주소 None = 거절). `Houses` 복제 → 클라가 메시/번지 텍스트를 직접 만듦.
- 검증: `verify_neighborhood_roads.py`에 주택 검사(도로/필지 위치, 도로를 바라봄, 번호 중복) 추가.

### 확인할 것 (빌드 후)
1. 창고 맵 트럭 위치/방향, 터미널에서 "필수 상자 N개 부족" → 슬롯에 다 꽂으면 "출발 [E]".
2. 출발 → L_Villa에서 트럭이 `DeliveryTruckArrivalAnchor`에 나타나고 택배가 슬롯에 꽂혀 있는지 (앵커 높이가 예전엔 택배 기준이었을 수 있음 → 트럭이 떨어지거나 묻히면 앵커를 바닥으로).
3. 트럭 정차 + 무인 → 셔터/경사로 열림 → 택배 꺼내 배달.

---

## 최근 완료: 트럭 짐칸·선반·운전석 칸 (2026-11-04, 커밋 `ae81959` 푸시)

사용자 판단: 차량은 거의 끝. 아래는 참고 기록. PIE 확인 항목은 남아 있으면 이어서 볼 것.

## 짐칸 선반 + 슬롯 시스템 (2026-11-04)

사용자 설계: 양쪽 벽 선반 3×3(총 18칸). 상자를 들고 선반을 보면 빈 칸에 반투명 고스트, E로 자동 장착. 슬롯 상자는 물리 꺼짐 + 트럭에 고정 + **규칙 전부 정지(안전지대)**. 슬롯 크기 구분은 아직 없음(나중에 소형/대형 가능). 나중에 "선반에 실린 상자 = 출발 시 실린 택배 = 배달할 상자"로 루프 연결 예정(보류 이슈 #2). 의자 2개(짐칸 안쪽 양쪽, 마주 보게)는 **사용자가 메시를 찾아서 줌**.

### 한 것 (빌드 + 에셋 + BP 확인, **PIE 미확인, 커밋 안 함**)
- **선반 메시** `E:\ETC\delivery-truck\working_source\build_delivery_truck_shelf.py` → `SM_DeliveryTruck_Shelf.fbx`. 트럭 .blend에서 UV를 따와 트럭 텍스처 사용 (프레임 = 뒷문 손잡이 회색, 판 = 범퍼 짙은 회색). 210×60×185cm, 판 윗면 4/66/128. 충돌은 `UBX_` 박스 7개.
  - UE 5.7 Interchange는 `auto_generate_collision=False`면 UBX/UCX도 안 가져온다. True로 둬야 커스텀 박스가 들어옴.
- **UE 에셋** `configure_delivery_truck_shelf_assets.py` (에디터: `run_delivery_truck_shelf_assets_editor.py`): 선반 임포트 + `M_CargoSlotPreview`(반투명 Unlit, 하늘색, 불투명도 0.35).
- **C++**
  - `ADeliveryTruck`: `CargoShelfLeft` (-225,-125,95.6) / `CargoShelfRight` (yaw 180). 셔터·경사로처럼 weld 안 함 + Vehicle 채널 무시. `CargoSlotPackages`(리플리케이트, 18칸, 인덱스 = 선반*9 + 층*3 + 열). 슬롯 = 열 오프셋 {-68,0,68}, 높이 {29.6,91.6,153.6}, 벽에서 30. `FindFreeCargoSlotInView`(시선 레이와 35cm 이내 + 벽에 안 가림), `StorePackageInCargoSlot` / `RemovePackageFromCargo`(서버), `Show/HideCargoSlotPreview`(로컬).
  - `ADeliveryPackage::StoredInTruck`(리플리케이트): 저장 중엔 Tick 규칙, 충돌 데미지, 장난감 이름 듣기 정지. 저장 시 물리 끔, Vehicle 채널 무시, 선반에 attach(weld 없음).
  - `AWeirdPackageCharacter`: 들고 있을 때 `UpdateCargoSlotFocus`(시선이 트럭 또는 저장된 상자에 맞으면 빈 슬롯 찾기 → 고스트), 프롬프트 "선반에 넣기 [E]", `ServerStoreHeldPackageInCargo`(거리 검증). 저장된 상자도 잡기 가능(잡을 때 슬롯에서 빼고 물리 복구).

### 좌석 (2026-11-04, 빌드 + BP 적용, PIE 미확인)
- 출처: Fab "MLV: Refined (Personnel Module)" by Ruver, **CC BY 4.0**. 원본 `E:\ETC\mlv-refined-personnel-module`. 출처 표기 `Docs/ThirdPartyCredits.md`, `E:\ETC\delivery-truck\ATTRIBUTION.md`. 게임 크레딧에도 넣어야 함.
- `build_delivery_truck_seat.py`: 원본 `Object192`(앞좌석 2개)에서 -X쪽 하나(1,574면)만 추출, +X를 보게, 피벗 바닥 중앙, 67×53×105cm, 트럭 범퍼 짙은 회색 UV, UBX 박스 2개. 원본 시트 텍스처는 V-Ray 맵이라 실파일 없음.
- `configure_delivery_truck_shelf_assets.py`가 선반+좌석 임포트(`INTERIOR_MESHES`). 이미 있는 `M_CargoSlotPreview`는 다시 만들지 않음 (`DeleteAllMaterialExpressions`가 에디터를 크래시시킴).
- C++: `CabSeatDriver` (110,-60,95.6) / `CabSeatPassenger` (110,60,95.6) 충돌 없음. `CargoSeatLeft` (-25,-91.4,95.6) yaw 90 / `CargoSeatRight` yaw -90, 충돌 있음(선반과 같은 방식). `PassengerSeat2/3` → (-25, ∓85, 140).
- **창문 유리화 (2026-11-04, 재임포트 + 검증, PIE 미확인):** `build_delivery_truck.py`의 `assign_window_glass`가 텍스처에서 유리색(0.35,0.42,0.47 ±0.1, 높이 ≥ 2.0m)인 면 14개(앞유리 6, 문 창문, 옆 작은 창)를 두 번째 머티리얼 슬롯으로 옮김. UE에서 슬롯 0 `DeliveryTruckExterior` = `M_DeliveryTruck_Blue`, 슬롯 1 `DeliveryTruckGlass` = `M_DeliveryTruck_Glass`(반투명, Surface 라이팅, 불투명도 0.35, 양면). 운전석 칸엔 대시보드/바닥이 없어서 유리 너머로 좌석과 빈 껍데기가 보인다.

### 운전석 칸 꾸미기 (진행 중, 2026-11-04)
- 사용자 결정: 운전석 칸은 꾸민다 + 유리 불투명도 올림. 유리는 Fab "Advanced Glass Material Pack"(스탠다드 라이선스, 무료) 사용 → 사용자가 프로젝트에 추가 예정. 대시보드는 Fab "Car-Dash"(Abhiraj Pratap Singh, 스탠다드 라이선스, OBJ zip) → 사용자가 `E:\ETC\car-dash`에 받을 예정. 핸들은 MLV에서 추출.
- **빌드는 사용자가 직접 돌린다. Claude는 Build.bat 실행 금지.**
- 완료: `build_delivery_truck_mlv_parts.py`(구 `_seat.py`)가 좌석 + 핸들(`SM_DeliveryTruck_SteeringWheel`, 지름 30cm, 림 짙은 회색/허브 밝은 회색) 출력. 트럭 빌드에 운전석 칸 바닥판(칸막이 ~ x 1.65*1.25) 추가 후 재빌드(FBX만, UE 재임포트는 아직). 좌석 크기 C++: 운전석 칸 2배 (117, ∓60), 짐칸 1.5배 (-25, ∓74.6) — **빌드 전**.
- 이후 완료 (에셋 임포트 끝, **C++는 사용자 빌드 대기**):
  - 유리: `MI_DeliveryTruck_Glass` (부모 `AdvancedGlassPack/.../M_Glass_CleanMaster`, Opacity 0.5, Color (0.25,0.32,0.38), Metallic 0.5, Roughness 0.05). 마스터에 Used With Skeletal Mesh를 켰다(팩 에셋 수정). 처음 만든 `M_DeliveryTruck_Glass`는 스크립트가 삭제.
  - 대시보드: `build_delivery_truck_dashboard.py` — Car-Dash OBJ(cm)의 온전한 절반(Y≤0)을 미러링해 대칭으로, 180° 회전, 피벗 = 앞유리 쪽 윗변 중앙, 짙은 회색. 137×36×44cm, 5,092면. 출처는 `Docs/ThirdPartyCredits.md`(Fab 스탠다드 섹션).
  - 운전석 칸 실제 깊이는 칸막이(x 50) ~ 앞유리 아랫단(x≈169) **119cm**. 2배 좌석(134cm)은 수치상 대시보드와 겹치지만 밖에서 보면 대시보드에 가려 자연스러워서 사용자 요청대로 2배 유지 (블렌더 비교 렌더로 확인).
  - C++: `CabDashboard` (169,0,196) ×1.75, `CabSteeringWheel` (160,-60,215) ×2, 둘 다 충돌 없음. 좌석 크기 변경과 함께 빌드 필요.
- 사용자 빌드 완료 (2026-11-04). BP에 `CabDashboard`/`CabSteeringWheel`/좌석 스케일 반영 확인, verify 스크립트 통과.
- **버그 수정:** 유리 슬롯이 비어 있었다 (처음 유리 작업 때부터). UE Python에서 `mesh.get_editor_property("materials")[i]`는 복사본이라 거기에 `set_editor_property`해도 반영 안 됨 → 새 `SkeletalMaterial`을 만들어 리스트째 넣도록 수정 (`imported_material_slot_name`은 읽기 전용이라 슬롯 이름을 FBX 이름으로 유지). 스크립트 끝에서 슬롯 저장을 검증한다. 지금 슬롯 0 = `M_DeliveryTruck_Blue`, 슬롯 1 = `MI_DeliveryTruck_Glass`.
- 사용자 확인 (2026-11-04): 유리 진하기 OK. 앞좌석도 1.5배로, 대시보드/핸들 위치 조정 요청 → C++ 기본값 변경 (**빌드 대기**): 운전석 칸 좌석 (100, ∓60, 95.6) ×1.5, `CabDashboard` (178, 0, 212) ×1.75 (윗면이 앞유리 아랫단에 닿아 보닛 안쪽을 가림), `CabSteeringWheel` (160, -60, 222) ×1.5. 블렌더 렌더(운전석 시점/정면/옆)로 확인한 값.
- 주의: BP 에디터에서 이 컴포넌트를 직접 옮기고 저장하면 BP 값이 C++ 기본값보다 우선한다. 이후 C++에서 바꿔도 BP에 저장된 값은 안 바뀐다.
- 사용자가 BP에서 직접 조정한 값을 C++ 기본값으로 반영 (**빌드 대기**): `CabDashboard` (207, 0, 173) 스케일 (3.031, 1.931, 1.75), `CabSteeringWheel` (182, -60, 174) Roll -10 ×1.5. 앞좌석은 (100, ∓60) ×1.5 그대로.
- 트럭 메시에 운전석 칸 **방화벽**(앞 막) 추가: x 201(앞유리 아래 끝 x 201.5, z 180) 세로 면, 폭 ±130, 바닥~180, 짙은 회색. 대시보드 앞부분과 보닛 속을 가림. 재임포트 완료, BP의 조정값 유지 확인.

### PIE에서 확인할 것
1. 상자 들고 짐칸에서 선반 보기 → 고스트 위치/크기, 프롬프트.
2. E → 장착, 트럭 몰아도 안 떨어지는지, 다른 클라이언트에도 붙어 보이는지.
3. 장착 상자 보고 E → 다시 들기. 탄산/유리/꽃 상자가 선반에서 경고가 안 올라가는지.
4. 선반 충돌(사람/상자), 셔터가 열린 채로 위쪽 선반과 안 겹치는지(선반 꼭대기 바닥+185, 접힌 셔터 바닥+193).

---

## 이전 작업: 트럭 1.25배 + 짐칸 자동 개폐 (2026-11-04)

사용자 결정: 짐칸에 사람이 들어감 → 트럭 1.25배. 뒷문은 운전자 없음 + 정차 시 자동으로 열리고, 움직이거나 운전자가 타면 닫힘. 열리면 경사로가 나옴. 짐칸 택배 칸은 사용자가 나중에 따로 만듦.

### 한 것 (빌드 + 에셋 적용 + 커맨드릿 검증 완료, **PIE 미확인, 커밋 안 함**)
- **블렌더** (`E:\ETC\delivery-truck\working_source\build_delivery_truck.py`, git 밖. 원본 백업은 스크래치 폴더에만 있음)
  - `VEHICLE_SCALE = 1.25`. 루트/바퀴 본 tail +Y (회전 0).
  - **스케일 100 해결:** 리그를 cm로 익스포트 (`scene.unit_settings.scale_length = 0.01` + 리그 ×100 → 익스포트 후 원복). 미터 단위에서는 FBX 옵션 4종 × UE convert_scene_unit 켜기/끄기 모두 루트 스케일 100이었음.
  - 셔터 면(21개)을 `SM_DeliveryTruck_CargoDoor`로 분리 (피벗 = 위쪽 힌지). 경사로 `SM_DeliveryTruck_Ramp` 220×140×4cm (피벗 = 트럭 쪽 윗변, -X로 뻗음). 짐칸 바닥판(문턱 높이)과 운전석 칸막이 면 추가.
  - `WP_TRUCK_OUTPUT` 환경변수로 출력 폴더 바꿔 테스트 가능. `validate_delivery_truck_fbx.py -- <fbx>`로 경로 지정 가능.
- **UE 에셋** (`configure_delivery_truck_cargo_assets.py`, 에디터에서 `run_delivery_truck_cargo_assets_editor.py`로 실행)
  - 기존 SK 위에 덮어쓰기 임포트 + 스켈레톤 ref pose 갱신. 기존 피직스 에셋 유지 (새로 만들면 바퀴 본에도 바디가 생김). 루트 identity 검증 후 저장.
  - 피직스: 루트 바디 박스 8개로 짐칸을 비움 (바닥 윗면 95.6, 벽/지붕/문 위/문 옆 기둥, 운전석 블록 x≥50).
  - `M_DeliveryTruck_Blue` 양면 + `bUsedWithSkeletalMesh` (MapCheck 경고 해결). COM (0,0,69.4), ChassisHeight 200, ChassisWidth 225.
- **C++**
  - 바퀴 반지름 44.41, 폭 30, 서스펜션 10/15. 좌석/하차/카메라(암 800) 위치 ×1.25. 하차: 운전석 (125,-210,110), 조수석 (125,210,110), 짐칸 좌석 (-680,0,110) (경사로 끝 바깥).
  - `CargoDoorMesh`/`CargoDeckMesh`/`CargoRampMesh` + 각 BoxComponent 충돌(BoxComponent, **weld 안 함**, Vehicle 채널 무시).
  - 서버: 운전자 없음 + 속도 ≤ `CargoOpenSpeed`(30) 가 `CargoOpenDelay`(1초) 지속 → `bCargoOpen`(리플리케이트). 운전자 탑승 또는 속도 > `CargoCloseSpeed`(100) → 닫힘.
  - 각 머신이 `CargoAnimProgress` 0→1 셔터(피치 +96, 천장 아래 수평) → 1→2 발판+경사로(60% 함께 슬라이드, 40% 경사로가 발판 끝에서 피치 +25.8). 발판 60cm(경사로 메시 X 스케일)가 범퍼(문턱 뒤 48cm) 위로 나가고, 경사로는 범퍼 바깥에서 시작로 보간. 닫힐 땐 역순. 셔터 충돌은 완전히 닫혔을 때만, 경사로 충돌은 완전히 펼쳐졌을 때만 켬.
  - 레이아웃/검증 스크립트 값 갱신, BP 적용 완료.

### PIE에서 확인할 것
1. 주행: WheelLoad, 직진/조향/후진, 크기가 커져서 느낌이 달라졌는지 (Mass 1500 그대로).
2. 내리고 1초 뒤 셔터가 **안쪽 위로** 접히는지 (방향 반대면 `CargoDoorOpenPitch`를 -96으로. 1차 PIE: 안쪽 접힘 확인, 각도 88→96으로 올림), 경사로가 나와서 끝이 땅에 닿는지.
3. 경사로로 걸어 올라가 짐칸에 서서 다닐 수 있는지, 벽/지붕 충돌, 운전석 칸막이.
4. 타면 경사로 → 셔터 순으로 닫히는지. 멀티 클라이언트에서 같은 모습인지.
5. 에디터에서 지면 정차 직후 차체가 경사로/셔터 충돌에 밀리지 않는지 (Vehicle 채널 무시).

### 주의
- `import_delivery_truck_asset.py`는 **실행하지 말 것**: 피직스 에셋을 새로 만들고 BP `anim_class`를 비운다. 재임포트는 `run_delivery_truck_cargo_assets_editor.py`로.
- `fix_delivery_truck_root_bone.py`, `fix_delivery_truck_drivetrain_and_collision.py`, `fix_delivery_truck_center_of_mass.py`는 1.25배 이전 값이라 쓰지 않는다.
- 에디터 -ExecutePythonScript 실행은 종료 시 크래시 코드(-1073741819)를 내지만 결과는 저장됨.

---

## 남은 이슈 (트럭)

| # | 내용 | 상태 |
|---|---|---|
| 2 | 트럭과 배달 루프 연결 | **끝남** (①②③ 완료, ④ 종료 존은 ③-6에서 트럭 옆으로. 2026-11-10) |
| 3 | 짐 실은 채 주행하면 택배가 물리로 굴러다녀 파손됨. 화물 고정 장치 없음 | **의도적 보류** |
| 5 | 엔진 토크 커브가 `OffroadCar_TorqueCurve`. BP 설명 문구도 오프로드 그대로 | **의도적 유지** (엔진 새로 만들기 어려움) |
| 7 | 좌석별 하차 위치. `ExitPoint` z=80이 캡슐 반높이(88)보다 낮아 첫 검사가 늘 실패하고, 예비 위치가 항상 `+Right`(조수석 쪽)였음 | **수정 (2026-11-03, 빌드+BP 적용, PIE 미확인).** 운전자 `ExitPoint` (100,-155,110), 조수석 `PassengerExitPoint` (100,155,110), 짐칸 좌석 2·3 `CargoExitPoint` (-400,0,110). 막혀 있으면 다른 하차 지점 순서로 시도 |
| 8 | 감속/하차 브레이크. `SetBrakeInput`으로 약한 브레이크를 주면 `bReverseAsBrake` 때문에 전진 중엔 1.0(풀브레이크)으로 바뀌고 후진 기어로 바뀜. 무인 시엔 `bRequiresControllerForInputs` 때문에 입력 자체가 무시됨 | **수정 (2026-11-03, 빌드 성공, PIE 미확인).** 손 떼면 브레이크 0 + `IdleBrakeInput`(= `CoastingBrakeInput` 0.15, 리플렉션으로 설정). 하차 시 서버에서만 `SetRequiresControllerForInputs(false)` → 같은 감속 → `ParkSpeedThreshold`(30cm/s) 이하에서 `SetParked(true)`. 탑승 시 원복. 멀티 클라이언트 PIE에서 RPC 경고 확인 필요 |
| - | 동승석 2, 3 위치가 CargoRoot와 같음 (x=-95). 하차할 공간이 없으면 피드백 없이 실패. 동승자도 운전석 쪽 EntryPoint로 탐 (하차는 좌석별로 수정됨) | 사소함 |

## 남은 이슈 (프로젝트 전반)

- ~~디버그 화면 출력 플래그가 기본으로 켜져 있다.~~ 2026-11-26에 기본 false로 바꿈.
- 레거시 필드가 남아 있다: `MandatoryOrderCandidates` / `OptionalOrderCandidates`, `PackagePhysicsHandle`, `bAutoRestartRoundOnEnd`, `PreselectedOptionalOrderIds`. `VillaGenerationDefinition`에 트리 방식과 층 방식(MinFloors, LobbyModules 등) 설정이 같이 있다.
- ~~`TryEndDeliveryRound`는 필수 택배가 빠져도 `SucceedDelivery()`를 호출한다.~~ 의도된 동작(평점으로 판정). 2026-12-21 영수증에 평점 변화와 미배달(필수) 개수를 보여 줘서 해결.
- 메시지 포맷 경고: `"평점 {0:+0.0;-0.0;0.0}"`. FText는 이 숫자 포맷을 지원하지 않는다 (LogTextFormatter Warning).
- `Saved/Crashes`에 커맨드릿 실행 리포트가 많이 쌓여 있다 (정리해도 됨).

---

## 완료 기록

### 2026-11-03
- **트럭 루트 본**: FBX 루트 본 roll 90 / scale 100 때문에 Chaos 서스펜션이 옆을 향해 WheelLoad 0N → 넘어짐. UE 에셋에서 identity로 리셋해 해결 (사용자 PIE 확인). 이후 1.25배 작업에서 블렌더 빌드 자체를 고쳐 근본 해결.
- 감속(IdleBrakeInput), 하차 후 주차, 좌석별 하차 지점, 핸드브레이크 스페이스. 커밋 `631bb7b` 푸시.
- Git 도입: GitHub private 저장소, `.gitignore`, 첫 커밋.
- **트럭 #1**: 운전자가 접속을 끊으면 트럭이 삭제되던 문제 수정.
  `AWeirdPackagePlayerController::PawnLeavingGame()`에서 트럭 좌석을 먼저 해제한다 (`ADeliveryTruck::ReleaseOccupantForLeavingController`). 운전자 캐릭터는 지우고 트럭은 남긴다.
- **트럭 #4**: 디퍼렌셜 AllWheelDrive → RearWheelDrive (C++ 기본값 + BP).
- **트럭 #6**: 피직스 에셋 캡슐 → 박스 (`fix_delivery_truck_drivetrain_and_collision.py`). 단 루트 본 프레임 문제 때문에 박스 크기/위치는 루트 본 수정 때 다시 계산해야 한다.
- 무게중심 오버라이드: 오프로드 값 (0,0,75) → (0,0,55.5). 루트 본 프레임 문제로 아직 올바르지 않다. 루트 본 수정 스크립트가 다시 넣는다.
