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

- ①② 사용자 PIE 확인 완료, 커밋 `cc7ad74` 푸시 (2026-11-05).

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
- 2~4번 방해(문패·택배함·대문)는 커밋 `ac7c7ad`로 푸시됨. 1차 빌드 실패: 람다가 static `CubeMesh`를 캡처 → 캡처 제거.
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

### 번지·호수 명패 (빌드·PIE 확인 완료, 커밋 `cfd52a7`, 2026-11-10)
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

### 동네 생성기 커밋 `be4aa9e` 푸시 (2026-11-10)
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
