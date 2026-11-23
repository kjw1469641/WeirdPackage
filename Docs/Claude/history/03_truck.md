# 개발 기록 03: 배달 트럭

> 이 문서는 대화 기록(`E:\unreal\.wp-claude\scratch\history_src\days\*.txt`), `Docs/Claude/WORKLOG.md`, `Docs/Claude/TECH_NOTES.md` 1~2절, `Docs/ThirdPartyCredits.md`, `E:\ETC\delivery-truck\ATTRIBUTION.md`, 현재 소스(`DeliveryTruck.*`, `WeirdPackageGameMode.*`)를 읽고 정리했다. git 기록은 보지 않았다. 커밋 해시는 대화에 나온 것만 적었다.
>
> **날짜 표기:** 대화 기록의 시각은 UTC다. WORKLOG는 한국 시간(KST = UTC+9)으로 날짜를 적어서, 대화 기록 기준 11-03 오후(UTC) 작업이 WORKLOG에는 "2026-11-04"로 적힌 경우가 있다. 이 문서는 대화 기록의 UTC 날짜를 쓰고, WORKLOG 날짜가 다르면 괄호로 같이 적는다.
>
> **인용:** 큰따옴표 안의 한국어는 진우가 채팅에 쓴 말 그대로다(맞춤법 포함). "선택지 답"은 Claude가 띄운 선택 창(AskUserQuestion)에 진우가 고른 답이다.

## 요약

배달 트럭은 Sketchfab의 CC BY 모델(Jasmin Daniel, "DELIVERY TRUCK")을 블렌더 스크립트로 리깅해 Chaos 차량으로 쓰는 것에서 출발했다. 11-03 이전(이전 "Cowork" 시기와 같은 날 앞선 세션)의 작업은 대화 기록이 없다. 기록이 있는 첫 문제는 트럭이 옆으로 넘어지고 WheelLoad가 0N인 것이었다. 원인은 FBX 루트 본의 roll 90°, scale 100이었다. 먼저 UE 에셋에서 루트 본을 identity로 고쳤고, 나중에 1.25배 확대 작업 때 블렌더에서 리그를 cm 단위로 내보내 근본적으로 해결했다. 같은 날 감속(IdleBrakeInput), 무인 주차, 좌석별 하차 지점을 정리했다. 이어서 진우의 설계대로 짐칸을 사람이 들어가는 공간으로 바꿨다. 트럭을 1.25배로 키우고, 셔터와 발판+경사로가 자동으로 열리고 닫히게 했다. 양쪽 벽에는 3×3 선반 두 개(18칸)를 달고, 상자를 들고 빈 칸을 보면 반투명 "고스트 박스"가 뜨는 슬롯 시스템을 만들었다. 11-04에는 좌석, 핸들, 대시보드, 유리, 방화벽으로 운전석 칸을 꾸몄다. 그다음 `TruckCargoZone`을 없애고 "선반에 실린 상자 = 출발한 택배 = 배달할 상자"로 루프를 연결했다. 배송 맵에서는 트럭과 슬롯 상태를 스냅샷으로 복원한다(`FindOrSpawnDeliveryTruck`). 이후 11-13~11-18에 멀티 클라이언트 버그를 고쳤고, 택배 크기(소·중·대)에 맞춰 슬롯 축소·확대 애니메이션을 넣었다. 물리 들기 도입에 따른 트럭 밀림(1.3m → 15cm)과 바퀴 트레이스 문제를 고쳤고, 운전 중 W를 떼면 브레이크가 걸리던 것도 관성 주행으로 바꿨다.

---

## 0. 출발점 (2026-11-03 이전, 기록 없음)

11-03 이전 작업은 대화 기록이 없다. 아래는 11-03 첫 세션이 읽은 WORKLOG, 커밋 메시지 초안(`E:\unreal\.wp-git\commit_message.txt`), 당시 코드에서 거꾸로 알아낸 상태다.

- **모델:** `E:\ETC\delivery-truck\source\DELIVERY_TRUCK.zip` (Sketchfab, Jasmin Daniel, CC BY 4.0). 블렌더 스크립트 `working_source/build_delivery_truck.py`가 OBJ를 읽어 리깅한다. 본은 루트 `DeliveryTruck` + 바퀴 `PhysWheel_FL/FR/BL/BR` 4개이고, 결과는 `output/SK_DeliveryTruck.fbx`다.
- **UE 쪽 스크립트(이전 시기):** `import_delivery_truck_asset.py`, `configure_delivery_truck_native.py`, `configure_delivery_truck_layout.py`, `audit_*`, `remove_delivery_truck_legacy_components.py` 등. 트럭 C++ 클래스는 `ADeliveryTruck`(`AWheeledVehiclePawn` 계열), `UDeliveryTruckWheel`, `UDeliveryTruckAnimInstance`다(애님 BP 없이 C++ AnimInstance).
- **이미 있던 기능:** 운전석 1 + 동승석 3(`PassengerSeat1~3`), 탑승 시 캐릭터를 숨기고 좌석에 붙이는 방식(`SetOccupantPresentation`), 안전 속도(`SafeExitSpeed` 300)를 넘을 때 하차하면 데미지와 튕겨 나감(`ApplyUnsafeExit`, `UnsafeExitUpwardVelocity` 180), 핸드브레이크.
- **11-03 같은 날 앞선 세션(대화 기록 없음, 백업 커밋 `1659341` 메시지로만 확인):**
  - 운전자 접속 종료 시 트럭이 삭제되던 문제 수정. `AWeirdPackagePlayerController::PawnLeavingGame()`에서 `ADeliveryTruck::ReleaseOccupantForLeavingController`로 좌석을 먼저 해제한다(WORKLOG "트럭 #1").
  - 디퍼렌셜 AllWheelDrive → RearWheelDrive (C++ 기본값 + BP, "트럭 #4").
  - 피직스 에셋 캡슐 → 박스(`fix_delivery_truck_drivetrain_and_collision.py`, "트럭 #6").
  - 무게중심 오버라이드: 오프로드 템플릿 값 (0,0,75) → (0,0,55.5).
  - 넘어짐 원인 진단과 수정 스크립트 `fix_delivery_truck_root_bone.py` 작성(아직 실행 안 함).
- **당시 문제:** PIE에서 트럭이 옆으로 넘어지거나 오뚝이처럼 흔들렸다. `showdebug vehicle`에서 WheelLoad 4개가 모두 0N이었다.
- **엔진 토크 커브:** 템플릿 `OffroadCar_TorqueCurve`를 그대로 쓴다. WORKLOG 이슈 #5에 "의도적 유지(엔진 새로 만들기 어려움)"로 남아 있다. CLAUDE.md는 이 때문에 OffroadCar 템플릿을 지우지 말라고 적어 둔다.

---

## 1. 타임라인

### 1-1. 루트 본 identity 리셋: UE 에셋에서 응급 처치 (11-03 11:29~11:38 UTC)

- **계기:** 진우: "WORKLOG 보고 트럭 작업 이어서 해줘". 첫 시도는 GitKraken CLI 훅 오류로 모든 도구 호출이 막혀서 실패했다. 진우가 환경을 고친 뒤 같은 요청을 다시 보냈다.
- **원인(앞선 세션의 진단, 스크립트 주석):** 블렌더 스크립트가 루트 본을 위쪽(`head (0,0,0)` → `tail (0,0,0.5)`)으로 만들었다. FBX primary bone axis가 Y라서 루트 본에 Lcl Rotation (90,0,0)이 들어갔고, 단위 변환 때문에 스케일 100도 붙었다. Chaos는 앞, 위, 서스펜션 방향을 루트 물리 바디(= 루트 본 프레임) 기준으로 잡는다. 그래서 서스펜션 레이가 옆으로 나가 땅을 못 찾았다. 무게중심 오버라이드 (0,0,Z)도 돌아간 프레임 기준으로 해석돼 옆으로 밀렸다.
- **시도:**
  - 백업 커밋 `1659341`을 만들었다(로컬).
  - `fix_delivery_truck_root_bone.py`를 커맨드릿으로 처음 실행했다. `SkeletonModifier.set_bone_transform(..., move_children=False)` + `commit_skeleton_to_skeletal_mesh()`를 쓰고, 바퀴 본이 0.5cm 넘게 움직이면 저장하지 않게 했다.
- **결과:**
  - 로그 `[TruckRoot] root before: roll 90.000009, scale (100,100,100)` → identity로 바뀌었다.
  - 바퀴 본 4개는 0.000cm 이동했다(FL (160.09, -99.20, 35.53) 등).
  - 차체 박스를 center (-33.6, 1.3, 147.9), size (579.2, 246.7, 214.6)로, 무게중심 오버라이드를 (0,0,55.5)로 다시 넣었다.
- **PIE:** 진우 "어어 이건 수정 잘 됐다." 에셋을 로컬 커밋 `c01838d`로 남겼다.
- **채택.** 다만 FBX 자체는 여전히 틀린 상태라 다시 임포트하면 깨진다.

### 1-2. 블렌더 쪽 근본 수정 첫 시도 → 보류 (11-03 11:41~12:07)

- **진우의 작업 규칙 두 가지(이후 메모리에 저장):** "블렌더는 D 드라이브에 설치되어 있단다. 그리고 깃에 올리는건 내가 올리라고 할 때만 올려줘. 너랑만 작업하는게 아니거든. 올려달라고 할 때 이제 이전이랑 비교해서 바뀐 파일만 올려주면 돼. ㅇㅋ?" Claude가 그 전에 만든 로컬 커밋 2개는 푸시하지 않은 상태로 보고했다.
- **시도:** 스크래치 폴더에서 루트/바퀴 본 tail을 +Y로 바꾸고, `apply_scale_options` 4종(FBX_SCALE_ALL/UNITS/NONE/CUSTOM)으로 각각 내보냈다. `io_scene_fbx.parse_fbx`로 FBX 노드를 덤프했다.
- **결과:**
  - **회전:** 본을 +Y로 두면 루트 본 Lcl Rotation이 사라졌다(해결 방법 확인).
  - **스케일:** 어떤 옵션이든 100이 `UnitScaleFactor` 아니면 Armature 노드 `Lcl Scaling` 중 한쪽에 남았다.
  - UE에서 실제로 임포트해 보려 했지만, FBX 임포트는 `-nullrhi` 커맨드릿에서 Slate assert(`CurrentApplication.IsValid()`)로 크래시했다. 이 경험이 CLAUDE.md "UE 5.7 Python 주의점"에 들어갔다.
  - 같은 시각 Codex가 `DeliveryTruck.cpp/h`, `BP_DeliveryTruck`, 트럭 Python 스크립트 2개를 고치고 있어서, 충돌을 피하려고 에디터를 띄우지 않고 멈췄다.
- **진우 판단:** "근데 그러면 지금 이거 적용 안된거지? 지금 이상한거 없이 잘 작동 되는데 이게 필요할까?" → Claude는 다시 임포트할 때만 필요하다고 답했다 → 진우 "ㅇㅋㅇㅋ 그러면 얘는 일단은 냅둬주라".
- **보류.** WORKLOG 4단계를 "보류. 다시 임포트하기 전에 반드시 할 것"으로 바꿨다. 이 보류는 몇 시간 뒤 1.25배 작업(1-5)에서 풀렸다.

### 1-3. 감속과 하차 후 브레이크·주차 (11-03 12:15~12:21)

- **계기(진우):** "지금 차량 운전을 할 때 이제 가속을 안 누르면 천천히 멈춰야 하잖아. … 지금 브레이크를 아예 걸어버리는 쪽으로 해보고 있는데 좀 빡세게 걸리는 것 같아서 브레이크가. 그리고 동일하게 운전자가 운전중에 내렸을 때도 되야 하는데 동일하게 안되던데? 지금 0.04로 해봤는데 이것도 좀 빡세게 걸리는 것 같아"
  - 당시 진우(또는 Codex)가 시험하던 방식: `SetBrakeInput`으로 약한 브레이크(0.04)를 주고, `UnPossessed`에서 주차 브레이크(`UnoccupiedBrakeInput` 0.65)를 줬다. WORKLOG #8에는 "사용자 의도 기능, 나중에 수정 예정"으로 적혀 있었다.
- **원인(엔진 코드 `ChaosVehicleMovementComponent.cpp` 확인):**
  1. 이 트럭은 `bReverseAsBrake`가 켜져 있다. 전진 3.6km/h 이상에서 브레이크 값이 0보다 조금이라도 크면 `CalcThrottleBrakeInput`이 1.0(풀브레이크)으로 바꾸고, 기어도 후진(-1)으로 바뀐다. 그래서 0.04든 0.01이든 세게 걸렸다.
  2. `bRequiresControllerForInputs`(기본 true) 때문에 컨트롤러가 없으면 입력 처리를 건너뛴다. 그래서 `UnPossessed`에서 넣은 브레이크는 무시됐다.
- **수정(진우 "수정해줘"):**
  - 손을 떼면 브레이크 입력은 0으로 두고, Chaos의 `IdleBrakeInput`을 `CoastingBrakeInput`(0.15)으로 건다. `IdleBrakeInput`은 protected이고 setter가 없어서 리플렉션(`FindFProperty<FFloatProperty>`)으로 쓴다.
  - 하차 시: 서버에서만 `SetRequiresControllerForInputs(false)` → 같은 감속 → `ParkSpeedThreshold` 30cm/s 이하에서 `SetParked(true)`. 탑승하면 원래대로 되돌린다. `UnoccupiedBrakeInput`은 삭제했다(BP에 저장된 값 없음을 확인).
  - 빌드는 Claude가 돌렸다(이때는 아직 "빌드 금지" 규칙이 없었다).
- **PIE:** 진우 "아주 잘 된다. 좋다."
- **채택.** 하지만 "운전자가 타 있어도 손을 떼면 0.15가 걸린다"는 부작용이 남았고, 11-18에 진우가 다시 지적했다(1-17).

### 1-4. 좌석별 하차 지점 (11-03 14:43~14:48)

- **계기(진우):** "내릴 때 조수석 쪽에서 내리거든? 이거 운전자는 운전석 쪽에서 내리게, 조수석 쪽은 조수석에서 내리게, 또 뒤에 창고 쪽은 차량 뒤 쪽에서 내려지게 만들어주라."
- **원인:**
  - `ExitPoint`가 조수석 쪽(y +155)에 있었다. 운전석은 y -48이다.
  - 높이 z 80이 캐릭터 캡슐 반높이(88)보다 낮아서 첫 위치 검사가 항상 바닥에 걸려 실패했다.
  - 그러면 예비 위치로 갔는데, 예비 위치는 무조건 `+Right`(조수석 쪽)로 계산됐다.
- **수정:**
  - 운전석 `ExitPoint` (100, -155, 110), 새 `PassengerExitPoint` (100, 155, 110), 새 `CargoExitPoint` (-400, 0, 110).
  - `FindExitLocation(Character, PreferredExitPoint, …)`: 원래 자리가 막혀 있으면 다른 하차 지점을 순서대로 시도한다.
  - `configure_delivery_truck_layout.py`, `verify_delivery_truck_native_config.py`에 값을 반영하고, 커맨드릿으로 BP에 적용·검증했다.
- **PIE:** 진우 "오케이 좋다." (바로 다음 요청으로 넘어감)
- **채택.** 이 값은 1.25배 작업 때 다시 바뀌었다(숫자 표 참고).

### 1-5. 짐칸 개폐 설계와 1.25배 확대, 블렌더 근본 해결 (11-03 14:50~15:33; WORKLOG는 "11-04")

- **계기(진우):** "다음은 차량 뒤 쪽 창고 부분이 열리고, 닫고 하게 해야 해. 할 수 있어?"
- **조사:** 블렌더로 뒤쪽과 내부를 렌더했다. 뒷문은 위로 말려 올라가는 셔터식이고, 몸체와 한 메시(몸체 껍데기 381면의 뒷면 일부)였다.
- **설계 질문 1 (선택지 답):**
  - 문 방식 = "셔터 위로 올리기"
  - 짐칸 사용 = "사람도 들어감"
  - 열기 조건 = 진우가 직접 입력: "실제로 플레이어가 여닫는게 아니라, 정차( + 운전자 없을 때) 중일 때 자동으로 열리고 움직이면 닫히는 구조."
  - Claude가 추천한 "뒤에서 E, 정차 중에만"과 "항상 가능(열고 달리면 택배가 빠지는 재미)"은 **채택되지 않았다**.
- **진우:** "전체적으로 바뀐거 이쁘게 정리해서 함 올리고 시작해줘. ㅇㅋ? 짐칸에는 택배 상자 넣는 칸 따로 만들어서 할 예정이니까 걱정말고 ㄱㄱ" → 원격 `308b5e3` 위로 로컬 커밋 2개와 현재 변경을 하나로 묶어 **`f283f03`**("배달 트럭 주행/탑승 정리: 루트 본 수정, 감속·주차, 좌석별 하차")을 푸시했다.
- **문제 발견:** 짐칸 내부 높이가 캐릭터(176cm)보다 낮았다.
- **설계 질문 2 (선택지 답):**
  - 짐칸 크기 = "트럭 1.25배 키우기"(Claude 추천. 내부 210cm, 문 192cm로 예상). 채택되지 않은 안: "짐칸 바닥 낮추고 문 키우기"(모델 수정이 많고 뒷바퀴 하우스와 겹침), "웅크려서 들어가기".
  - 오르기 = "문 열리면 경사로 나옴". 채택되지 않은 안: 고정 발판·계단, 점프(1.25배면 불가능).
- **블렌더 (`build_delivery_truck.py`, git 밖. 수정 전 원본은 스크래치 폴더에만 백업):**
  - `VEHICLE_SCALE = 1.25`, `global_scale=0.01 * VEHICLE_SCALE`. 루트/바퀴 본 tail을 +Y로(회전 0).
  - **스케일 100 실험:** UE 임포트를 `UnrealEditor.exe … -ExecutePythonScript … -RenderOffscreen`(창 있는 에디터 실행)으로 바꿔 커맨드릿 크래시를 피했다. 미터 단위로 내보낸 FBX는 4옵션 × `convert_scene_unit` 켜기/끄기 **8조합 모두** 루트 스케일 100.000이었다. 씬 단위를 cm로(`scene.unit_settings.scale_length = 0.01` + 리그 ×100, 내보낸 뒤 원복) 바꾸자 FBX `UnitScaleFactor`가 1이 되고, UE에서 4조합 모두 root scale 1.000, FL 바퀴 (200.1, -124.0, 44.4)로 나왔다. **채택.**
  - 셔터 면 21개를 법선과 위치로 골라 `SM_DeliveryTruck_CargoDoor`로 분리했다(피벗 = 위쪽 힌지). 처음 렌더에서는 +90°로 돌리면 바깥으로 열려서, 안쪽(천장 쪽)으로 접히는 방향을 확인했다.
  - 경사로 `SM_DeliveryTruck_Ramp` 220×140×4cm(피벗 = 트럭 쪽 윗변, -X로 뻗음), 짐칸 바닥판(문턱 높이), 운전석 칸막이 면을 추가했다.
  - 출력 크기 7.39 × 3.28 × 3.19m(전: 5.91 × 2.62 × 2.55m). 검증 스크립트 `validate_delivery_truck_fbx.py`가 경로 인자를 받게 고쳤다. 처음에는 경로 치환이 안 돼서 옛 FBX를 검사하고 실패했다. `WP_TRUCK_OUTPUT` 환경변수로 출력 폴더를 바꿀 수 있게 했다.
- **UE 에셋 (`configure_delivery_truck_cargo_assets.py`, 실행 래퍼 `run_delivery_truck_cargo_assets_editor.py`):**
  - 기존 SK 위에 덮어쓰기 임포트 + 스켈레톤 ref pose 갱신. **기존 피직스 에셋은 유지**한다(새로 만들면 바퀴 본에도 바디가 생긴다). 루트 identity를 검증한 뒤 저장한다.
  - 피직스: 루트 바디 박스 8개로 짐칸 안을 비웠다(바닥 윗면 95.6, 벽, 지붕, 문 위, 문 옆 기둥, 운전석 블록 x≥50).
  - `M_DeliveryTruck_Blue`를 양면으로 바꾸고 `bUsedWithSkeletalMesh`를 켰다(안에서 벽이 투명하게 보이던 문제와 MapCheck 경고를 같이 해결). COM (0,0,69.4), ChassisHeight 200, ChassisWidth 225.
- **C++:**
  - 바퀴 반지름 44.41, 폭 30, 서스펜션 MaxRaise/MaxDrop 8/12 → 10/15(`DeliveryTruckWheel.cpp`).
  - 좌석, 하차 지점, 카메라 위치 ×1.25(카메라 암 650 → 800). `CargoRoot` (-95,0,75) → (-119,0,96).
  - `CargoDoorMesh`/`CargoRampMesh` + 각 `BoxComponent` 충돌. weld하지 않고 Vehicle 채널을 무시한다(차체 물리가 자기 부품에 밀리지 않게).
  - 서버: 운전자 없음 + 속도 ≤ `CargoOpenSpeed`(30)가 `CargoOpenDelay`(1초) 이어지면 `bCargoOpen`(복제) = true. 운전자 탑승 또는 속도 > `CargoCloseSpeed`(100)면 닫힌다.
  - 각 머신이 `CargoAnimProgress`를 스스로 보간한다(클라이언트 연출 분리).
  - 빌드는 Claude가 돌렸다(헤더 변경, 약 10분).
- **주의로 남긴 것:** `import_delivery_truck_asset.py`는 이제 **실행 금지**다(피직스 에셋을 새로 만들고 BP `anim_class`를 비운다). 1.25배 이전 값을 가진 `fix_delivery_truck_root_bone.py`, `fix_delivery_truck_drivetrain_and_collision.py`, `fix_delivery_truck_center_of_mass.py`는 쓰지 않는다. `-ExecutePythonScript` 실행은 종료할 때 크래시 코드(-1073741819)를 내지만 결과는 저장된다.
- **결과:** 짐칸 안 높이 215cm, 문 높이 194cm, 경사로 기울기 약 26°. 빌드, BP 적용, 커맨드릿 검증까지 됐다. PIE는 이 시점에 아직 안 봤다.

### 1-6. 셔터 각도와 "발판 + 경사로" (11-03 16:21~16:37)

- **계기(진우, 스크린샷 2장 첨부):** "안쪽 문 올라가는거 각도 조금만 더 올려주고, 뒤 경사로 나오는거는 저렇게 바로 일직선으로 되면 뒷범퍼랑 곂치니까 평평한 바닥 나오고 경사로가 이어지게 가능한가?"
  - 이 말로 보아 1차 PIE에서 셔터가 안쪽으로 접히는 것은 확인됐다. 스크린샷은 C: 임시 폴더에 있었고 지금은 볼 수 없다.
- **분석:** 닫힌 셔터는 원래 뒤로 약 6° 기울어 있어서, 88°로 열면 끝이 27cm 처졌다. 범퍼는 문턱 뒤로 48cm 튀어나와 있었다.
- **수정:**
  - `CargoDoorOpenPitch` 88 → **96**. 천장 아래에 수평으로 붙는다.
  - **발판 60cm**(`CargoDeckMesh`, 경사로 메시를 X로 줄여 재사용, `CargoDeckLength`)가 문턱 높이(95.6)로 범퍼 위를 덮는다. 경사로는 범퍼 바깥(x -423)에서 시작한다.
  - 애니메이션: `CargoAnimProgress` 0→1은 셔터, 1→2는 발판+경사로다. 앞 60% 동안 둘이 함께 바닥 밑에서 미끄러져 나오고, 뒤 40% 동안 경사로가 발판 끝에서 `CargoRampDeployedPitch` 25.8°로 내려간다. 닫힐 때는 역순이다. 셔터 충돌은 완전히 닫혔을 때만, 발판·경사로 충돌은 완전히 펼쳤을 때만 켠다.
  - 경사로 끝이 x -621까지 나와서 `CargoExitPoint`를 -600 → **-680**으로 옮겼다.
- **PIE:** 진우 "좋다 지금 잘 나오는데?"
- **채택.** 기존의 "경사로가 바로 일직선으로 나오는" 방식은 범퍼와 겹쳐서 버렸다.

### 1-7. 선반 + 슬롯 + 고스트 박스 설계와 구현 (11-03 17:30~17:59; WORKLOG "11-04")

자세한 내용은 [2절](#2-선반-슬롯과-고스트-박스-자세히)에 있다. 순서만 적는다.

1. 진우가 "안에 택배 상자 둘 선반이랑 의자"를 꺼냈다. Claude는 선반은 직접 만들고, 의자는 찾아서 받는 쪽을 추천했다.
2. 진우가 슬롯 + 반투명 미리보기 방식을 설명하고 "아직 만들지 말고 이해먼저 하고 가자"라고 했다.
3. 4가지 질문(크기, 규칙, 칸 수, 루프 연결)에 진우가 답했다.
4. 선반 메시를 블렌더로 만들었다. `UCX_` 충돌이 0개로 들어와서 `UBX_` + `auto_generate_collision=True`로 고쳤다.
5. C++ 슬롯 시스템을 만들었다. 컴파일 오류 2개(변수 이름이 멤버와 겹침, `AddIgnoredComponent` 오버로드 모호)를 고친 뒤 빌드에 성공했고, BP에 선반 2개와 슬롯 18칸이 들어간 것을 확인했다.

- **PIE:** 다음 날 첫 메시지에서 진우 "어어 지금 얼추 괜찮은 것 같은데?" (11-04 06:08)

### 1-8. 좌석: MLV에서 하나 떼어 네 군데에 (11-04 06:08~06:36)

- **계기(진우):** Fab 링크(MLV: Refined (Personnel Module))를 보내며 "여기서 의자만 좀 떼서 쓸 수 있나? 저작권은 봤는데 명시만 하면 괜찮다 그거 같거든?"
- **라이선스 확인(브라우저):** CC BY 4.0. 일부만 떼어 쓰기, 수정, 상업적 사용 모두 가능하고, 출처와 수정 사실을 표기해야 한다.
- **진우의 방향 수정:** Claude는 뒤쪽 좌석 쪽을 생각했지만, 진우는 "뒤에거 말고 앞 좌석들 있잖아. 운전석이랑 보조석 그것들만 쓰게. 저거 하나 떼서 상태보고 우리 트럭에 운전석, 보조석, 뒤 짐칸에 저번에 말한것 처럼 두 개 넣는걸로."
- **추출:** 오브젝트 416개 중 이름에 "seat"가 없어서 위에서 렌더해 눈으로 찾았다. 앞좌석 2개가 `Object192` 하나로 묶여 있어서, 왼쪽 것만 잘랐다. 1,574면, 67×53×105cm(실제 차 좌석 크기). 원본 시트 텍스처는 3ds Max V-Ray 전용 맵이라 실제 이미지 파일이 없었다.
- **색:** 진우 "트럭 짙은 회색"(범퍼·선반 판과 같은 색, 트럭 텍스처 UV 재사용). 채택되지 않은 안: 트럭 파랑(벽과 섞임).
- **구현:**
  - `build_delivery_truck_seat.py`(뒤에 `build_delivery_truck_mlv_parts.py`로 이름 바꿈), UBX 박스 2개.
  - `configure_delivery_truck_shelf_assets.py`가 선반과 좌석을 함께 임포트한다(`INTERIOR_MESHES`). 다시 돌릴 때 기존 `M_CargoSlotPreview`를 새로 만들다가 `DeleteAllMaterialExpressions`에서 에디터가 크래시해서, 이미 있으면 건드리지 않게 고쳤다.
  - C++: `CabSeatDriver` (110,-60,95.6), `CabSeatPassenger` (110,60,95.6)는 충돌 없음. `CargoSeatLeft` (-25,-91.4,95.6) yaw 90 / `CargoSeatRight` yaw -90은 충돌 있음. `PassengerSeat2/3` (-119,∓60,125) → (-25,∓85,140)(탄 캐릭터가 숨겨진 채 의자 위치에 붙기 때문).
  - 출처 문서 `Docs/ThirdPartyCredits.md`를 새로 만들었고, `ATTRIBUTION.md`에도 추가했다.
- **발견:** 창문이 텍스처로 칠한 불투명 면이라 운전석 좌석이 밖에서 안 보였다 → 진우 "유리로 바꿔줘".

### 1-9. 창문 유리 (11-04 06:47~06:50)

- **방법:** 텍스처에서 유리색(0.35,0.42,0.47 ±0.1, 차체 파랑 0.31,0.54,0.64와 구분)을 쓰는 면 중 높이 조건(최종 스크립트 `WINDOW_MIN_Z = 1.6`, 스케일 전 미터; WORKLOG에는 "≥ 2.0m"로 적힘)을 만족하는 **14면**을 두 번째 머티리얼 슬롯으로 옮겼다(`assign_window_glass`). 아래 그릴에 같은 색을 쓰는 면 하나는 높이 조건으로 뺐다.
- **UE:** 직접 만든 `M_DeliveryTruck_Glass`(반투명, 양면, 불투명도 0.35)를 썼다. 재임포트 후 루트 identity, 바퀴, 박스 8개, COM, AnimInstance가 그대로인 것을 스크립트가 확인했다.
- **나중에 밝혀진 것(1-11):** 이때 유리 슬롯은 **실제로는 비어 있었다**.

### 1-10. 운전석 칸 꾸미기, "빌드는 내가" 규칙 (11-04 07:08~07:25)

- **계기(진우):** "유리 머티리얼 그냥 [Advanced Glass Material Pack] 이걸로 해도 되긴 해. 그리고 의자 크기는 두배로 한 번 키워봐 지금 되게 작아 의자가. 그리고 지금 운전석 쪽이 텅 텅 비어 있는데 이거를 꾸미든지, 아니면 운전석이랑 보조석은 타면 시야를 1인칭에서 3인칭으로 바꿔서 차량 내부를 못 보게 하든지 해야 할 것 같은데? 근데 또 생각해보면 창문을 유리로 바꾸면 안이 보일 거 아니야? 그러면 꾸미는게 맞는데. 어떻게 생각혀?"
- **Claude 의견:**
  - 운전자는 이미 3인칭이다. 하지만 밖의 다른 플레이어와 조수석(1인칭)은 실내를 본다. 그래서 3인칭 전환만으로는 해결이 안 되고, 꾸미는 쪽을 추천했다.
  - 짐칸 좌석 2배는 깊이 134cm라 통로 250cm 가운데서 서로 겹친다. 그래서 앞 2배, 뒤 1.5배를 제안했다.
- **진우 결정:** "1번은 무료로 받을 수 있는거야. 프로젝트에 추가해 놓을테니까 그렇게 해주고. 2번은 그런거면 일단 너 말대로 앞은 2배 뒤는 1.5배로 해줘. 3번은 그러면 꾸미고 유리 불투명도를 조금 더하자. … 대쉬보드는 [Car-Dash] 이거 써도 돼." 그리고 **"마지막으로 빌드는 너가 돌리지 말아줘. 내가 돌릴게."** → 메모리 `no-builds-by-claude`. 이후 11-04 작업은 진우가 빌드했다.
- **구현:**
  - 핸들: MLV에서 림 + 허브를 추출해 `SM_DeliveryTruck_SteeringWheel`(지름 30cm, 2,701면)을 만들었다.
  - 운전석 칸 바닥판을 트럭 빌드에 추가했다(칸막이 ~ x 1.65×1.25).
  - 유리: 팩의 `M_Glass_CleanMaster`를 부모로 `MI_DeliveryTruck_Glass`를 만들었다(Opacity 0.5, Color (0.25,0.32,0.38), Metallic 0.5, Roughness 0.05). 마스터에 Used With Skeletal Mesh를 켰고(팩 에셋 수정), 처음 만든 `M_DeliveryTruck_Glass`는 스크립트가 삭제했다.
  - 대시보드(`build_delivery_truck_dashboard.py`): Car-Dash OBJ는 한쪽 절반만 온전해서 Y≤0 절반을 미러링해 대칭으로 만들었다. 180° 회전, 피벗 = 앞유리 쪽 윗변 중앙, 137×36×44cm, 5,092면.
  - 운전석 칸 실제 깊이는 칸막이(x 50) ~ 앞유리 아랫단(x≈169) **119cm**다. 2배 좌석(134cm)은 수치상 대시보드와 겹치지만, 블렌더 비교 렌더("2배 + 대시보드 1.75배 + 핸들 2배" vs "좌석 1.25배")에서 겹친 부분이 대시보드에 가려 자연스러워서 2배를 유지했다.
  - C++: `CabDashboard` (169,0,196) ×1.75, `CabSteeringWheel` (160,-60,215) ×2(충돌 없음). 좌석 크기를 바꿨다(운전석 칸 2배 (117,∓60), 짐칸 1.5배 (-25,∓74.6)).
- **진우 빌드** ("빌드했어", 07:34).

### 1-11. 유리 슬롯이 처음부터 비어 있던 버그 (11-04 07:35~07:40)

- **발견:** 빌드 후 BP를 점검하는 스크립트가 트럭 메시의 머티리얼 슬롯 하나가 비어 있는 것을 찾았다.
- **첫 가설(틀림):** 옛 유리 머티리얼 삭제 순서 문제. 순서를 바꿔 다시 돌려도 여전히 비어 있었다.
- **원인:** UE Python에서 `mesh.get_editor_property("materials")[i]`는 **복사본**이다. 거기에 `set_editor_property`해도 메시에 반영되지 않는다. 그 뒤 시도에서는 `imported_material_slot_name`이 읽기 전용이라 실패했다.
- **수정:** 새 `SkeletalMaterial`을 만들어 리스트째 넣는다. 슬롯 이름은 FBX 이름을 유지하고, 스크립트 끝에서 저장된 슬롯을 검증한다. 결과는 슬롯 0 = `M_DeliveryTruck_Blue`, 슬롯 1 = `MI_DeliveryTruck_Glass`다.
- **의미:** 1-9 이후 진우가 PIE에서 본 창문은 의도한 유리가 아니었을 수 있다. 이 교훈은 CLAUDE.md에 "배열 프로퍼티에서 꺼낸 구조체는 복사본"으로 들어갔다.

### 1-12. 좌석 1.5배, 대시보드·핸들 위치, 진우의 BP 직접 조정, 방화벽 (11-04 07:55~08:33)

- **진우(스크린샷 2장):** "유리는 적당해. 근데 앞 좌석 좌석 크기도 뒤처럼 1.5로 해주고, 대시보드랑 핸들 위치 좀 조정해주라. 세세하게 조정하는게 힘들 것 같으면 대시보드랑 핸들은 하는 방법을 알려주면 내가 해볼게"
- **1차(Claude, 블렌더 3방향 렌더로 맞춤):** 앞좌석 (100,∓60,95.6) ×1.5, `CabDashboard` (178,0,212) ×1.75(윗면이 앞유리 아랫단에 닿아 보닛 안쪽 파란 면을 가림), `CabSteeringWheel` (160,-60,222) ×1.5. BP에서 직접 조정하는 방법도 안내했다. 이때 "BP에서 저장한 값이 C++ 기본값보다 우선한다"는 주의를 붙였다.
- **2차(진우가 BP에서 직접 조정, 스크린샷):** "지금 bp 만져서 위치랑 크기 좀 조정해놨거든? 이정도로 했는데 저 앞 틈으로 내부가 보이니까 바닥에 깐 것처럼 앞에다가도 막 하나 처서 내부 안보이게 해주라. 그리고 지금 내가 해놓은걸 디폴트로 해줘 ㅇㅋ?"
  - 진우의 값: `CabDashboard` (207, 0, 173) 스케일 (3.031, 1.931, 1.75), `CabSteeringWheel` (182, -60, 174) Roll -10 ×1.5. 이 값을 C++ 기본값으로 옮겼다.
  - **방화벽(앞 막):** x 201(앞유리 아래 끝 x 201.5, z 180) 바로 뒤에 세운 면. 폭 ±130, 바닥~180, 짙은 회색(`CAB_FIREWALL_X = 1.608`, `CAB_FIREWALL_TOP_Z = 1.44`, 스케일 전 값). 재임포트 후 BP 조정값이 유지되는 것을 확인했다.
- **진우:** "아주 좋아 차량은 거의 끝난 것 같아. 여기서 깃에 한 번 올려주고 다음 넘어가는게 좋아보여"
- **커밋 `3204571`** 푸시(147개 파일). 진우가 추가한 `Content/AdvancedGlassPack/`(90MB, 118개, 100MB 넘는 파일 없음)와 `TestMap.umap`이 포함됐다.

### 1-13. TruckCargoZone 대체: 슬롯 기준 출발과 배송 맵 복원 (11-04 09:38~16:31)

- **계기(진우):** "넘어가기 전에 지금 트럭 선반에 실린게 TruckCargoZone 처럼 출발 판정 + 맵 이동 이런거 다 되는거야?" → 답: 연결돼 있지 않았다. 출발은 창고 맵의 `TruckCargoZone` 트리거 존이 판정했고, 트럭은 TestMap에만 있었다.
- **진우의 그림:** "배송 맵이 따로 있어. 빌라가 다가 아니야. 빌라 1개에 주택 몇 개 이렇게 둘 예정이긴 하거든? 그래서 차고지에서 트럭에 택배 상자를 다 싣고 출발을 하면 이제 그 배송 맵에서 시작을 하는거고." 후속 답: 시드 기반 동네, 빌라는 같은 맵 안 외부/내부를 포털로 연결, 주택은 현관 앞 배달 + 앞마당 방해, "종료 존이 이제 차고지 복귀 지점. 둘이 같은 위치."
- **존 처리:** Claude는 대체를 추천했다(판정 기준이 두 개면 헷갈림) → 진우 "ㅇㅋㅇㅋ 그러면 대체하자. 너 말대로 두 개 있을 이유가 없다."
- **구현(단계 ①②):**
  - `fix_replace_truck_cargo_zone.py`(에디터 실행): DeliveryTestMap·TestMap의 `BP_TruckCargoZone` 액터를 제거했다. DeliveryTestMap의 예전 존 자리 바닥 (-370, -1660, 0)에 트럭을 놓고(yaw 0), `BP_TruckCargoZone` 에셋을 삭제했다. `TruckCargoZone.h/.cpp`도 삭제했다.
  - `ADeliveryTruck`: `LoadedPackageCount`/`LoadedRequiredPackageCount`(복제, `OnRep_CargoCounts`) + `OnCargoLoadChanged`, `AreRequiredPackagesLoaded`, `TryBeginDelivery`, `BuildLoadedPackageSnapshots`(슬롯 번호 포함). `SetPackageLoadedForDispatch`는 **PreDispatch 단계에서만** 실림 상태와 매니페스트를 바꾼다(배송 맵에서 선반에서 빼는 건 "실림 해제"가 아님).
  - `FDispatchPackageSnapshot::CargoSlotIndex`를 추가했다. `RelativeToTruck`은 트럭 액터 기준이다(슬롯 복원이 실패할 때의 대비).
  - `DeliveryDispatchTerminal`: `CargoZone` → `CargoTruck`(비우면 레벨의 첫 트럭 자동 사용). 문구 "필수 상자 N개 부족" / "출발 [E]".
  - GameMode: `BeginDispatchFromCargo` → `BeginDispatchFromTruck`. 복원 시 `FindOrSpawnDeliveryTruck`은 맵에 트럭이 있으면 앵커로 옮기고(`ETeleportType::ResetPhysics`), 없으면 `DeliveryTruckClass`(= `/Game/testBP/BP_DeliveryTruck`)를 앵커에 생성한다(`AdjustIfPossibleButAlwaysSpawn`). 그다음 택배를 생성해 원래 슬롯에 `StorePackageInCargoSlot`한다. 트럭이 무인 정차 상태라 셔터와 경사로는 저절로 열린다.
  - CLAUDE.md 게임 루프 설명을 고쳤다.
- **진우 빌드 후 점검:**
  - `fix_truck_dispatch_placement.py`: L_Villa 도착 앵커 z 120(예전 존 중심 높이, 트럭이 1.5m 위에서 떨어질 상황) → -30(바닥).
  - DeliveryTestMap 출발 터미널이 트럭 차체 안(-661,-1658)에 묻혀 있어서 운전석 쪽 뒷바퀴 옆 (-660, -1900, 6)으로 옮겼다.
  - 첫 실행은 트럭을 찾는 조건이 이름이 "BP_DeliveryTruck"으로 시작하는 도착 앵커까지 잡아서 중간에 멈췄다(진우 "마저 해주라 안 끝난것 같어"). 클래스 이름 정확 일치(`BP_DeliveryTruck_C`)로 고쳤다.
  - 겹침 검사는 처음에 오브젝트 타입을 안 넣어서 아무것도 못 잡았다. 타입을 넣고 다시 검사해 두 맵 모두 트럭과 펼친 경사로 영역이 빈 것을 확인했다.
- **PIE(진우):** "어어 다 잘 되는데 지금 빌라 들어가기를 상자를 든 상태에서 못한다."
  - 원인: 캐릭터가 들고 있으면 상호작용 대상을 아예 찾지 않았고, E는 무조건 내려놓기였다.
  - 수정: `IInteractable::CanInteractWhileCarrying`(기본 false, `AVillaEntrancePortal`만 true). E 우선순위는 선반 슬롯 > 들고 쓸 수 있는 대상 > 내려놓기다. 서버 `ServerInteractWithActor`도 같은 조건을 검사한다.
  - 진우 "어어 이건 된다."
- **커밋 `cc7ad74`** 푸시(진우 "오케오케 일단 이거 올리고"). WORKLOG: "①② 사용자 PIE 확인 완료(2026-11-05)".
- **배송 맵을 바꿀 때의 안내:** `BP_DeliveryGameMode.DeliveryMap`만 바꾸고, 새 맵에 `DeliveryTruckArrivalAnchor`(바닥 높이, 트럭+경사로 공간)와 종료 존을 둔다.

### 1-14. 동네 맵에 트럭 연결 (11-05~11-10, 동네 생성기 작업 안에서)

동네 생성기는 별도 문서 주제다. 트럭과 관련된 것만 적는다.

- ③-2(11-05): `NeighborhoodGenerator`의 시작 광장 (0,0) = 생성기 원점에 트럭 앵커와 종료 존을 둔다. `configure_neighborhood_map.py`가 `/Game/Maps/L_Neighborhood`에 생성기, 앵커, 종료 존, 트럭을 배치했다. 골목은 폭 5m + 볼라드로 "사람만 통과, 트럭 불가"이고, 주택 앞 대문은 폭 2.2m라 트럭이 못 들어간다.
- ③-4(11-06): 빌라 필지는 "트럭이 갈 수 있는 도로 옆, 막다른 길 아닌 필지"를 먼저 고른다.
- ③-6(11-10): `BP_DeliveryGameMode.DeliveryMap` = `L_Neighborhood`. 종료 존이 트럭 뒤 경사로 자리에 있어서 트럭 옆 (-200,-450,100)으로 옮겼다.
- 전체 루프 PIE(11-10, 진우): "출발 → 동네 도착 → 배달까지 대체로 됨". 동네 생성기는 커밋 `be4aa9e`로 푸시됐다.

### 1-15. 멀티 준비: 클라이언트에서 선반 택배가 굴러다님 (11-13)

- **발견:** 진우가 "멀티 테스트 준비"를 요청했고, 서브에이전트가 코드를 읽기 전용으로 검토해 찾았다.
- **원인:** `StorePackageInCargoSlot`은 서버에서만 물리를 끄고 Vehicle 채널을 무시한다. `StoredInTruck`은 OnRep이 없는 `Replicated`였다. 트래블 후 같은 프레임에 생성과 부착이 되면 클라이언트는 `ReplicatedMovement` 대신 부착 정보만 받아서 "물리 끔"을 알 길이 없었다. 그래서 클라이언트 쪽 복사본만 물리로 굴러다녔다.
- **수정:** `ReplicatedUsing=OnRep_StoredInTruck`. OnRep에서 같은 운동학 상태와 Vehicle 무시를 적용하고, 꺼낼 때는 되돌린다. 같은 묶음에서 탑승 캐릭터(숨김 + 충돌 꺼짐 → 엔진이 비관련으로 보고 클라이언트에서 지움)에 `bAlwaysRelevant`를 걸었고, 복원 택배의 `PackageDefinition`도 복제하게 했다.
- **진우:** "대충 괜찮은 것 같은데?" → "커밋하고 푸시"(커밋 해시는 이 문서의 범위에서 확인하지 않았다).

### 1-16. 18칸 = 주문 상한, 택배 크기와 슬롯 축소 애니메이션 (11-13, 11-16)

- **11-13 라운드 난이도 설계(진우):** "지금 상자 놓을 수 있는 칸이 총 18개잖어. 최대치를 거기로 잡고. 중반으로 가면서 상자를 최대치로 가져갈 수 있게 하는데 여기서는 필수 비율이 적고, 후반으로 가면 갈수록 18개에서 필수 비율을 계속 올리는거지." 트럭 선반 칸 수가 게임 전체의 주문 상한이 됐다(주문 슬롯 6 → 18).
- **11-16 택배 크기(선택지 답):** Claude는 "여러 칸 차지(중형 가로 2칸, 대형 2×2칸)"를 추천했다. 다른 안은 "짐칸 바닥 전용 자리", "바닥에 자유롭게"였다. 진우는 셋 다 고르지 않고 직접 썼다. "큰 상자도 그냥 한 칸에 들어가게 해줘. 넣었다가 뺐다가 하는 애니메이션 만들어서 그냥 상자는 그냥 들어가고 그냥 나가고, 큰 상자는 작아지면서 들어가고 커지면서 나오고 하게."
  - 이 결정은 11-03에 진우가 한 말("대형으로 나눈다고 해도 슬롯에서는 그냥 똑같이 보이게 해도 될 것 같어")과 이어진다.
- **구현:**
  - `ADeliveryPackage::StartCargoInsertAnimation`(서버 타이머 0.3초, 선반 기준 위치 이동 + 스케일 축소), `StartCargoExitAnimation`(스케일만 복원). 클라이언트는 부착과 컴포넌트 스케일 복제로 본다.
  - `StorePackageInCargoSlot(..., bAnimate=true)`: 들고 있던 자리(`KeepWorld`)에서 선반에 붙인 뒤 미끄러져 들어간다.
  - `GetCargoSlotMeshTransform(SlotIndex, Package)`: 고스트와 슬롯 자리는 항상 소형 스케일(`GetBaseMeshScale`)로 잡는다.
  - 스냅샷에 `PackageSize`와 `PackageMeshWorldScale`을 저장한다. 복원은 애니메이션 없이 바로 꽂고, 슬롯이 없으면 전체 크기로 둔다.
- **PIE:** WORKLOG 11-17 "진우 PIE 3차: 택배 크기 … OK".

### 1-17. 들고 있는 상자 ↔ 트럭 물리 (11-17)

물리 들기 자체는 다른 문서 주제다. 트럭에 생긴 영향만 적는다.

- **계기(진우):** "괜찮은데 지금 트럭 - 박스 간에 물리가 작동을 해서 큰 상자를 들고 들어가면 서로 밀려나면서 막 이상하게 날아가게 돼."
- **시도 1, QueryOnly(폐기):** 들고 있는 상자는 매 프레임 순간이동하는 운동학 물체라서, 질량이 무한한 것처럼 트럭과 꽂힌 택배를 밀었다. 들고 있는 동안 아무것도 밀지 않게 했다.
  - 진우: 바닥 상자를 툭 밀어내는 것도 안 되게 된 점에 대해 "이거는 되게 해주면 안되나?"
- **시도 2, 수동 밀기(폐기):** 서버가 매 틱 `PushLooseBodiesWithHeldPackage`로 닿은 물리 물체(폰·차량 제외)를 최대 220cm/s(`HeldPackagePushSpeed`)로 밀었다. 트럭과 꽂힌 택배는 계속 안 밀었다.
- **바퀴 문제(진우, 스크린샷):** "밖에서는 아직 둘이 상호작용이 되더라. 트럭 내에서는 안 되는 것 같긴 한데."
  - 원인: 바퀴 서스펜션 트레이스(WorldDynamic 채널)가 바퀴 밑에 들어간 들고 있는 상자를 땅으로 보고 트럭을 들어 올렸다.
  - 시도 2-a(폐기): 들고 있는 동안만 상자가 그 트레이스 채널을 무시하게 했다. 빌라 벽까지 뚫리는 부작용이 생길 수 있어서 바로 아래 방식으로 바꿨다.
- **진우의 방향 전환:** "지금은 상자가 물리를 무시하고 벽을 뚫고 하는 판정이잖아. 그거 말고. 상자가 밀리는 구조로. … 하기전에 먼저 내가 원하는 방식을 생각하고 있는지 검증 먼저하고 만들어줘." 확인 질문에 대한 답: "물리로 갈거니까 상자로 트럭을 치든 플레이어가 몸으로 트럭을 치든 트럭은 막 움직이지 않겠지. 현실같이. ㅇㅋ?"
- **최종(채택):**
  - 물리 들기(힘으로 hold 지점까지 끌어당김, 미는 힘 한도 1500N).
  - 트럭 쪽은 `ADeliveryTruck::BeginPlay`에서 `SetWheelTraceResponseToChannel(ECC_PhysicsBody, ECR_Ignore)`를 건다. 바퀴는 상자를 땅으로 보지 않는다. 대신 바닥 상자를 바퀴가 타고 넘지 않고, 차체 충돌만 남는다.
- **진우:** "괜찮다. 근데 좀 이상하긴 한데 이후 손 들어와서 손에다가 달면 좀 달라지는 부분이라 이후 캐릭터랑 애니메이션 오면 수정하자." 커밋 `90b2ebe`(11-17, 여러 작업을 함께 넣음).

### 1-18. 2인 자동 테스트로 찾은 트럭 문제: 밀림, 무인 브레이크, 주차 감쇠 (11-18)

- **계기(진우):** "너가 어떻게 해서든 확인해볼 수 있는게 있나? 혼자서 다 확인하기 힘든디" → 창 없는 리슨 서버와 클라이언트 프로세스로 도는 자동 테스트(`UWeirdPackageAutoTestSubsystem`, `Scripts/run_autotest.ps1`)를 만들었다. 시나리오에는 "대형 상자를 들고 트럭 옆면으로 7초 걷기"와 "슬롯 꽂기 → 빼기 → 다시 꽂기"가 들어 있다.
- **찾은 것과 고친 것(실행 9회):**
  1. 걷는 캐릭터가 물리 물체를 미는 힘이 엔진 기본 7500N(질량 무관)이라 트럭을 **1.3m** 밀었다 → `PushForceFactor` 150000(1500N).
  2. 시작할 때 트럭이 주차돼 있지 않았다(주차는 운전자가 내린 뒤에만 됐다). 4회차에도 트럭이 37cm 움직였다. 원인은 Chaos가 컨트롤러 없이는 입력을 건너뛰어서 주차 브레이크가 아예 적용되지 않은 것이었다 → BeginPlay에서 `ApplyUnoccupiedBrake`(내린 뒤와 같은 경로).
  3. 주차해도 타이어가 옆으로 미끄러졌다(가로 마찰) → 주차 중에만 `ParkedLinearDamping`/`ParkedAngularDamping` 80을 걸고, 탈 때 원래 값으로 되돌린다. 바퀴가 땅에 닿아 안정됐을 때(`|Vz| ≤ 15`)만 주차한다.
- **결과:** 대형 상자로 트럭 옆면을 4초 동안 밀었을 때 밀린 거리가 **128cm → 77 → 35 → 15cm**로 줄었다.
- **진우 결정:** "15cm면 괜찮음". 채택되지 않은 안: 주차 중 완전 고정(운전 코드를 건드려야 해서 탑승·하차 재확인이 필요).
- 같은 날 진우가 "영어로 말하지 말라고. 한글로 말해."라고 했다(요약 상자가 영어로 나감) → 메모리 `korean-everywhere`.

### 1-19. 운전 중 W를 떼면 브레이크 → 관성 주행 (11-18)

- **계기(진우):** "이건 잘 되긴 하는데 그 w를 안 누르면 무조건 브레이크가 걸리더라? 운전자가 타고 있어도. 이건 고쳐줘." 이어서 "다 된건가? 이전에도 약한 브레이크 없었나? 모르겠네"
- **원인:** 11-03에 넣은 `IdleBrakeInput`(= `CoastingBrakeInput` 0.15)이 운전 중에도 걸려 있었다. 트럭 브레이크 토크가 커서 0.15도 꽤 세게 느껴졌다. 11-03 당시 진우는 "아주 잘 된다"고 했지만, 이 부작용은 그때부터 있었다.
- **수정:** `ApplyCoastingBrake(bOccupied)`. 운전자가 있으면 0(엔진 저항만 남는 관성 주행), 빈 트럭만 0.15로 세운 뒤 주차한다. PossessedBy, PawnClientRestart, ApplyUnoccupiedBrake, BeginPlay에서 부른다.
- **검증(자동 테스트에 "운전" 단계 추가):** 클라이언트가 실제 RPC로 타서 W 1.5초 → 3초 손 떼기 → 브레이크 → 하차 → 8초 뒤 주차를 확인했다.
  - W를 뗀 동안 속도는 451 → 407cm/s였다(초당 약 15cm/s 감속, 관성 주행).
  - 하차 후 정지, 주차 감쇠 적용, 속도 0.
  - 참고: 7m/s로 달리다 내렸더니 빈 트럭이 창고 바닥 끝(x≈3800)을 넘어 떨어진 적이 있다. 창고 맵에는 바깥 벽이 없다.
- 같은 날 "동시 집기" 테스트도 추가했다(트럭과 무관).

### 1-20. 이후: 달리는 트럭 하차 래그돌 (11-19~11-22, 캐릭터 작업 안에서)

- 캐릭터(CourierA1)와 래그돌이 들어오면서 `ApplyUnsafeExit`에서 데미지 뒤 `PlayRagdoll(ImpactRagdollTime 2초, 발사 속도)`를 부르게 됐다.
- 11-22 진우: "달리는 트럭에서 내리면 안 구름" → 래그돌 감쇠 8 → 3, 앞구르기 회전 추가. 자동 테스트(약 400cm/s로 굴러가는 트럭에서 하차, `cli_exit_ragdoll`)에서 320~363cm 이동했다.
- 자세한 내용은 캐릭터 문서에서 다룬다.

---

## 2. 선반 슬롯과 고스트 박스 (자세히)

### 2-1. 진우가 낸 설계 (11-03 17:30~17:45 UTC)

- **선반과 의자 메시:** 진우 "어떻게 의자랑 선반 메쉬 따로 필요해? 아무래도 만드는것보다 찾아서 주는게 좋겠지?" Claude는 선반은 단순한 판과 기둥이고 짐칸 치수에 맞춰야 하니 직접 만들고, 곡면이 많은 의자는 찾아서 받는 쪽을 추천했다. 트럭 메시에 합치지 않고 별도 스태틱 메시 컴포넌트로 두면 에디터에서 바로 옮길 수 있다는 이유였다.
- **진우의 설명(원문):** "의자는 안쪽 깊게 양 쪽으로 두 개 놓을거고, 의자끼리 바라보게 둘거야. … 그리고 선반도 똑같이 양쪽 벽에 둘거야. 근데 상자 크기만큼 선반이 커지면 일단 차에 다 들어가기 힘들긴 하니까 또, 차 안 선반에 상자가 있을 때는 물리도 꺼서 고정시켜 놓을거니까 그렇게는 안할거고. 음 선반에 상자를 위한 공간을 만들어서 들고 있다가 거기에 끼운다는 느낌으로 갈거야. 이 공간은 실제로 보이는 틀 같은 공간이 아니라 상자를 위한 가상 틀으로 해서 하는 식으로 할거야. 물론 거기에 들어가 있는 상자는 밖에서 보이겠지. 플레이어가 상자를 들고 차 안에 들어가서 선반을 보면 투명? 반투명? 하게 상자 모양이 보이면서 여기 둘 수 있다를 보여주고 거기서 상호작용을 하면 거기에 상자가 집어넣어지는거지 자동으로. 여러 다른 게임에서 많이 사용하는 시스템이긴 해. 어때 좀 이해가 가? 아직 만들지 말고 이해먼저 하고 가자"
- **Claude가 다시 정리한 내용:** 눈에 보이는 칸막이 없는 가상 슬롯, 내 화면에만 보이는 고스트, 서버가 처리하는 넣기(물리 끔 + 트럭에 부착), 꽂힌 상자를 보고 E를 누르면 다시 들기.
- **진우가 정한 4가지(원문):**
  1. 크기: "1번 소형. 대형으로 나눈다고 해도 슬롯에서는 그냥 똑같이 보이게 해도 될 것 같어. 아직 상자 크기를 나눌 생각은 없긴 하지만."
  2. 규칙: "2번 그것도 멈출거긴 해. 일종의 안전지대이지."
  3. 칸 수: "3번 아무래도 3x3으로 하는게 편하지 않을까?"
  4. 루프: "4번 트럭 선반에 실린 상자 = 출발할 때 실린 택배 = 배달할 상자 다 똑같이 판단할거야."
- **진우:** "오케오케 일단 그러면 그거 먼저 해주는데 선반 깔을 차량이랑 잘 맞춰줘 알겠지? 의자는 찾아서 줄게."

### 2-2. 선반 메시 (`build_delivery_truck_shelf.py` → `SM_DeliveryTruck_Shelf.fbx`)

- 트럭 .blend에서 UV를 따와 트럭 텍스처 색을 쓴다. 프레임은 뒷문 손잡이 회색, 판은 범퍼 짙은 회색이다("깔을 차량이랑 맞춰줘"에 대한 답).
- 210 × 60 × 185cm, 판 윗면 높이 4 / 66 / 128cm, 3층 × 3열, 상자(51cm) 하나씩 들어간다.
- 위치: 양쪽 벽의 문 쪽(x -330 ~ -120). 안쪽 약 160cm는 의자 자리로 비우고, 가운데 통로는 130cm다.
- 높이: 선반 꼭대기는 바닥+185, 접힌 셔터는 바닥+193이라 열린 셔터와 겹치지 않는다.
- **충돌 시행착오:** 처음에 `UCX_` 접두어로 넣었더니 충돌이 0개로 들어왔다. 박스 전용 `UBX_`로 바꿨지만 그래도 안 들어왔다. 원인은 UE 5.7 Interchange가 `auto_generate_collision=False`이면 UBX/UCX 커스텀 충돌까지 버리는 것이었다. True로 두자 박스 7개가 들어왔다. 검사도 "볼록 헐 개수" 대신 "전체 단순 충돌 개수"로 바꿨다. 이 교훈은 CLAUDE.md에 들어갔다.
- UE 임포트 `configure_delivery_truck_shelf_assets.py`(래퍼 `run_delivery_truck_shelf_assets_editor.py`). 여기서 고스트 머티리얼 `M_CargoSlotPreview`(반투명 Unlit, 하늘색, 불투명도 0.35)도 만든다.

### 2-3. 슬롯 데이터와 배치 (`ADeliveryTruck`)

- `CargoShelfLeft` (-225, -125, 95.6), `CargoShelfRight`(yaw 180). 셔터·경사로처럼 weld하지 않고 Vehicle 채널을 무시한다.
- `CargoSlotPackages`(복제, `TArray<TObjectPtr<ADeliveryPackage>>`, 18칸). 인덱스 = 선반×9 + 층×3 + 열. 개수는 `2 × 열 수 × 층 수`로 계산하고, BP 값이 바뀔 수 있어서 BeginPlay(서버)에서 `SetNum`한다.
- BP에서 조정하는 값: `CargoSlotColumnOffsets` {-68, 0, 68}, `CargoSlotLevelHeights` {29.6, 91.6, 153.6}(판 윗면 + 상자 반 높이), `CargoSlotDepth` 30(벽에서), `CargoSlotFocusRadius` 35, `CargoSlotPreviewMaterial`.
- 슬롯 데이터에 소형/대형 구분 필드를 미리 넣어 두겠다고 했지만, 현재 코드에는 그런 필드가 없다. 크기 구분은 11-16에 "모든 크기가 같은 칸, 소형 스케일로 꽂힘"으로 해결됐다.

### 2-4. 고스트 박스 동작

- **찾기 (`FindFreeCargoSlotInView`):** 빈 슬롯마다 시선 레이 위 거리(`AlongRay`, 0 < d ≤ 최대 거리)와 레이에서 벗어난 거리(`OffRay` ≤ 35cm)를 잰다. 눈에서 슬롯까지 Visibility 트레이스를 쏴서 트럭 벽에 가리면 뺀다. 이때 선반, 꽂힌 상자, 들고 있는 상자, 본인은 무시한다. 점수 `OffRay + AlongRay × 0.05`가 가장 작은 칸을 고른다. 그래서 "트럭 벽 너머 칸은 안 잡힌다".
- **표시 (`ShowCargoSlotPreview` / `HideCargoSlotPreview`, 로컬 전용):** 트럭에 붙은 `CargoSlotPreview` 컴포넌트 하나를 재사용한다. 들고 있는 상자의 스태틱 메시로 바꾸고, 모든 머티리얼 슬롯을 고스트 머티리얼로 덮는다. 위치는 `GetCargoSlotMeshTransform`(메시 피벗과 바운드 중심 차이 보정, 11-16부터는 항상 소형 스케일)로 잡는다. 복제되지 않아서 다른 플레이어에게는 안 보인다.
- **캐릭터 쪽 (`AWeirdPackageCharacter`):** 들고 있을 때 `UpdateCargoSlotFocus`가 시선이 트럭이나 꽂힌 상자에 맞으면 빈 슬롯을 찾아 고스트를 띄우고, 프롬프트 "선반에 넣기 [E]"를 보인다. E를 누르면 `ServerStoreHeldPackageInCargo`(서버에서 거리 검증)를 부른다.
- **E 우선순위(11-04 추가):** 선반 슬롯 > 들고 쓸 수 있는 대상(빌라 입구) > 내려놓기.

### 2-5. 넣기, 빼기, 안전지대

- **넣기 (`StorePackageInCargoSlot`, 서버):** 물리를 끄고 Vehicle 채널을 무시한다(꽂힌 상자가 자기가 타고 있는 트럭을 밀지 않게). 선반에 attach하되 weld하지 않는다. 그다음 `SetStoredInTruck(this)`, `SetPackageLoadedForDispatch`(PreDispatch에서만), `RefreshCargoCounts`, `ForceNetUpdate`.
- **빼기 (`RemovePackageFromCargo`):** 꽂힌 상자를 보고 E를 누르면 잡기 경로에서 슬롯에서 빼고 물리와 Vehicle 충돌을 되돌린다. 11-16부터는 커지는 애니메이션이 붙었다.
- **안전지대 (`ADeliveryPackage::StoredInTruck`, 복제):** 저장 중에는 Tick 규칙(탄산 압력, 유리 바닥 타이머, 꽃, 거울), 충돌 데미지, 장난감 이름 듣기가 멈춘다. 11-13에 OnRep을 붙였다(1-15).
- **루프 연결:** 진우의 4번 결정이 11-04 `TruckCargoZone` 대체로 이어졌고(1-13), 11-13에는 18칸이 라운드 주문 상한이 됐다(1-16).

### 2-6. 검증 상태

- 빌드, BP 컴포넌트(선반 2, 슬롯 18, 고스트 머티리얼), 상자 메시 피벗(중앙)은 스크립트로 확인했다.
- 진우 PIE: 11-04 "어어 지금 얼추 괜찮은 것 같은데?"(고스트, 넣기, 빼기를 각각 따로 평가한 말은 기록에 없다). 11-05 창고 → 빌라 슬롯 복원 정상. 11-18 자동 테스트에서 클라이언트의 꽂기 → 빼기 → 다시 꽂기가 정상이었다.
- WORKLOG "PIE에서 확인할 것"의 4가지(고스트 위치·크기, 주행 중 안 떨어짐과 다른 클라이언트 표시, 규칙 정지, 선반 충돌·셔터 겹침)를 각각 확인했다는 기록은 없다.

---

## 3. 버린 시도 모음

| 시점 | 시도 | 버린 이유 |
|---|---|---|
| 11-03 이전 | `SetBrakeInput` 약한 브레이크(0.04), `UnPossessed` 주차 브레이크 0.65 | `bReverseAsBrake` 때문에 1.0 + 후진 기어로 바뀌고, 무인일 때는 입력이 무시됨 |
| 11-03 | 블렌더 근본 수정 1차(미터 단위 + 익스포트 옵션 조합) | 스케일 100이 어느 조합에서도 사라지지 않음. 진우 "냅둬주라"로 보류했다가 cm 익스포트로 해결 |
| 11-03 | 커맨드릿(`-nullrhi`)에서 FBX 임포트 | Slate assert 크래시. 에디터 `-ExecutePythonScript -RenderOffscreen`으로 바꿈 |
| 11-03 | 뒷문을 플레이어가 E로 여닫기(정차 중 / 항상) | 진우: 자동 개폐 |
| 11-03 | 양쪽 여닫이 문 | 셔터 선택 |
| 11-03 | 짐칸 바닥 낮추기 / 웅크려 들어가기 / 고정 계단 / 점프 | 1.25배 + 경사로 선택 |
| 11-03 | 셔터 88°, 경사로가 바로 일직선으로 나옴 | 끝이 27cm 처짐, 뒷범퍼와 겹침 → 96° + 60cm 발판 |
| 11-03 | 선반 충돌 `UCX_`, `auto_generate_collision=False` | 충돌 0개로 들어옴 |
| 11-04 | 직접 만든 유리 `M_DeliveryTruck_Glass`(0.35) | 진우가 Advanced Glass 팩 지정, 불투명도 0.5로. 게다가 슬롯이 비어 있어서 실제로 적용된 적이 없음 |
| 11-04 | 운전석 칸을 꾸미지 않고 3인칭으로 가리기 | 밖의 플레이어와 조수석에서 보임 → 꾸미기 |
| 11-04 | 앞좌석 2배, 대시보드·핸들 Claude 배치 | 진우: 앞도 1.5배, BP에서 직접 조정한 값을 기본값으로 |
| 11-04 | `TruckCargoZone` 유지(트럭 없는 테스트 맵용) | 판정 기준 두 개는 헷갈림 → 삭제 |
| 11-16 | 큰 택배가 여러 칸 차지 / 바닥 전용 자리 / 바닥 자유 | 진우: 한 칸 + 축소·확대 애니메이션 |
| 11-17 | 들고 있는 상자 QueryOnly(아무것도 안 밂) | 바닥 상자도 못 밂 |
| 11-17 | 서버 수동 밀기(`HeldPackagePushSpeed` 220) | 진우가 물리 기반 들기를 원함 |
| 11-17 | 들고 있는 동안만 상자가 바퀴 트레이스 무시 | 빌라 벽 관통 위험 → 바퀴가 PhysicsBody 전체 무시 |
| 11-18 | 주차 중 트럭 완전 고정 | 진우 "15cm면 괜찮음" |
| 11-18 | 운전 중에도 `IdleBrakeInput` 0.15 | 운전자 있으면 0(관성) |
| 11-22 (참고, 캐릭터 문서) | 클라이언트 화면에서만 상자를 부드럽게 보이기, 캡슐이 자기 상자 무시 | 트럭 밀림 62~98cm 등 부작용으로 되돌림(WORKLOG) |

---

## 4. 진우의 설계 결정 모음

| 날짜(UTC) | 결정 | 근거 원문 |
|---|---|---|
| 11-03 | 커밋·푸시는 요청할 때만, 바뀐 파일만 | "깃에 올리는건 내가 올리라고 할 때만 올려줘. 너랑만 작업하는게 아니거든." |
| 11-03 | 블렌더 근본 수정 보류(당시) | "ㅇㅋㅇㅋ 그러면 얘는 일단은 냅둬주라" |
| 11-03 | 좌석마다 자기 쪽 하차, 짐칸은 뒤로 | "운전자는 운전석 쪽에서 내리게, 조수석 쪽은 조수석에서 내리게, 또 뒤에 창고 쪽은 차량 뒤 쪽에서" |
| 11-03 | 뒷문 = 셔터, 짐칸에 사람이 들어감, 자동 개폐 | "정차( + 운전자 없을 때) 중일 때 자동으로 열리고 움직이면 닫히는 구조." |
| 11-03 | 트럭 1.25배 + 열리면 경사로 | 선택지 답 |
| 11-03 | 경사로 앞에 평평한 발판 | "평평한 바닥 나오고 경사로가 이어지게 가능한가?" |
| 11-03 | 의자 2개 마주 보게, 선반 양쪽 벽, 가상 슬롯 + 반투명 미리보기 | 2-1의 원문 |
| 11-03 | 슬롯 크기 통일, 안전지대, 3×3, 선반 = 출발 = 배달 | "1번 소형…", "일종의 안전지대이지.", "3x3", "다 똑같이 판단할거야." |
| 11-04 | MLV 앞좌석 하나로 네 자리 모두 | "운전석이랑 보조석 그것들만 쓰게. 저거 하나 떼서" |
| 11-04 | 좌석 색 짙은 회색 | "트럭 짙은 회색" |
| 11-04 | 유리 = Advanced Glass 팩, 운전석 칸은 꾸미고 유리는 더 진하게, 대시보드 = Car-Dash | "그러면 꾸미고 유리 불투명도를 조금 더하자." |
| 11-04 | Claude는 빌드하지 않음 | "빌드는 너가 돌리지 말아줘. 내가 돌릴게." |
| 11-04 | 앞좌석도 1.5배, 대시보드·핸들은 진우 BP 값을 기본값으로, 앞 막 추가 | "지금 내가 해놓은걸 디폴트로 해줘 ㅇㅋ?" |
| 11-04 | "차량은 거의 끝" | "아주 좋아 차량은 거의 끝난 것 같아." |
| 11-04 | 배송 맵 = 시드 동네, 시작 지점 = 차고지 복귀 = 종료 존 | "종료 존이 이제 차고지 복귀 지점. 둘이 같은 위치." |
| 11-04 | `TruckCargoZone` 삭제 | "두 개 있을 이유가 없다." |
| 11-13 | 주문 상한 = 선반 18칸 | "지금 상자 놓을 수 있는 칸이 총 18개잖어. 최대치를 거기로 잡고." |
| 11-16 | 큰 상자도 한 칸, 작아지며 들어가고 커지며 나옴 | 1-16 원문 |
| 11-17 | 물리 들기, 트럭은 쉽게 안 움직임 | "트럭은 막 움직이지 않겠지. 현실같이." |
| 11-18 | 트럭 밀림 15cm 허용 | "15cm면 괜찮음" |
| 11-18 | 운전 중 W를 떼면 브레이크 없이 | "w를 안 누르면 무조건 브레이크가 걸리더라? … 이건 고쳐줘." |

---

## 5. 숫자 변화

| 항목 | 이전 | 이후 | 언제 |
|---|---|---|---|
| 루트 본 | roll 90°, scale 100 | identity(UE 수정) → 블렌더 cm 익스포트로 근본 해결 | 11-03 |
| WheelLoad | 4개 모두 0N | 정상(진우 PIE 확인. 기대값 약 3,000~4,000N, 실측값 기록 없음) | 11-03 |
| 무게중심 오버라이드 | (0,0,75) 오프로드 템플릿 | (0,0,55.5) → 1.25배 후 (0,0,69.4) | 11-03 |
| 디퍼렌셜 | AllWheelDrive | RearWheelDrive | 11-03 이전 세션 |
| 차체 충돌 | 캡슐 → 박스 1개 (center -33.6,1.3,147.9 / size 579×247×215) | 박스 8개(짐칸 비움) | 11-03 |
| 트럭 크기(FBX) | 5.91 × 2.62 × 2.55m | 7.39 × 3.28 × 3.19m (×1.25) | 11-03 |
| 바퀴 반지름 | 35.53 | 44.41 | 11-03 |
| 서스펜션 MaxRaise/Drop | 8 / 12 | 10 / 15 | 11-03 |
| 질량 | 1500 | 1500(그대로) | - |
| 카메라 암 | 650 | 800 | 11-03 |
| `DriverSeat` | (105,-48,105) | (131,-60,131) | 11-03 |
| `CargoRoot` | (-95,0,75) | (-119,0,96) | 11-03 |
| 손 뗐을 때 브레이크 | `SetBrakeInput` 0.04 (실제로는 1.0) | `IdleBrakeInput` 0.15 → 운전 중 0, 무인만 0.15 | 11-03 → 11-18 |
| 무인 주차 브레이크 | `UnoccupiedBrakeInput` 0.65(무시됨) | 삭제, 30cm/s 이하에서 `SetParked` | 11-03 |
| 운전석 하차 지점 | (100,155,80) 조수석 쪽, 검사 늘 실패 | (100,-155,110) | 11-03 |
| 짐칸 하차 지점 | 없음(예비 위치) | (-400,0,110) → (-600) ×1.25 → (-680) 경사로 밖 | 11-03 |
| 짐칸 높이 / 문 높이 | 176cm 캐릭터보다 낮음 | 215 / 194cm | 11-03 |
| 셔터 열림 각도 | 88° | 96° | 11-03 |
| 발판 / 경사로 | 없음 / 바로 일직선 | 60cm 발판 + 220cm 경사로 25.8° | 11-03 |
| 셔터 열림 조건 | - | 무인 + ≤30cm/s 1초, 닫힘 >100cm/s 또는 탑승 | 11-03 |
| 슬롯 | 없음(`TruckCargoZone`) | 2 × 3×3 = 18칸 | 11-03 |
| 고스트 | - | 불투명도 0.35 하늘색 Unlit, 포커스 반경 35cm | 11-03 |
| 창문 | 불투명 텍스처 | 14면 유리, 불투명도 0.35(실제로는 빈 슬롯) → MI 0.5 | 11-04 |
| 운전석 칸 좌석 | (110,∓60) ×1 | 2배 (117,∓60) → 1.5배 (100,∓60) | 11-04 |
| 짐칸 좌석 | (-25,∓91.4) ×1 | 1.5배 (-25,∓74.6) | 11-04 |
| `PassengerSeat2/3` | (-119,∓60,125) | (-25,∓85,140) | 11-04 |
| `CabDashboard` | (169,0,196) ×1.75 | (178,0,212) → 진우 BP (207,0,173) (3.031,1.931,1.75) | 11-04 |
| `CabSteeringWheel` | (160,-60,215) ×2 | (160,-60,222) ×1.5 → 진우 BP (182,-60,174) Roll -10 ×1.5 | 11-04 |
| 창고 트럭 위치 | TestMap에만 있음 | DeliveryTestMap (-370,-1660,0) | 11-04 |
| 출발 터미널 | (-661,-1658) 차체 안 | (-660,-1900,6) | 11-04 |
| L_Villa 도착 앵커 z | 120 | -30 | 11-04 |
| L_Neighborhood 종료 존 | 트럭 뒤 경사로 자리 | (-200,-450,100) | 11-10 |
| 주문 슬롯 상한 | 6 | 18(= 선반 칸) | 11-13 |
| 슬롯 넣기 애니메이션 | 즉시 | 0.3초 미끄러짐 + 축소(중 1.4배, 대 1.9배 → 소형 스케일) | 11-16 |
| 캐릭터가 미는 힘 | 7500N(엔진 기본) | 1500N(`PushForceFactor` 150000) | 11-18 |
| 주차 감쇠 | 없음 | 선형·각 80(주차 중만) | 11-18 |
| 대형 상자로 4초 밀 때 트럭 이동 | 128cm | 77 → 35 → 15cm | 11-18 |
| 관성 주행 감속 | (브레이크) | 451 → 407cm/s, 약 15cm/s² | 11-18 |

---

## 6. 외부 에셋과 라이선스

| 에셋 | 원작 / 제작자 | 라이선스 | 우리가 바꾼 것 | 표기 위치 |
|---|---|---|---|---|
| `SK_DeliveryTruck`, `SM_DeliveryTruck_CargoDoor`, `SM_DeliveryTruck_Ramp` | DELIVERY TRUCK / Jasmin Daniel (Sketchfab) | CC BY 4.0 (출처 표기 필수, 게임 크레딧에도) | 1.25배, Chaos 리그, 셔터 분리, 짐칸 바닥·칸막이·운전석 바닥·방화벽·경사로 추가, 창문 면 분리 | `Docs/ThirdPartyCredits.md`, `E:\ETC\delivery-truck\ATTRIBUTION.md` |
| `SM_DeliveryTruck_Seat`, `SM_DeliveryTruck_SteeringWheel` | MLV: Refined (Personnel Module) / Ruver (Fab) | CC BY 4.0 | 앞좌석 하나와 핸들만 추출, 회전·피벗, 좌석 박스 충돌, 트럭 텍스처 색으로 다시 칠함 | 같음 |
| `Content/AdvancedGlassPack/` + `MI_DeliveryTruck_Glass` | Advanced Glass Material Pack / UB (Fab) | Fab 스탠다드(무료 등급), 표기 의무 없음 | `M_Glass_CleanMaster`에 Used With Skeletal Mesh 켬, 트럭 인스턴스 추가 | `Docs/ThirdPartyCredits.md` |
| `SM_DeliveryTruck_Dashboard` | Car-Dash / Abhiraj Pratap Singh (Fab) | Fab 스탠다드, 표기 의무 없음 | 온전한 절반을 미러링, 트럭 색 | 같음 |
| `SM_DeliveryTruck_Shelf` | 직접 제작(트럭 텍스처 재사용) | - | - | `ATTRIBUTION.md`에 "original work" |
| `OffroadCar_TorqueCurve` | UE Vehicle 템플릿 | 엔진 템플릿 | 그대로 사용(이슈 #5 의도적 유지) | - |

- 라이선스 확인은 Claude가 Fab 페이지를 브라우저로 읽어서 했다(11-04). 다운로드는 Fab 로그인이 필요해서 진우가 직접 했다(`E:\ETC\mlv-refined-personnel-module`, `E:\ETC\car-dash`, 유리 팩은 프로젝트에 추가).
- 남은 일: CC BY 에셋은 **게임 크레딧 화면에도** 넣어야 한다(아직 크레딧 화면 없음).

---

## 7. 발표·포트폴리오에서 쓸 만한 포인트

1. **"WheelLoad 0N" 추적:** 증상(넘어짐)에서 출발해 Chaos가 루트 물리 바디 프레임을 기준으로 삼는다는 점을 찾았고, FBX 노드를 덤프해 roll 90°와 scale 100을 확인했다. 응급 처치(UE 에셋)와 근본 해결(블렌더 cm 익스포트)을 나눴고, 8조합 실험 표로 "옵션이 아니라 단위가 문제"라는 것을 증명했다.
2. **엔진 소스를 읽어 찾은 브레이크 버그:** `bReverseAsBrake`가 약한 브레이크를 풀브레이크 + 후진으로 바꾸고, `bRequiresControllerForInputs`가 무인 트럭의 입력을 무시한다. protected `IdleBrakeInput`은 리플렉션으로 설정했다. 2주 뒤 자동 테스트와 진우 피드백으로 "운전 중에도 걸리던 부작용"까지 정리했다(451 → 407cm/s 관성 측정).
3. **서버 권한 + 로컬 연출 분리의 교과서 같은 예:**
   - 짐칸 개폐는 서버가 `bCargoOpen` 하나만 복제하고, 각 머신이 0→2 진행값으로 셔터 → 발판 → 경사로를 애니메이션한다.
   - 고스트 박스는 로컬 전용이고, 넣기는 서버 RPC + 거리 검증으로 한다.
   - 클라이언트에서만 선반 택배가 굴러다닌 버그(부착 시 `ReplicatedMovement`가 오지 않음)를 OnRep으로 고쳤다.
4. **고스트 박스 슬롯 UX:** 진우가 "여러 다른 게임에서 많이 사용하는 시스템"이라고 설명한 것을 시선 레이 거리 + 가림 트레이스 + 점수로 구현했다. 18칸은 이후 게임 디자인(라운드 주문 상한)의 기준값이 됐고, 큰 상자는 "한 칸 + 축소 애니메이션"으로 수용량 문제를 디자인으로 풀었다.
5. **절차적 파이프라인으로 만든 차량:** 블렌더 스크립트(트럭, 선반, 좌석·핸들, 대시보드)와 UE Python(임포트, 피직스 박스, 머티리얼 슬롯, 검증)으로 다시 만들 수 있다. 실제로 겪은 함정이 문서로 남았다: `-nullrhi` FBX 크래시, Interchange UBX 무시, 배열 구조체 복사본으로 유리 슬롯이 비어 있던 것.
6. **자동 테스트로 숫자를 만든 물리 튜닝:** 2인 헤드리스 테스트가 사람 눈에 안 띄던 것을 찾았다(트럭 1.3m 밀림, 무인 트럭 브레이크 없음, 주차 중 옆 미끄러짐). 128 → 77 → 35 → 15cm로 줄인 뒤 마지막 판단(15cm 허용)은 진우에게 맡겼다.

---

## 8. 관련 파일과 스크립트 위치

**C++ (`E:\unreal\WeirdPackage\Source\WeirdPackage\`)**
- `Gameplay/Vehicles/DeliveryTruck.h/.cpp`: 탑승·하차, 브레이크·주차(`ApplyCoastingBrake`, `ApplyUnoccupiedBrake`, `TryParkUnoccupied`, `SetParkedDamping`), 짐칸 개폐(`UpdateCargoOpenState`, `UpdateCargoAnimation`, `ApplyCargoPose`), 슬롯(`FindFreeCargoSlotInView`, `StorePackageInCargoSlot`, `RemovePackageFromCargo`, `Show/HideCargoSlotPreview`, `GetCargoSlotMeshTransform`), 출발(`AreRequiredPackagesLoaded`, `TryBeginDelivery`, `BuildLoadedPackageSnapshots`), `ReleaseOccupantForLeavingController`, `ApplyUnsafeExit`, 바퀴 트레이스(BeginPlay)
- `Gameplay/Vehicles/DeliveryTruckWheel.h/.cpp`(바퀴 반지름·서스펜션), `DeliveryTruckAnimInstance.h/.cpp`
- `Gameplay/DeliveryPackage.h/.cpp`: `StoredInTruck`/`OnRep_StoredInTruck`, `StartCargoInsertAnimation`/`StartCargoExitAnimation`, `GetBaseMeshScale`
- `Player/WeirdPackageCharacter.h/.cpp`: `UpdateCargoSlotFocus`, `ServerStoreHeldPackageInCargo`, E 우선순위
- `Player/WeirdPackagePlayerController.cpp`: `PawnLeavingGame`
- `Gameplay/Interaction/Interactable.h`: `CanInteractWhileCarrying`
- `Gameplay/DeliveryDispatchTerminal.h/.cpp`: `CargoTruck`
- `Gameplay/DeliveryTruckArrivalAnchor.h/.cpp`
- `Core/WeirdPackageGameMode.h/.cpp`: `BeginDispatchFromTruck`, `FindOrSpawnDeliveryTruck`, `FindDeliveryTruckArrivalAnchor`, `DeliveryTruckClass`
- `Core/Data/DispatchPackageSnapshot.h`: `CargoSlotIndex`, `RelativeToTruck`, `PackageSize`, `PackageMeshWorldScale`
- `Core/WeirdPackageAutoTest.h/.cpp` + `Scripts/run_autotest.ps1`: 트럭 벽 걷기, 슬롯, 운전·주차, 하차 래그돌 테스트
- 삭제됨: `Gameplay/TruckCargoZone.h/.cpp`, `BP_TruckCargoZone`

**에셋**
- `Content/Vehicles/DeliveryTruck/`: `SK_DeliveryTruck`(+ `_PhysicsAsset`, `_Skeleton`), `SM_DeliveryTruck_CargoDoor`, `_Ramp`, `_Shelf`, `_Seat`, `_SteeringWheel`, `_Dashboard`, `M_DeliveryTruck_Blue`, `T_DeliveryTruck_Blue`, `MI_DeliveryTruck_Glass`, `M_CargoSlotPreview`
- `Content/testBP/BP_DeliveryTruck`, `Content/Game/BP_DeliveryGameMode`(`DeliveryTruckClass`, `DeliveryMap`)
- 맵: `DeliveryTestMap`(창고 트럭·터미널), `TestMap`, `L_Villa`(앵커), `L_Neighborhood`(앵커·종료 존·트럭)

**UE Python (`Content/Python/`)**
- 지금 쓰는 것: `configure_delivery_truck_cargo_assets.py` + `run_delivery_truck_cargo_assets_editor.py`(트럭 재임포트·피직스 박스 8개·머티리얼 슬롯), `configure_delivery_truck_shelf_assets.py` + `run_delivery_truck_shelf_assets_editor.py`(선반·좌석·핸들·대시보드·고스트 머티리얼), `configure_delivery_truck_layout.py`, `verify_delivery_truck_native_config.py`, `fix_replace_truck_cargo_zone.py` + `run_fix_replace_truck_cargo_zone_editor.py`, `fix_truck_dispatch_placement.py`
- 쓰지 말 것(WORKLOG 주의): `import_delivery_truck_asset.py`(피직스 에셋을 새로 만들고 AnimClass를 비움), `fix_delivery_truck_root_bone.py`, `fix_delivery_truck_drivetrain_and_collision.py`, `fix_delivery_truck_center_of_mass.py`(1.25배 이전 값)
- 조사용: `audit_delivery_truck_*.py`, `audit_generated_delivery_truck.py`

**블렌더 (`E:\ETC\delivery-truck\`, git 밖)**
- `working_source/build_delivery_truck.py`(본체, cm 익스포트, 셔터·경사로·바닥·칸막이·운전석 바닥·방화벽·유리 면), `build_delivery_truck_shelf.py`, `build_delivery_truck_mlv_parts.py`(구 `_seat.py`), `build_delivery_truck_dashboard.py`, `validate_delivery_truck_fbx.py`, `inspect_offroad_reference.py`
- `output/`(FBX와 .blend), `source/DELIVERY_TRUCK.zip`, `ATTRIBUTION.md`
- 외부 원본: `E:\ETC\mlv-refined-personnel-module`, `E:\ETC\car-dash`

**문서:** `Docs/Claude/WORKLOG.md`(트럭 절들, "남은 이슈 (트럭)"), `Docs/Claude/TECH_NOTES.md` 1~2절, `Docs/ThirdPartyCredits.md`, `Docs/Claude/MULTI_TEST.md`

---

## 9. 확인하지 못한 것과 빈 구간

- **11-03 이전 전부:** 모델 선택, 첫 리깅, Chaos 설정, 동승석, 위험 하차 등 트럭 최초 도입 과정은 대화 기록이 없다(전체 대화 기록도 11-03부터 시작). 같은 날 앞선 세션(접속 종료 처리, 후륜구동, 캡슐 → 박스, 근본 원인 진단)도 결과(WORKLOG, 커밋 메시지)만 남아 있고 과정은 없다.
- **진우의 첨부 이미지:** 11-03(셔터·경사로 2장), 11-04(운전석 칸 3장), 11-17(바퀴 들림 1장)은 C: 임시 폴더 경로만 남아 있어 내용을 확인하지 못했다.
- **PIE로 따로 확인했다는 기록이 없는 것:** 1.25배 트럭의 주행감(질량 1500 그대로), WheelLoad 실측값, 멀티 클라이언트에서 하차 후 `ServerUpdateState` 경고 여부(11-03 "확인 필요"로 남음), 선반 PIE 체크리스트 4항목, 셔터가 열린 채 위쪽 선반과의 간섭.
- **WORKLOG 이슈 표가 오래됨:** #3(주행 중 택배 굴러다님, 의도적 보류)은 선반 고정(안전지대)이 생긴 뒤에도 표에 그대로 남아 있다. 지금도 유효한 이슈인지는 확인하지 못했다. #7, #8의 "PIE 미확인" 표기도 이후 진우 확인("좋다", "아주 잘 된다")이 반영되지 않았다. 동승석 2·3이 운전석 쪽 EntryPoint로 타는 "사소함" 항목도 그대로다.
- **슬롯 소형/대형 필드:** 11-03 Claude가 "슬롯 데이터에 소형/대형 구분 필드는 넣어 두겠다"고 했지만, 현재 헤더에는 그런 필드가 없다. 당시 실제로 넣었다가 뺐는지, 처음부터 안 넣었는지는 확인하지 못했다.
- **빌드 주체:** 11-04에 "Claude 빌드 금지" 규칙이 생겼지만, 11-16~11-18 대화에는 Claude가 빌드를 돌린 흔적이 있다(HANDOFF에는 "빌드는 진우 지시로 Claude가 함"). 규칙이 언제 어떻게 풀렸는지는 이 문서 범위에서 따로 확인하지 않았다.
- **창 높이 조건:** WORKLOG에는 유리 면 "높이 ≥ 2.0m"로, 현재 스크립트에는 `WINDOW_MIN_Z = 1.6`(스케일 전)으로 적혀 있다. 1.6×1.25 = 2.0이라 같은 값으로 보이지만 확정하지 않았다.
- **11-13 멀티 수정 커밋 해시**와 11-18 자동 테스트 작업의 커밋 여부는 확인하지 않았다(WORKLOG 기준 "커밋 안 함").
- **현재 미커밋 상태:** HANDOFF는 `DeliveryTruck.cpp`에 출처가 불분명한 큰 diff(줄바꿈, 이전 작업, 또는 Codex)가 있다고 적어 두었다. git을 보지 않았으므로 이 문서는 그 내용을 반영하지 않았다.
- 창고 맵 바깥 벽 부재(빈 트럭이 바닥 끝으로 떨어질 수 있음)는 11-18에 관찰만 했고 조치 기록이 없다.
