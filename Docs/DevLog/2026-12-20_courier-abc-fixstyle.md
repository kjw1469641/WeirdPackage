# A·B·C 로우폴리: fix본 D와 부위별로 같게 (2026-12-20)

> 진우: "아니지 아니지. 너 맘대로 하지말고 내가 보여준 FIX본처럼 해야지. 전공자가 아닌 내가봐도 다른데. 다시해."
> 진우: "파츠별로 나눠서 보고 파츠별로 똑같이 만들어야지. 에효"
> 진우: "신발 윗 부분 보면 한 점으로 저렇게 모이게 되잖아. 저건 잘못된거야. ... 이건 고쳐줘." / "D 신발도 저런 식으로 고쳐줘. 지금 아주 좋아. 그 뒤에 A랑 B도 같은 방식으로 고쳐줘"
> 진우: "눈도 꼭짓점 쪽이 되게 몰려있네. 아까 신발 윗 부분 말했던 그거처럼 그것도 고쳐야지"
> 진우: "언리얼에 넣어" / "A도 해줘"

## 무엇이 틀렸었나
1차(`2026-12-20_courier-abc-lowpoly.md`)는 조끼·깃·주머니를 정점 합치기로 줄여서, 삼각형이 잘게 엉킨 그물이었다. fix본은 모든 부위가 크고 고른 사각형이다. 그래서 부위를 하나씩 떼어 fix본 D의 같은 부위와 나란히 보고, 부위마다 fix와 같은 방식으로 다시 만들었다.

## 부위별 방식
| 부위 | fix본 D | 이번 방식 |
|---|---|---|
| 조끼 | 매끈한 얇은 판 1,482 | 위경도 격자를 조끼 바깥 면에 덮고, 조끼가 없는 칸(팔 구멍·앞섶·목)은 비운 뒤 테두리를 다듬고 두께 |
| 몸·머리 | 큐브에서 만든 알 1,154 | 큐브 구 격자를 원본 표면에 맞춤 |
| 팔 | 고리 있는 막대 888 | 캡슐 모양 격자 |
| 다리 | 끝이 열린 원통 1,000 | 끝이 열린 원통 |
| 밑창 | 둥근 상자 1,028 | 큐브 구 격자 |
| 신발 상판 | 원래 그물(윗면 극점) | 큐브 구 격자: 한 점으로 모이는 곳 없음(진우 지적) |
| 양말 | 원래 그물 | 원래 그물 |
| 주머니·덮개·명찰 | 뒤가 열린 상자 | 원래 한 장짜리 격자를 몇 줄마다 남겨 성기게 + 두께, 뒤는 열림 |
| 끈·챙·깃 | | 원래 격자를 성기게 + 두께 |
| 소매·소매 끝단 | | A의 원래 그물. B는 A와 같은 메시라, 같은 번호 정점 위치만 가져옴. C는 한 장짜리 면을 다시 짠 뒤 두께 |
| 눈 | 큐브 구 4×4×4, 한 눈 98 | 큐브 구 4×4×4(98정점)를 눈 자체의 축에 맞춤. 처음엔 UV 구라 위아래 극점이 있었다(진우 지적) |
| 모자 정수리 | 한 겹 반구 279 | 한 겹 반구. 크림색 판은 D처럼 직선 칼선 |

- 색은 면마다(원본의 가장 가까운 면). 가중치도 원본에서 옮겼고, 빈 정점은 0개다.
- 정점 수: A 13,125 / B 17,437 / C 14,117. 원본은 19만 / 66만 / 35만이다.

![C 부위별 1](images/2026-12-20_courier-abc-fixstyle/01_C_parts1.png)
![C 부위별 2](images/2026-12-20_courier-abc-fixstyle/02_C_parts2.png)
![A·B 부위별 1](images/2026-12-20_courier-abc-fixstyle/03_AB_parts1.png)
![A·B 부위별 2](images/2026-12-20_courier-abc-fixstyle/04_AB_parts2.png)
![A](images/2026-12-20_courier-abc-fixstyle/05_A_34.png)
![B](images/2026-12-20_courier-abc-fixstyle/06_B_34.png)
![C](images/2026-12-20_courier-abc-fixstyle/07_C_34.png)
![B 몸통](images/2026-12-20_courier-abc-fixstyle/08_B_torso.png)
![C 모자](images/2026-12-20_courier-abc-fixstyle/09_C_cap.png)

## 신발 극점
fix본 D도 신발 윗면에서 선이 한 점으로 모였다(fix 작업 때 신발은 손대지 않았기 때문이다). 신발 상판을 큐브 구 격자로 바꿨다. 한 짝이 1,410정점에서 892정점이 됐다.
- D도 고쳤다: `scratch/courier_d/Courier_D_AnimSet_v05.blend`(`lp_abc/d_shoes.py`). 신발의 Smooth by Angle도 뺐다. **언리얼의 D는 아직 v04.**

![신발](images/2026-12-20_courier-abc-fixstyle/10_shoe_pole_fixed.png)
![D 신발](images/2026-12-20_courier-abc-fixstyle/11_D_shoes_v05.png)

## 눈 극점
A·B·C 눈을 UV 구로 만들어 위아래에 선 12개가 한 점으로 모였다. fix본 D의 눈은 이미 큐브 구 4×4×4(극점 없음)라 D는 그대로 두고, A·B·C만 같은 격자로 바꿨다.
- B 눈은 원본이 기울어 있고 위가 평평하게 잘린 졸린 눈이라, 축에 맞춘 상자로 맞추면 한쪽이 찌그러졌다. 그래서 눈 정점들의 주축(PCA)으로 돌려서 맞춘다(`prim.fit_oriented`).
- 다른 부위는 그대로고 정점 수 합계도 같다(눈 98 → 98).

![눈](images/2026-12-20_courier-abc-fixstyle/15_eye_pole_fixed.png)
![얼굴](images/2026-12-20_courier-abc-fixstyle/16_eyes_on_face.png)

## 포즈
![A](images/2026-12-20_courier-abc-fixstyle/12_pose_A.png)
![B](images/2026-12-20_courier-abc-fixstyle/13_pose_B.png)
![C](images/2026-12-20_courier-abc-fixstyle/14_pose_C.png)

## 언리얼에 넣음 (B·C·D)
- 내보내기: `ue_export/export_courier_fbx.py`(접두어 B3_/C3_/D3_)와 `export_courier_fparms.py`. 원본은 B v06, C v12, D v05다. 이전 FBX는 `ue_export/_pre_1220`에 있다.
- 정점 수: B 17,437 / C 14,117 / D 12,134. D는 신발이 가벼워져서 13,170에서 줄었다.
- 가져오기: `run_courier_bcd_import_editor.py`(COURIERS=B,C,D)는 SUCCESS였다. 키는 B 168.0 / C 167.9 / D 170.8cm이고 재질 슬롯은 6개다. 애니 28개씩, 재질, 물리 에셋, 1인칭 팔도 다시 만들었다. 에디터는 끝낼 때 죽었지만, 저장은 그 전에 끝났다.
- 이어서 `configure_courier_looks.py`와 `configure_courier_look_carry.py`도 SUCCESS였다.
- 이전 언리얼 에셋 백업: `E:\unreal\.wp-claude\backup\content_1220`(CourierB·C·D·Looks, git에 없는 폴더라서).
- 게임 확인: `scratch/run_look_tests.ps1 -Looks 1,2,3`. 대기·걷기·달리기·들고 걷기·들고 달리기가 정상이다. 손과 손잡이 거리도 이전과 비슷하다(예: D 걷기 20cm).
  - 던지기와 넘어짐은 로그로 확인했다. 그 구간에서 카메라가 벽 뒤로 들어가 화면이 검게 나오는데, 이전 실행도 같았다.
  - 넘어진 뒤 골반 높이가 B -25, C -14, D -22cm로 바닥 아래였다. B·D 잠김은 기존 문제이고, 이번에는 C도 끝에 아래로 내려갔다.
- 영상: `E:\unreal\.wp-claude\devlog_media\2026-12-20_courier-abc-fixstyle\{B,C,D}_ingame_game_speed.mp4`

![B](images/2026-12-20_courier-abc-fixstyle/17_B_ingame.png)
![C](images/2026-12-20_courier-abc-fixstyle/18_C_ingame.png)
![D](images/2026-12-20_courier-abc-fixstyle/19_D_ingame.png)
![1인칭](images/2026-12-20_courier-abc-fixstyle/20_BCD_fp_carry.png)

## 언리얼에 넣음 (A)
A1은 게임 기본 캐릭터다. A1 애니(35개 넘음)는 언리얼에서 스크립트로 만든 것이라, 뼈대와 애니는 그대로 두고 **메시만** 바꿨다.
- 확인: Blender A의 뼈 위치와 언리얼 `SK_Courier_A1_Skeleton`의 기준 포즈가 정확히 같다(Y 부호만 반대). 다만 언리얼 A1 뼈대에는 맨 위에 `A1_Rig` 뼈가 있다. 그래서 내보내기에 `KEEP_RIG_NAME=1` 옵션을 넣어 아마추어 이름을 그대로 둔다.
- 내보내기: `export_courier_fbx.py`, `export_courier_fparms.py`(KEEP_RIG_NAME=1) → `ue_export/A`. 29파츠, 13,125정점, 1인칭 팔 3,248정점.
- 가져오기: 새 `Content/Python/run_courier_a1_lowpoly_import_editor.py`. `V03/SK_Courier_A1`과 `V03/FP/SK_Courier_A1_FPArms`를 기존 뼈대 위에 덮어쓴다.
  - 재질 슬롯 6개는 같은 이름의 예전 재질로 되돌리고, 물리 에셋 `PA_Courier_A1`도 유지한다.
  - 결과: 키 167.8cm(이전 168.0). 파일은 42MB에서 3MB로, 1인칭 팔은 9.7MB에서 0.8MB로 줄었다.
  - 예전 파일 백업: `E:\unreal\.wp-claude\backup\content_1220\CourierA1_V03`. git에도 있다.
- 게임: 대기·걷기·달리기·들기·던지기·넘어짐·일어남이 모두 정상이다.
  - 손과 손잡이 거리: 걷기 9.1cm(이전 9.2), 1인칭 12.2cm(이전 12.1).
  - 넘어진 뒤 골반은 23cm로 바닥 위에 있다.
- 영상: `E:\unreal\.wp-claude\devlog_media\2026-12-20_courier-abc-fixstyle\A_ingame_game_speed.mp4`

![A](images/2026-12-20_courier-abc-fixstyle/21_A_ingame.png)
![A 1인칭](images/2026-12-20_courier-abc-fixstyle/22_A_fp_carry.png)

## 파일
- `scratch/courier_a/Courier_A1_AnimSet_v06_fixstyle.blend` (눈 고친 판. v05는 UV 구 눈)
- `scratch/courier_b/Courier_B_AnimSet_v06_fixstyle.blend` (같음)
- `scratch/courier_c/Courier_C_AnimSet_v12_fixstyle.blend` (같음. v11은 UV 구 눈)
- `scratch/courier_d/Courier_D_AnimSet_v05.blend`
- 스크립트(`scratch/lp_abc/`):
  - `build_lp2.py <X> <원본> <출력>`: 부위별 방식, 목표 정점 수는 `TARGETS`
  - `prim.py`: 큐브 구(축 맞춤 `fit_oriented` 포함), UV 구, 원통을 원본에 맞춤
  - `part_render.py`: 부위만 떼어 렌더하고 통계 출력
  - `d_shoes.py`
- 언리얼: A·B·C·D 모두 넣었다(위).
