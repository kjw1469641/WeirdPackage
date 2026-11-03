# 작업 로그 / 남은 이슈

세션을 끝낼 때 **"현재 진행 중"**과 **"남은 이슈"**를 최신 상태로 고치고, 끝난 일은 "완료 기록"으로 옮긴다.
최신 항목이 위로 오게 쓴다.

---

## 현재 진행 중: 배달 트럭 물리 (2026-11-03)

### 증상
PIE에서 트럭이 옆으로 넘어지거나 오뚝이처럼 흔들린다. `showdebug vehicle`에서 **WheelLoad 4개가 모두 0N**이다 (바퀴가 무게를 안 받음).

### 근본 원인 (확인됨)
- `E:\ETC\delivery-truck\output\SK_DeliveryTruck.fbx`에서 루트 본 `DeliveryTruck`의 **Lcl Rotation이 (90, 0, 0)**이다.
  블렌더 빌드 스크립트가 루트 본을 위쪽(`head (0,0,0)` → `tail (0,0,0.5)`)으로 만들고, FBX primary bone axis가 Y라서 생긴 회전이다.
- 피직스 에셋을 분석해보면 루트 본에 **스케일 100**도 들어가 있다 (FBX 단위 변환 때문).
- Chaos 차량은 앞/위/서스펜션 방향을 **루트 물리 바디(=루트 본 프레임)** 기준으로 정한다. 루트 본이 90° 누워 있으면 서스펜션 레이가 옆으로 나가서 땅을 못 찾고, 차는 충돌체 위에 얹혀 넘어진다.
  CenterOfMassOverride도 이 회전된 프레임으로 해석돼서, (0,0,Z)를 넣으면 무게중심이 옆으로 밀린다.

### 다음 할 일
1. ~~백업 커밋~~ 완료 (`1659341`, 푸시 안 함).
2. ~~`fix_delivery_truck_root_bone.py` 실행~~ 완료 (2026-11-03, 로그 `Saved/Logs/TruckRoot.log`, `[TruckRoot] SUCCESS`).
   - 루트 본: roll 90 / scale 100 → identity. 바퀴 본 4개 이동량 0.000cm.
   - 차체 박스 center (-33.6, 1.3, 147.9), size (579.2, 246.7, 214.6). 본 로컬 값과 같아짐 (프레임이 이제 identity).
   - 무게중심 오버라이드 (0, 0, 55.5). BP 값은 전과 같아서 diff 없음.
   - 바뀐 파일: `SK_DeliveryTruck`, `SK_DeliveryTruck_PhysicsAsset`. **아직 커밋 안 함** (PIE 확인 후 커밋).
3. ~~PIE 확인~~ 완료. 사용자가 주행 정상 확인 (2026-11-03). 에셋 커밋 `c01838d` (푸시 안 함).
4. **보류 (사용자 결정, 2026-11-03).** 지금 트럭은 정상 동작하므로 블렌더 스크립트는 건드리지 않는다. **단, FBX를 다시 임포트하면(`import_delivery_truck_asset.py`) 루트 본이 다시 깨지므로 그 전에 아래 작업을 끝낼 것.** (Blender: `D:\Blender\blender.exe`, 백그라운드 빌드 3초)
   - 확인됨: 루트/바퀴 본 tail을 +Y 방향(`(0, 0.5, 0)`)으로 바꾸면 FBX의 루트 LimbNode에 Lcl 회전이 없어진다 (스크래치 폴더에서 익스포트 후 `io_scene_fbx.parse_fbx`로 덤프).
   - 미확인: 스케일. `FBX_SCALE_ALL`/`UNITS` → UnitScaleFactor 100 + 미터 값. `NONE`/`CUSTOM` → Armature 노드에 Lcl Scaling 100. 어느 쪽이 UE에서 루트 스케일 1이 되는지 임포트로 확인해야 한다.
   - **FBX 임포트는 `-nullrhi` 커맨드릿에서 안 된다** (`ImportAssetTasks`에서 `SlateApplication CurrentApplication.IsValid()` assert로 크래시). 열린 에디터에서 실행해야 한다.
   - 아직 `build_delivery_truck.py`는 수정하지 않았다.
   (이전 3단계 확인 항목: 메시가 제자리에 있는지(스키닝 깨짐 여부), PIE에서 WheelLoad 4개가 각각 약 3,000~4,000N인지, 직진, 조향, 후진이 되는지.
   - `SK_DeliveryTruck_Skeleton`은 수정되지 않았다. 스켈레톤 에디터에서 ref pose 불일치 경고가 뜨거나 트럭 메시가 이상하게 보이면 스켈레톤의 레퍼런스 포즈를 메시 기준으로 갱신해야 할 수 있다.
   - 실패하면 `git checkout -- Content/Vehicles/DeliveryTruck`로 되돌릴 수 있다.)
4. 1~3이 성공하면 **블렌더 쪽도 고친다**: `build_delivery_truck.py`에서 루트 본 방향과 익스포트 옵션을 바꿔서, 다시 임포트해도 루트 본이 identity로 나오게 한다. 그 전까지 `import_delivery_truck_asset.py`는 **실행하지 않는다** (메시와 피직스 에셋을 다시 만들어서 수정이 날아간다).

### 참고 수치
- 바퀴 본(컴포넌트 공간, cm): FL (160.1, -99.2, 35.5) / FR (160.1, 99.2, 35.5) / BL (-160.1, -92.6, 35.5) / BR (-160.1, 92.7, 35.5)
- 메시 바운드: x[-329.1, 261.9] y[-129.9, 132.5] z 최대 255.2
- 바퀴 반지름 35.53, Mass 1500, ChassisHeight 160
- 의도한 차체 박스(차량 공간): center (-33.6, 1.3, 147.9), size (579.2, 246.7, 214.6)
- 의도한 무게중심(차량 공간): (0, 0, 55.5)

---

## 남은 이슈 (트럭)

| # | 내용 | 상태 |
|---|---|---|
| 2 | 트럭이 배달 루프와 연결되지 않음. 트럭은 TestMap에만 있고, `TruckCargoZone`은 맵에 고정된 별도 액터이며, 빌라에서는 `ArrivalAnchor`에 택배가 복원됨. `CargoRoot`는 비어 있음 | **의도적 보류.** 사용자가 나중에 설계 |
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
- `M_DeliveryTruck_Blue`에 `bUsedWithSkeletalMesh` 플래그가 빠져 있다 (MapCheck 경고).
- `Saved/Crashes`에 커맨드릿 실행 리포트가 많이 쌓여 있다 (정리해도 됨).

---

## 완료 기록

### 2026-11-03
- Git 도입: GitHub private 저장소, `.gitignore`, 첫 커밋.
- **트럭 #1**: 운전자가 접속을 끊으면 트럭이 삭제되던 문제 수정.
  `AWeirdPackagePlayerController::PawnLeavingGame()`에서 트럭 좌석을 먼저 해제한다 (`ADeliveryTruck::ReleaseOccupantForLeavingController`). 운전자 캐릭터는 지우고 트럭은 남긴다.
- **트럭 #4**: 디퍼렌셜 AllWheelDrive → RearWheelDrive (C++ 기본값 + BP).
- **트럭 #6**: 피직스 에셋 캡슐 → 박스 (`fix_delivery_truck_drivetrain_and_collision.py`). 단 루트 본 프레임 문제 때문에 박스 크기/위치는 루트 본 수정 때 다시 계산해야 한다.
- 무게중심 오버라이드: 오프로드 값 (0,0,75) → (0,0,55.5). 루트 본 프레임 문제로 아직 올바르지 않다. 루트 본 수정 스크립트가 다시 넣는다.
