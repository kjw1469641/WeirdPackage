# 1인칭 팔 개발 기록 (2026-11-19 ~ 11-22)

> 이 문서는 대화 기록(`E:\unreal\.wp-claude\scratch\history_src\days\2026-11-19~22.txt`), `Docs/Claude/WORKLOG.md`(CourierA1 4차~15차), `HANDOFF.md` 5절, `TECH_NOTES.md` 8절, 현재 소스를 대조해서 썼다.
> 시각은 대화 기록의 UTC 기준이다(한국 시간은 +9시간). 따옴표 안은 진우가 실제로 쓴 말이고, 줄임은 "…"로 표시했다.
> 확실하지 않은 부분은 **(불확실)** 로 표시했다.

## 요약

11월 19일 진우가 "자기 팔 정도는 보여 주기는 해야지"라고 요청하면서 시작했다. 처음에는 몸 메시를 하나 더 붙이고 마스크 머티리얼로 팔만 보이게 했다(리더 포즈). 하지만 잘린 팔 안쪽이 보였다. 그래서 카메라에 붙인 뷰모델 팔로 바꾸고 자체 AnimInstance로 IK를 돌렸다. 그다음 Blender로 몸 메시를 잘라 팔 전용 메시 `SK_Courier_A1_FPArms`를 만들었다. 11월 20일에는 Big Walk를 AssetRipper로 추출해 참고했다. 이 과정에서 팔이 통째로 컬링되던 버그(`SetBoundsScale(6)`), 손 떨림 원인 세 가지, 벽에 손이 들어가는 문제(물러나기)를 고쳤다. 가장 오래 걸린 건 "손이 상자 안에 들어가 보인다"였다. 측정해 보니 실제 침투는 0cm였고, 카메라가 두 손 사이 위에서 내려다보는 기하 때문에 그렇게 보였다. 엔진 1인칭 렌더링(`FirstPersonScale` 0.2/0.5)은 진우가 "???????? 이게 맞아?"라며 반려했다. 그래서 1인칭 전용 그립(`GetTopSideGripWorldTransforms`)과 화면 밖 어깨 당김(`UpdateFirstPersonCarryPull`)을 만들었다. 11월 21일에는 상자 폭에 따라 어깨를 벌리는 처리를 넣었다. 11월 22일 진우가 "어깨 자체가 카메라에 달려 있으니까 … big walk도 이런 형식일텐데?"라고 지적했다. 그래서 당김과 가변 벌림을 모두 없애고 어깨를 카메라 기준 (3, ±39.9, −12)에 고정했다(`FirstPersonShoulderSpread` 25). 이것이 현재 상태다.

---

## 타임라인

### 0단계. 계기: "자기 팔 정도는 보여 주기는 해야지" (11-19 04:11)

- 이전 상태: 1인칭에서는 자기 캐릭터가 전혀 보이지 않았다.
- 진우(4차 피드백, 달리기 팔·래그돌 요청과 함께):
  > "그리고 마지막으로 자기 자신은 지금처럼 자기 캐릭터 못 보는건 좋은데, 대신 자기 팔 정도는 보여 주기는 해야지. 기본적인 1인칭 게임 그거 알지? 카메라에 팔만 달려있는거 그거. 자기거 클라에서만 그거 쓰게하면 되지 않을까?"

### 1단계. 몸 메시 복제 + 마스크 머티리얼 (4차, 11-19 04:13~04:58)

- **방법**:
  - 캐릭터에 `FirstPersonArms`(USkeletalMeshComponent)를 추가했다. 몸 메시와 같은 메시를 쓰고, 몸 메시에 붙인 뒤 `SetLeaderPoseComponent`로 몸 포즈를 그대로 따르게 했다. 그래서 IK와 던지기가 그대로 반영됐다.
  - `OnlyOwnerSee`, 그림자 없음. 래그돌 중에는 숨긴다.
  - 머티리얼은 `V03/FP/M_FP_<슬롯>` 6개다(`Cream_Trim`, `CUSTOM_BodyColor`, `CUSTOM_UniformColor`, `Eye_Dark`, `NicknamePlate`, `Shoe_Brown`). 원본을 복사해서 Masked로 바꾸고 팔 마스크를 넣었다. 스크립트는 `Content/Python/configure_courier_fp_arms.py`다.
  - 마스크 기준은 기준 포즈(T포즈)의 위치다. |Y| > 38이고 100 < Z < 150인 정점만 보인다.
  - `PreSkinnedPosition`은 버텍스 셰이더 전용이다. 그래서 Custom 노드에서 마스크를 계산하고 VertexInterpolator로 픽셀 단계에 넘겼다.
  - Python으로는 이 노드를 만들 수 없었다. 그래서 C++ 에디터 툴에 `UCourierEditorTools::AddFirstPersonArmMask(UMaterial*, MinSide, MinZ, MaxZ)`를 추가했다. 첫 빌드는 헤더 경로 하나 때문에 실패했다. 클래스 이름이 `UMaterialExpressionPreSkinnedPosition`인 것을 확인하고 다시 빌드했다.
  - 머티리얼이 하나라도 없으면 팔 컴포넌트를 숨긴다.
- **왜 이 방법이었나**: 당시 Claude는 "원본 모델 파일이 없어서 팔만 있는 메시를 따로 만들 수 없었어요"라고 판단했다. 나중에(7차) UE에서 FBX를 내보내 Blender로 자르는 방법을 찾았다.
- **결과**: 렌더에서는 팔과 소매만 남았다(`Docs/Claude/images/courier_fp_arms.png`). 한계도 직접 적었다. 몸에 붙어 있어서 카메라 피치를 따라가지 않는다. 그래서 서 있을 때는 팔이 옆에 내려가 잘 안 보이고, 들기·던지기·상호작용 때만 보인다. 이때 Claude는 "일반 FPS처럼 카메라에 고정된 팔이 필요하면 말씀해 주세요"라고 물었다.
- **상태**: 7차에서 폐기했다(머티리얼 에셋과 스크립트는 남아 있음).

### 2단계. 카메라에 붙은 뷰모델 팔 (5차, 11-19 05:51~06:16)

- **계기**: 진우가 스크린샷 3장을 보냈다.
  > "팔 안쪽이 저래 보이면 안되는데? 너가 말한 일반 FPS 처럼 하는 것도 나쁘지 않아보여. 고쳐주고."
- 원인: 마스크로 자른 팔은 속이 빈 껍데기라 잘린 단면 안쪽이 보였다.
- **방법**:
  - `FirstPersonArms`를 카메라에 붙였다. 어깨는 카메라 기준 `FirstPersonShoulderOffset` (−8, 0, −28)이다. 즉 뒤·아래라서 잘린 단면이 니어 평면 뒤에 숨는다.
  - 리더 포즈 대신 자체 AnimInstance를 쓴다(같은 `UCourierAnimInstance`). 자기가 1인칭 팔인지는 `GetSkelMeshComponent() == Character->FirstPersonArms`로 판단한다.
  - 1인칭 모드에서는 그립 IK를 자기 컴포넌트 공간에서 계산한다(`GetHeldPackageHandIKTargetsInSpace`). 팔 늘이기는 `FirstPersonArmStretch` 1.8이다(어깨가 화면 밖이라 늘어난 게 안 보인다는 전제).
  - 빈손이면 준비 자세다. 카메라 기준 손목 `FirstPersonReadyHand` (42, ∓22, −30), 걸을 때 흔들림 `FirstPersonBob` 1.5cm. 던지기·누르기 중에는 이 자세가 풀린다.
  - 시선에 따라 상체를 숙이는 처리는 1인칭 팔에서 끈다.
  - 로컬로 조종 중이고, 래그돌이 아니고, 숨김 상태(트럭 탑승)가 아닐 때만 틱하고 보인다.
- **결과(테스트)**: 들고 있을 때 손과 그립 거리 6.0(손바닥 오프셋 6cm이므로 딱 맞음), 빈손 손 위치는 정확히 (42, ±22, −30)이다. 화면은 직접 보지 못했다.

### 3단계. 크기·거리 조정 1차 (6차, 11-19 07:01~08:48), 반려

- **계기**: 진우는 "음 좀 1인칭 팔이랑 걷고 달리기가 아직 많이 아쉬운데.."라고 했다. 이어서 사진 4장과 함께 "일단 1인칭 팔 조정해주고."라고 했다. WORKLOG에는 "1인칭 팔이 너무 크고 가깝다"로 정리돼 있다.
- **시도**: 어깨를 (−8, 0, −28)에서 (−20, 0, −40)으로 옮기고, 빈손 손목을 (42, ∓22, −30)에서 (52, ∓24, −27)로 옮겼다. 테스트에서 빈손 손은 (46.5, ±24.6, −28)이었다. 팔 늘이기 한계 때문에 목표까지 가지 못했다.
- **결과**: 진우가 반려했다(11-19 09:11). 같은 회차의 모캡 리타깃 걷기, 상자 높이 제한과 함께였다.
  > "아까 문제에서 제대로 고쳐진게 하나가 없네? … 그리고 1인칭 게임들 봐라. 손이 저런 식으로 나와있냐? 참고해라. 참고하라고 해서 아까처럼 이상한거 처 가져와서 넣어놓고 다 했다고 말하지말고. 그리고 아까 저 사진은 달라진게 없네? 똑같어. 뭐가 문제인지를 인지하기가 쉽지 않나봐? 그럼 다시 처 물어봐라. 알겠냐?"
- 이후 Claude는 1인칭 팔 모양을 선택지로 물었다(상자 옆 잡은 손만 작게 / 들 때만 보이기 / 전용 모델). 진우는 기타 칸에 이렇게 답했다.
  > "지금 몸 메시 잘라서 1인칭 용으로 만들면 되잖아. 아예 따로 처음부터 만들 필요는 없지."

### 4단계. Blender로 자른 팔 전용 메시 (7차, 11-19 09:39~11:05)

- **방법**:
  1. UE에서 `SK_Courier_A1`를 FBX로 내보냈다. 커맨드릿(-nullrhi)에서는 크래시해서 오프스크린 에디터로 실행했다.
  2. `Content/Python/blender_courier_fp_arms.py`(D:\Blender)에서 팔 뼈(`upperarm`, `forearm`, `hand`, `thumb` 좌우) 가중치가 `ARM_WEIGHT` 0.5 이상인 정점만 남겼다. 소매도 포함된다. 정점 수는 191k에서 41,827로 줄었다. 잘린 구멍은 엣지 1,024개를 메워 막았다(속이 비어 보이지 않게).
  3. `run_courier_fp_arms_import_editor.py`로 `V03/FP/SK_Courier_A1_FPArms`를 임포트했다. 몸 스켈레톤을 그대로 쓰고, 슬롯은 2개이며 몸 머티리얼을 쓴다. 팔은 원래 T포즈 위치(높이 123.5, 폭 ±113)에 있다.
  4. `FirstPersonArms`는 이제 이 메시(`FirstPersonArmsMesh`)를 쓴다. 마스크 방식(`M_FP_*`, `AddFirstPersonArmMask`) 코드는 걷어냈다. 에셋과 함수는 남아 있다.
- **결과**: 렌더에서 잘린 끝이 막힌 것을 확인했다(`scratch/fparms_sheet.png`). 테스트에서 손은 그립에 붙었다. 하지만 Claude는 "실제 1인칭 화면에서 어떻게 보이는지는 제가 확인할 방법이 없어서 아직 못 봤어요"라고 보고했다. 이 한계가 다음 날 렌더 스크린샷 테스트를 만든 계기가 됐다.
- 같은 날 Claude는 진우 말에 따라 '참고'를 '가져다 넣기'로 받아들인 잘못을 인정했다. 이후 "모르면 먼저 묻고, 큰 변경은 미리보기 후 적용" 규칙을 기억 파일에 남겼다(`ask-before-applying-references.md`).

### 5단계. Big Walk 1차 참고 + 컬링 버그 + 렌더 스크린샷 검증 (8차, 11-20 00:57~01:56)

- **계기**(11-20 00:57):
  > "그리고 지금 1인칭 시점 팔 생김새도 아직 이상해. 1인칭 시점은 big walk 라는 게임이 있거든? 그거 참고해도 되고. E:\SteamLibrary\steamapps\common\Big Walk 필요하면 게임파일 뜯어서 그 부분만 보고 참고해봐."
- Big Walk는 Unity(IL2CPP) 게임이다. 그래서 추출 도구가 필요하다고 보고 허락을 물었고, 진우가 "AssetRipper 받아서 추출"을 골랐다(자세한 분석은 아래 Big Walk 절).
- **렌더 스크린샷 테스트를 새로 만들었다**:
  - `Scripts/run_autotest.ps1 -RenderClient`로 실행하면 클라이언트가 `-nullrhi` 대신 `-RenderOffscreen -windowed -ResX=1280 -ResY=720`으로 렌더한다.
  - 자동 테스트가 `fp_carry_level`, `fp_carry_down35`, `fp_carry_up25`, `fp_ready` 스크린샷을 `E:\unreal\.wp-claude\scratch\fpshots`에 남긴다.
  - 이것으로 처음으로 Claude가 1인칭 화면을 직접 볼 수 있게 됐다.
- **팔이 안 보이던 진짜 원인(컬링 버그)**:
  - 팔 메시 바운드는 T포즈 기준이다. 옆으로 길고 얇은 상자 모양이다.
  - 팔을 앞으로 굽히면 이 바운드가 카메라 뒤에 남아서, 메시가 통째로 컬링되는 경우가 있었다.
  - `FirstPersonArms->SetBoundsScale(6.0f)`로 고쳤다. 6차 "달라진게 없네? 똑같어"의 원인 중 하나였을 가능성이 있다(**불확실**: 당시 진우 화면에서 컬링이 실제로 일어났는지는 확인하지 않았다).
- **값 변화**(같은 회차 안에서 두 번 조정):
  - 어깨: (−20, 0, −40) → (−12, 0, −38) → (−26, 0, −34)
  - 크기: 새로 만든 `FirstPersonArmsScale` 0.75. 카메라 바로 앞이라 굵어 보였기 때문이다.
  - 빈손 손목: (40, −17, −16) → (36, ∓25, −19)
  - 들 때는 1인칭에서만 손을 상자 옆면 위로 `FirstPersonGripRaise` 12cm 올렸다(애님 인스턴스 값).
- **결과**: 빈손이면 화면 아래 양 모서리에 손이 보인다. 아래를 보며 들면 팔이 모서리에서 상자 옆면을 잡는다. 정면이나 위를 보며 들면 상자가 화면 아래쪽이라 손이 화면 밖이다.
- 진우 결정: "지금도 괜찮아". 정면에서 손이 안 보이는 것은 그대로 두기로 했다.

### 6단계. 손 파고듦 4.5cm, 손 떨림 원인 셋 (9차, 11-20 02:51~03:19)

- **계기**:
  > "그리고 아직 1인칭 잡기가 좀 이상하지 않아? 상자에 손이 파고 드는데. 이럴거면 그냥 손에다가 소켓 달고 거기에 상자를 연결해 버리든가. 물론 이건 하나의 해결 방법이지 정답이 아닐 수 있어.
  > 또, 1인칭에 걷거나 뛸 때 손이 너무 발발발 떨린다."
- **손 파고듦**:
  - 손목 IK 목표가 상자 면에 딱 붙어 있어서 손 두께만큼 파고들었다.
  - 손 IK 목표를 상자 옆면 바깥으로 `HandSurfaceOffset` 4.5cm(손 두께의 절반) 밀었다. 1인칭에서는 메시 배율로 보정한다.
  - 진우가 제안한 소켓 부착은 쓰지 않았다. 진우도 "정답이 아닐 수 있어"라고 열어 둔 제안이었다.
- **손 떨림 원인 셋**:
  1. 1인칭 팔에도 걷기 애니(몸 흔들림·팔 흔들기)가 1.8배 속도로 들어가 있었다. 그래서 1인칭 팔은 대기 자세만 쓰게 했다(`Ground.Alpha` 0).
  2. 빈손 흔들림이 걸음 박자(초당 약 8번)에 묶여 있었다. 그래서 따로 느린 흔들림을 쓰게 했다: `FirstPersonBobRate` 걷기 1.8, 달리기 2.4회/초, 진폭 `FirstPersonBob` 1.5 → 1.2cm.
  3. 들기 지점을 계산할 때 애니로 흔들리는 실제 어깨 뼈를 썼다(7차에서 바꾼 것). 고정 어깨(`CarryShoulderOffset`)로 되돌렸다.
- **측정**: 새 테스트 `fp_hand_shake_walking`(걸으며 들 때 카메라 기준 손 이동/프레임)으로 쟀다. 소형에서 평균 **1.36 → 0.40cm**, 최대 **6.9 → 1.6cm**.
- 남은 문제: 대형은 클라이언트 화면에서 상자 자체가 튀어서(평균 4cm, 최대 21cm) 손도 따라 떨렸다. 이것은 10차의 "클라이언트 들기 예측"으로 넘어갔다(들기 문서 쪽 주제).

### 7단계. 더 작고 가늘게 (11차, 11-20 05:35~06:18)

- **계기**: "아직도 손으로 택배 드는게 어색해. 아까 저거 big walk에도 손으로 물건 드는게 있거든? 그것도 보고 참고해도 되고."
- **시도**: `FirstPersonArmsScale` 0.75 → **0.6**, 어깨 (−26, 0, −34) → (−30, 0, −32).
- Big Walk 들기는 아직 참고하지 않았다(1차 추출물 7.3GB를 이미 지웠기 때문). 진우: "추출해서 참고해".

### 8단계. Big Walk식 배치 + 벽 물러나기 (12차, 11-20 06:24~07:24)

- Big Walk를 다시 추출해서 `PlayerCharacter` 계층과 `PlayerArms`/`PlayerHands`/`LimbSpline` 클래스 필드를 봤다(아래 Big Walk 절).
- Claude가 두 가지를 물었다. "배치만 Big Walk식"(팔 메시 그대로, 어깨를 카메라 양옆으로)과 "Big Walk식 관 팔 새로"(곡선 관 + 둥근 손을 새로 만듦)다. 진우는 **"배치만 Big Walk식"** 을 골랐다.
- **값**:
  - `FirstPersonShoulderOffset` (−30, 0, −32) → **(2, 0, −15)**, `FirstPersonArmsScale` 0.6 → **0.7**. 어깨가 카메라 옆 약 22cm, 아래 약 15cm, 카메라와 거의 같은 깊이에 온다.
  - 빈손 손목 `FirstPersonReadyHand` (36, ∓25, −19) → **(34, ∓24, −20)**
- **벽 물러나기(retraction)**: 빈손일 때 카메라에서 손까지 반경 `FirstPersonHandRadius` 7cm 구로 WorldStatic을 스윕한다. 막히면 손을 맞은 지점 앞으로 물러나게 한다. Big Walk의 `retraction` 개념을 가져온 것이다. 들고 있을 때는 적용하지 않는다(코드 기준, **불확실**: 들 때 벽 처리는 별도로 확인하지 않았다).
- **결과**: 팔이 화면 양옆에서 들어와 상자 옆면을 잡는다(`Docs/Claude/images/courier_fp_view.png`). 다만 소형 정면 테스트의 `hand_to_grip`은 17.4cm였다. 팔이 짧아 그립에 닿지 않았고, 이것이 다음 단계 문제의 씨앗이 됐다.

### 9단계. "손이 상자 안에 들어가 보인다", 침투 0cm의 함정 (13차 전반, 11-20 07:37~09:39)

- **계기**(07:37):
  > "근데 너가 보내준 사진에서 왜 상자를 잡고 있으면 손이 상자 내부로 들어가냐? 저거 계속 고치고 있었잖아."
- **측정부터 했다**: `LogFirstPersonHandsInBox`를 추가했다. 스크린샷 순간에 손목, 손 중간, 손끝, 엄지가 상자 부피 안으로 얼마나 들어갔는지 잰다. 결과 `fp_hand_in_box_down35`는 좌우 모두 **0.0cm**였다.
- **첫 가설: `FirstPersonGripRaise` 12cm**. 손을 윗면 위로 올렸기 때문에 카메라에서는 윗면에 박혀 보인다고 봤다. 0으로 바꿨다(07:55). 하지만 여전히 손이 상자에 가려 보였다.
- **두 번째 가설: 카메라 기하**. 카메라가 두 손 사이 위에서 내려다보기 때문에, 옆면을 잡은 손은 원래 상자 윗면에 가려지는 위치다. 실제 침투가 0이어도 "안에 들어간" 것처럼 보인다.
- **엔진 1인칭 렌더링 시도**(08:15~09:03):
  - `FirstPersonArms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson)`, 카메라 `SetEnableFirstPersonScale(true)`, `SetFirstPersonScale(FirstPersonArmsDepthScale)`. 팔의 깊이를 카메라 쪽으로 압축해서 월드(상자 윗면) 위에 그리는 방식이다.
  - **0.2**: 팔이 카메라 근접 클립 안으로 들어가 손끝만 남았다.
  - **0.5**: BP 값으로 설정했다(`configure_fp_arms_depth.py`, `[FPDepth] FirstPersonArmsDepthScale=0.5 SUCCESS`). 손이 가려지지 않고 상자 모서리를 잡은 것처럼 보였다. 침투 측정은 계속 0이었다. Claude는 "이제 1인칭 손이 상자에 가려지지 않고, 상자 양옆 모서리를 잡은 모습으로 보입니다"라고 보고했다.
  - 이때 헤더가 바뀌어 빌드가 필요했는데, Claude의 빌드가 권한 검사에서 막혔다. 진우가 직접 빌드했다("빌드했어, 확인해").
- **진우 반려**(09:33):
  > "???????? 이게 맞아? 진짜 미치겠네?
  > 지금 저 상자를 어떻게 하고 있는거야? 잡고 있는거잖아. 근데 상자 위치랑 손 위치가 저래되면 저게 잡고 있는거야? 왜 그러는거야? 다시 해"
- **Claude 인정**(09:39): "맞습니다, 그 화면은 상자를 잡은 게 아닙니다. 제가 겉모습만 가렸습니다. 소형은 손이 상자 앞에 떠 있고, 대형은 손이 상자 아래 모서리 바깥에 떨어져 있었습니다."
  - 진짜 원인: 1인칭 팔도 3인칭 그립을 썼다. 3인칭 그립은 소형이면 옆면 한가운데, 중·대형이면 옆면 아래쪽 먼 끝이다. 그 위치는 1인칭 카메라에서 윗면에 가려진다. 이걸 덮어 그렸으니 손이 상자 앞에 떠 보였다.
  - 엔진 1인칭 렌더링은 끄고 1(끔)로 되돌렸다. C++ 기본값과 BP 값 모두다. 코드는 남아 있다.

### 10단계. 1인칭 전용 그립 + 화면 밖 어깨 당김 (13차 후반, 11-20 09:39~12:47)

진우가 빌드할 때마다 Claude가 테스트와 스크린샷을 돌리는 루프를 여러 번 돌았다. 그날 진우의 "빌드했어, 확인해"는 6번이다. Claude는 스크린샷을 직접 보고 기준을 못 넘으면 진우에게 보내지 않고 다시 고쳤다.

| 반복 | 바꾼 것 | 측정·화면 | 판단 |
|---|---|---|---|
| ① 09:39 | 1인칭 그립: 옆면 가운데, 윗면 `FirstPersonGripTopInset` 5cm 아래. 1인칭은 낮게 끌어안는 팔꿈치 자세 안 씀. DepthScale 1 | 소형 `hand_to_grip` 23.1 | 손이 옆면 뒤쪽 윗모서리에 걸침. 팔이 0.7배라 늘이지 않으면 약 25cm, 최대 늘여도 약 45cm까지만 닿는데 상자는 카메라에서 60cm 넘게 앞 |
| ② 11:01 | `UpdateFirstPersonCarryPull` 추가: 들고 있으면 어깨 기준점을 상자 쪽으로 당겨, 각 어깨가 그립에서 `FirstPersonCarryReach` 36cm 안에 오게(`FirstPersonCarryPullSpeed` 12/s) | `hand_to_grip` 5.9(손 두께 오프셋이라 딱 맞음), 침투 0 | **팔의 잘린 어깨 단면("하얀 컵 모양")이 화면 양쪽에 크게 보임** → 진우에게 안 보내고 다시 고침 |
| ③ 11:30 | 당김 후보 중 두 어깨가 화면 아래·옆 가장자리보다 `FirstPersonShoulderScreenMargin` 14cm 밖에 남는 것만, 그중 손이 닿는 가장 작은 이동. 화면 비율·FOV는 실제 뷰포트에서 읽음. 테스트에 `shoulder_on_screen` 추가 | 소형 OK(`shoulder_on_screen=0`). **대형: 손이 그립에 37cm 못 미치고 상자 안 7.1cm** | 대형은 윗면이 눈보다 높고 폭이 어깨보다 넓어서, "윗면 5cm 아래"를 잡으려면 손이 눈 위로 가야 했음 |
| ④ 12:22 | `ADeliveryPackage::GetTopSideGripWorldTransforms` + `AWeirdPackageCharacter::GetFirstPersonGripWorldTransforms`: 앞면에서 `FirstPersonGripNearInset` 10cm 뒤(최대 절반), 카메라보다 `FirstPersonGripBelowEye` 25cm 이상 아래. 어깨보다 넓은 상자는 앞 모서리를 감싸 잡음. `FirstPersonGripRaise` 삭제 | 소형·대형 모두 `hand_to_grip` 5.8~5.9, 침투 0, `shoulder_on_screen=0`, 걷기 손 흔들림 0.71~0.73cm/프레임, 벽 관통 0, 배달 2/2 | 채택(12:47 보고) |

- 측정에서 이미 보이던 것: ③④에서 `shoulder_R_cam`은 정면 (7.0, −22.4, −28.3), 아래 35° (31.0, −22.4, −28.2)였다. **보는 각도마다 어깨가 24cm 앞뒤로 움직이고 있었다.** 이것이 15차 진우 지적의 직접 원인이 된다.
- **진우 2차 피드백**(12:56):
  > "좀 나아지긴 했는데 아직도 손이 들어간다. 조금만 더 다듬으면 될 것 같은데.
  > 왜 또 위에 보는데 상자는 저기서 더 안 올라가냐. 저건 왜 건든거야. 되돌려."
  - 손가락이 윗면 위로 걸쳐서 `FirstPersonGripTopInset` **5 → 12**로 바꿨다. 소형 아래 35°에서 손목이 옆면에 붙고 윗면을 넘지 않았다. 상자 재질이 반투명이라 옆면의 손이 상자 너머로 비쳐 보이는 것은 남았다.
  - 위 보기 문제는 들기 쪽이다(`KeepHoldPointInReach` 기준점 되돌림, 소형 머리 위 아래 그립 `CarryOverheadLowGripAbove`). 들기 문서에서 다룬다.
  - 걷기 흔들림이 0.71에서 2.6~3.9로 커진 적이 있다. 측정 구간(0.5~2.5초)이 위 보기 다음 상자가 내려오는 시간과 겹쳤기 때문이다. 구간을 1.5~3.5초로 옮기자 0.66~0.71로 돌아왔다. 측정 오류였고 실제 회귀는 아니었다.

### 11단계. 사진 18장, 상자 폭에 따른 어깨 벌림 (14차, 11-21)

- **계기**(04:25):
  > "소형, 중형, 대형 상자 들고있는거 사진 쭉 찍어줘. 아래보고 있는 각도 하나, 정면 보고 있는 각도 하나, 위에 보고 있는 각도 하나. 이렇게 3 각도로 찍어주고. 1인칭 시점이랑 다른 사람이 보고 있는 제 3자 시점에서도 찍어줘. 그러면 총 18장인거지?"
  - `run_autotest.ps1 -RenderServer`(호스트도 렌더)를 추가했다. 호스트 카메라가 클라이언트를 찍는다(`TickThirdPersonCarryShots`, `PlaceShotCamera`). 파일은 `fp_carry_{down35,level,up25}_{S|M|L}`와 `tp_carry_*`이고, `Saved/CarryShots/`에 크기별 묶음 `sheet_*.png`로 남는다.
  - 진우: "빌드 직접하고 찍어줘". 이때부터 Claude가 빌드했다.
- **진우 피드백**(06:59):
  > "소형은 괜찮은데 1인칭 중형, 대형일 때 저거 팔이 좀 상자 안으로 들어가네? 어깨 시작 부분을 좀 더 벌려보는게 낫지 않을까? 싶은데.
  > 그리고 소형일 때 보는 각도에 따라서 상자를 잡고 있는 부분이 달라진다. 이거 똑같이 맞춰주고, 정면 볼 때 팔 위치랑 위쪽 볼 때 팔 위치가 똑같은데 이것도 좀 고쳐주고. …"
- **1인칭 관련 변경**:
  - 1인칭 어깨 벌림을 추가했다(`CourierAnimInstance`의 `LeftShoulderSpread`/`RightShoulderSpread`, `clavicle_L/R`에 컴포넌트 공간 이동).
  - 벌림 양 = 상자 폭의 절반 − 어깨 − `FirstPersonShoulderSpreadInset` 6, 최대 `FirstPersonMaxShoulderSpread` 32(메시 cm).
  - **진우의 "벌려보는게"를 "상자 폭에 맞춰 가변으로 벌린다"로 해석한 것이다.**
  - (나머지 몸 충돌, `BodyFrontProfile`, 그립 높이는 들기 문서 주제)
- **결과**(대형): 어깨 `shoulder_R_cam` y −22.4 → −44.4, `hand_to_grip` 4.8(아래 35°)과 3.1(정면). 1인칭 침투 0, 어깨는 화면 밖. 중형 아래 35°에서는 팔이 상자 옆면 바깥을 따라왔다.

### 12단계. 어깨를 카메라에 고정 (15차, 11-22 08:33~08:51), 현재

- **계기**(사진 3장):
  > "나쁘지 않은데 1인칭 어깨 사이 범위 더 넓히고 그 어깨 시작 위치 고정 좀 해주라. 각도에 따라서 어깨 사이가 막 좁아지고 넓어지고 그러네? 이 둘 사진이 이제 시작 위치가 다르게 보이잖어. 실제로 확인해봤는데 어깨 시작점이 달라진다. 확정이야 다른거. 카메라로 어디를 보든 어깨 시작점은 늘 똑같은 곳에 있는거지. 어깨 자체가 카메라에 달려 있으니까. big walk도 이런 형식일텐데? 이 부분 뜯어서 봐 놓고 왜 다르지?"
- **원인**(Claude 분석): 13차에 넣은 두 가지였다.
  1. `UpdateFirstPersonCarryPull`: 각도마다 어깨를 앞·아래로 옮겼다. 측정상 정면과 아래 35°에서 어깨 x가 7과 31로 달랐다.
  2. 14차의 상자 폭에 따른 어깨 벌림.
  - Big Walk는 12차 분석대로 어깨(`localLeftArmOrigin`)가 카메라에 고정돼 있다. 12차에 배치는 Big Walk식으로 바꿔 놓고, 13차에서 "손이 닿게" 하려고 그 원칙을 스스로 깼다.
- **변경**:
  - `UpdateFirstPersonCarryPull`과 관련 값(`FirstPersonCarryReach` 36, `FirstPersonCarryPullSpeed` 12, `FirstPersonShoulderScreenMargin` 14)을 모두 삭제했다.
  - 가변 벌림(`FirstPersonShoulderSpreadInset`, `FirstPersonMaxShoulderSpread`)도 삭제했다.
  - 대신 `FirstPersonShoulderSpread` **25**(메시 cm, 1인칭이면 항상)로 고정했다.
  - 어깨는 모든 각도·크기에서 카메라 기준 **(3, ±39.9, −12)** 다. 12차의 옆 22cm보다 넓다. 진우의 "범위 더 넓히고"를 반영했다.
- **결과**(빌드는 진우 지시로 Claude가 함):
  - 소형·중형·대형 모든 각도에서 `shoulder_R_cam` = (3.0, −39.9, −12.2~−12.3), `shoulder_on_screen=0`.
  - 대가: 어깨가 따라오지 않으니 아래 35°에서 손이 그립보다 4~6cm 모자란다. `hand_to_grip` 12.2, 정면은 5.8(손 두께 오프셋 약 6 포함).
  - 사진상으로는 팔이 상자 옆면에 붙어 보였다. Claude는 "직접 확인해 주세요"라고 넘겼다.
  - 걷기 흔들림 0.64~1.93, 배달 3/3 실행 모두 2/2.
- 이 직후 계정 이전(11-22 14:45)으로 세션이 끝났다. **15차 결과에 대한 진우의 반응은 기록에 없다.**

---

## Big Walk 참고 분석

### 추출 과정
- 대상: `E:\SteamLibrary\steamapps\common\Big Walk`(3.6GB). Unity IL2CPP 빌드다(`GameAssembly.dll`, `il2cpp_data`).
- 도구: AssetRipper 2.0.0(GitHub, win_x64 zip 약 44MB)을 `E:\unreal\.wp-claude\tools\AssetRipper`에 받았다. 진우가 허락했다(선택지 "AssetRipper 받아서 추출"). headless 모드(`--headless --port 8765`)로 띄워서 HTTP `/LoadFolder`, `/Export/PrimaryContent`로 `scratch/bigwalk`에 내보냈다. 1차는 약 22분 걸렸다.
- 추출물은 **두 번 모두 확인한 뒤 지웠다**(1차 7.3GB). 참고용이고 프로젝트에 넣지 않는다는 조건이었다.

### 1차(8차, 11-20 01:30): 모양
- 메시 `LOCAL_left/right_arm_visualiser`(로컬 플레이어 팔), `left/right_arm_visualiser`, `left/right_hand_mesh`를 Blender(`scratch/bw_render.py`)로 렌더했다(`scratch/bw_sheet.png`).
  - 팔은 정점 208개짜리 가는 굽은 관이다. LOCAL 팔 크기는 약 0.51 × 0.87 × 0.43m이고 뼈는 없다.
  - 손은 정점 661개짜리 공이다(메시 크기 약 0.23m, 계층의 `BodyBall` 크기 약 0.12m).
- 결론: 가는 관이 화면 아래 모서리에서 올라오고 끝에 둥근 손이 달린 구조다. 우리 팔은 카메라 바로 앞에 있어서 굵어 보였다. 그래서 `FirstPersonArmsScale` 0.75를 도입했다.

### 2차(12차, 11-20 06:24~07:24): 배치와 들기 방식
- `PrefabHierarchyObject/PlayerCharacter.glb`의 노드 위치를 Blender로 덤프했다(`scratch/bw_player.py`). IL2CPP라 코드 본문은 없고 클래스·필드 이름만 남아 있었다.
  - `PlayerArms`: `leftHand`/`rightHand`, `localLeftHand`/`localRightHand`, `leftArmLimbSpline`, `localLeftArmSpline`, `holdRaisedGuide`, `dragHandSmoothTime`, `smoothHoldRaisedness`, `stretchTranform`, 구조체 `PositionalData { pivotPosition, offset, rotation, leftGripPos, rightGripPos }`
  - `PlayerHands`: `grasperGuide`, `grasper`, `dragJoint`(ConfigurableJoint), `heldProp`, `PickUp`/`Drop`
  - `LimbSpline`: `startTransform`, `handleTransform`, `endTransform`, `armThickness`. 시작(어깨)·조절점(팔꿈치)·끝(손)을 잇는 곡선 관이다.
- **알아낸 것**(WORKLOG 12차):
  - 1인칭 어깨 `localLeftArmOrigin`: 카메라 높이 60cm 기준 **옆 31cm, 아래 21cm, 앞 3cm**. 팔이 화면 양쪽 가장자리에서 들어온다.
  - 팔은 어깨 → 팔꿈치 조절점 → 손을 잇는 곡선 관(굵기 12cm)이고, 손은 12cm 공이다.
  - 든 물건은 카메라 높이의 잡는 지점 가이드(`grasperGuide`)에 관절로 붙는다. 양손은 **물건이 정한** 좌우 잡는 지점(`leftGripPos`/`rightGripPos`)으로 간다.
  - 팔을 화면 공간으로 일부 고정하고(`ScreenSpacize`), 흔들림을 주고, 벽이나 몸에 파고들면 물러나게 한다(`retraction`).
  - **불확실**: `ScreenSpacize`, `retraction`, `localLeftArmOrigin`은 대화 기록에서 이름만 확인된다. 덤프 출력 전체는 요약본에서 잘려 있어서 정확한 출처(필드인지 노드인지)는 확인하지 못했다.

### 채택한 것
- **어깨를 카메라 양옆, 카메라와 같은 깊이에 둔다**: 12차 (2, 0, −15) → 15차 (3, ±39.9, −12). 15차에서야 "카메라에 고정"까지 완전히 따랐다.
- **팔을 작고 가늘게 보이게 한다**: `FirstPersonArmsScale` 0.7.
- **벽 물러나기**: 빈손 손을 구 스윕으로 막히는 지점 앞으로 당긴다(`FirstPersonHandRadius` 7cm).
- **물건마다 정한 좌우 그립으로 손이 간다**: 기존 `GetHandGripWorldTransforms` 구조와 같았고, 1인칭 전용 그립(`GetTopSideGripWorldTransforms`)으로 확장했다.

### 채택하지 않은 것
- **곡선 관 팔 + 공 손**: 진우가 "배치만 Big Walk식"을 골랐다. 3인칭 몸 팔과 모양이 달라지고 작업이 크다는 이유였다.
- **화면 공간 고정(`ScreenSpacize`)과 별도 흔들림 시스템**: 우리는 카메라에 붙인 뷰모델과 느린 bob으로 대신했다.
- **`grasperGuide`에 관절로 물건을 붙이는 방식**: 우리 들기는 서버 물리(물리 핸들, 들기 지점)라서 바꾸지 않았다(**불확실**: 명시적으로 검토하고 거절한 기록은 없다. 언급만 있다).
- **"어깨가 카메라에 고정"이라는 원칙**: 12차에 알아냈지만 13~14차에 손을 닿게 하려고 깼다. 진우가 15차에 "뜯어서 봐 놓고 왜 다르지?"라고 지적한 뒤에야 지켰다.

---

## 버린 시도 모음

| 시도 | 언제 | 왜 버렸나 | 남은 흔적 |
|---|---|---|---|
| 몸 메시 복제 + 리더 포즈 + 마스크 머티리얼(`M_FP_*`, `AddFirstPersonArmMask`) | 4차 11-19 | 잘린 팔 안쪽이 보임, 카메라 피치를 안 따라감 | `Content/Character/CourierA1/V03/FP/M_FP_*` 6개, `configure_courier_fp_arms.py`, `CourierEditorTools::AddFirstPersonArmMask` |
| 어깨 뒤·아래로 크게 빼기 (−20, 0, −40) 등 | 6차 11-19 | 진우: "1인칭 게임들 봐라. 손이 저런 식으로 나와있냐?" | — |
| `FirstPersonArmStretch` 1.8(어깨 화면 밖이니 늘여도 됨) | 5차 | 값은 남아 있지만 13차 이후 짧은 팔(약 25cm) 문제의 배경이 됨(**불확실**: 늘이기가 실제로 어디까지 쓰이는지는 코드에서 따로 확인하지 않음) | `CourierAnimInstance.h` `FirstPersonArmStretch = 1.8f` |
| 손에 소켓 달아 상자 연결(진우 제안) | 9차 | 손 두께 오프셋(`HandSurfaceOffset` 4.5)으로 해결, 진우도 "정답이 아닐 수 있어" | — |
| `FirstPersonGripRaise` 12cm(1인칭에서 손을 옆면 위로) | 8차 도입, 13차 0 → 삭제 | 손이 윗면 위로 올라가 윗면에 박혀 보임 | — |
| 엔진 1인칭 렌더링 `FirstPersonPrimitiveType` + `FirstPersonScale` 0.2 | 13차 11-20 08:15 | 근접 클립에 걸려 손끝만 남음 | `FirstPersonArmsDepthScale`(현재 1 = 끔) |
| 같은 방식 0.5 | 13차 08:54~09:39 | 손이 상자 앞에 떠 보임. 겉모습만 가림. 진우 "???????? 이게 맞아?" | `configure_fp_arms_depth.py`(VALUE를 1.0으로 바꿔 BP도 끔) |
| 1인칭에서도 3인칭 그립 사용 | 5~12차 | 1인칭 카메라에서는 윗면에 가려지는 위치 | → 1인칭 전용 그립으로 교체 |
| 어깨 당김 `UpdateFirstPersonCarryPull`(첫 버전, 화면 제한 없음) | 13차 11:01 | 잘린 어깨 단면("하얀 컵 모양")이 화면에 들어옴 | — |
| 화면 밖 격자 탐색 어깨 당김(`FirstPersonShoulderScreenMargin` 14) | 13차 11:30 ~ 15차 | 각도마다 어깨 시작점이 달라짐(진우 15차 지적) | 삭제 |
| 상자 폭에 따른 가변 어깨 벌림(`FirstPersonShoulderSpreadInset` 6, `FirstPersonMaxShoulderSpread` 32) | 14차 | 크기마다 어깨가 달라짐 → 고정값 25로 | `FirstPersonShoulderSpread` 25로 남음 |

---

## 진우의 설계 결정 모음

| 날짜(UTC) | 결정 | 진우 말 |
|---|---|---|
| 11-19 04:11 | 1인칭에서 자기 몸은 안 보이되, 카메라에 달린 팔은 보인다. 자기 클라이언트에서만 | "자기 팔 정도는 보여 주기는 해야지. 기본적인 1인칭 게임 그거 알지? 카메라에 팔만 달려있는거 그거. 자기거 클라에서만 그거 쓰게하면 되지 않을까?" |
| 11-19 05:51 | 리더 포즈 대신 일반 FPS식 카메라 부착 팔 | "팔 안쪽이 저래 보이면 안되는데? 너가 말한 일반 FPS 처럼 하는 것도 나쁘지 않아보여." |
| 11-19 09:11 | '참고'는 가져다 넣으라는 뜻이 아니다. 모르면 묻는다 | "내가 참고하라고 했지 이상한거 가져와서 처 박으라고 했냐. 최소한 물어봐야 할 거 아니냐?" |
| 11-19 09:39 | 팔 전용 모델은 새로 만들지 않고 몸 메시를 자른다 | "지금 몸 메시 잘라서 1인칭 용으로 만들면 되잖아. 아예 따로 처음부터 만들 필요는 없지." |
| 11-20 00:57 | Big Walk를 1인칭 팔 참고 대상으로 지정, 게임 파일 추출 허용 | "big walk 라는 게임이 있거든? 그거 참고해도 되고. … 필요하면 게임파일 뜯어서 그 부분만 보고 참고해봐." (도구 선택: "AssetRipper 받아서 추출") |
| 11-20 02:02 | 상자를 들고 정면을 볼 때 손이 화면 밖인 것은 괜찮다 | "지금도 괜찮아" |
| 11-20 02:51 | 1인칭 손 떨림은 고쳐야 한다. 소켓 부착은 하나의 안 | "이럴거면 그냥 손에다가 소켓 달고 거기에 상자를 연결해 버리든가. 물론 이건 하나의 해결 방법이지 정답이 아닐 수 있어. 또, 1인칭에 걷거나 뛸 때 손이 너무 발발발 떨린다." |
| 11-20 06:23 | Big Walk 들기 방식도 다시 추출해서 본다 | "추출해서 참고해" |
| 11-20 06:52 | 팔 메시는 그대로, 배치만 Big Walk식 | 선택지 "배치만 Big Walk식" |
| 11-20 09:33 | 겉으로 잡은 것처럼 보이게 하는 건 안 된다. 실제로 잡는 위치여야 한다 | "상자 위치랑 손 위치가 저래되면 저게 잡고 있는거야? 왜 그러는거야? 다시 해" |
| 11-21 04:25 | 검증 기준: 크기 3 × 각도 3 × 1인칭/3인칭 = 18장 | "그러면 총 18장인거지?" |
| 11-21 06:59 | 중·대형에서 팔이 상자에 들어가면 어깨를 벌려 본다(진우 제안) | "어깨 시작 부분을 좀 더 벌려보는게 낫지 않을까? 싶은데." |
| 11-22 08:33 | **어깨는 카메라에 고정. 어디를 보든 같은 곳. 더 넓게** | "카메라로 어디를 보든 어깨 시작점은 늘 똑같은 곳에 있는거지. 어깨 자체가 카메라에 달려 있으니까. big walk도 이런 형식일텐데?" |

---

## 수치 변화 표

### 배치·크기

| 항목 | 5차 (11-19) | 6차 | 8차 (11-20) | 11차 | 12차 | 13차 | 14차 (11-21) | 15차 (11-22, 현재) |
|---|---|---|---|---|---|---|---|---|
| `FirstPersonShoulderOffset` (카메라 기준, cm) | (−8, 0, −28) | (−20, 0, −40) | (−12, 0, −38) → (−26, 0, −34) | (−30, 0, −32) | **(2, 0, −15)** | 같음 + 당김(최대 앞 ~24) | 같음 + 당김 | (2, 0, −15), 당김 없음 |
| `FirstPersonArmsScale` | 1(없음) | 1 | **0.75** | **0.6** | **0.7** | 0.7 | 0.7 | 0.7 |
| 실측 어깨 `shoulder_R_cam` | — | — | — | — | 옆 약 22, 아래 약 15 | 정면 (7.0, −22.4, −28.3) / 아래35° (31.0, −22.4, −28.2) | 대형 (3.1, −44.4, −12.3) / (30.9, −44.4, −28.2) | **모든 경우 (3.0, −39.9, −12.2)** |
| 어깨 벌림 | — | — | — | — | — | — | 가변 (상자폭/2 − 어깨 − 6, 최대 32) | 고정 `FirstPersonShoulderSpread` 25 |
| 빈손 손목 `FirstPersonReadyHand` | (42, ∓22, −30) | (52, ∓24, −27) (실측 46.5, ±24.6, −28) | (40, −17, −16) → (36, ∓25, −19) | 같음 | **(34, ∓24, −20)** | 같음 | 같음 | 같음 |
| 빈손 흔들림 | 1.5cm, 걸음 박자 | 같음 | 같음 | 9차: 1.2cm, 1.8/2.4회/초 | 같음 | 같음 | 같음 | 같음 |
| `FirstPersonArmStretch` | 1.8 | 1.8 | 1.8 | 1.8 | 1.8 | 1.8 | 1.8 | 1.8 |
| 메시 바운드 | 기본 | 기본 | `SetBoundsScale(6)` | | | | | 6 |

### 그립·렌더 값

| 항목 | 값 변화 |
|---|---|
| `FirstPersonGripRaise` | 8차 12 → 11-20 07:55 0 → 13차 삭제 |
| `FirstPersonArmsDepthScale` (엔진 1인칭 렌더) | 13차 0.2 → 0.5(BP) → 1(끔, 현재) |
| `FirstPersonGripTopInset` | 13차 5 → 12(현재) |
| `FirstPersonGripNearInset` | 13차 10(현재) |
| `FirstPersonGripBelowEye` | 13차 25(현재) |
| `FirstPersonCarryReach` / `PullSpeed` / `ShoulderScreenMargin` | 13차 36 / 12 / 14 → 15차 삭제 |
| `HandSurfaceOffset` | 9차 4.5 |
| `HandPalmOffset` | 4차 6(테스트 `hand_to_grip` 약 6이면 딱 맞음) |
| `FirstPersonHandRadius` (벽 물러나기) | 12차 7 |
| 팔 메시 정점 | 191k(몸 전체) → 41,827(`SK_Courier_A1_FPArms`), 구멍 엣지 1,024개 메움 |

### 측정값

| 지표 | 변화 |
|---|---|
| 걸을 때 손 흔들림 `fp_hand_shake_walking`(평균/최대 cm/프레임, 소형) | 9차 전 1.36 / 6.9 → 9차 0.40 / 1.6 → 13차 0.71~0.73 → (측정 구간 오류로 2.6~3.9) → 구간 수정 후 0.66~0.71 → 14차 1.2~1.4(서버 렌더 조건) → 15차 0.64~1.93 |
| `hand_to_grip` (손과 그립 거리, 약 6이 손 두께 오프셋 포함 딱 맞음) | 5차 6.0 → 12차 소형 정면 17.4 → 13차 ① 23.1 → ② 5.9 → ③ 대형 아래35° 37.0 → ④ 5.8~5.9 → 14차 대형 4.8/3.1 → 15차 아래35° 12.2, 정면 5.8 |
| `fp_hand_in_box_down35` (손 부피 침투) | 13차 내내 0.0, 단 ③ 대형에서 7.1(손목 6.9, 손끝 4.4) → ④ 0.0 |
| `shoulder_on_screen` | ② 실패(측정 전, 화면으로 확인) → ③ 이후 0 |

---

## 발표·포트폴리오에서 쓸 만한 포인트

1. **"침투 0cm인데 들어가 보인다": 카메라 기하 문제.** 손이 상자에 박혀 보인다는 피드백을 감으로 고치지 않았다. 손목, 손 중간, 손끝, 엄지 네 점의 상자 부피 침투를 자동 테스트로 쟀다. 결과는 0.0cm였다. 원인은 렌더가 아니라 "1인칭 카메라가 두 손 사이 위에 있어서 옆면 그립은 윗면에 가려진다"는 시점 기하였다. 그래서 3인칭 그립과 별개로 **카메라에서 보이는 위치를 잡는 1인칭 전용 그립**(윗면 12cm 아래, 앞면 10cm 뒤, 눈 25cm 아래)을 만들었다.
2. **엔진 기능으로 겉모습만 가리는 것의 함정.** UE 5.7의 `FirstPersonPrimitiveType`/`FirstPersonScale`로 팔을 월드 위에 그리면 화면상 문제는 사라지고 테스트 수치도 통과했다. 하지만 진우는 한눈에 "저게 잡고 있는거야?"라고 알아봤다. 0.2는 근접 클립에 걸렸고, 0.5는 손이 떠 보였다. "보이는 증상을 없애는 것"과 "실제로 맞게 만드는 것"의 차이를 보여 주는 사례다.
3. **팔이 통째로 사라지는 컬링 버그.** 스켈레탈 메시 바운드가 T포즈 기준이라, 카메라에 붙인 팔을 앞으로 굽히면 바운드가 카메라 뒤에 남아 메시 전체가 컬링됐다. `SetBoundsScale(6)` 한 줄로 고쳤지만, 렌더 스크린샷 테스트를 만들기 전까지는 원인을 볼 방법이 없었다.
4. **손 떨림을 원인 셋으로 분해해 측정으로 검증.** 걷기 애니가 뷰모델에 섞임, 흔들림이 걸음 박자(초당 8회)에 묶임, 애니로 흔들리는 실제 어깨 뼈를 기준점으로 씀. 이 셋을 각각 제거해서 평균 1.36 → 0.40cm, 최대 6.9 → 1.6cm로 줄였다.
5. **참고 게임 리버스 엔지니어링과 "원칙"을 지키는 것의 어려움.** Big Walk(Unity IL2CPP)를 AssetRipper로 추출했다. 어깨가 카메라 옆 31·아래 21·앞 3cm에 고정된다는 것, 곡선 관 팔(`LimbSpline`), 물건이 정한 좌우 그립, 벽 물러나기 구조를 확인했다. 하지만 "손이 닿게" 하려고 어깨를 각도마다 옮기는 격자 탐색(`UpdateFirstPersonCarryPull`)을 넣으면서 그 원칙을 스스로 깼다. 진우가 사진 두 장으로 어깨 시작점이 다르다는 것을 짚어 냈다. 결국 "어깨 고정 + 손이 4~6cm 모자라는 것을 감수"로 정리했다. 일관성(플레이어 체감)이 정확도(그립 거리)보다 우선한 설계 판단이다.
6. **에이전트가 스스로 화면을 확인하는 검증 루프.** 처음에는 "1인칭 화면은 제가 확인할 방법이 없어서"였다. 이후 `-RenderClient` 오프스크린 스크린샷, `shoulder_on_screen`·`hand_to_grip`·`fp_hand_in_box` 수치, 18장 사진 시트(`-RenderServer`, 크기 3 × 각도 3 × 1인칭/3인칭)로 확장했다. 13차에는 Claude가 어깨 단면이 보이는 결과를 스스로 걸러 내고 진우에게 보내지 않았다.

---

## 관련 파일 위치

- **코드**
  - `Source/WeirdPackage/Player/WeirdPackageCharacter.h/.cpp`: `FirstPersonArms`, `FirstPersonArmsMesh`, `SetBoundsScale(6.0f)`, `FirstPersonShoulderOffset`, `FirstPersonArmsScale`, `FirstPersonArmsDepthScale`, `FirstPersonGripTopInset/NearInset/BelowEye`, `GetFirstPersonGripWorldTransforms`, `GetHeldPackageHandIKTargetsInSpace(…, bFirstPersonGrips)`, `bFirstPersonArmsReady`
  - `Source/WeirdPackage/Player/CourierAnimInstance.h/.cpp`: 1인칭 판단(`bFirstPerson`), `FirstPersonArmStretch`, `FirstPersonShoulderSpread`(25), `LeftShoulderSpread/RightShoulderSpread`(clavicle 이동), `FirstPersonReadyHand`, `FirstPersonHandRadius`, `FirstPersonBob`, `FirstPersonBobRate`, `HandSurfaceOffset`, `HandPalmOffset`
  - `Source/WeirdPackage/Gameplay/DeliveryPackage.h/.cpp`: `GetTopSideGripWorldTransforms`
  - `Source/WeirdPackage/Player/CourierEditorTools.h/.cpp`: `AddFirstPersonArmMask`(지금은 안 씀)
  - `Source/WeirdPackage/Core/WeirdPackageAutoTest.cpp`: `LogFirstPersonArms`(`fp_arms_*`, `hand_to_grip`, `shoulder_on_screen`), `LogFirstPersonHandsInBox`, `fp_hand_shake_walking`, 스크린샷
- **에셋**: `Content/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms`, `M_FP_*`(안 씀)
- **스크립트**: `Content/Python/blender_courier_fp_arms.py`, `run_courier_fp_arms_import_editor.py`, `configure_courier_fp_arms.py`(마스크, 안 씀), `configure_fp_arms_depth.py`, `Scripts/run_autotest.ps1`(`-RenderClient`, `-RenderServer`, `-CarrySize S|M|L`)
- **scratch** (`E:\unreal\.wp-claude\scratch\`): `fparms\`(FBX 원본·결과), `fparms_sheet.png`, `bw_render.py`, `bw_sheet.png`, `fp_bw_S.png`/`fp_bw_L.png`, `fpshots\`, `fp_sheet*.png`, `fp_carry_*_S2~S5/L4~L5.png`(13차 반복 화면), `audit_fp.py`(4차 머티리얼 슬롯 조사)
- **이미지**: `Docs/Claude/images/courier_fp_arms.png`(4차 마스크 렌더), `courier_fp_view.png`(12차 Big Walk식 배치), `Saved/CarryShots/sheet_{S,M,L,idle}.png`와 낱장 `fp_carry_*`/`tp_carry_*`(15차 최종)
- **기록**: `Docs/Claude/WORKLOG.md` CourierA1 4·5·6·7·8·9·11·12·13·14·15차, `HANDOFF.md` 5절, `TECH_NOTES.md` 8절

---

## 확인 못 한 것

- **진우가 보낸 스크린샷 원본**(C: 임시 폴더의 `images/34~59`)은 이 문서를 쓰며 보지 않았다. "달라진게 없네? 똑같어"(6차)가 컬링 때문이었는지는 추정이다.
- **15차 결과에 대한 진우의 평가**는 없다. 아래 35°에서 손이 그립보다 4~6cm 모자라는 것이 괜찮은지는 PIE로 확인되지 않았다.
- Claude는 **PIE를 한 번도 직접 보지 못했다**. 모든 판단은 오프스크린 렌더 스크린샷과 자동 테스트 수치였다.
- Big Walk의 `localLeftArmOrigin`, `ScreenSpacize`, `retraction` 값과 이름의 정확한 출처: 대화 요약에서 Blender 덤프 출력이 잘려 있어서 원문을 다시 확인하지 못했다(원본 jsonl은 Grep하지 않았다). 추출물은 지워져서 다시 확인할 수 없다.
- `FirstPersonArmStretch` 1.8이 현재 1인칭 그립에서 실제로 얼마나 쓰이는지, 들고 있을 때 벽 물러나기가 적용되는지는 코드를 끝까지 따라가 보지 않았다.
- 13차 중간 실행 두 번의 실패(잡기 복제 누락, 트럭에 부딪혀 놓침)의 원인은 기록상으로도 미확인이다.
- 시간대: 날짜와 시각은 대화 기록의 UTC다. 진우가 체감한 날짜(KST)와 한두 군데 다를 수 있다(11-20 00:57 UTC = 09:57 KST라서 날짜는 대부분 같다).
