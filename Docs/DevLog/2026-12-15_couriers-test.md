# B·C·D 게임 테스트: 걷기·들기·던지기·넘어지기 (2026-12-15)

> 진우: (B·C·D로 걷기·들기·넘어지기 테스트해서 맞출까) "응, 테스트해"

## 한 줄 요약
호스트 1명과 클라이언트 1명을 띄워서 클라이언트를 A1·B·C·D로 차례로 바꾸고 같은 순서로 움직이게 했다. 순서는 대기, 걷기, 달리기, 상자 들고 걷기·달리기, 던지기, 넘어지기, 일어나기다. 네 캐릭터 모두 끝까지 해냈고, 호스트 화면에도 같은 캐릭터로 보였다(복제 확인). 손이 상자에 덜 닿던 것은 팔 늘어나는 한도를 캐릭터마다 정해 많이 줄였다. B·D는 일어나는 순간 몸이 바닥 아래로 잠기는 문제가 남았다.

영상: `E:\unreal\.wp-claude\devlog_media\2026-12-15_couriers-test\`
- `showcase_<A1|B|C|D>.mp4`: 호스트 화면, 게임 속도
- `fp_carry_<B|C|D>.mp4`: 들고 있는 동안의 1인칭

![C](images/2026-12-15_couriers-test/01_C_showcase.png)
![D](images/2026-12-15_couriers-test/02_D_showcase.png)

## 손이 상자에 닿는가
상자 위치는 카메라 기준이고, 팔이 닿는 거리는 A1 팔 길이(어깨~손목 62cm)를 기준으로 한다. B·C·D는 팔이 훨씬 짧다(B 45, C 28, D 35cm). 그래서 손이 손잡이에서 떨어져 있었다. 데이터 에셋에 캐릭터별 들기 값(`CarryReach`, `CarryReachPivotForward`, `MaxArmStretch`, `FirstPersonArmStretch`)을 추가했다. 팔 늘어나는 한도는 B 1.5/2.4, C 2.3/3.0, D 1.9/2.8배(3인칭/1인칭)로 정했다(`configure_courier_look_carry.py`).

손과 손잡이 사이 거리(걷기, 평균 cm):

| | 3인칭 처음 → 지금 | 1인칭 처음 → 지금 |
|---|---|---|
| A1 | 9 | 12 |
| B | 25 → 15 | 25 → 20 |
| C | 44 → 23 | 46 → 31 |
| D | 33 → 19 | 36 → 20 |

![D 1인칭](images/2026-12-15_couriers-test/03_D_fp_carry.png)
![B 1인칭](images/2026-12-15_couriers-test/04_B_fp_carry.png)

1인칭에서 D·C는 상자 양옆에 손이 보인다. B는 들고 있는 동안 손이 화면에 거의 안 보인다.

## 넘어질 때 바닥에 잠김 (남은 문제)
![B](images/2026-12-15_couriers-test/05_B_sinking.png)
![D](images/2026-12-15_couriers-test/06_D_sinking.png)

- B 머리 물리 몸체가 실제 머리(폭 80cm)보다 작았다. 반지름을 1.25배로 넓혔다(`configure_courier_bcd_physics.py` `HEAD_WIDEN`).
- 그래도 B·D는 누워 있다가 일어나는 순간 몸이 바닥 아래로 잠겼다가 올라온다. 누워 있는 동안의 로그(머리 37~56cm, 골반 1~13cm)는 바닥 위다. 그래서 일어날 때 누운 자세와 선 자세를 뼈별로 섞는 단계(`EndCourierRagdoll`의 스냅샷 + `RecoverBlend`)가 원인으로 보인다.
- A1에는 루트와 골반 사이에 `a1_rig` 뼈가 있고 B·C·D에는 없다. C는 잠기는 장면이 안 보였다. 아직 확인하지 못했다.

## 테스트 도구
- `-WPCourierLook=N`: 서버가 모든 플레이어를 캐릭터 N으로 바꾼다(`UCourierStatsComponent::LoadRunState`).
- `-WPAnimShowcase` 끝에 던지기(클라이언트)와 넘어뜨리기(호스트 `PlayRagdoll`)를 붙였다.
- `scratch/run_look_tests.ps1 [-Looks 0,1,2,3]`: 캐릭터마다 쇼케이스를 돌리고 결과를 `scratch/showcase/look_N`에 모은다.
- `scratch/pick_sheet.ps1`: 프레임 시퀀스에서 골라 모아 보기.
