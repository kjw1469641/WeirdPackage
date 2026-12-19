# B·C·D도 매점 유니폼 염색이 되게: A1 재질로 맞추기 (2026-12-15)

> 진우: (B·C·D 다음 할 일로) "유니폼 색 재질"

## 한 줄 요약
B·C·D 재질을 A1과 같은 재질로 바꿨다. 이제 매점 염색(`Param` 색)이 네 캐릭터 모두 조끼와 모자에 먹는다. 기본 색은 원래와 똑같다.

![염색 무조명](images/2026-12-15_courier-uniform-dye/01_dye_unlit.png)

왼쪽부터 A1(노랑), D(빨강), C(초록), B(파랑). 언리얼 무조명 촬영이고, 매점 6색 가운데 4가지를 게임과 같은 방식으로 입혔다.

![창고 조명](images/2026-12-15_courier-uniform-dye/02_dye_warehouse.png)
![던지기](images/2026-12-15_courier-uniform-dye/03_dye_throw.png)

## 왜 안 됐나
- 게임은 메시의 `CUSTOM_UniformColor` 슬롯에 동적 재질을 만들고 `Param`에 색을 넣는다(`WeirdPackageCharacter.cpp` `ApplyShopLook`).
- A1의 재질은 슬롯마다 `Param` 하나로 색을 정한다.
- B·C·D는 FBX를 가져올 때 생긴 `FBXLegacyPhongSurfaceMaterial` 인스턴스라 색이 `DiffuseColor`에 있고, `Param`이 없다.

## 한 것 (`Content/Python/configure_courier_bcd_materials.py`)
- 슬롯 색이 A1 재질과 같으면 A1 재질을 그대로 쓴다. 유니폼, 트림, 눈, 명찰, 신발이 해당되고, 색 값이 소수 셋째 자리까지 같았다.
- 몸 색은 캐릭터마다 달라서 A1 몸 재질을 부모로 한 `MI_<X>_BodyColor`를 만들고 원래 색을 `Param`에 넣었다. B (0.29,0.40,0.29), C (0.641,0.262,0.314), D (0.36,0.56,0.40)이다.
- 쓰지 않게 된 FBX 재질은 지웠다.
- `run_courier_bcd_import_editor.py`가 가져오기 끝에 이 스크립트를 부른다. 다시 가져와도 재질이 유지된다.
- 검증: 슬롯마다 바탕 재질이 A1 것인지, `Param`이 있는지, 색이 원래와 같은지 다시 읽어 확인한다. 하나라도 틀리면 저장하지 않는다.

## 시행착오
처음 돌렸을 때 SUCCESS가 나왔지만 몸과 옷이 전부 검정이 될 뻔했다. 언리얼 Python은 재질에 없는 파라미터(`Param`)를 물으면 오류 없이 검정을 돌려준다. 그 값을 원래 색으로 알고 저장해 버렸다. 이제 실제로 있는 파라미터만 읽고, 색이 원래와 같은지까지 검증한다. B·C·D는 FBX에서 다시 가져와서 복구했다.

## 남은 것
- 게임 안에서 B·C·D로 염색해 보는 것은 아직 못 한다. 플레이어 캐릭터가 A1로 고정돼 있다(게임 연결 작업).
- `CourierB/CUSTOM_BodyColor_001`은 FBX 가져오기가 남기는 안 쓰는 재질이다. 해는 없다.
- 확인 도구: `scratch/vest_fix/ue_check.py`에 `UEC_DYE="r,g,b;..."`(선형, B·C·D·A1 순서)를 추가했다.
