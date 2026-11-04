# 작업 로그 / 남은 이슈

세션을 끝낼 때 **"현재 진행 중"**과 **"남은 이슈"**를 최신 상태로 고치고, 끝난 일은 "완료 기록"으로 옮긴다.
최신 항목이 위로 오게 쓴다.

---

## 현재 진행 중: 트럭 ↔ 배달 루프 연결 (2026-11-04)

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

### 확인할 것 (빌드 후)
1. 창고 맵 트럭 위치/방향, 터미널에서 "필수 상자 N개 부족" → 슬롯에 다 꽂으면 "출발 [E]".
2. 출발 → L_Villa에서 트럭이 `DeliveryTruckArrivalAnchor`에 나타나고 택배가 슬롯에 꽂혀 있는지 (앵커 높이가 예전엔 택배 기준이었을 수 있음 → 트럭이 떨어지거나 묻히면 앵커를 바닥으로).
3. 트럭 정차 + 무인 → 셔터/경사로 열림 → 택배 꺼내 배달.

---

## 최근 완료: 트럭 짐칸·선반·운전석 칸 (2026-11-04, 커밋 `3204571` 푸시)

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
| 2 | 트럭과 배달 루프 연결 | **진행 중** (위 "현재 진행 중" ①② 완료, ③④ 남음) |
| 3 | 짐 실은 채 주행하면 택배가 물리로 굴러다녀 파손됨. 화물 고정 장치 없음 | **의도적 보류** |
| 5 | 엔진 토크 커브가 `OffroadCar_TorqueCurve`. BP 설명 문구도 오프로드 그대로 | **의도적 유지** (엔진 새로 만들기 어려움) |
| 7 | 좌석별 하차 위치. `ExitPoint` z=80이 캡슐 반높이(88)보다 낮아 첫 검사가 늘 실패하고, 예비 위치가 항상 `+Right`(조수석 쪽)였음 | **수정 (2026-11-03, 빌드+BP 적용, PIE 미확인).** 운전자 `ExitPoint` (100,-155,110), 조수석 `PassengerExitPoint` (100,155,110), 짐칸 좌석 2·3 `CargoExitPoint` (-400,0,110). 막혀 있으면 다른 하차 지점 순서로 시도 |
| 8 | 감속/하차 브레이크. `SetBrakeInput`으로 약한 브레이크를 주면 `bReverseAsBrake` 때문에 전진 중엔 1.0(풀브레이크)으로 바뀌고 후진 기어로 바뀜. 무인 시엔 `bRequiresControllerForInputs` 때문에 입력 자체가 무시됨 | **수정 (2026-11-03, 빌드 성공, PIE 미확인).** 손 떼면 브레이크 0 + `IdleBrakeInput`(= `CoastingBrakeInput` 0.15, 리플렉션으로 설정). 하차 시 서버에서만 `SetRequiresControllerForInputs(false)` → 같은 감속 → `ParkSpeedThreshold`(30cm/s) 이하에서 `SetParked(true)`. 탑승 시 원복. 멀티 클라이언트 PIE에서 RPC 경고 확인 필요 |
| - | 동승석 2, 3 위치가 CargoRoot와 같음 (x=-95). 하차할 공간이 없으면 피드백 없이 실패. 동승자도 운전석 쪽 EntryPoint로 탐 (하차는 좌석별로 수정됨) | 사소함 |

## 남은 이슈 (프로젝트 전반)

- 디버그 화면 출력 플래그가 기본으로 켜져 있다. 플레이테스트 전에 끌 것.
- 레거시 필드가 남아 있다: `MandatoryOrderCandidates` / `OptionalOrderCandidates`, `PackagePhysicsHandle`, `bAutoRestartRoundOnEnd`, `PreselectedOptionalOrderIds`. `VillaGenerationDefinition`에 트리 방식과 층 방식(MinFloors, LobbyModules 등) 설정이 같이 있다.
- `AWeirdPackageGameState::TryEndDeliveryRound`는 필수 택배가 빠져도 `SucceedDelivery()`를 호출한다 (페널티만 적용). 결과 UI에서 헷갈릴 수 있다.
- 메시지 포맷 경고: `"평점 {0:+0.0;-0.0;0.0}"`. FText는 이 숫자 포맷을 지원하지 않는다 (LogTextFormatter Warning).
- `Saved/Crashes`에 커맨드릿 실행 리포트가 많이 쌓여 있다 (정리해도 됨).

---

## 완료 기록

### 2026-11-03
- **트럭 루트 본**: FBX 루트 본 roll 90 / scale 100 때문에 Chaos 서스펜션이 옆을 향해 WheelLoad 0N → 넘어짐. UE 에셋에서 identity로 리셋해 해결 (사용자 PIE 확인). 이후 1.25배 작업에서 블렌더 빌드 자체를 고쳐 근본 해결.
- 감속(IdleBrakeInput), 하차 후 주차, 좌석별 하차 지점, 핸드브레이크 스페이스. 커밋 `f283f03` 푸시.
- Git 도입: GitHub private 저장소, `.gitignore`, 첫 커밋.
- **트럭 #1**: 운전자가 접속을 끊으면 트럭이 삭제되던 문제 수정.
  `AWeirdPackagePlayerController::PawnLeavingGame()`에서 트럭 좌석을 먼저 해제한다 (`ADeliveryTruck::ReleaseOccupantForLeavingController`). 운전자 캐릭터는 지우고 트럭은 남긴다.
- **트럭 #4**: 디퍼렌셜 AllWheelDrive → RearWheelDrive (C++ 기본값 + BP).
- **트럭 #6**: 피직스 에셋 캡슐 → 박스 (`fix_delivery_truck_drivetrain_and_collision.py`). 단 루트 본 프레임 문제 때문에 박스 크기/위치는 루트 본 수정 때 다시 계산해야 한다.
- 무게중심 오버라이드: 오프로드 값 (0,0,75) → (0,0,55.5). 루트 본 프레임 문제로 아직 올바르지 않다. 루트 본 수정 스크립트가 다시 넣는다.
