# 넘어질 때 바닥에 잠기는 문제 고침 (2026-12-20)

> 진우: (다음 할 일 후보 중에서) "잠김 고치기"

## 한 줄 요약
원인은 엔진 쪽이었다. 네 캐릭터 모두 뼈대 맨 위 뼈에 100배 크기가 들어 있다(블렌더의 미터 단위 리그). 이런 뼈대로 래그돌을 하면 언리얼이 그 크기로 두 번 나눠서, 화면에 그려지는 몸이 실제 물리 몸체보다 골반 높이만큼(B 62cm, A 45cm) 몸의 발 쪽 방향으로 밀려 있었다. 물리 몸체는 바닥 위에 제대로 있었고 보이는 몸만 바닥 아래로 들어간 것이다. 일어날 때도 그 밀린 자세에서 시작해서 "잠겼다가 올라오는" 것처럼 보였다. 맨 위 뼈에 충돌 없는 작은 몸체를 붙여 골반에 고정했더니 네 캐릭터 모두 몸이 바닥 위에 눕고 바닥 위에서 일어난다. 메시와 애니는 다시 가져오지 않았다.

영상: `E:\unreal\.wp-claude\devlog_media\2026-12-20_ragdoll-sinking\`
- `ABCD_ragdoll_fixed_quarter.mp4`: 고친 뒤 A·B·C·D가 넘어졌다 일어나는 장면(2×2, 1/4 속도)
- `<A|B|C|D>_ragdoll_quarter.mp4`: 캐릭터별

## 전 / 후
고치기 전(12-15, B): 누운 몸이 바닥에 파묻혀 머리만 보인다.
![전 B](images/2026-12-20_ragdoll-sinking/01_before_B.png)

고친 뒤 B: 넘어져 바닥 위에 엎드렸다가 그대로 일어난다.
![후 B](images/2026-12-20_ragdoll-sinking/02_after_B.png)

C, D, A도 같다(D는 상자에 조금 가렸지만 기록상 바닥 위).
![후 C](images/2026-12-20_ragdoll-sinking/03_after_C.png)
![후 D](images/2026-12-20_ragdoll-sinking/04_after_D.png)
![후 A](images/2026-12-20_ragdoll-sinking/05_after_A.png)

## 어떻게 찾았나
- 처음엔 B의 물리 몸체가 몸보다 가늘어서라고 의심했다. Blender에서 메시가 몸체 밖으로 얼마나 나오는지 쟀더니 네 캐릭터 모두 최대 3~4cm라서 아니었다(`scratch/sink/body_fit.py`).
- 테스트용 기록 `-WPRagdollProbe`를 넣었다. 넘어지는 순간부터 일어난 뒤 1.5초까지, 골반 **뼈**와 골반 **물리 몸체**의 바닥 위 높이를 프레임마다 남긴다.
  - 고치기 전(B): 넘어진 다음 프레임에 몸체 64cm인데 뼈 2.5cm. 차이는 B 골반 높이 62.5cm였다. A도 41/2(차이 45).
  - 이 차이를 엔진 코드(`PhysAnim.cpp` `PerformBlendPhysicsBones`)에서 따라가 보면, 맨 위 뼈 크기로 한 번 나눈 값을 다시 한 번 나눈다. 맨 위 뼈에 물리 몸체가 있으면 이 계산을 타지 않는다.
- 고친 뒤: 네 캐릭터 모두 넘어지는 동안 내내 뼈와 몸체 차이 0.1~0.2cm. 누웠을 때 골반·머리·발이 바닥 위(B 골반 15, 발 7cm).

## 바꾼 것
- C++
  - `UCourierEditorTools::AddRagdollRootAnchor`: 맨 위 뼈에 반지름 3cm 구, 충돌 끔, 1kg, 골반과 완전 고정 관절.
  - `UCourierEditorTools::DescribeRagdoll`: 몸체·관절 목록(Python 확인용).
  - `AWeirdPackageCharacter::LogRagdollProbe`(`-WPRagdollProbe`일 때만).
  - 쇼케이스 카메라: 벽에 막히면 막히지 않은 쪽(오른쪽, 왼쪽, 뒤)에서 찍는다. 넘어진 동안에는 골반을 본다.
- 에셋: `PA_Courier_A1`·`B`·`C`·`D`에 고정 몸체(`configure_courier_ragdoll_root_anchor.py`, SUCCESS). 이전 파일은 `E:\unreal\.wp-claude\backup\pa_1220`.
- 물리 에셋을 다시 만드는 스크립트(`configure_courier_bcd_physics.py`, `configure_courier_physics_asset.py`)도 끝에 고정 몸체를 붙이므로, 다시 가져와도 유지된다.
- 조사용(읽기 전용): `audit_courier_physics_detail.py`, `audit_courier_bone_scale.py`, `audit_warehouse_floor.py`.

## 남은 것
- 근본적으로는 뼈대에 100배 크기가 없는 게 맞다. 지금 방식은 그 위에 덧댄 것이다. A1 뼈대를 바꾸면 언리얼에서 만든 A1 애니를 다시 맞춰야 해서 하지 않았다.
- 들기 손 거리(3인칭 걷기): A 11, B 19, C 31, D 20cm. 고정 몸체 전후 B는 같았다(19.1 → 19.2). C가 큰 것은 12-20 새 메시 이후 값이라 이번 일과는 별개다.
