# 계정 이전 인수인계 (2026-11-22 작성)

진우가 다른 Claude 계정(같은 팀 시트)으로 옮기면서, 이전 계정의 Claude가 알던 내용을 **빠짐없이** 넘기려고 만든 문서다.
새 계정의 Claude는 이 문서 → `CLAUDE.md` → `Docs/Claude/WORKLOG.md` 순서로 읽고, 아래 규칙대로 똑같이 일하면 된다.

이전 계정 작업은 2026-11-03부터 2026-11-22까지 **한 세션**(`44be6731-05e6-420a-8fea-5350fecd35a0`)에서 이어졌다.
그 대화 원본 전체를 `E:\unreal\.wp-claude\handoff\transcript\`에 복사해 두었다(아래 "원본 자료").

---

## 0. 새 계정에서 처음 할 일

1. 이 문서, `CLAUDE.md`, `Docs/Claude/WORKLOG.md`(특히 맨 위 "캐릭터 CourierA1" 절의 13~15차)를 읽는다.
2. 기억(auto memory) 확인: `%USERPROFILE%\.claude\projects\E--unreal-WeirdPackage\memory\`에 `MEMORY.md`와 6개 파일이 있는지 본다.
   - 같은 PC·같은 Windows 사용자면 계정과 상관없이 이미 그 자리에 있을 가능성이 크다(기억은 계정이 아니라 PC의 `~/.claude`에 저장됨).
   - 없으면 `E:\unreal\.wp-claude\handoff\memory\*`를 그 폴더로 복사한다(앱이 관리하는 데이터라 C 드라이브 예외).
   - 내용은 이 문서 9절에 원문 그대로도 있다.
3. `git status`로 미커밋 변경을 확인한다(4절). 이전 계정이 남긴 변경은 **전부 커밋 안 된 상태**다. 진우가 "올려줘" 하기 전까지 커밋하지 않는다.
4. 진우에게 할 첫 보고는 짧게: 인수인계를 읽었고, 지금 상태(15차 끝, 빌드·자동 테스트 통과, PIE 미확인, 커밋 안 함)와 열린 문제(6절)를 안다고.

---

## 1. 진우와 일하는 방식 (가장 중요)

`CLAUDE.md`의 규칙과 기억 파일 6개, 그리고 대화에서 굳어진 습관을 합친 것이다. 기억 파일 원문은 9절.

### 말투·표시
- **한국어만.** 채팅 답변뿐 아니라 사용자에게 보이는 모든 곳: 계획 목록(`update_plan` 항목), 마무리 상자(`wrap_up` recap·질문·버튼), 질문 창(AskUserQuestion) 질문·선택지까지 전부 한국어. 영어로 냈다가 두 번 지적받았다("영어로 말하지 말라고. 한글로 말해.").
- 코드, 식별자, 로그 문자열은 원래대로 둬도 된다.
- 답변은 간결하게. 결과는 표·짧은 목록으로, 숫자(측정값)와 함께.
- "됐다"고 말하기 전에 실제로 확인한다. 확인 못 한 것(PIE 미확인, 빌드 전 등)은 그렇다고 분명히 쓴다.

### 판단
- **"참고해"는 가져다 넣으라는 뜻이 아니다.** 참고 대상을 보고 우리 것을 설계한다. 2026-11-19에 Epic 마네킹 모캡을 그대로 리타깃해 넣었다가 전부 반려됐다.
- 피드백 뜻이 애매하면 **고치기 전에 묻는다**. 예: "상자가 왜 떠 있냐"를 "상자 높이를 제한하라"로 잘못 읽어 반려된 적이 있다.
- 큰 시각 변경(걸음새, 1인칭 팔 등)은 미리보기를 먼저 보여 주고 승인받는다.
- 게임 디자인 방향(큰 설계 변경)은 진우가 정한다. 먼저 묻는다.
- 진우가 "되돌려"라고 하면 내가 바꾼 것 중 그 증상을 만든 부분을 찾아 정확히 되돌리고, 왜 그랬는지 설명한다("저건 왜 건든거야" 같은 지적이 나온다).

### 빌드
- **기본: Claude는 빌드하지 않는다.** 코드를 고친 뒤 "헤더가 바뀌어서 에디터 끄고 빌드해야 한다"고 말하고 진우가 빌드한다. 진우가 "빌드했어, 확인해"라고 하면 테스트를 돌린다.
- **예외: 진우가 "네가 빌드해", "빌드 직접하고 찍어줘"처럼 명시하면 그 요청에 한해 빌드한다.** 에디터가 꺼져 있는지(`tasklist | findstr UnrealEditor`) 먼저 본다. 빌드는 10분을 넘길 수 있어 백그라운드로 돌린다.
- 자동 모드 권한 검사가 빌드를 막을 때가 있다. 막히면 우회하지 말고 진우에게 직접 빌드할지, 시킬지 묻는다.

### Git
- **커밋·푸시는 진우가 "올려줘"라고 할 때만.** CLAUDE.md의 "에셋 스크립트 전에 먼저 커밋"보다 이 규칙이 우선이다(진우 지시). 위험한 에셋 스크립트 전에는 백업을 할지 진우에게 묻는다.
- 올릴 때는 `git add -A` 대신 **바뀐 파일만** 골라 스테이징한다(Codex도 같은 저장소에서 작업).
- 커밋 메시지: 한국어 요약 한 줄 + 항목. 메시지 초안은 `E:\unreal\.wp-claude\scratch\`에 둔다.
- 푸시 토큰 `E:\unreal\.wp-git\token.txt`는 **절대 출력·커밋하지 않는다.** 푸시할 때만 URL에 넣는다(CLAUDE.md 참고).
- git 실행 파일: `E:\PortableGit\cmd\git.exe`(Git Bash에서는 `/e/PortableGit/cmd/git.exe`).

### 개발 일지 (2026-11-23 추가)
- 작업마다 사진과 중요한 대화를 `Docs/DevLog/`에 보기 좋게 정리해 저장한다. 사진이 없으면 찍어서, 움직임이 중요하면 동영상까지 남긴다(진우: "사진이 없다면 찍어서라도 저장을 하라고 하는거지. 필요하다면 동영상까지도"). 규칙·양식은 `Docs/DevLog/README.md`. 바꾸기 전 사진을 먼저 찍어 둘 것. ffmpeg는 아직 없으니 처음 필요할 때 진우에게 묻고 E 드라이브에 받는다.

### 파일 위치
- **C 드라이브에 아무것도 만들지 않는다.** 임시 스크립트·로그·사진·커밋 메시지는 전부 `E:\unreal\.wp-claude\scratch\`. 세션 scratchpad(C:\Users\...\Temp\claude)나 Git Bash `/tmp`(C로 연결됨)도 쓰지 않는다(2026-11-12에 지적받고 전부 E로 옮김).
- 앱이 관리하는 데이터(`~/.claude`의 대화 기록·기억, 앱 캐시)는 건드리지 않는다. 엔진/UBT의 AppData 캐시도 기존 동작이라 그대로 둔다.
- 사용자에게 보여 줄 사진은 프로젝트 안 `Saved/CarryShots/`에 복사해서 보낸다(앱 파일 창은 프로젝트 폴더 안만 열림).

### Codex
- 같은 프로젝트를 Codex도 고친다. 시작할 때 `git status`로 내가 모르는 변경이 있는지 보고, 같은 파일을 동시에 고치지 않게 조심한다.
- 미커밋 변경 중 `DeliveryTruck.cpp`, `VillaCorridorHazards.*`, `WeirdPackage.Build.cs`, `.gitignore`의 큰 diff는 이전 계정 Claude가 이번 세션 후반에 직접 고친 게 아니다(줄바꿈이나 이전 작업, 또는 Codex일 수 있음). 손대기 전에 확인.

---

## 2. 환경·도구

| 항목 | 위치 |
|---|---|
| 프로젝트 | `E:\unreal\WeirdPackage` (UE 5.7.4, C++ 모듈 `WeirdPackage`) |
| 엔진 | `E:\epic games\UE_5.7` |
| 빌드 | `"E:\epic games\UE_5.7\Engine\Build\BatchFiles\Build.bat" WeirdPackageEditor Win64 Development -Project="E:\unreal\WeirdPackage\WeirdPackage.uproject" -WaitMutex` (헤더 바꾸면 에디터 끄고) |
| Python 커맨드릿 | CLAUDE.md "에디터 Python 스크립트 실행" 참고. 에셋 수정 스크립트는 에디터가 꺼져 있을 때 |
| Blender | `D:\Blender\blender.exe` (트럭 빌드 스크립트 `E:\ETC\delivery-truck\working_source\build_delivery_truck.py`, 몸 단면 `Content/Python/blender_courier_body_profile.py`) |
| git | `E:\PortableGit\cmd\git.exe`, 원격 `https://github.com/kjw1469641/WeirdPackage`(private), 브랜치 `main` |
| 임시 작업 | `E:\unreal\.wp-claude\scratch\` (편집 스크립트, 로그 사본 `S/M/L_cli.log`·`_srv.log`, 몸 단면 `body_profile.json`, 사진 `fpshots\`) |
| AssetRipper | `E:\unreal\.wp-claude\tools\AssetRipper` (Big Walk 추출에 썼음. 추출물은 확인 뒤 지웠다) |
| Claude 앱 데이터 이동 스크립트 | `E:\unreal\.wp-claude\move_claude_data.ps1` 등(Cowork 시절 C→E 정션 이동용). `moved\`에 옮긴 데이터가 있다. 지금 작업과는 무관 |
| 사진 결과 | `E:\unreal\WeirdPackage\Saved\CarryShots\` (Saved는 gitignore) |

### Windows PowerShell 5.1 주의
- `&&` 없음 → `A; if ($?) { B }`. 네이티브 exe에 `2>&1` 쓰지 말 것.
- 파일 읽기·검색은 전용 도구(Read/Grep)를 쓰고, 여러 줄 편집은 Python으로 "정확히 1회 일치하면 교체" 방식이 안전했다(`assert s.count(a)==1`). 파일은 LF 줄바꿈이니 `newline=''`로 쓴다.

---

## 3. 자동 테스트와 사진 (이 세션의 핵심 검증 도구)

`Scripts/run_autotest.ps1` = 리슨 서버 1 + 클라이언트 1을 띄워 창고 → 동네 배송 → 복귀까지 자동으로 돈다. 명령줄 `-WPAutoTest`가 있을 때만 `UWeirdPackageAutoTestSubsystem`이 켜진다.

```powershell
& "E:\unreal\WeirdPackage\Scripts\run_autotest.ps1" -CarrySize S -RenderClient -RenderServer
```

- `-CarrySize S|M|L`: 들기 테스트 상자 크기(기본 L).
- `-RenderClient`: 클라이언트를 오프스크린 렌더 → 1인칭 사진 `fp_carry_{down35,level,up25}_{S|M|L}.png`, `fp_ready_*`.
- `-RenderServer`: 호스트도 렌더 → 호스트 카메라로 클라이언트를 찍은 3인칭 사진 `tp_carry_*`, 대기 자세 `tp_idle_*`.
- 사진: `E:/unreal/.wp-claude/scratch/fpshots/`. 크기별 6장을 System.Drawing으로 한 장(`sheet_S/M/L.png`, 윗줄 1인칭·아랫줄 3인칭, 왼쪽부터 아래35°/정면/위25°)으로 묶어 보고, `Saved/CarryShots/`에 복사해서 진우에게 보냈다.
- 로그: `Saved/Logs/AutoTest_Server.log`, `AutoTest_Client.log`. 실행마다 지워지니 `scratch\S_cli.log`처럼 복사해 둔다. `[WPAutoTest]` 줄 중 `RESULT`, `FAIL`, `DEBUG_UP`, `Critical error`를 본다.
- 한 번 실행에 3~5분. 세 크기를 연달아 돌리면 10분을 넘으니 백그라운드로 실행한다.
- 빌드 직후 첫 실행은 엔진 캐시 준비로 테스트가 시작조차 안 될 수 있다(로그에 `WPAutoTest` 줄이 2개뿐). 다시 돌리면 된다.

주요 지표:
| 지표 | 뜻 |
|---|---|
| `fp_hand_in_box_down35` | 1인칭 손이 상자 안에 들어간 깊이(cm), 0이 정상 |
| `fp_arms_carry(_down35)` | `hand_to_grip`(손과 그립 거리, 손 두께 오프셋 약 5.8 포함), `shoulder_R_cam`(카메라 기준 어깨), `shoulder_on_screen`(1이면 잘린 어깨가 화면에 보임) |
| `DEBUG_UP` | 위 60°에서 원래 목표(raw)·실제 상자(reached) 위치. 메시 기준 좌표 |
| `fp_hand_shake_walking` | 걸을 때 손 흔들림(cm/프레임). 측정은 걷기 시작 1.5~3.5초(위 보기 후 상자 하강 제외) |
| `wall` | 트럭에 대고 걷기: 관통 프레임, 상자 유지, `box_from_pawn`(끝날 때 상자 중심과 몸 중심 거리) |
| `throw_hit` | 호스트가 던진 상자에 클라이언트가 맞음: 날아간 거리 `capsule_followed`, 던진 방향 일치 `along_throw`(1=정확히) |
| `throw_back` | 참가자가 던진 상자에 방장이 맞음: `host_ragdolled=1`이어야 한다 |
| `cli_exit_ragdoll` | 약 400cm/s로 굴러가는 트럭에서 내렸을 때 이동 거리·최대 회전 |
| `tp_carry_shots` | 3인칭 사진 몇 장 찍었는지(3/3) |
| `after_delivery delivered=` | 배송 성공 수 |

---

## 4. 지금 상태 (2026-11-22)

- 마지막 커밋: `16957da` (2026-11-18, "2인 멀티 자동 테스트 추가, 테스트로 찾은 버그 수정"). 그 뒤 작업은 **전부 미커밋**.
- 미커밋 변경(수정): `.gitignore`, `Content/Character/BP_DeliveryCharacter.uasset`, `Docs/Claude/WORKLOG.md`, `Scripts/run_autotest.ps1`, `Core/WeirdPackageAutoTest.cpp/.h`, `Gameplay/DeliveryPackage.cpp/.h`, `Gameplay/Vehicles/DeliveryTruck.cpp`, `Gameplay/Villa/VillaCorridorHazards.cpp/.h`, `Player/WeirdPackageCharacter.cpp/.h`, `WeirdPackage.Build.cs`.
- 미추적(새 파일): `Content/Character/CourierA1/`(새 캐릭터 메시·애니·머티리얼), `Player/CourierAnimInstance.cpp/.h`, `Player/CourierEditorTools.cpp/.h`, `Content/Python/`의 courier·fp 관련 스크립트 다수, `Docs/Claude/images/`, `Docs/Claude/HANDOFF.md`(이 문서). `Content/Python/__pycache__/`는 올리지 말 것.
- 마지막 빌드: 성공(2026-11-22, 15차 코드). 마지막 자동 테스트: 소·중·대 모두 통과, 배송 2/2.
- PIE(에디터 플레이)로 진우가 확인한 건 없다(진우가 직접 플레이하며 사진을 보내 피드백하는 식).

---

## 5. 이번 세션 후반의 흐름 (WORKLOG 13~15차를 대화 맥락과 함께)

WORKLOG에 차수별 기록이 있다. 여기에는 거기 없는 "왜"와 진우의 반응을 보탠다.

### 13차 (11-20): 1인칭 상자 잡기
- 진우: 1인칭에서 손이 상자 안으로 들어가 보인다 → (뷰모델 시도 후) "???? 이게 맞아? … 저게 잡고 있는거야? 다시 해".
- 엔진 1인칭 렌더(`FirstPersonArmsDepthScale` 0.2/0.5)는 버리고 1(끔)로 두었다. BP 값은 `Content/Python/configure_fp_arms_depth.py`(VALUE=1.0)로 설정.
- 1인칭 전용 그립 `GetTopSideGripWorldTransforms`: 옆면에서 윗면 `FirstPersonGripTopInset`(12, 처음 5였는데 손가락이 윗면에 걸쳐 12로) 아래, 앞면 10cm 뒤, 카메라보다 25cm 아래.
- 진우: "위를 보는데 상자가 안 올라간다, 저건 왜 건든거야, 되돌려" → `KeepHoldPointInReach`의 기준점이 머리 위에서도 캡슐 간격 이상이던 것을 되돌림.
- 소형이 위를 볼 때 아래 그립으로 바꾸는 처리(`CarryOverheadLowGripAbove`)를 넣었다가 14차에 없앴다.
- 테스트 수정: 걷기 흔들림 측정 구간 1.5~3.5초, 상자 놓친 뒤 null 크래시 수정.

### 14차 (11-21): 사진 18장 + 몸 충돌
- 진우가 "소형·중형·대형 × 아래/정면/위 × 1인칭/3인칭, 18장" 찍어 달라고 해서 `-RenderServer`와 3인칭 촬영(`TickThirdPersonCarryShots`, `PlaceShotCamera`)을 만들었다.
- 진우 피드백: 1인칭 중·대형에서 팔이 상자 안으로 들어감, 소형은 각도마다 잡는 위치가 다름(같게), 정면과 위를 볼 때 팔이 같음, 중·대형 정면에서 팔이 이상함.
- 원인: 상자가 자기 캡슐(반경 34)과 안 부딪히게 상자 중심을 65cm 이상 떼어 둬서, 팔(62cm)이 늘 끝까지 뻗어 있었다.
- 질문(들고 있는 사람 몸 충돌만 끌지) 창이 세션 중단으로 끊겼다. 진우가 "마저 해줘"라고 해서 **추천안(그 사람 캡슐만 충돌 끔)으로 진행**했다.
  - `UpdateHeldPackageBodyIgnore`: 모든 축이 자유인 물리 제약(`UPhysicsConstraintComponent`)의 충돌 끄기 + 서로 스윕 무시. 다른 플레이어·벽과는 그대로 부딪힌다.
  - `KeepHoldPointClearOfBody`: 캡슐 원통 대신 몸 앞면 높이별 표 `BodyFrontProfile`(`body_profile.json`에서, 모자 챙 34cm는 제외)로 거리를 잡는다. 배 40cm, 가슴 22~26cm.
  - 그립은 각도와 상관없이 같다. 중·대형 낮은 그립 `LowGripHeight` 9→28, `LowGripMaxHeightFraction` 0.3→0.35.
- 결과: 서버 렌더 중 걷다가 상자를 놓치던 문제가 사라졌다(자기 캡슐 충돌이 원인이었던 것으로 보임).

### 15차 (11-22): 1인칭 어깨 고정, 레그돌, 대기 팔
- 진우: "1인칭 어깨 사이 범위 더 넓히고 시작 위치 고정해라. 각도에 따라 어깨 사이가 좁아졌다 넓어졌다 한다. 어깨는 카메라에 달려 있으니 늘 같은 곳. Big Walk도 그런데 뜯어 봐 놓고 왜 다르지?"
  - 원인: 13차의 어깨 당김(`UpdateFirstPersonCarryPull`, 각도마다 어깨를 앞·아래로 옮김)과 14차의 상자 폭에 따른 어깨 벌림. 둘 다 없애고 `FirstPersonShoulderSpread` 25(메시 cm, 항상)로 고정. 어깨는 카메라 기준 (3, ±39.9, -12).
- 진우: "상자에 맞으면 던진 방향으로 날아가야 하는데 거의 안 날아가고 방향도 다르다. 달리는 트럭에서 내리면 안 구른다."
  - 맞은 방향: 튕긴 뒤 상자 속도 → 던진 방향(`MarkThrownBy(Thrower, Direction)`, `ThrownDirection`). 날림 350/150 → 600/220.
  - 구르기: `RagdollAngularDamping` 8 → 3. 11차에 "빙빙 돈다"고 해서 2→8로 올렸던 값이라 중간값이다. 땅으로 250cm/s 넘게 날리면 앞구르기 회전(`RagdollTumblePerSpeed` 0.008).
- 진우: "팔 각도 바꾸면서 idle이 이상해졌다. 어깨 쪽 각도 살짝만 내리자. 진짜 살짝만." → `IdleArmLower` 6°(서 있고 빈손, 3인칭만, 위팔 컴포넌트 공간 가산 회전).
- 결과(빌드는 진우 지시로 Claude가 함): 맞으면 3.8~4.3m를 던진 방향(0.96~1.00)으로 날아감, 트럭 하차 3.2~3.6m 구름. 사진 `Saved/CarryShots/`.

---

## 6. 열린 문제 / 다음 할 일

1. ~~**벽에 대고 걸으면 상자가 몸 안으로 들어온다**(14차부터).~~ → 11-23 16차에 고침(앞으로 못 걷게). 12-09 재확인. 자기 캡슐이 더 이상 상자를 막지 않아서다. 벽 테스트 끝 `box_from_pawn` 소형 18.7·48, 중형 5.7·12.2cm. 진우에게 "고칠까요?"라고 물었지만 아직 답이 없다. 아이디어: 상자가 몸 앞면 안쪽으로 밀리면 그 방향 이동 속도를 막는다(서버·클라 예측 차이에 주의).
2. **1인칭 어깨를 고정하면서 손이 그립보다 4~6cm 모자람**(아래 35°, `hand_to_grip` 10~12). 사진상으로는 괜찮아 보였지만 진우 확인 전. 어깨 넓이(25)가 마음에 드는지도 확인 전.
3. 레그돌 회전 감쇠 3이 "빙빙 돈다"는 예전 지적을 다시 부를 수 있다. 다른 화면 방향 반전 1~2회, 회전 최대 412~560°/s.
4. 대기 팔 6°가 적당한지 진우 확인 전(`tp_idle_*` 사진만 보냄).
5. 1인칭 대형 상자는 정면·위를 볼 때 화면을 거의 덮는다(이전부터, 진우가 괜찮다고 한 적 있음).
6. 3인칭 사진 카메라가 캐릭터 왼쪽 뒤에서 찍힌다(앞쪽을 의도했지만 그렇게 나옴). 원인 미확인. 진우가 불만을 말하진 않았다.
7. 걷기 흔들림이 서버 렌더 조건에서 0.64~1.93(예전 비렌더 0.66~0.71). 직접 비교는 아님.
8. 가끔 배송 1/2: 테스트가 존에 옮겨 놓은 상자가 아직 미끄러지는 중이었다(들기와 무관해 보임). 이전에도 유리 택배 파손 1회.
9. 전부 미커밋. 진우가 "올려줘"하면 바뀐 파일만 골라 올린다(`__pycache__` 제외, 토큰 제외).
10. WORKLOG 맨 위의 오래된 "빌드 대기 / PIE 미확인" 항목들(트럭↔배달 루프, 동네 생성기 등)은 그대로다. 진우가 PIE로 확인하며 정리할 것.

---

## 7. 코드 지도 (이번 작업과 관련된 부분)

- `Player/WeirdPackageCharacter.*`
  - 들기: `UpdateHeldPackageTarget` → `KeepHoldPointInReach`(손 닿는 거리로 당김, 기준점 `CarryReachPivotForward(High)`) ↔ `KeepHoldPointClearOfBody`(몸 앞면 표) 번갈아. 서버 `DriveHeldPackage`, 클라 예측 `UpdateCarryPrediction`.
  - `UpdateHeldPackageBodyIgnore`, `GetBodyFrontBetween`, `BodyFrontProfile`.
  - 1인칭 팔: `FirstPersonArms`(카메라에 붙은 별도 스켈 메시, 0.7배, `FirstPersonShoulderOffset` (2,0,-15)), `GetFirstPersonGripWorldTransforms`.
  - 레그돌: `PlayRagdoll` → `MulticastPlayRagdoll` → `StartCourierRagdoll`(구르기 회전), `UpdateRagdoll`(주인은 캡슐이 골반을 따라감, 다른 화면은 당김).
  - 던지기: `ThrowHeldPackage` → `ReleaseThrow`(`MarkThrownBy`).
- `Player/CourierAnimInstance.*`: C++로 짠 애님 그래프(프록시 노드). 들기 레이어(쇄골), `SpineAim/ChestAim/HeadAim`, `LeftIdleArm/RightIdleArm`, `Left/RightShoulderSpread`(1인칭), 양손 TwoBoneIK(`HandSurfaceOffset` 4.5, `HandPalmOffset`), 1인칭 빈손 준비 자세·흔들림. `bFirstPerson` = 이 메시가 `Character->FirstPersonArms`일 때.
- `Gameplay/DeliveryPackage.*`: `GetHandGripWorldTransforms`(소형 옆면 가운데, 중·대형 `LowGrip*`), `GetTopSideGripWorldTransforms`(1인칭), 던져 맞힘(`ThrownHit*`, OnHit).
- `Gameplay/Vehicles/DeliveryTruck.cpp`: `ApplyUnsafeExit`(안전 속도 300 넘으면 레그돌).
- `Core/WeirdPackageAutoTest.*`: 자동 테스트 전부(3절).

---

## 8. UE 5.7 / 작업 요령 (겪은 것)

CLAUDE.md의 "UE 5.7 Python 주의점"에 더해:
- 애님 그래프는 C++ 프록시 노드로 짰다. 노드를 추가하면 `Initialize`에서 링크하고 **`GetCustomNodes`에도 넣어야** 한다.
- `FAnimNode_ModifyBone`의 `BMM_Additive` + `BCS_ComponentSpace`로 뼈를 가산 회전·이동시킨다. 메시 공간은 X 앞, +Y 왼쪽, Z 위.
- 특정 두 물체만 충돌을 끄는 공개 API가 없어, 모든 축이 자유인 물리 제약의 `SetDisableCollision(true)`를 썼다.
- Python 편집 스크립트로 여러 곳을 고칠 때 하나라도 일치 실패하면 그 파일 전체가 안 써진다. 실패한 파일만 다시 하면 된다.
- Claude Code 자동 모드 권한 검사가 빌드 명령이 섞인 한 줄 명령을 통째로 막은 적이 있다(편집까지 안 됨). 편집과 빌드는 따로 실행한다.

---

## 9. 기억 파일 원문 (`memory\`)

### MEMORY.md
```
- [Git: commit only when asked](git-commit-only-when-asked.md) — no self-initiated commits; upload only changed files
- [Blender location](blender-location.md) — D:\Blender\blender.exe
- [No builds by Claude](no-builds-by-claude.md) — never run Build.bat/UBT; 진우 builds
- [Korean everywhere](korean-everywhere.md) — wrap_up box, dialogs, plan items too; never English to 진우
- [Scratch files on E](scratch-on-e-drive.md) — temp scripts in E:\unreal\.wp-claude\scratch, never C: scratchpad or /tmp
- [Ask before applying references](ask-before-applying-references.md) — '참고' = design from it, not import; ask when unsure; preview before applying
```

### git-commit-only-when-asked.md
Commit/push only when 진우 says "올려줘" (or similar). Do not make backup commits on my own, even though CLAUDE.md says to commit before asset-changing scripts — this instruction overrides that. When asked, commit only the files changed since the last upload (compare against the previous state), not `git add -A`.
**Why:** Codex also works in the same repo; unrequested commits mix in or interfere with others' work.
**How to apply:** Before risky asset scripts, tell the user and let them decide on a backup instead of committing. Stage specific files I changed.

### blender-location.md
Blender executable: `D:\Blender\blender.exe`. Use it for the delivery truck build script (`E:\ETC\delivery-truck\working_source\build_delivery_truck.py`) in background mode.

### no-builds-by-claude.md
Do not run `Build.bat WeirdPackageEditor ...` (or any UBT build) for this project. Edit the code, then tell 진우 it needs a build; they run it.
**Why:** 진우 asked explicitly on 2026-11-04 ("빌드는 너가 돌리지 말아줘. 내가 돌릴게").
Exception: when 진우 explicitly says to build it myself (e.g. 2026-11-21 "빌드 직접하고 찍어줘"), run the build for that request only (editor must be closed: `tasklist | findstr UnrealEditor`). The default stays: don't build unasked.
**How to apply:** Run asset/editor Python scripts that do not depend on new C++ before editing headers; leave scripts that need new components (e.g. configure_delivery_truck_layout.py) until after their build, and say so.

### korean-everywhere.md
진우 sees every UI surface, not only the chat reply. Everything shown to them must be in Korean: the chat message, `wrap_up` recap / ask / button labels, AskUserQuestion questions and options, and `update_plan` task items.
**Why:** 진우 said "영어로 말하지 말라고. 한글로 말해." after a wrap_up box (recap, question, buttons) came out in English, after being told once before ("한글로 해") when an AskUserQuestion dialog was in English.
**How to apply:** Before any tool call whose text the user sees, write that text in Korean. Code, identifiers, and log text can stay as they are.

### scratch-on-e-drive.md
Put all temporary files (edit scripts, `editlib.py`, commit message drafts, checksums) in `E:\unreal\.wp-claude\scratch`, not the session scratchpad under `C:\Users\...\AppData\Local\Temp\claude` and not Git Bash `/tmp` (that also maps to C:).
**Why:** 진우's rule is nothing created on C:. On 2026-11-12 they noticed my scratchpad files on C and had me move them all to E.
**How to apply:** Import `editlib` from `E:/unreal/.wp-claude/scratch`. App-managed data (~/.claude transcripts and memory, the Cowork runtime, app caches) stays where the app keeps it. It can't be moved safely, so don't touch it.

### ask-before-applying-references.md
When 진우 says to "참고" (reference) something, I study it to design our own version. I don't import or retarget it into the game as the deliverable. When the intent of feedback is unclear, I ask before changing anything, for example "why is the box floating" vs "limit the box height". Big visual changes such as gaits or first-person arms are shown as previews for approval first, and I never report them as finished without checking the result.
**Why:** 2026-11-19: I retargeted Epic mannequin mocap straight into the game after "참고해도 되니까". I also clamped how high a box can be held when the actual complaint was hands not touching the box, and called both done. 진우 rejected all of it and said to ask whenever unsure.
**How to apply:** For each feedback item, restate the problem I think it is. If I'm not sure that's what was meant, ask with AskUserQuestion before editing. Put new animations in a Preview folder and render them, then let 진우 decide whether to wire them in.

### devlog-photos-and-conversations.md (2026-11-23 추가)
For every piece of work that has 진우's feedback/decisions, a visible change, a troubleshooting fix, a measurable result, or an abandoned attempt, write a DevLog entry before wrapping up: `Docs/DevLog/YYYY-MM-DD_주제.md` with 진우's key words verbatim, what was done, problem → cause → fix, dropped attempts, before/after numbers, and before/after photos in `Docs/DevLog/images/<entry>/` (resized ≤1600px). Originals and videos go to `E:\unreal\.wp-claude\devlog_media\<entry>\` (outside git). Rules and template: `Docs/DevLog/README.md`.
**Why:** 2026-11-23 진우 had to reconstruct the whole development history for presentations/portfolio and photos were mostly missing ("사진이 없다면 찍어서라도 저장을 하라고 하는거지. 필요하다면 동영상까지도").
**How to apply:** Take "before" shots before changing visuals. If no photo exists, capture one (autotest -RenderClient/-RenderServer, editor render scripts, Blender, or copy the screenshot 진우 sent from the C: temp path). For motion make a video from frame captures with ffmpeg; ffmpeg is not installed yet — ask 진우 before downloading it to `E:\unreal\.wp-claude\tools\ffmpeg\`. Never store on C:.

---

## 10. 원본 자료

- 대화 원본 전체(2026-11-03 ~ 11-22, 약 150MB JSONL): `E:\unreal\.wp-claude\handoff\transcript\44be6731-05e6-420a-8fea-5350fecd35a0.jsonl`
  - 같은 폴더 하위 `44be6731-…\`에 도구 결과·서브에이전트 기록.
  - 진우의 정확한 말이나 예전 결정이 궁금하면 이 파일을 Grep으로 찾는다(예: `"올려줘"`, `"참고"`, 특정 파일 이름). 너무 커서 통째로 읽지 말 것.
  - 토큰 문자열이 없는 것은 확인했다(2026-11-22).
- 기억 파일 사본: `E:\unreal\.wp-claude\handoff\memory\`
- 개발 연대기(07-26 기획 ~ 11-22, 작업 묶음 34개, 시간순): `Docs/Claude/history/TIMELINE.md`
- 시스템별 개발 과정 기록(00 기획·기반 + 01~09, 확인 필요 목록): `Docs/Claude/history/README.md`
- Codex 대화 복구본(2026-07-26 ~ 11-05, 기획부터, 진우가 줌): `E:\unreal\.wp-claude\handoff\codex_history_recovery\index.html`. 11-03 이전은 "Cowork 시절"이 아니라 대부분 이 Codex 대화에 있다.
- 트러블슈팅·핵심 기술 분야별 정리: `Docs/Claude/TECH_NOTES.md`
- 발표·포트폴리오 자료집: `Docs/Claude/PORTFOLIO.md`
- 차수별 작업 기록: `Docs/Claude/WORKLOG.md`(가장 자세함), 2인 멀티 점검표 `Docs/Claude/MULTI_TEST.md`, 맵 분석 `Docs/Claude/MapAnalysis_적용후보.md`, 렌더 사진 `Docs/Claude/images/`.
