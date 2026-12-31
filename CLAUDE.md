# WeirdPackage: Claude 작업 가이드

이 파일은 Claude Code가 세션을 시작할 때마다 읽는 프로젝트 안내서다.
**진행 중인 작업과 남은 이슈는 `Docs/Claude/WORKLOG.md`에 있다. 작업 시작 전에 반드시 읽고, 작업이 끝나면 갱신할 것.**
**2026-11-22 계정 이전: 이전 계정 Claude가 알던 내용(일하는 방식, 기억, 현재 상태, 열린 문제)은 `Docs/Claude/HANDOFF.md`에 있다. 처음 시작할 때 먼저 읽을 것.**
**개발 일지 (2026-11-23 진우 요청): 작업마다 사진과 중요한 대화를 `Docs/DevLog/`에 보기 좋게 정리해 저장한다. 사진이 없으면 찍어서, 움직임이 중요하면 동영상까지 남긴다. 규칙과 양식은 `Docs/DevLog/README.md`.**

## 사용자

- 진우 (GitHub `kjw1469641`). 한국어로 대화한다. 답변은 간결하게.
- **C 드라이브에는 아무것도 설치하거나 파일을 만들지 않는다.** 모든 작업과 도구는 E 드라이브에 둔다.
  (엔진/UBT가 원래 쓰는 AppData 캐시는 기존 동작이므로 건드리지 않는다.)
- 게임 디자인 방향(트럭을 배달 루프에 연결할지 등)은 사용자가 정한다. 큰 설계 변경은 먼저 물어본다.
- 같은 프로젝트를 **Codex도 작업한다.** 시작할 때 `git status`로 내가 모르는 변경이 있는지 확인하고, 같은 파일을 동시에 고치지 않도록 주의한다.

## 프로젝트 개요

- 언리얼 **5.7.4**, C++ 모듈 `WeirdPackage` 하나. 엔진 위치는 `E:\epic games\UE_5.7`.
- 장르: **멀티플레이 협동 1인칭 "이상한 택배" 배달 게임.** 서버 권한 구조이고 리플리케이션을 전제로 짠다.
- 플러그인: ChaosVehicles, ModelViewViewModel(MVVM), Niagara, PythonScriptPlugin, ModelingToolsEditorMode.

### 게임 루프

1. **창고** (`/Game/Maps/DeliveryTestMap`): `UDeliveryRoundDefinition`(`DA_Round_Test`)이 필수/선택 주문, 랜덤 수령인, 랜덤 호수를 만든다. 플레이어가 택배를 들어 트럭(`BP_DeliveryTruck`) 짐칸 선반 슬롯에 꽂고 `DeliveryDispatchTerminal`로 출발한다. 출발 판정은 트럭 슬롯 기준이다 (`TruckCargoZone`은 2026-11-04에 제거).
2. GameMode가 트럭 슬롯의 택배를 `FDispatchPackageSnapshot`(슬롯 번호 포함)으로 GameInstance에 저장한 뒤 **서버 트래블**한다.
3. **빌라** (`/Game/Maps/L_Villa`): `VillaLayoutGenerator`가 시드 기반으로 모듈(`Content/Villa/Modules`, 18종)을 이어 붙인다. 트럭이 `DeliveryTruckArrivalAnchor` 위치에 생성되고(맵에 트럭이 있으면 그걸 옮김) 택배는 원래 슬롯에 꽂힌 채 복원된다. 앞으로 배송 맵은 빌라 1 + 주택 여러 채를 시드로 생성하는 동네가 될 예정이다.
4. 주소가 맞는 `DeliveryDropoffZone`에 두면 배달 완료. `DeliveryRoundEndZone`에서 라운드를 끝내고, 복귀 투표 후 창고로 돌아간다.
5. **팀 평점**: 3.0에서 시작해 1.0 이하면 실패. 라운드 중 변화는 `RoundRatingDelta`에 모았다가 종료 시 반영한다. 필수 택배 미배달은 개당 -2.

- `/Game/Maps/TestMap`: 기본 맵이자 에디터 시작 맵. 기능 테스트용이고 트럭은 여기와 창고 맵(`DeliveryTestMap`)에 배치돼 있다.

### 이상한 택배 (`EPackageHandlingRule`, `UPackageDefinition` = `Content/DA/DA_Package_*`)

| 규칙 | 동작 |
|---|---|
| Carbonated | 충격이 쌓이면 압력 경고, 임계 충격 시 폭발(물리 + 플레이어 데미지) |
| FragileGlass | 바닥에 닿은 시간 5초 경고, 누적 10초 파손 |
| VentilationSensitiveFlowers | 어둡고 밀폐된 곳(`PackageEnvironmentVolume`)에서 8초 경고, 15초 과성장 |
| VintageMirror | 반사 환경에서 가짜 상자(디코이) 생성 |
| RecipientNameToy | 수령인 이름을 들으면 깨어남 (`RecipientNameSpeaker`, `GameState::ReportSpokenRecipientName`) |

관련 시스템: `PowerCircuit`(정전 시 환경을 어둡게 만듦), `GuardDog`, `PackageLossVolume`, 손전등, 들기/던지기/라벨 확인(`WeirdPackageCharacter`), 일지와 HUD(`UI/`, MVVM `DeliveryHUDViewModel`).

### 소스 구조 (`Source/WeirdPackage/`)

- `Core/`: GameMode(라운드 흐름, 주문 생성, 트래블, 복귀 투표), GameState(평점, 진행, 매니페스트), GameInstance(맵 간 데이터), `Data/`(라운드 정의, 스냅샷)
- `Gameplay/`: 택배, 존, 볼륨, 터미널, 경비견, 회로 / `Data/`(택배 정의, 피드백 큐, 빌라 생성 정의) / `Villa/` / `Vehicles/`(트럭) / `Interaction/Interactable.h`
- `Player/`: Character, PlayerController, HealthComponent
- `UI/`: 위젯 베이스 클래스, ViewModel

### 에셋 규칙

- C++ 클래스의 블루프린트 자식은 대부분 `Content/testBP/`에 있다 (이름과 달리 실사용 BP). GameMode BP는 `Content/Game/BP_DeliveryGameMode`.
- 트럭 에셋은 `Content/Vehicles/DeliveryTruck/`. 원본은 `E:\ETC\delivery-truck\`(블렌더 빌드 스크립트 `working_source/build_delivery_truck.py`, 출력 FBX `output/SK_DeliveryTruck.fbx`).
- `Content/Vehicles/OffroadCar`, `Content/VehicleTemplate`는 템플릿이다. **트럭이 `OffroadCar_TorqueCurve`를 참조하므로 지우지 않는다** (의도된 상태).

## 작업 방법

### 빌드 (헤더를 바꿨으면 에디터를 끄고)

```
"E:\epic games\UE_5.7\Engine\Build\BatchFiles\Build.bat" WeirdPackageEditor Win64 Development -Project="E:\unreal\WeirdPackage\WeirdPackage.uproject" -WaitMutex
```

### 에디터 Python 스크립트 실행 (커맨드릿)

에셋을 수정하는 스크립트는 **에디터가 꺼져 있을 때** 실행한다. 확인: `tasklist | findstr UnrealEditor`

```
"E:\epic games\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "E:\unreal\WeirdPackage\WeirdPackage.uproject" -run=pythonscript -script="E:\unreal\WeirdPackage\Content\Python\<script>.py" -unattended -nop4 -nosplash -nullrhi -NoSound -abslog="E:\unreal\WeirdPackage\Saved\Logs\<Name>.log"
```

- 결과는 로그에서 스크립트 접두어(`[TruckRoot]` 등)와 `LogPython: Error`로 확인한다.
- 스크립트 이름 규칙: `audit_*`(읽기 전용 조사), `configure_*` / `fix_*`(수정), `verify_*`(검증), `run_*_editor.py`(에디터 실행용 래퍼).
- 수정 스크립트는 수정 후 다시 읽어서 검증하고, 실패하면 저장하지 않게 만든다. `[Tag] SUCCESS`로 끝낸다.

### UE 5.7 Python 주의점 (실제로 겪은 것)

- `unreal.SkeletalBodySetup` 타입이 없다. `unreal.ObjectIterator(unreal.BodySetup)`으로 찾고 `get_outer()`로 피직스 에셋을 필터링한다.
- `unreal.Rotator`의 위치 인자 순서는 (roll, pitch, yaw)다. **항상 키워드 인자로 쓴다.**
- `SubobjectDataBlueprintFunctionLibrary.get_object`는 deprecated이지만 동작은 한다.
- BP 기본값은 `unreal.get_default_object(load_blueprint_class(...))`에서 컴포넌트를 찾아 수정한 뒤 `compile_blueprint`와 `save_asset`을 한다.
- `EditDefaultsOnly` 구조체 필드는 `set_editor_property`로 못 바꾼다 ("cannot be edited on instances"). 구조체를 `import_text("(Field=..., ...)")`로 통째로 채운다.
- 배열 프로퍼티에서 `arr[i]`로 꺼낸 구조체는 복사본이다. 고친 뒤 새 구조체 리스트를 만들어 배열 전체를 다시 `set_editor_property`한다 (스켈레탈 메시 머티리얼 슬롯에서 겪음).
- FBX 임포트는 `-nullrhi` 커맨드릿에서 크래시한다(Slate). `UnrealEditor.exe ... -ExecutePythonScript=<run_*_editor.py> -unattended -RenderOffscreen`으로 돌리고 스크립트 끝에서 `quit_editor()`.
- `load_asset`으로 맵(UWorld)을 잡아 둔 채 `load_level`을 하면 "World Memory Leaks"로 에디터가 죽는다. 레벨을 먼저 열고 `get_editor_world()`를 쓴다.
- Interchange FBX 임포트는 `auto_generate_collision=False`면 `UBX_`/`UCX_` 커스텀 충돌도 버린다. True로 둬야 들어온다.

### Git

- 원격: `https://github.com/kjw1469641/WeirdPackage` (private), 브랜치는 `main`. 실험적인 큰 작업은 `feature/<이름>`.
- git: `E:\PortableGit\cmd\git.exe` (PATH에 없을 수 있음).
- 푸시 토큰은 `E:\unreal\.wp-git\token.txt`에 있다. **절대 출력하거나 커밋하지 않는다.** 푸시할 때만 URL에 넣는다:
  `git -c credential.helper= push "https://x-access-token:<TOKEN>@github.com/kjw1469641/WeirdPackage.git" main`
- 사용자가 "올려줘"라고 하면: 변경 내용을 보고 한국어 커밋 메시지(요약 한 줄 + 항목)를 써서 커밋하고 푸시한다.
- **커밋은 진우 이름으로만 남긴다** (2026-12-31 진우). `Co-Authored-By: Claude` 줄을 넣지 않는다. 이메일은 계정 번호가 붙은 `147119421+kjw1469641@users.noreply.github.com`(저장소 설정에 있음).
- **에셋을 크게 바꾸는 스크립트를 돌리기 전에는 먼저 커밋한다.** 되돌릴 수 있게.
- `.gitignore`는 Binaries, Intermediate, Saved, DerivedDataCache, IDE 파일을 제외한다.
- `E:\unreal\.wp-git\push.bat`, `run_unreal.bat`은 Cowork 시절 수동 실행용이다. Code 세션에서는 직접 명령을 쓴다.

### 코드 스타일

- 기존 스타일을 따른다: 영어 주석은 `/** */`, UI 문자열은 한국어 `NSLOCTEXT`.
- 게임플레이 상태 변경은 서버(`HasAuthority()`)에서만 하고, 연출은 OnRep / Multicast / `BP_On...` 이벤트로 분리한다.
- 수치는 `UPROPERTY(EditDefaultsOnly)`나 DataAsset으로 노출해서 BP에서 조정할 수 있게 한다.
- 디버그 화면 출력 플래그(`bShowImpactDebug`, `bShowRuleStateDebug`, `bShowRatingDebug`)는 2026-11-26부터 기본값이 false다(송장 HUD와 겹쳐서). 필요하면 BP나 인스턴스에서 켠다.
