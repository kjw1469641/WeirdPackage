# B·C·D 팔 올리면 옷이 찢어져 보임: 모델 문제가 아니라 미리보기 조명 (2026-12-10)

> 진우: "지금 캐릭터들 추가 했거든? 괜찮나 봐바" → (점검 결과를 보고) "옷 찢어짐부터"

## 한 줄 요약
언리얼 미리보기에서 던지기·점프 때 조끼에 검은 구멍이 나고 소매가 떠 보였다. 조사해 보니 **옷은 멀쩡했다.** 앞으로 내민 팔의 그림자가 조끼에 떨어졌는데, 미리보기 장면은 아래쪽 하늘이 검고 빛이 거의 카메라 쪽에서 와서 그 그림자가 새까맣게 나온 것이다. 창고 맵 조명에서는 A1과 똑같이 보인다. 고친 것은 없다.

## 처음 본 것
![미리보기 던지기](images/2026-12-10_courier-vest-check/01_preview_throw.png)

왼쪽부터 D, C, B. 조끼와 몸에 검은 얼룩이 있고, D 소매 끝이 초승달처럼 떠 보인다.

![D 확대](images/2026-12-10_courier-vest-check/02_preview_throw_D_zoom.png)

확대해 보니 검은 영역 안에 주머니 테두리가 그대로 있다. 구멍이 아니라 어두운 표면이다.

## 가른 순서
| 확인 | 결과 | 뜻 |
|---|---|---|
| Blender에서 같은 프레임(던지기 12, 점프 9) 렌더 | 세 캐릭터 모두 멀쩡함 | 스키닝 가중치 문제가 아님 |
| Blender에서 뒷면을 안 그리게(언리얼처럼) 렌더 | 조끼·소매 멀쩡함 (B 머리만 안쪽이 보임, 내보낼 때 이미 뒤집음) | 면 방향 문제가 아님 |
| 모디파이어 조사 | 아마추어 + 서브디비전뿐, 부피 보존(DQS) 없음 | Blender와 언리얼 변형이 같음 |
| 언리얼 무조명 촬영 | 옷 전부 멀쩡, 소매가 팔을 감쌈 | 지오메트리는 정상, 조명 문제 |
| B에 A1 게임 머티리얼을 씌움 | 얼룩 그대로 | 머티리얼 문제가 아님 |
| VSM 끔 / VSM 캐시 끔 / Lumen HW RT 끔 | VSM을 끌 때만 사라짐 (CSM은 팔 그림자를 못 그림) | 실제 팔 그림자 |
| **창고 맵(게임 조명)에 A1과 같이 세움** | B·C·D도 A1처럼 보임, 얼룩·찢어짐 없음 | 미리보기 장면 탓 |

![Blender D](images/2026-12-10_courier-vest-check/03_blender_D_throw.png)
![Blender B 뒷면 안 그림](images/2026-12-10_courier-vest-check/04_blender_B_throw_cull.png)
![언리얼 무조명](images/2026-12-10_courier-vest-check/05_ue_throw_unlit.png)
![A1과 게임 머티리얼 B](images/2026-12-10_courier-vest-check/06_ue_throw_A1_and_gamemat.png)

왼쪽부터 B(A1 머티리얼), A1, D, C, B. A1은 팔을 위로 들어 조끼 앞을 가리지 않아서 그림자가 안 생겼을 뿐이다.

![VSM 끔](images/2026-12-10_courier-vest-check/07_ue_throw_novsm.png)

## 게임 조명 (창고 맵, 저장 안 함)
![창고 던지기](images/2026-12-10_courier-vest-check/08_warehouse_throw.png)
![창고 점프](images/2026-12-10_courier-vest-check/09_warehouse_jump.png)

왼쪽부터 A1, D, C, B. 씬 캡처라 자동 노출이 없어 전체가 어둡다. 네 캐릭터가 같은 정도로 어둡고, 찢어진 곳은 없다.

## 도구
- `E:/unreal/.wp-claude/scratch/vest_fix/`
  - `render_pose.py`: Blender에서 손이 가장 높은 프레임을 찍는다. `RP_CULL=1`이면 뒷면을 그리지 않는다.
  - `diag_mods.py`, `open_meshes.py`: 모디파이어, 가중치 수, 열린 메시 조사.
  - `ue_check.py`: `run_courier_bcd_preview_editor.py`를 복사해 고친 것이다. A1을 같이 세우고, 무조명 촬영, 콘솔 명령(`UEC_CMDS`), 게임 맵(`UEC_MAP`, `UEC_ORIGIN`)을 지원한다. 원본 스크립트는 건드리지 않았다.
- 원본 미리보기 장면은 하늘이 반만 있고 아래가 검정이다. 캐릭터 그림자를 볼 때는 무조명이나 게임 맵으로 같이 확인해야 한다.

## 남은 것
- 점검 때 나온 나머지는 그대로 남아 있다: 정점 수(B 66만, C 35만, D 30만), 유니폼 색 `Param` 없음, 물리 에셋 없음, 1인칭 팔 없음, 게임 연결 안 됨.
