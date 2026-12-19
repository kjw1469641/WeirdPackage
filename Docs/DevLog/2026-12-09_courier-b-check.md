# B 포즈별·각도별 점검 (2026-12-09)

> 진우: "훨씬 나아지긴 했는데 이전 B도 이렇게 보면 이상한거 없는지 볼 수 있나?"

C에서 쓴 점검(포즈 16개 × 0~360°, 45° 간격)을 B 최신본(리그 v09, 애니 `Courier_B_AnimSet_v02.blend`)에 그대로 돌렸다. 고친 것은 없다. 보기만 했다.

## 한 일
- 렌더 스크립트를 B에도 쓸 수 있게 일반화했다: `scratch/courier_c/rig/turntable.py`.
  - 뼈대(C_Rig/B_Rig)와 클립 접두어(`C3_`/`B3_`)를 알아서 찾는다.
  - 기본 자세가 팔 내림(B)이면 T 포즈는 팔을 옆으로 들어서 만든다.
  - `REFERENCE_*` 물체는 숨긴다.
- 확대 스크립트 `rig/render_anim_zoom.py`도 B 클립과 `REFERENCE_*` 숨김을 지원한다.
- 판은 `anim/make_turn_boards_b.sh`로 만들고, 사진 원본은 `scratch/courier_b/turn/`에 있다.
- C와 같은 확대 점검도 했다.
  - 머리를 숨기고 고개 든·숙인 자세의 깃과 조끼
  - 걷기·달리기의 어깨와 발목
  - T 포즈 겨드랑이, 던지기, 점프

![B 포즈 점검 1](images/2026-12-09_courier-b-check/b_turn_v02_1.png)
![B 포즈 점검 2](images/2026-12-09_courier-b-check/b_turn_v02_2.png)
![B 포즈 점검 3](images/2026-12-09_courier-b-check/b_turn_v02_3.png)
![B 포즈 점검 4](images/2026-12-09_courier-b-check/b_turn_v02_4.png)

## 이상한 곳
![문제 모음](images/2026-12-09_courier-b-check/b_check_issues.png)

1. **던지기 준비:** C v06과 같은 문제다. 팔을 머리 위로 들면 아래팔과 손이 얼굴 양옆으로 들어간다. B도 머리가 어깨보다 넓다.
2. **점프 공중:** 위로 뻗은 위팔이 머리 아래 옆면에 닿아 조금 들어간다.
3. **T 포즈:** B는 아직 팔 내린 자세가 기본이다. 팔을 옆으로 들면 소매가 어깨에서 눌려 접히고, 겨드랑이 쪽에 조끼 진동둘레 안이 보인다.
4. **만세:** 팔이 통째로 머리 속에 들어가서 보이지 않는다. 소매는 어깨 위에 납작하게 뭉친다. 게임 클립에는 없는 시험 자세다.

## 괜찮은 곳
- **깃·조끼:** 머리를 숨기고 고개를 들거나 숙여 봐도 깃과 조끼가 머리를 따라가지 않는다. 뚫고 나오는 곳도 없다.

![머리 숨김 깃 (위부터 기본, 고개 듦, 숙임)](images/2026-12-09_courier-b-check/b_check_collar_headhidden.png)

- **걷기·달리기 어깨:** 소매와 조끼 사이에 틈이 없다.
- **발목:** 다리가 가늘어서 굽어도 양말과 떨어지지 않는다. 달리기 무릎도 둥글게 굽는다.

![발목·던지기·점프](images/2026-12-09_courier-b-check/b_check_legs_throw.png)

## 고치기: 리그 v10, 애니 v03

> 진우: "C처럼 고쳐"

C에서 쓴 방법으로 1~3을 고쳤다. 4(만세)는 게임 클립에 없는 자세라 따로 손대지 않았다.

### 리그 v10 (`rig/build_rig_b_v10.py`)
- **소매:** 위팔에만 붙였다(C 리그 v03과 같음). v09는 소매 윗부분이 가슴·쇄골도 따라가서, 팔을 옆으로 들면 어깨에서 납작하게 접혔다.
- **조끼 진동둘레:** 조끼 메시에서 직접 메웠다(C 모델 v63과 같음).
  - 구멍 둘레에 말린 가장자리를 잘라낸다.
  - 바깥 면의 구멍을 채운다.
  - 채운 면을 셔츠 위, 주변 조끼와 같은 높이(5~17mm)에 맞춘다.
  - 이음 자국이 없고, 팔을 들어도 조끼 안이 보이지 않는다.
- **빈 그룹 정리:** 예전 리그 스크립트 버그로 생긴 빈 버텍스 그룹(`chest.001` 등) 19,122개를 지웠다.
- **T 포즈 기본 자세:** `rig/rest_to_tpose_b.py`로 바꿨다. C의 역스키닝 방식을 그대로 썼다.
  - 팔을 다시 내리면 원래 모델과 0.001mm 차이다.
  - 팔 내린 자세는 `Courier_B_Rig_v10_down.blend`, T 포즈는 `Courier_B_Rig_v10.blend`다.

![T 포즈 전후 (위 v09, 아래 v10)](images/2026-12-09_courier-b-check/b_rig_v10_tpose_before_after.png)

### 애니 v03 (`rig/author_b_set_v03.py`, 만드는 스크립트 `rig/make_author_b_v03.py`)
- 클립마다 먼저 팔을 원래 모델 각도로 내리고 시작한다. 팔 각도는 B 그대로다(C처럼 8° 올리지 않음).
- **던지기:** C v06과 같은 가슴 앞 동작이다. 가슴 앞에서 팔꿈치를 벌려 당겼다가 앞으로 민다.
- **팔 검사:** 매 프레임 위팔·아래팔·손이 머리에서 2cm 이상 떨어져 있는지 본다.
  - 닿으면 팔꿈치, 그다음 위팔을 옆으로 벌린다.
  - B 머리 메시는 법선이 안쪽을 향해서 부호를 자동으로 맞춘다.
- **점프:** B는 머리가 어깨보다 훨씬 넓어서 팔을 머리 위로 올리지 않는다. 머리 옆으로 넓은 V자를 만든다.
  - 이렇게 바꾼 뒤 팔 검사가 밀어낸 클립은 하나도 없다.

![던지기·점프 전후](images/2026-12-09_courier-b-check/b_fix_v03_arms.png)
![점프 흐름](images/2026-12-09_courier-b-check/b_fix_v03_jump.png)
![T 포즈 겨드랑이와 걷기·달리기 어깨 (v03)](images/2026-12-09_courier-b-check/b_fix_v03_shoulder.png)

### 다시 찍은 판 (포즈 16개 × 0~360°)
![B v03 1](images/2026-12-09_courier-b-check/b_turn_v03_1.png)
![B v03 2](images/2026-12-09_courier-b-check/b_turn_v03_2.png)
![B v03 3](images/2026-12-09_courier-b-check/b_turn_v03_3.png)
![B v03 4](images/2026-12-09_courier-b-check/b_turn_v03_4.png)

## 애니 v03 영상·클립 시트

> 진우: "영상·시트 다시 만들기"

C v09와 함께 28개 클립을 모두 찍었다. 한 프레임 걸러 30fps로 찍었고, 속도는 실제와 같다.
- 렌더는 `scratch/courier_c/rig/anim_sheet.py`로 했다.
- 조립은 `scratch/courier_c/anim/make_video_b03.sh`, `make_sheets_b03.sh`가 한다.
- 영상:
  - `E:\unreal\.wp-claude\devlog_media\2026-12-09_courier-b-check\b_anim_v03_all.mp4` (28개 전부)
  - `...\b_anim_v03_walk_run.mp4` (걷기·달리기 8방향)

![B 걷기 v03](images/2026-12-09_courier-b-check/b_anim_v03_walk.png)
![B 달리기 v03](images/2026-12-09_courier-b-check/b_anim_v03_run.png)
![B 서 있기·떨어지기·점프·착지·들기 v03](images/2026-12-09_courier-b-check/b_anim_v03_actions1.png)
![B 던지기·누르기·맞기·넘어지기·쓰러짐 v03](images/2026-12-09_courier-b-check/b_anim_v03_actions2.png)

## 확인 안 된 것
- 만세(시험 자세)는 여전히 팔이 머리 속에 묻힌다. 게임 클립에는 없다.
- 언리얼로 가져오기는 아직 하지 않았다.

## 파일 (`E:/unreal/.wp-claude/scratch/courier_b/`)
- `Courier_B_Rig_v10_down.blend`, `Courier_B_Rig_v10.blend`, `Courier_B_AnimSet_v03.blend` (28클립)
- 판 원본: `turn3/`, 확대: `diag3/`, `diag10/`
