# 07. 래그돌과 넘어짐 — 개발 이력

> 범위: 넘어짐 애니 클립(`AN_A1_Stumble`)에서 시작해 물리 래그돌로 바꾸고, 멀티플레이에서 맞추고, 무게감을 조정하기까지(2026-11-18 ~ 11-22).
> 출처: 대화 요약(`.wp-claude/scratch/history_src/days/2026-11-18~22.txt`), 원본 대화 기록(grep), `WORKLOG.md`(CourierA1 2·3·4·5·8·9·11·15차), `TECH_NOTES.md` 9절, `HANDOFF.md`, 현재 소스 코드.
> 시각은 대화 기록의 UTC 기준이다(한국 시간은 +9시간). "N차"는 WORKLOG의 CourierA1 작업 차수다.
> 모든 단계는 **빌드 + 2인 헤드리스 자동 테스트**로 검증했다. 진우가 PIE로 본 결과는 다음 차수의 피드백으로 들어왔다. 15차 결과는 진우가 아직 PIE로 확인하지 않았다.

## 요약

처음에는 넘어짐을 Python으로 만든 1.1초짜리 애니 클립 하나로 처리했다. 진우가 "어떻게 넘어지냐 따라 다를텐데 하나의 애니메이션으로 때우기 힘들어"라고 해서 물리 래그돌로 바꿨다. 엔진의 물리 에셋 자동 생성은 이 캐릭터(미터 단위 리그)에서 바디를 2개만 만들었다. 그래서 에디터 전용 C++ 함수 `UCourierEditorTools::CreateRagdollPhysicsAsset`을 추가해 18바디짜리 `PA_Courier_A1`을 만들었다. 래그돌은 각 머신에서 연출로만 돈다(`MulticastPlayRagdoll`). 이 기본 구조 위에 진우의 PIE 피드백이 여러 차례 들어왔다. 사망 시 공중에 떠 있음, 트럭 하차·빌라 추락·미끄러짐에 래그돌 없음, 일어나면 원래 자리로 되돌아감, 너무 가벼움, 너무 무거움, 빙빙 돎, 날아가는 방향이 이상함, 트럭에서 내려도 안 구름 등이다. 이 피드백을 반영하면서 지금의 구조가 만들어졌다.
- 지속 시간: 최소 시간 + 정지 감지. 몸 주인이 끝을 정하고, 서버가 강제 종료를 보장한다.
- 캡슐이 몸을 따라간다: Flying + `MaxFlySpeed` 0, 주인이 캡슐을 옮기고, 서버는 0.3초 뒤 주인 위치를 받아들인다.
- 다른 화면의 사본은 임계 감쇠 스프링으로 캡슐 쪽으로 당긴다.
- 던진 방향을 저장해서 맞은 사람을 그 방향으로 날린다(`ThrownDirection`).
- 빠르게 날아가면 앞구르기 회전을 준다.

수치는 여러 번 오갔다. 중력 1.8 → 1.35, 회전 감쇠 2 → 8 → 3, 맞았을 때 날림 450 → 350 → 600. 왜 그 값이었는지는 아래 표에 정리했다.

---

## 타임라인

### 0단계. 넘어짐 애니 클립 (2026-11-18)

- **계기**: 11-18 19:28에 진우가 캐릭터 모델과 애니를 검토해 달라고 했다. 검토 결과에 "물리 에셋이 없어요. 쓰러질 때 래그돌 같은 걸 쓰려면 필요해요."라는 지적이 있었다. 이어서 진우가 "다른 필요한 애니메이션도 싹 다 만들어줘봐. 프로토타입 느낌으로다가 볼거기는 한데 그래도 완성도 있게"라고 요청했다(20:56).
- **시도**: `configure_courier_anim_set.py`로 애니 8종을 Python에서 직접 키 입력해 만들었다. 그중 넘어짐이 `AN_A1_Stumble`(1.10초, 33키, "미끄러져 엉덩방아를 찧고 일어남")이다.
  - 쓰이는 곳: 빌라 미끄러운 바닥, 바닥 붕괴로 떨어질 때.
  - 서버의 `PlayCourierAction(Stumble)`이 모든 머신에 보낸다. `VillaCorridorHazards`의 미끄러짐·추락이 이것을 부른다.
- **결과**: 자동 테스트에서 클라이언트에 Stumble 액션이 도착하는 것까지 확인했다(`cli_anim_actions last_action=4`).
- **이후**: 다음 날 래그돌로 대체됐다. 클립은 물리 에셋이 없거나 `bRagdollOnStumble`이 false일 때의 대체 수단으로 남아 있다.

### 1단계. 넘어짐 = 래그돌 → 원래 자세로 복귀 (2026-11-19 00:30, CourierA1 2차)

- **계기(진우)**: "넘어짐 이거는 레그돌 썼다가 idle로 되돌리면 되지 않을까? 어떻게 넘어지냐 따라 다를텐데 하나의 애니메이션으로 때우기 힘들어."
- **물리 에셋 생성, 1차 시도(실패)**:
  - `configure_courier_physics_asset.py` 첫 버전은 엔진 기본 생성(`SkeletalMeshEditorSubsystem.CreatePhysicsAsset`)을 썼다.
  - 로그: `bodies=2 ['chest', 'pelvis']`, `FAILED: too few bodies, not saving`. 스크립트가 검증에서 걸러 저장하지 않았다.
  - 원인: 엔진 소스(`PhysicsAssetUtils.h`)를 보니 `FPhysAssetCreateParams.MinBoneSize`의 기본값이 20이었다. 이 리그는 뼈 길이가 미터 단위 값이라, 대부분의 뼈가 "너무 작은 뼈"로 건너뛰어졌다.
  - Python에서는 이 생성 파라미터를 바꿀 수 없었다(`PhysicsAssetFactory` 등을 `audit_courier_phys.py`로 조사).
- **물리 에셋 생성, 2차 시도(성공)**:
  - 에디터 전용 C++ `UCourierEditorTools::CreateRagdollPhysicsAsset(Mesh, AssetPath, MinBoneSize)`를 추가했다.
    - `FPhysicsAssetUtils::CreateFromSkeletalMesh`를 직접 호출한다.
    - 파라미터: `GeomType=EFG_Sphyl`(캡슐), `EVW_DominantWeight`, `bAutoOrientToBone`, `bCreateConstraints`, `bWalkPastSmall`, `bDisableCollisionsByDefault`, `AngularConstraintMode=ACM_Limited`.
    - `WeirdPackage.Build.cs`에 에디터 빌드에서만 `UnrealEd`, `PhysicsUtilities`를 넣었다.
  - 스크립트는 `MinBoneSize` 0.05 → 0.02 → 0.01 → 0.005 순으로 시도해서, 원하는 12개 뼈(골반, 척추, 가슴, 머리, 팔·다리 위아래)가 다 나오면 멈춘다.
  - 결과: 0.05에서 바로 **18바디**가 나왔다(calf, chest, foot, forearm, hand, head, pelvis, spine, thigh, thumb, upperarm). 에셋은 `V03/PA_Courier_A1`이다. 스크립트는 메시 할당과 핵심 바디(pelvis·chest·head·thigh)를 다시 읽어 확인한 뒤에만 저장하고, 마지막에 `[CourierPhys] SUCCESS`를 찍는다.
- **래그돌 코드(첫 버전)**:
  - `AWeirdPackageCharacter::StartCourierRagdoll`: Stumble 액션이 오면 각 머신에서 **연출로만** 래그돌한다.
    - `StumbleRagdollTime` 1.4초, 시작 튕김 `RagdollKick` (0,0,150).
    - 메시 충돌 타입은 PhysicsBody이고 WorldStatic/WorldDynamic에만 막힌다. 플레이어, 상자, 트럭과는 무시한다. 게임플레이에 영향이 없게 하려는 것이다.
    - 캡슐과 게임플레이 상태(함정 쪽 기절)는 그대로 둔다.
  - 평소에는 메시 충돌을 끈다(`BeginPlay`). 물리 에셋을 넣기 전처럼 캡슐만 충돌한다.
  - 복귀: 끝날 때 `SnapshotPose`로 포즈를 찍는다. 메시를 캡슐에 다시 붙이고, 스냅샷 루트를 "누워 있던 자리" 기준으로 다시 계산한다. 그다음 애님의 `RecoverBlend`(`FAnimNode_PoseSnapshot` + TwoWayBlend)로 `RagdollRecoverBlendTime` 0.5초 동안 현재 그래프 포즈로 블렌드한다.
- **테스트**: `srv_ragdoll_early ragdolling=1 simulating=1`, 2.6초 뒤 `srv_ragdoll_late ragdolling=0 simulating=0 attached=1 mesh_rel=(0,0,-90)`. 시뮬이 꺼지고 캡슐에 다시 붙어 상대 위치가 복원됐다.
- **남긴 불확실성**: Claude가 "빌라 미끄러운 바닥에서 래그돌로 쓰러지고 일어나는 모습: 헤드리스 테스트로는 화면이 안 보여서 여기가 가장 불확실해요"라고 보고했다.

### 2단계. 모든 넘어짐을 래그돌에 연결 (2026-11-19 03:24, 3차)

- **계기(진우 PIE)**:
  > "빌라 미끄러지는 바닥에서 안 미끄러지고, … 빌라 구멍에 떨어지면 이후 아래층에서 레그돌, 떨어지는 애니메이션 그런거 하나 없이 그냥 뿅하고 나타나서 확인이 안되고, 죽은 경우 저 7번째 사진처럼 공중에 누워서 idle 애니메이션이 재생이 된다. 기본적으로 죽으면 레그돌로 간다고 했는디. 그래서 레그돌은 확인도 못했어."
  > "달리는 차에서 내리면 데미지와 레그돌 같이 하기로 했는데 이것도 데미지만 있고"
- **시도**:
  - **공통 API**: 서버의 `PlayRagdoll(Duration, Velocity)` → `MulticastPlayRagdoll(At, Velocity, Duration)`(Reliable, 서버 위치 포함).
    - 순간이동 복제보다 RPC가 먼저 도착하면(구멍에 빠져 아래층으로 옮겨진 경우) 몸을 서버 위치로 옮긴 뒤 래그돌한다.
  - **사망(쓰러짐)**: `HandlePlayerDowned`에서 `Duration` 0으로 래그돌한다. 일어나지 않는 계속 래그돌이다.
    - 원인: 쓰러질 때 `DisableMovement`로 이동을 바로 멈춰서, 공중에서 쓰러지면 캡슐과 몸이 공중에 떠 있었다.
    - 수정: 공중이면 착지(`Landed`)할 때까지 이동을 멈추지 않는다(`bStopMovementOnLanding`).
    - `OnRep_Downed`는 체력 리셋 때도 불리므로 `bIsDowned`를 확인하게 했다.
  - **달리는 트럭에서 하차**: `ADeliveryTruck::ApplyUnsafeExit`에서 데미지를 준 뒤 `PlayRagdoll(ImpactRagdollTime 2초, 발사 속도)`를 부른다. 래그돌은 안전 속도 `SafeExitSpeed` 300을 넘을 때만 일어난다.
    - "탑승 숨김 해제" RPC보다 래그돌 RPC가 먼저 오면 충돌 꺼진 몸이 땅을 뚫는다. 그래서 클라이언트에서 충돌을 직접 켠다.
  - **빌라 붕괴 추락**: 예전에는 아래층 160cm 위에 서 있는 채로 나타났다.
    - 이제 아래층 천장 밑(최대 `VillaFallArrivalHeight` 230cm, 천장을 트레이스해서 낮춤)에 나타나고, 아래로 `VillaFallRagdollSpeed` 450의 래그돌로 떨어진다.
  - **미끄러짐**: 미끄러지는 기준 속도 `SlipSpeedByLevel`이 680/600/480이었다. 달리기(500)보다 커서 점프 착지 때만 미끄러졌다.
    - 430/380/270으로 낮췄다. 1단계부터 달리면 미끄러지고, 3단계는 걸어도 미끄러진다.
    - 래그돌 시간은 기절 시간 + 0.3초다(현재 코드: `max(StumbleRagdollTime, SlipStun + 0.3)`, 발사 속도는 `SlipLaunch + RagdollKick`).
- **결과**: 빌드·자동 테스트 통과(`cli_anim_actions … ragdolling=1`, `srv_ragdoll_late` 정상). 이 테스트의 하차는 정지 상태라, 달리는 하차는 검증하지 못했다.

### 3단계. 지속 시간 유동화 + 캡슐이 몸을 따라감 + 무게감 (2026-11-19 04:11, 4차)

- **계기(진우 PIE)**:
  > "레그돌은 나쁘지 않은데 손 좀 봐야 할 것 같다. 레그돌 상태에서 기본으로 돌아오는 시간을 지금은 고정 2초를 줬는데 이거를 좀 바꾸긴 해야겠네. 유동적으로 좀 되게. 그리고 레그돌 들어가면 뭔가 너무 가벼워진다. 무게만 말하는게 아니라 뭔가 그런 느낌이야."
  > "달리는 트럭에서 내리면 레그돌은 발생하는데 실제 캐릭터 위치랑 레그돌로 날아간 위치가 서로 다르게 돼서 … 레그돌로 굴러갔다가 2초가 지나고 레그돌이 끝나면 뒤로 돌아와."
- **시도 ① 지속 시간 = 최소 시간 + 정지 감지**:
  - 최소 시간: 넘어짐 `StumbleRagdollTime` 1.4 → 0.8, 충격 `ImpactRagdollTime` 2.0 → 1.0.
  - 최소 시간 뒤 골반 속도가 `RagdollRestSpeed` 40cm/s 아래로 `RagdollRestHold` 0.3초 이어지면 일어난다. 최대는 `RagdollMaxTime` 5초.
  - **몸 주인(로컬 조종 머신)이 판단**한다: `ServerRequestEndRagdoll` → `MulticastEndRagdoll`로 모든 화면이 같이 일어난다.
  - 주인이 끊기거나 요청이 안 와도 끝나도록, 서버가 최대 + 1.5초에 강제로 끝낸다(`ForceEndRagdoll`).
- **시도 ② 캡슐이 몸을 따라감(하차 후 되돌아가던 문제)**:
  - 원인: 래그돌은 메시만 날아가고 캡슐은 내린 자리에 남았다. 끝나면 메시가 캡슐로 되돌아갔다.
  - 래그돌 동안 이동 모드를 `MOVE_Flying`, `MaxFlySpeed` 0으로 둔다. 중력 낙하도 없고 입력으로도 못 움직인다.
  - 주인이 매 틱 골반 XY와 그 아래 바닥 + 캡슐 반높이로 캡슐을 옮긴다(스윕).
  - 서버는 0.3초 뒤에 원격 주인의 위치를 받아들인다(`AcceptOwnerRagdollPosition`: `bIgnoreClientMovementErrorChecksAndCorrection`, `bServerAcceptClientAuthoritativePosition`).
    - 바로 받지 않는 이유: 순간이동 전에 보낸 이동 패킷이 섞일 수 있다(코드 주석: "once moves sent before the ragdoll (from before a teleport) have arrived").
  - 끝나면 `RestoreMovementAfterRagdoll`이 플래그를 끄고 `MOVE_Falling`으로 되돌린다.
  - 사망 래그돌도 같은 방식이다. 캡슐과 카메라가 쓰러진 몸 위치로 따라간다.
  - `PlayCourierAction(Stumble)`도 물리 에셋이 있으면 `PlayRagdoll`로 간다.
- **시도 ③ 무게감**:
  - 래그돌 중 중력 `RagdollGravityScale` 1.8배. 엔진 중력은 그대로 두고, `UpdateRagdoll`에서 바디마다 `(배율-1)×중력`을 가속도로 더한다.
  - 감쇠: 선형 `RagdollLinearDamping` 0.2, 회전 `RagdollAngularDamping` 2.0(바디마다 `UpdateDampingProperties`).
  - 시작 튕김 `RagdollKick` 150 → 60.
  - 느낌은 화면으로 봐야 알 수 있어서 모두 `EditDefaultsOnly`로 노출했다.
- **결과**: 래그돌 중 골반-캡슐 거리 11~13cm(WORKLOG에는 8~21cm로 기록됨), 끝난 뒤 메시 상대 위치 (0,0,-90) 복원.
- **확인 못 한 것**: 달리는 트럭 하차는 테스트에서 여전히 정지 상태였다.

### 4단계. 무게 중간값 + 던진 상자 맞으면 넘어짐 + 순간이동 견고성 (2026-11-19 05:51, 5차)

- **계기(진우 PIE)**:
  > "레그돌은 이전보다 좋아졌어 근데 중력을 너무 올린 것 같은데? 튕기는 힘까지 줄였는데 중력까지 늘어나니까 거의 안날아가. 이거 좀 중점 찾아주고."
  > "추가적으로 던지는 상자에 플레이어가 맞으면 튕겨나게 해주라. 트롤링 추가하는거지. 튕기면서 레그돌 + 데미지 이렇게 있으면 괜찮아보이는데?"
- **시도 ① 무게 중간값**: 중력 1.8 → **1.35**배, 튕김 60 → **100**. 이전 두 버전의 중간쯤이다.
- **시도 ② 던진 상자 피격(트롤링)**:
  - `ADeliveryPackage::MarkThrownBy`를 `ReleaseThrow`에서 부른다. 던진 사람과 시각을 기록한다.
  - `OnHit`: `ThrownHitWindow` 2초 안에, 던진 사람이 아닌 플레이어를 `ThrownHitMinSpeed` 300 이상으로 맞히면 다음을 적용한다(한 번만).
    - 데미지: 소·중·대 8/14/20 (`ThrownHitDamage`).
    - 래그돌: 상자 진행 방향 `ThrownHitKnockback` 450 + 위 `ThrownHitLift` 250. 이때 방향은 **충돌 시점의 상자 속도**였다(→ 7단계에서 고침).
    - 이미 래그돌이거나 쓰러진 사람은 제외한다.
  - 창고에서도 된다. 평점 판정(배달 단계에서만)보다 앞에서 처리한다.
  - `PlayRagdoll`은 맞은 사람이 들고 있던 상자를 놓게 한다.
  - 테스트: 호스트가 160cm 앞의 클라이언트에게 작은 상자를 던짐 → `throw_hit client_ragdolled=1 damage=8`.
- **시도 ③ 래그돌 중 순간이동 견고성**(테스트에서 발견):
  - 첫 실행에서 `srv_ragdoll_late ragdolling=1 … pelvis_to_capsule=152`가 나왔다. 2.6초가 지나도 래그돌이 안 끝났고, 몸과 캡슐이 152cm 떨어져 있었다.
  - 원인: 테스트가 넘어짐을 보낸 뒤 순간이동시켰다. 캡슐이 "옛 몸"을 따라가서 순간이동이 사라졌다.
  - 수정(코드): 이미 래그돌인데 200cm 넘게 떨어진 위치에서 새 래그돌이 오면 먼저 `EndCourierRagdoll`로 일으켜 세우고 새 위치에서 다시 시작한다. 게임에서는 미끄러진 채 구멍에 빠지는 경우다.
  - 수정(테스트): 넘어짐을 순간이동 뒤에 보낸다(게임과 같은 순서).
  - 재실행: `srv_ragdoll_late ragdolling=0 … mesh_rel=(0,0,-90)` 정상.
  - **남은 위험**: 래그돌 중에 서버가 다른 방법으로 순간이동시키면(포털 등) 클라이언트 위치가 우선이라 사라질 수 있다.

### 5단계. 맞은 래그돌이 굴러간 자리에서 일어나게 + 다른 화면 동기화 (2026-11-20 00:57, 8차)

- **계기(진우 PIE)**:
  > "상자를 던져서 맞췄을 때 맞은 플레이어 캐릭터가 데미지 입으면서 레그돌로 뒤로 구르는데, 이것도 이전 달리던 트럭에서 내렸을 때 레그돌 문제처럼 레그돌로 굴러간 자리에서 일어나는게 아니라 맞은 지점 약간 뒤에서 일어나게 돼서 이상해."
- **측정 추가**: `throw_hit … capsule_followed`(캡슐이 따라간 거리)와 `body_to_capsule_at_end`(서버 화면 사본과 캡슐의 차이, 일어날 때).
- **시도 ① 캡슐 스윕을 WorldStatic만**:
  - 원인: 주인이 캡슐을 옮길 때 스윕이 맞힌 상자나 다른 물체에도 막혀서, 캡슐이 맞은 자리에 남았다.
  - 수정: `SweepSingleByObjectType(…ECC_WorldStatic…)`로 벽·바닥에만 막히게 했다. 바닥은 `LineTrace`(WorldStatic)로 찾는다.
  - 결과: 캡슐이 271~509cm 따라간다.
- **시도 ② 다른 화면 사본을 캡슐 쪽으로 당김**:
  - 각 머신이 래그돌을 따로 시뮬레이션하므로 다른 화면의 몸은 주인 화면과 어긋난다.
  - 0.3초 뒤부터, 복제된 캡슐과의 수평 거리가 `RagdollSyncSlack`을 넘으면 넘는 만큼 비례하는 힘으로 모든 바디를 당긴다.
  - 처음 값은 Slack 20 / Strength 25였다. 일어날 때 46cm 어긋나서 같은 날 **Slack 10 / Strength 60**으로 올렸다.
  - 결과: `body_to_capsule_at_end` 34~96cm로 실행마다 들쭉날쭉했다. 진우에게는 "그래도 일어날 때 30~60cm 정도는 어긋날 수 있어요"라고 보고했다.
- **9차(같은 날)**: 다른 화면 사본과 캡슐의 차이가 일어날 때 56~81cm로 여전히 남았다(기록만 하고 수정하지 않음).

### 6단계. 왔다 갔다·빙빙 도는 문제 (2026-11-20 05:35, 11차)

- **계기(진우 PIE)**:
  > "상자 던져서 플레이어 맞추면 레그돌하고 넘어지는거 지금 되게 이상해. 레그돌을 하면서 이상한 축 하나를 기준으로 막 도는 느낌이 있어서 여기갔다 저기갔다 막 왔다갔다 그래. 뭐라 정확하게 어떻게 되는지 말하기가 쉽지 않네. 일단 찾아보고 해봐"
- **접근**: Claude의 첫 의심은 5단계의 동기화 당김이었다(감쇠 없는 스프링 = 진자). 하지만 "추측으로 고치지 않으려고" 먼저 측정을 넣었다.
  - `throw_hit_motion`: 다른 화면(서버) 사본의 골반 수평 속도가 40cm/s 넘는 상태에서 방향이 뒤집힌 횟수(`reversals`, 내적 < 0)와 최대 회전 속도(`max_spin_deg_s`).
  - `cli_own_ragdoll_motion`: 같은 값을 주인(맞은 사람) 화면에서. 주인 화면에는 당김이 없다.
- **측정 결과(수정 전)**:
  - 다른 화면: reversals 1, 회전 471~790°/s.
  - 주인 화면: reversals 0, 회전 269~481°/s.
  - 해석: 회전은 양쪽 모두 470~480°/s였다. 둥근(콩 모양) 몸이 공처럼 구르는 물리 자체가 원인이다. 방향 반전은 다른 화면에서만 있었으므로, 감쇠 없는 동기화 당김이 원인이다. **원인이 둘이었다.**
- **수정**:
  - `RagdollAngularDamping` 2 → **8**.
  - 맞았을 때 날림 450/250 → **350/150**.
  - 동기화 당김에 감쇠 항을 넣었다(임계 감쇠): `Pull = 방향 × (거리 − Slack) × k − 상대속도 × 2√k`, 최대 3000으로 제한. 상대속도는 골반 속도 − 캡슐 속도(수평).
- **결과**: 다른 화면 회전 471 → 219°/s, 주인 화면 481 → 323°/s. 일어날 때 차이 36~72 → 22cm. 다른 화면 방향 반전은 여전히 1회. 캡슐이 따라간 거리는 137cm로 줄었다(날림을 줄인 결과).

### 7단계. 던진 방향으로 날아가게 + 트럭 하차 구르기 (2026-11-22 08:33, 15차)

- **계기(진우 PIE)**:
  > "상자 던지기를 통한 레그돌은 아직 이상하다. 상자를 던져서 맞으면 던진 방향으로 사람이 날아가야 하는데 다르게 날아가네? 거의 날아가지고 않고. 달리는 트럭에서 내리는 레그돌도 이상하네? 안굴러가 이건."
- **원인 ① 방향**: 날림 방향을 `OnHit` 시점의 상자 속도로 정했다. 그런데 `OnHit`이 불릴 때는 이미 충돌로 상자 속도가 꺾이거나 뒤집힌 뒤다.
  - 수정: 던질 때 방향을 저장한다. `ReleaseThrow` → `MarkThrownBy(this, PendingThrowDirection)` → `ThrownDirection`(수평 정규화).
  - 맞으면 이 방향으로 날린다. 값이 없을 때만 예전처럼 속도나 피해자 방향을 쓴다.
- **원인 ② 거리**: 11차에서 날림을 350/150으로 줄이고 회전 감쇠를 8로 올린 것이 겹쳤다. 날림을 **600/220**으로 키웠다.
- **원인 ③ 트럭 하차 안 구름**: 회전 감쇠 8이 구르기를 막았다.
  - `RagdollAngularDamping` 8 → **3**. 11차에 "빙빙 돈다"고 해서 2 → 8로 올렸던 값이라 그 사이 값을 골랐다.
  - 앞구르기 회전 추가: 수평 발사 속도가 `RagdollTumbleMinSpeed` 250cm/s를 넘으면, 모든 바디에 `Up × 진행방향` 축으로 `속도 × RagdollTumblePerSpeed`(0.008) rad/s의 각속도를 준다. 400cm/s면 약 3.2rad/s(약 183°/s)다.
- **측정 추가**:
  - `throw_hit … along_throw`: 굴러간 방향과 던진 방향의 일치도(1 = 같은 방향).
  - `cli_exit_ragdoll`: 테스트의 트럭 하차 단계를 브레이크 없이 약 400cm/s로 굴러가는 중에 내리도록 바꿨다. 내린 뒤 이동 거리와 최대 회전을 잰다.
- **결과**(소·중·대 자동 테스트 3회):
  - 맞음: 383~431cm 이동(전 158cm), `along_throw` 0.96~1.00.
  - 하차: 320~363cm 이동, 회전 최대 460~551°/s.
  - 다른 화면: 방향 반전 1~2회, 회전 최대 412~560°/s(HANDOFF 기록).
  - 주인 화면 회전 344~522°/s.
- **상태**: 빌드는 Claude가 직접 했다(진우 요청). PIE는 진우가 아직 확인하지 않았다. 이 직후 계정 이전(11-22 14:45)으로 대화가 끝났다.

---

## 멀티플레이 동기화 구조 (현재)

```
서버: 원인(미끄러짐/추락/하차/피격/Stumble) → PlayRagdoll(Duration, LaunchVelocity)
        └ 들고 있던 상자 놓기 → MulticastPlayRagdoll(At=서버 캡슐 위치, Velocity, Duration)  [Reliable]
모든 머신(전용 서버 제외): MulticastPlayRagdoll_Implementation
        ├ (클라) 충돌 꺼진 상태면 켜기 — 트럭 탑승 숨김 해제 RPC보다 먼저 온 경우
        ├ 이미 래그돌인데 At이 골반에서 200cm 넘게 멀면 → EndCourierRagdoll 후 새로 시작
        ├ (클라) At이 캡슐과 100cm 넘게 다르면 → 주인은 캡슐을, 남은 메시를 At으로 옮김(순간이동 복제보다 RPC가 먼저 온 경우)
        └ StartCourierRagdoll: 메시 시뮬(WorldStatic/Dynamic만 충돌), 감쇠, 발사 속도, 앞구르기 회전, 1인칭 팔 숨김
                              이동 모드 Flying + MaxFlySpeed 0 (주인·서버)
                              서버: 0.3초 뒤 AcceptOwnerRagdollPosition, 최대+1.5초 뒤 ForceEndRagdoll
매 틱 UpdateRagdoll:
        ├ 모든 머신: 추가 중력 (RagdollGravityScale-1)×g
        ├ 주인이 아님: 캡슐 쪽 임계 감쇠 스프링 (0.3초 뒤, Slack 10, k 60, 최대 3000)
        └ 주인: 골반 아래 바닥 + 반높이로 캡슐 이동(WorldStatic만 스윕) → 정지 감지 → ServerRequestEndRagdoll
끝: MulticastEndRagdoll → EndCourierRagdoll (쓰러진 상태면 무시)
        └ 포즈 스냅샷 → 메시를 캡슐에 재부착 → 루트 재계산 → RecoverBlend 0.5초 → Falling 복귀
```

설계 원칙과 그 이유:
- **래그돌 자체는 복제하지 않는다.** 각 머신이 같은 시작 조건(위치, 발사 속도)으로 따로 시뮬레이션한다. 메시는 플레이어·상자·트럭과 충돌하지 않으므로 게임플레이 결과를 바꿀 수 없다.
- **진실은 캡슐이다.** 주인의 몸이 기준이고, 주인 머신이 캡슐을 옮긴다. 캡슐은 원래의 CharacterMovement 복제로 서버와 다른 화면에 퍼진다. 서버가 주인 위치를 그대로 받도록 0.3초 뒤 검증을 끈다.
- **끝은 주인이 정한다.** 정지 감지는 주인 화면의 몸 기준이라, 모두 같은 순간에 일어난다. 서버의 강제 종료는 안전장치다.
- **다른 화면은 수렴만 시킨다.** 사본이 캡슐에서 멀어지면 당긴다. 감쇠가 없으면 진자가 되므로 임계 감쇠를 쓴다.
- **쓰러짐(사망)은 같은 경로에서 `Duration` 0**이다. `MulticastEndRagdoll`과 `EndCourierRagdoll` 둘 다 `bIsDowned`면 무시한다.

---

## 수치 튜닝 이력

| 값 | 변화 | 날짜·차수 | 이유 / 결과 |
|---|---|---|---|
| `MinBoneSize`(물리 에셋 생성) | 엔진 기본 20 → 0.05 | 11-19 2차 | 기본값으로는 바디 2개. 0.05에서 18바디 |
| `StumbleRagdollTime` | 1.4 (고정) → 0.8 (최소 시간) | 2차 → 11-19 4차 | 진우: 고정 시간 말고 "유동적으로" |
| `ImpactRagdollTime` | 2.0 (고정) → 1.0 (최소 시간) | 3차 → 4차 | 같음. 하차·추락·피격 공통 |
| `RagdollRestSpeed` / `RestHold` / `MaxTime` | 새로 40cm/s / 0.3s / 5s | 4차 | 정지 감지. 서버 강제 종료는 Max + 1.5s |
| `RagdollRecoverBlendTime` | 0.5 (그대로) | 2차 | 포즈 스냅샷 블렌드 |
| `RagdollKick` (위) | 150 → 60 → **100** | 2차 → 4차 → 5차 | 4차: 무게감(가벼움 지적). 5차: "거의 안날아가" → 중간값 |
| `RagdollGravityScale` | (없음) → 1.8 → **1.35** | 4차 → 5차 | 4차: "너무 가벼워진다". 5차: "중력을 너무 올린 것 같은데?" → 중간값 |
| `RagdollLinearDamping` | 0.2 (그대로) | 4차 | 무게감 |
| `RagdollAngularDamping` | 2.0 → 8 → **3** | 4차 → 11-20 11차 → 11-22 15차 | 11차: 회전 470~480°/s, "빙빙" → 8. 15차: 트럭에서 "안굴러가" → 2와 8 사이 |
| `RagdollTumblePerSpeed` / `TumbleMinSpeed` | 새로 0.008 / 250 | 15차 | 감쇠만 낮추면 굴러가는 방향이 정해지지 않아 앞구르기를 직접 준다. 하차 320~363cm |
| `ThrownHitKnockback` / `Lift` | 450/250 → 350/150 → **600/220** | 5차 → 11차 → 15차 | 11차: 빙빙 도는 것 완화. 15차: "거의 날아가지고 않고" → 383~431cm |
| 날림 방향 | 충돌 시점 상자 속도 → **던진 방향**(`ThrownDirection`) | 15차 | OnHit 때는 이미 속도가 꺾인 뒤. `along_throw` 0.96~1.00 |
| `ThrownHitWindow` / `MinSpeed` / 데미지 | 2s / 300 / 8·14·20 (그대로) | 5차 | 트롤링 피격 조건 |
| `RagdollSyncSlack` / `Strength` | (없음) → 20/25 → **10/60** | 11-20 8차(같은 날 두 번) | 일어날 때 46cm 어긋남 → 강화 |
| 동기화 감쇠 항 | 없음 → 2√k (임계 감쇠) | 11차 | 다른 화면에서만 방향 반전. 끝 차이 36~72 → 22cm |
| 서버 위치 수용 지연 | 0.3s (그대로) | 4차 | 순간이동 전 패킷이 섞이지 않게 |
| 래그돌 재시작 거리 | 200cm (그대로) | 5차 | 미끄러진 채 구멍에 빠진 경우 |
| `SlipSpeedByLevel` | 680/600/480 → 430/380/270 | 3차 | 달리기 500보다 커서 미끄러지지 않았음 |
| `VillaFallArrivalHeight` / `VillaFallRagdollSpeed` | 160 서 있기 → 230(천장 트레이스) / 450 | 3차 | "뿅하고 나타나서" |

측정값 흐름(던진 상자 피격, 서버 화면 = 다른 화면 사본):

| 시점 | 캡슐이 따라간 거리 | 일어날 때 몸-캡슐 차이 | 회전 최대(다른 화면 / 주인) | 방향 반전 | 던진 방향 일치 |
|---|---|---|---|---|---|
| 8차 이전 | 거의 0(맞은 자리에서 일어남, 진우 관찰) | — | — | — | — |
| 8차 (Sync 10/60) | 271~509cm | 34~96cm | — | — | — |
| 11차 수정 전 | 270~274cm | 36~72cm | 471~790 / 269~481°/s | 1 / 0 | — |
| 11차 수정 후 | 137cm | 22cm | 219 / 323°/s | 1 / 0 | — |
| 15차 | 383~431cm | 42~59cm | 412~560 / 344~522°/s | 1~2 / 0 | 0.96~1.00 |

(15차 수치는 자동 테스트 3회의 범위다. 11차 수정 후는 1회 실행이다.)

---

## 버린 시도 모음

1. **넘어짐 애니 클립 하나(`AN_A1_Stumble`)**: 넘어지는 상황마다 모양이 달라야 해서 래그돌로 바꿨다. 대체 수단으로만 남아 있다.
2. **엔진 기본 물리 에셋 생성**: 미터 단위 리그에서 바디 2개. 저장하지 않고 버렸다. C++ 생성 함수로 대체했다.
3. **고정 시간 래그돌**(1.4초 / 2초): 최소 시간 + 정지 감지로 대체.
4. **메시만 날아가고 캡슐은 제자리**(2~3차): 일어나면 원래 자리로 되돌아갔다. 캡슐이 몸을 따라가는 구조로 대체.
5. **`DisableMovement`로 즉시 정지하는 사망 처리**: 공중에 떠 있었다. 착지 후 정지 + 계속 래그돌로 대체.
6. **중력 1.8배 + 튕김 60**: 너무 무거워 "거의 안날아가". 중간값(1.35, 100)으로.
7. **모든 물체에 막히는 캡슐 스윕**: 맞힌 상자에 걸려 캡슐이 맞은 자리에 남았다. WorldStatic만으로.
8. **감쇠 없는 동기화 당김(Slack 20, Strength 25 → 10/60)**: 진자처럼 왔다 갔다 했다. 임계 감쇠 추가.
9. **회전 감쇠 8**: 빙빙 도는 건 줄었지만 트럭에서 내려도 안 굴렀다. 3 + 방향을 정한 앞구르기로.
10. **충돌 시점 상자 속도로 날림 방향 결정**: 이미 꺾인 속도라 엉뚱한 방향. 던진 방향 저장으로.
11. **날림 350/150**: 빙빙 도는 것을 줄이려고 낮췄는데, 15차에 "거의 날아가지고 않고"라는 지적을 받았다. 600/220으로.
12. (테스트 쪽) 넘어짐을 보낸 뒤 순간이동시키는 순서: 게임과 순서가 달라 가짜 실패(`pelvis_to_capsule=152`)를 만들었다. 다만 실제로 일어날 수 있는 경우라서 코드 쪽 견고성도 같이 넣었다.

---

## 진우의 설계 결정 모음

| 날짜(UTC) | 결정 | 인용 |
|---|---|---|
| 11-19 00:30 | 넘어짐은 애니 대신 래그돌 후 복귀 | "넘어짐 이거는 레그돌 썼다가 idle로 되돌리면 되지 않을까? 어떻게 넘어지냐 따라 다를텐데 하나의 애니메이션으로 때우기 힘들어." |
| 11-19 03:24 | 사망 = 래그돌, 달리는 차 하차 = 데미지 + 래그돌 (이전에 정한 것을 재확인) | "기본적으로 죽으면 레그돌로 간다고 했는디", "달리는 차에서 내리면 데미지와 레그돌 같이 하기로 했는데" |
| 11-19 04:11 | 복귀 시간은 고정이 아니라 유동적으로, 무게감을 더 | "기본으로 돌아오는 시간을 지금은 고정 2초를 줬는데 … 유동적으로 좀 되게", "레그돌 들어가면 뭔가 너무 가벼워진다" |
| 11-19 04:11 | 래그돌이 끝난 자리에서 일어나야 함 | "레그돌로 굴러갔다가 2초가 지나고 레그돌이 끝나면 뒤로 돌아와. 뭔 말인지 알지?" |
| 11-19 05:51 | 무게는 1.8배와 이전 사이의 중간 | "이거 좀 중점 찾아주고." |
| 11-19 05:51 | 던진 상자 피격 = 래그돌 + 데미지(트롤링 요소) | "던지는 상자에 플레이어가 맞으면 튕겨나게 해주라. 트롤링 추가하는거지." |
| 11-20 00:57 | 피격 래그돌도 굴러간 자리에서 일어나야 함 | "레그돌로 굴러간 자리에서 일어나는게 아니라 맞은 지점 약간 뒤에서 일어나게 돼서 이상해." |
| 11-20 05:35 | 이상한 회전은 원인부터 조사 | "뭐라 정확하게 어떻게 되는지 말하기가 쉽지 않네. 일단 찾아보고 해봐" |
| 11-22 08:33 | 맞으면 던진 방향으로, 충분히 멀리. 트럭 하차는 굴러야 함 | "던진 방향으로 사람이 날아가야 하는데", "안굴러가 이건." |

참고: 피격 판정을 창고에서도 켠 것(평점 판정보다 앞에서 처리)은 "트롤링"이라는 말에 맞춘 Claude의 해석이다. 진우가 따로 확인했다는 기록은 없다.

---

## 발표·포폴에서 쓸 만한 포인트

1. **"애니 하나" 대신 물리 래그돌 + 포즈 스냅샷 복귀**: 상황마다 다르게 넘어지고, 일어날 때는 `FAnimNode_PoseSnapshot`으로 마지막 축 늘어진 포즈에서 0.5초 동안 애님 그래프로 블렌드한다. 애님 블루프린트 없이 C++ 애님 그래프 안에서 한다.
2. **엔진 도구의 한계를 C++로 우회**: 미터 단위 리그에서 엔진 물리 에셋 생성이 바디 2개만 만들었다. 엔진 소스에서 `MinBoneSize` 20을 찾아, 에디터 전용 C++ 함수로 파라미터를 열고 Python 스크립트로 자동화·검증했다(2 → 18바디).
3. **멀티 래그돌의 "주인 기준" 구조**: 래그돌을 복제하지 않고 각 머신이 연출로 돌리되, 진실은 캡슐이다. 주인이 캡슐을 몸에 붙여 옮긴다(Flying + MaxFlySpeed 0, 서버는 0.3초 뒤 주인 위치 수용). 다른 화면은 임계 감쇠 스프링으로 수렴한다. 끝은 주인이 판단하고, 서버가 강제 종료로 보장한다.
4. **"말로 설명하기 어려운" 버그를 측정으로 분해**: 진우의 "이상한 축 하나를 기준으로 막 도는 느낌"을 방향 반전 횟수와 최대 회전 속도로 바꿔 쟀다. 주인 화면과 다른 화면을 비교해 원인 둘(둥근 몸의 구르기 / 감쇠 없는 동기화)을 분리했다. 회전 471 → 219°/s, 끝 위치 차이 36~72 → 22cm.
5. **물리 타이밍 함정**: `OnHit` 시점의 속도는 이미 충돌로 꺾인 뒤다. 던질 때 의도한 방향을 저장해 쓰자 날림 거리가 158 → 383~431cm로 늘고, 방향 일치도가 0.96~1.00이 됐다.
6. **수치는 오가며 수렴한다**: 회전 감쇠 2 → 8 → 3, 날림 450 → 350 → 600, 중력 1.8 → 1.35. 매번 이유와 측정값을 남겨서 다음에 되돌아가지 않게 했다(TECH_NOTES 13절의 교훈과 같음).

---

## 관련 파일

- 코드
  - `Source/WeirdPackage/Player/WeirdPackageCharacter.h/.cpp`: `PlayRagdoll`, `MulticastPlayRagdoll`, `StartCourierRagdoll`, `UpdateRagdoll`, `AcceptOwnerRagdollPosition`, `ServerRequestEndRagdoll`, `MulticastEndRagdoll`, `ForceEndRagdoll`, `RestoreMovementAfterRagdoll`, `EndCourierRagdoll`, `HandlePlayerDowned`, `Landed`, `PlayCourierAction`(Stumble → 래그돌), `ReleaseThrow`(`MarkThrownBy`). 수치는 `Animation|Ragdoll` 카테고리.
  - `Source/WeirdPackage/Player/CourierAnimInstance.h/.cpp`: `RecoverSnapshot`, `RecoverBlend`, `StartRagdollRecovery`.
  - `Source/WeirdPackage/Player/CourierEditorTools.h/.cpp`: `CreateRagdollPhysicsAsset`(에디터 전용).
  - `Source/WeirdPackage/WeirdPackage.Build.cs`: 에디터 빌드에서만 `UnrealEd`, `PhysicsUtilities`.
  - `Source/WeirdPackage/Gameplay/DeliveryPackage.h/.cpp`: `MarkThrownBy`, `ThrownDirection`, `ThrownHit*`, `OnHit` 피격 처리.
  - `Source/WeirdPackage/Gameplay/Vehicles/DeliveryTruck.cpp`: `ApplyUnsafeExit`(`SafeExitSpeed` 300, 발사 속도 = 트럭 속도×0.8 + 옆 200 + 위 180).
  - `Source/WeirdPackage/Gameplay/Villa/VillaCorridorHazards.h/.cpp`: 미끄러짐(`SlipSpeedByLevel`, `SlipStunByLevel` 1.0/1.4/1.8), 추락(`VillaFallArrivalHeight`, `VillaFallRagdollSpeed`).
  - `Source/WeirdPackage/Core/WeirdPackageAutoTest.cpp`: `srv_ragdoll_early/late`, `throw_hit`(`capsule_followed`, `along_throw`, `body_to_capsule_at_end`), `throw_hit_motion`, `cli_own_ragdoll_motion`, `cli_exit_ragdoll`.
- 에셋: `Content/Character/CourierA1/V03/PA_Courier_A1`(18바디), `V03/AN_A1_Stumble`(대체용 클립).
- 스크립트: `Content/Python/configure_courier_physics_asset.py`, `Content/Python/configure_courier_anim_set.py`(Stumble 클립), `E:\unreal\.wp-claude\scratch\audit_courier_phys.py`(Python 물리 에셋 API 조사용).
- 자동 테스트 실행: `Scripts/run_autotest.ps1 -CarrySize S|M|L`, 로그 `Saved/Logs/AutoTest_Server.log`, `AutoTest_Client.log`.
- 문서: `Docs/Claude/WORKLOG.md`(CourierA1 2·3·4·5·8·9·11·15차), `Docs/Claude/TECH_NOTES.md` 9절, `Docs/Claude/HANDOFF.md` 6절.

---

## 남은 문제

1. **15차 결과는 PIE 미확인**: 날림 600/220, 회전 감쇠 3, 앞구르기 회전. 진우의 확인이 필요하다.
2. **회전 감쇠 3이 "빙빙 돈다"를 다시 부를 수 있다**: 15차 측정에서 다른 화면 방향 반전 1~2회, 회전 최대 412~560°/s. 11차 수정 전(471°/s)과 비슷한 수준이다. 이번에는 앞구르기를 일부러 준 것이라 성격은 다르지만, 진우가 같은 불만을 다시 말할 가능성이 있다.
3. **다른 화면 사본과 캡슐의 끝 위치 차이**: 15차에 42~59cm(11차 후 22cm에서 날림을 키우며 다시 늘어남). 일어날 때 0.5초 블렌드로 메우지만, 다른 플레이어 눈에는 몸이 미끄러져 보일 수 있다.
4. **래그돌 중 다른 경로의 순간이동**(포털 등): 클라이언트 위치가 우선이라 순간이동이 사라질 수 있다. 래그돌 재시작(200cm)은 `MulticastPlayRagdoll`로 오는 경우만 다룬다.
5. **물리 에셋 관절 제한은 자동 생성 그대로**(`ACM_Limited` 기본값)다. 팔다리가 이상하게 꺾이는지는 아직 아무도 따로 점검하지 않았다.
6. **회전 측정은 골반 하나 기준**이다. 진우가 본 "이상한 축"이 팔다리 관절 쪽 현상이었다면 이 지표로는 안 잡힌다.
7. 커밋: 이 작업 전체가 미커밋이다(HANDOFF 기준).

## 확인 못 한 것

- 1단계 물리 에셋 실패의 원인 설명("미터 단위 리그라 MinBoneSize 20에 걸림")은 엔진 기본값과 결과(바디 2개)로 추론한 것이다. 뼈 길이 값을 직접 출력한 기록은 찾지 못했다. 0.05에서 18바디가 나온 것은 이 추론과 맞는다.
- 4차 골반-캡슐 거리: 대화 기록의 테스트에서는 11~13cm였다. WORKLOG에는 8~21cm로 적혀 있다. 여러 실행의 범위로 보인다.
- 8차 이전에 피격 래그돌에서 캡슐이 얼마나 따라갔는지 측정한 수치는 없다. 측정은 수정과 같이 들어갔고, "맞은 자리에서 일어남"은 진우의 관찰이다.
- 15차 이전의 피격 날림 거리 "158cm"는 WORKLOG 기록이다. 대화 기록에서 같은 수치의 원본 줄은 찾지 못했다(11차 수정 후 실행은 137cm).
- 진우가 3~11차 결과를 PIE로 어디까지 봤는지는 다음 피드백 내용으로만 추정했다. 예를 들어 5차 피격 기능은 8차 피드백에서 처음 언급된다.
- 래그돌 영상이나 사진 자료는 없다. HANDOFF와 TECH_NOTES에 "찍어 두면 좋은 것"으로만 적혀 있다.
