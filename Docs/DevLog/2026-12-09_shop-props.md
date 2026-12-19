# 2026-12-09 매점 남은 것: 자판기 단말기, 플라스틱 통, 카탈로그 탭

## 진우의 말 (원문)
> (다음 작업 고르기) "매점 남은 것"
> (시안 사진을 보고) 단말기 "C 택배 자판기", 주문 상자 "C 플라스틱 통"
> (한 화면에 다 넣은 카탈로그를 보고) "주문 카탈로그는 이전처럼 스크롤 형식이여도 괜찮을거야. 지금은 너무 다닥다닥 붙어있는 느낌이다. 그래서 가독성도 안 좋고. 스크롤이 별로라면 다른 방식을 사용해도 되겠지."
> (A 스크롤 / B 탭 사진을 보고) "B 탭"

## 남아 있던 것 (11-27 상점 1·2단계 뒤)
1. 카탈로그 9줄이 스크롤해야 다 보임.
2. 메인 메뉴 맵에 매점 코너가 없음. → 12-02 다듬기 3에서 창고를 다시 복사할 때 이미 들어가 있었다(WORKLOG만 예전 상태).
3. 단말기(검은 큐브 + 초록 판)와 주문 상자(분홍 큐브)가 임시 모양.

## 시안 (블렌더, `SourceArt/shop_props/build_shop_props.py --variant A|B|C`)
갈색 큐브는 배달 택배(소형 51 cm)로, 크기를 비교하려고 함께 놓았다.

![](images/2026-12-09_shop-props/concept_A.png)
![](images/2026-12-09_shop-props/concept_B.png)
![](images/2026-12-09_shop-props/concept_C.png)

- B의 갈색 상자는 배달 택배와 헷갈릴 수 있다고 적어 두었다. 진우는 단말기 C, 상자 C를 골랐다.

## 한 일
- **모델**: `build_shop_props.py -- --export`가 두 FBX를 만든다. 출력 폴더는 gitignore.
  - `SM_ShopVendingMachine`(66×90×182 cm, 바닥 가운데 기준, 앞 +X). 게임 모델에는 유리를 넣지 않아서 창 안의 작은 상자가 바로 보인다.
  - `SM_ShopTote`(42×42×38 cm, 가운데 기준). 충돌은 각각 UBX 상자 하나.
- **가져오기**: `run_shop_props_assets_editor.py`(에디터 실행) → `configure_shop_props_assets.py`가 `/Game/Shop/Props`에 메시 2개와 머티리얼을 만든다.
  - `MI_Shop_*` 9개는 `M_WarehouseTile` 위에 만들었다. 버튼 빛 `MI_Shop_ScreenGlow`는 `M_NeighborhoodEmissive` 위에 만들었다.
- **C++**
  - `AShopCatalogTerminal`: 몸체가 자판기다. 액터가 70 cm 위에 놓여서 몸체는 -70으로 내렸다. 주문한 통은 꺼내는 칸 앞(70, 0, -40)에 나온다.
  - `AShopItemBox`: 통 메시를 쓴다. `ToteBody` 슬롯의 `TileColor`를 품목 색으로 칠한다.
- **맵**: `fix_shop_corner.py`(커맨드릿)가 창고 맵과 메인 메뉴 맵에서 옛 초록 화면 판을 지우고 단말기의 회색 재질 덮어쓰기를 걷어냈다. `configure_warehouse_interior.py`의 `build_shop`에서도 그 두 가지를 뺐다.
- **카탈로그**(`UShopCatalogWidget`)
  - 1차: 9줄을 한 화면에 넣으려고 글씨와 여백을 줄였다. 진우가 "너무 다닥다닥, 가독성이 안 좋다"고 해서 되돌렸다.
  - 2차: 넉넉하게 했다. 이름 22, 설명 16, 제목 64, 줄 위아래 여백 11. "내 단계 0/4" 같은 보유 표시는 이름 옆에 둔다.
  - 판은 1160×1000으로 넓혀서 설명이 대부분 한 줄에 들어간다.
  - 방식 두 가지를 사진으로 비교했고, 진우가 **B 탭**을 골랐다.
    - 탭은 업그레이드(4) / 도구 · 소모품(4) / 꾸미기(1)다. 탭마다 4줄 이하라 스크롤이 없다.
    - 나누는 기준은 `TabOf`(효과 종류)이고, 새 품목은 따로 정하지 않으면 도구 · 소모품 탭에 들어간다.
    - 비교한 A(한 목록 스크롤)는 `-WPCatalogStyle=A`로 볼 수 있다. 처음 열 탭은 `-WPCatalogTab=`로 정한다.
- **테스트**: `-WPShopShot`에 매점 코너 넓게(`shop_corner`)와 통 가까이(`shop_totes`) 사진 단계를 넣었다. 실행은 `scratch/shop_shot.ps1`. 주문 9개, 열기, 도구 쓰기 모두 정상이다.

## 결과
| 전 (11-27) | 후 |
|---|---|
| ![](images/2026-12-09_shop-props/before_corner.png) | ![](images/2026-12-09_shop-props/game_corner.png) |
| ![](images/2026-12-09_shop-props/catalog_before.png) | ![](images/2026-12-09_shop-props/catalog_B_tab0.png) |

카탈로그 비교 (A 한 목록 스크롤 / B 탭 세 개, 진우 선택 B):

| A 스크롤 | B 업그레이드 | B 도구 · 소모품 | B 꾸미기 |
|---|---|---|---|
| ![](images/2026-12-09_shop-props/catalog_A_scroll.png) | ![](images/2026-12-09_shop-props/catalog_B_tab0.png) | ![](images/2026-12-09_shop-props/catalog_B_tab1.png) | ![](images/2026-12-09_shop-props/catalog_B_tab2.png) |

주문한 통 (품목 색): ![](images/2026-12-09_shop-props/game_totes.png)

## 확인 안 된 것
- PIE에서 자판기 앞 [E], 통 들기·던지기 느낌. 통이 예전 큐브(40 cm)와 크기가 비슷해서 물리는 같게 뒀다(4 kg).
- 자판기 한가운데를 지나는 가는 세로 줄. 바닥 칠 이음매와 같은 줄로 보이는데 원인은 확인하지 않았다.
- 1080p보다 작은 화면에서 넓어진 카탈로그(1160)가 잘리는지. 탭을 마우스로 눌러 보기(PIE).
