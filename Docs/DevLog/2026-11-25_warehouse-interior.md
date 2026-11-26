# 창고 실내: 드림코어 3a (바랜 사무 창고)

날짜: 2026-11-25. 맵 `DeliveryTestMap`. 앞선 결정은 [드림코어 룩 조사](2026-11-25_dreamcore-research.md)에 있다: 창고는 D 실내, 3a "하얗고 차가운 형광등".

## 요청
> 진우: "오케오케 넘어가보자" → 다음 작업으로 **창고 실내 (3a)** 를 골랐다.

## 시작할 때 창고
`audit_warehouse_layout.py`로 맵을 읽었다(읽기 전용).
- 80m짜리 회색 바둑판 바닥(`Floor`, `MI_ProcGrid`) 위에 트럭, 출발 터미널, 택배 스폰 18곳, 시험용 배달 존 3개, 라운드 종료 존만 있었다.
- 벽과 천장이 없다. 그래서 전에 빈 트럭이 바닥 끝을 넘어 떨어진 적도 있다.
- 내용물은 x -900~500, y -1900~0 안에 모여 있다(트럭 (-370,-1660), 터미널 (-660,-1900)).

## 만든 것
- `M_WarehouseTile`(`configure_warehouse_tile_material.py`): 월드 좌표 기준 정사각 타일.
  - 면의 방향(노멀)으로 바닥·벽·천장 평면을 골라서, 늘린 큐브 어디에 붙여도 타일 크기가 같다.
  - 줄눈과 체크무늬를 낼 수 있다. 파라미터는 TileColor, TileColor2, CheckerAmount, GroutColor, TileSize, GroutWidth, 거칠기, Specular.
- 미리보기 `run_warehouse_preview_editor.py`(실행 `scratch/run_warehouse_preview.ps1`):
  - 후보 하나씩 에디터 월드에 임시로 짓고, 시뮬레이션해서 다섯 자리에서 찍는다. 맵은 저장하지 않는다.
  - `WP_WH_VARIANT=map`이면 저장된 맵을 그대로 찍는다.

## 후보 (사진으로 고름)
A 흰 타일 홀(POOLS): 벽·바닥·천장이 전부 작은 흰 타일, 긴 형광등 줄, 천장 6m.

![](images/2026-11-25_warehouse-interior/option_A_white_tile_hall.png)

B 바랜 사무 창고: 아래는 연두 타일, 위는 하늘빛 흰 페인트, 체크무늬 바닥, 사각 매립등 천장, 천장 5m.

![](images/2026-11-25_warehouse-interior/option_B_pale_office.png)

C 끝없는 창고: 85×100m, 천장 14m, 9m 높이에 매달린 형광등 줄.

![](images/2026-11-25_warehouse-interior/option_C_endless.png)

> 진우: **B 바랜 사무 창고** → "그대로 맵에 적용"

## 맵에 적용
`configure_warehouse_interior.py`(커맨드릿, 다시 돌리면 `WH_*` 액터를 지우고 새로 짓는다):
- 방: x -1500~1100, y -2500~700(26×32m), 천장 5m. 트럭, 터미널, 스폰 줄이 모두 안에 들어간다.
- 벽은 하늘빛 흰색이다. 아래 140cm는 연두 타일 징두리이고, 그 위에 진녹색 띠가 있다.
- 천장은 60cm 흰 타일이다. 매립등 63개를 360cm 간격으로 달았다.
  - 등마다 차가운 흰빛 막대 조명이 하나씩 있다: 220cd, 길이 120, 반경 9m, 그림자 없음.
- 트럭 앞 +x 벽에 회색 셔터(420×400)를 달았다.
- 기존 `Floor`에는 체크무늬 머티리얼만 바꿔 달았다(45cm, 흰색과 세이지).
- 해와 하늘빛은 0으로 껐다(닫힌 방).
- `WH_PostProcess`: 수동 노출 -1, 블룸 0.9, 비네팅 0.3, 그레인 0.15, 약간 차가운 색 보정, 채도 0.9.
- 머티리얼 인스턴스 8개는 `/Game/Warehouse/Materials/`에 있다.

![](images/2026-11-25_warehouse-interior/applied_map.png)

![](images/2026-11-25_warehouse-interior/applied_ceiling.png)

## 문제 → 원인 → 해결
1. **시뮬레이션 월드에 액터를 만들 수 없음**
   - 원인: 파이썬에 `GameplayStatics.begin_deferred_actor_spawn_from_class`가 없다.
   - 해결: 후보 하나씩 에디터 월드에 짓고 시뮬레이션했다(실행마다 후보 1개). 큐브마다 자기 다이내믹 머티리얼을 두어서 시뮬레이션 복사본도 색을 유지한다.
2. **첫 사진이 거의 검정**
   - 원인: 새 머티리얼 셰이더가 컴파일되는 동안 찍혔다. 두 번째 실행부터는 캐시가 있어서 정상이었다.
3. **노출값을 바꿔도 사진이 똑같음**
   - 원인: `auto_exposure_bias`의 덮어쓰기 플래그(`override_auto_exposure_bias`)를 켜지 않았다.
   - 해결: 플래그를 켜고 -2~1을 비교해서 -1로 정했다.
4. **천장이 새까맘**
   - 장면 캡처에 루멘 표시 플래그를 켜도 그대로였다.
   - 원인: 아래로만 비추는 사각 조명(RectLight)이라 천장에 빛이 닿지 않았다.
   - 해결: 사방으로 빛나는 막대 조명(포인트 라이트 + `source_length`)을 등 40cm 아래에 달았다. 등 주변 천장이 밝아져서 실제 형광등처럼 보인다.

![](images/2026-11-25_warehouse-interior/fix_tube_light_ceiling.png)

5. **체크무늬가 안 나옴**(곳곳 사진에서 발견, 미리보기 B에서도 안 나왔음)
   - 원인: 컴포넌트 마스크 노드는 R·G 채널이 기본으로 켜져 있다. 체크 마스크에 줄눈(R)까지 실려서 체크 대신 줄눈 값이 섞였다.
   - 해결: 두 마스크의 채널 네 개를 모두 직접 지정하고, 스크립트가 저장 전에 마스크를 검사하게 했다. 머티리얼만 다시 만들었고 맵은 그대로다.

## 곳곳 사진 (2026-11-26)
> 진우: "확인해볼라고 했는데 지금 좀 힘들어서 곳곳 사진 좀 찍어주라 사진만으로도 확인 가능하게."

미리보기 스크립트에 눈높이 18곳(`t01`~`t18`)을 더했다(`WP_WH_VARIANT=map`). 체크무늬를 고친 뒤 찍은 사진이다.

![](images/2026-11-25_warehouse-interior/tour_1.png)

![](images/2026-11-25_warehouse-interior/tour_2.png)

![](images/2026-11-25_warehouse-interior/tour_3.png)

- 출발 터미널은 사진에 거의 보이지 않는다. 원래 바닥에 깐 평면(`Plane`) 하나뿐이기 때문이고, 이번 작업과는 관계없다.
- 바로 위를 보면 매립등 주변 천장이 하얗게 날아간다.
- 에디터가 한 번은 켜지는 데 9분 넘게 걸렸다(캐시 재생성으로 보임). 그 뒤로는 1분 안에 켜졌다.

## 버린 것
- A 흰 타일 홀, C 끝없는 창고(진우가 B를 고름).
- RectLight로 비추기(천장이 검게 나옴).
- 바닥 위에 2cm 타일 판 깔기: 스폰 지점(z=0)이 판 속에 묻힌다. 대신 기존 바닥의 머티리얼을 바꿨다.

## 확인 못 한 것
- PIE: 벽·천장 충돌, 트럭 주변 이동, 손전등, 체감 밝기.
- 사양: 그림자 없는 무버블 조명 63개. 아직 재지 않았다.
- 체크무늬는 고쳤다(위 5). 색이 너무 진한지는 진우가 사진으로 본다.

## 2차 수정 (2026-11-26)
> 진우: "출발지 문 키워주고 그 문 옆에 버튼 만들어서 지금 있는 출발 버튼 그거 연결해주고. 지금 있는 필요 없는 테스트 용도들 다 지워주고. 캐릭터가 들어왔다는 설정의 문 하나랑 만들어주고. 이 문은 출발 차고 문과 반대편에 있어야 해. 또 선택 상자. 필수 상자 나오는 곳 따로 만들어주고. 나왔다는 느낌의 물체? 물건? 통로? 뭐 그런 것도 만들어줘. 그리고 천장의 전등 반절로 줄여주고. 마지막으로 택배 트럭 이상한 그림자 지는거 없애줘."

`configure_warehouse_interior.py`를 다시 썼다(다시 돌리면 `WH_*`를 새로 지음).
- **출발**: 셔터 420×400 → 640×460. 바닥에 노란 정차선.
  - 셔터 옆(y -2130)에 노란 테두리의 버튼 판, 빨간 버튼, 초록 등을 달았다.
  - 기존 출발 터미널(상호작용 상자)을 버튼 위치로 옮기고, 바닥 평면은 숨겼다. 누르는 기능은 그대로다.
- **들어온 문**: 셔터 맞은편(-x 벽, y -300)에 닫힌 철문을 달았다. 작은 창, 손잡이, 위에 초록 등, 바닥 매트가 있다.
  - PlayerStart를 문 앞(-1250, -300)에 두고 방 안쪽을 보게 했다.
- **상자 나오는 곳**: +y 벽에서 컨베이어 두 대가 고무 띠 커튼을 지나 나오고, 미끄럼판으로 바닥 구역에 닿는다.
  - 빨강 = 필수(`Warehouse_01~12`), 파랑 = 선택(`Warehouse_13~24`).
  - 기존 스폰 지점 18개는 옮겼고(라운드 데이터가 01~18을 요구함) 19~24를 새로 만들었다.
- **코드**(빌드 필요):
  - `ADeliveryPackageSpawnPoint::SpawnArea`(Any/Required/Optional) 추가.
  - `GameMode`: 구역이 지정된 지점이 있으면 필수 상자는 필수 구역에, 선택 상자는 선택 구역에 ID 순으로 놓는다. 구역이 꽉 차면 다른 구역에 놓는다.
  - 구역이 없는 맵(TestMap)은 예전처럼 슬롯 ID로 놓는다.
- **천장 등**: 63 → 32(체크 배치), 등 하나는 220 → 300cd.
- **테스트용 삭제**: 창고 배달 존 3, 라운드 종료 존 1, 미리 놓인 캐릭터 1.

### 트럭의 이상한 그림자
- 조명·AO·루멘 GI·그림자를 하나씩 꺼 봐도 똑같았다. 그러니 그림자가 아니라 메시 노멀 문제다.

![](images/2026-11-25_warehouse-interior/truck_shadow_flags.png)

- 원인 1: 원본 OBJ(Sketchfab)가 상자 모서리까지 부드럽게 섞인 노멀을 가지고 있었다.
  - 고친 것: `build_delivery_truck.py`에 `fix_box_shading`을 넣었다. 원본 노멀을 지우고 30°보다 꺾인 모서리는 각지게 한다.
- 원인 2(진짜): UE 스켈레탈 메시 LOD 빌드 설정의 `recompute_normals`가 켜져 있어서, 고친 노멀을 버리고 다시 부드럽게 계산했다. 블렌더만 고쳤을 때는 사진이 똑같았다.
  - 고친 것: `configure_delivery_truck_cargo_assets.py`가 재임포트 뒤 이 설정을 끄고 검증한다.
- 재임포트 전 백업: `E:\unreal\.wp-claude\scratch\backup_truck_shading\`.

![](images/2026-11-25_warehouse-interior/truck_fixed.png)

![](images/2026-11-25_warehouse-interior/v2_1.png)

![](images/2026-11-25_warehouse-interior/v2_2.png)

### 빌드 뒤 확인 (2026-11-26)
- 진우 빌드 → 맵 스크립트를 다시 돌려 구역 값을 넣었다(필수 12, 선택 12).
- 2인 자동 테스트(`run_autotest.ps1 -CarrySize S`) 통과:
  - 창고 스폰 겹침 0, 짐 싣기, 출발 버튼 `dispatch=1`.
  - 동네 배달 2/2, 라운드 종료, 창고 복귀(2라운드).
- 시뮬레이션에서 상자 위치: 필수 2개는 빨강 구역, 선택 1개는 파랑 구역에 나왔다.
  - 그런데 필수 상자가 맨 뒷줄(`Warehouse_10`, `11` 자리)에 나왔다.
  - 원인: `FName::LexicalLess`. FName은 "Warehouse_10"을 이름 "Warehouse" + 숫자로 나눠 저장해서 "Warehouse_01"보다 앞에 온다.
  - 고친 것: 문자열로 비교(.cpp만). 진우 빌드 뒤 필수 2개가 (-925, 80), (-775, 80) = `Warehouse_01`, `02`(컨베이어 앞줄), 선택 1개가 `Warehouse_13`에 나오는 것을 확인했다.

![](images/2026-11-25_warehouse-interior/areas_order_fixed.png)

![](images/2026-11-25_warehouse-interior/areas_after_build.png)

## 튜토리얼 전광판 (2026-11-26)
> 진우: "이후 저기에 전광판? TV? 같은걸로 게임 방식이랑 튜토리얼 진행하는거 대충 써놓는걸로 하자. 또, 이후 상점도 만들긴 해야 해." → 다음 작업으로 전광판을 골랐다.

- 새 코드:
  - `AWarehouseInfoBoard`(Gameplay): 틀 큐브와 월드 공간 `UWidgetComponent`로 되어 있다. 모양은 `Style`(TV / LedSign / NoticeBoard), 문구는 `Title`과 `Sections`, 크기는 `ScreenSize`(480×270cm)로 바꾼다.
  - `UWarehouseInfoBoardWidget`(UI): 위젯 블루프린트 없이 코드로 화면을 만든다. 제목 아래 두 칸이다. 한글은 UMG 기본 글꼴로 잘 나온다.
  - `Build.cs`에 Slate와 SlateCore를 더했다.
- 문구: 튜토리얼 6단계, 게임 방식, 이상한 택배 5종, 조작. 키는 `IMC_Player`에서 읽었다(`audit_player_input_keys.py`).
  - E: 들기·놓기·꽂기·버튼
  - 좌클릭: 던지기
  - F: 손전등, J: 일지
  - Enter: 복귀 투표
- 미리보기에서 겪은 것:
  - 처음 400×225 화면은 글자가 작았다. 글자만 키우니 오른쪽 칸이 넘쳤다.
  - 그래서 화면을 480×270으로 키우고, 글자를 제목 70 / 소제목 44 / 본문 34로 정하고, 문구를 한 줄에 들어가게 줄였다.
- 후보(시작 위치에서 / A 셔터 벽 / B 천장에 매단 것):

![](images/2026-11-25_warehouse-interior/board_option_TV.png)

![](images/2026-11-25_warehouse-interior/board_option_LED.png)

![](images/2026-11-25_warehouse-interior/board_option_notice.png)

> 진우: **TV**, **A 셔터 벽**

- 맵: `configure_warehouse_interior.py`가 `WH_Board_TV`를 (1094, -400, 290)에 문 쪽을 보게 단다.
- C++ 기본 문구·크기를 바꿔서 진우가 빌드했다. 맵에서 새 문구가 다 들어가는 것을 사진으로 확인했다.

![](images/2026-11-25_warehouse-interior/board_applied.png)
