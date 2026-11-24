# 바닥 함정 길이를 지금 이동 속도에 맞춤 (2026-11-24)

## 한 줄 요약
PIE 미확인 항목을 정리하다 발견했다. 걷기·달리기를 500/800에서 300/500으로 바꾼(11-19) 뒤 빌라 바닥 함정 길이(520~600cm)를 그대로 두어서, 달려도 넘을 수 없는 길이가 돼 있었다. 340 / 365 / 395cm로 줄였다. 같이 걸렸던 잔디깎이와 경비견은 진우가 그대로 두기로 했다.

## 진우의 말 (원문)
> "PIE 정리"

> "바닥 함정 길이만 고치면 될 것 같고 나머지 두 개는 괜찮아 저 상태도." (잔디깎이 400/540/660, 경비견 220/280/340)

> "네가 빌드해"

## 한 일
- `audit_jump_and_trap_lengths.py`(새 파일, 읽기 전용): 캐릭터 BP의 점프 값과, 빌라 생성기 BP 및 맵에 놓인 생성기의 구멍 길이를 읽는다.
  - 점프 속도 420, 중력 1배라 0.86초 동안 떠 있다. 그대로 계산하면 걸으며 257cm, 달리며 429cm를 간다.
  - 뛸 때와 착지할 때의 몸 폭(약 70cm)을 더하면, 넘을 수 있는 구멍은 걸어서 약 325cm, 달려서 약 500cm다.
  - BP와 맵 두 곳(L_Villa, L_Neighborhood) 모두 코드 기본값을 그대로 쓰고 있었다.
- `AVillaLayoutGenerator::FloorTrapLengthByLevel` 520/560/600 → **340/365/395**.
  - 예전 값이 "걸어서 넘는 한계"와 "달려서 넘는 한계" 사이 어디쯤이었는지(8% / 24% / 40%)를 그대로 지금 한계에 옮겼다.
  - 무너진 바닥(900~980)은 지금도 점프로 못 넘어서 그대로 뒀다.
- `verify_villa_hazards.py`
  - 점프 한계 `JUMP_REACH`를 780에서 500으로 바꿨다.
  - `WALK_JUMP_REACH` 325를 추가했다. 바닥 함정이 걸어서도 넘을 만큼 짧으면 오류로 잡는다.

## 결과
| 확인 | 결과 |
|---|---|
| BP 기본값, L_Villa, L_Neighborhood 생성기 | 모두 (340, 365, 395) |
| `verify_villa_hazards` (R3-4·5-6·9-10·11+, 시드 20) | 방해 40/60/100/120개 모두 배치, **오류 0** |

## 사진
- 없음(값 변경). PIE에서 실제로 달려서 넘어지는지 봐야 한다(`DebugForcedVillaHazards`에 FloorTrap).

## 확인 안 된 것
- PIE로 직접 넘어 보지 않았다. 계산은 평평한 바닥에서 공중 조종을 하지 않는다고 본 것이다(공중 조종 0.05).

## 관련 파일
- `Source/WeirdPackage/Gameplay/Villa/VillaLayoutGenerator.h`
- `Content/Python/verify_villa_hazards.py`, `Content/Python/audit_jump_and_trap_lengths.py`
- `Docs/Claude/PIE_CHECKLIST.md` 0번 표
