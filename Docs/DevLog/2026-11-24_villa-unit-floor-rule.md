# 빌라 호수와 층: 기본 일치 + 가끔 어긋남 (2026-11-24)

## 한 줄 요약
빌라 호수와 실제 층의 규칙이 기록마다 엇갈려 있었다. 10-29에는 "무관"(Codex 시기), 11-05에는 "일치"(Claude 제안 승인)였다. 진우가 "기본 일치 + 가끔 어긋남"으로 정했다. 라운드 구간별 확률(1~2: 0%, 3~4: 15%, 5 이상: 30%)로 주문 호수가 다른 층(어느 층이든) 문에 붙는다.

## 진우의 말 (원문)
> "호수·층 규칙" (열린 문제 중 다음 작업으로 고름)

질문 창 답:
- 규칙: **"기본 일치 + 가끔 어긋남"** (다른 선택지: 지금처럼 일치 / 호수와 층 무관)
- 확률과 범위: **"조금씩 + 어느 층이든"** (0 / 15 / 30%, 어긋날 때는 어느 층이든)

> "네가 빌드해"

참고(예전 결정, `Docs/Claude/history/00_planning_foundation.md` (a)):
- 10-29: "빌라 내부가 뒤틀린거니까 30- 호들이 1층에 있을 수도 있고 뭐 2층 4층 갈 수도 있을 것 같아."
- 11-05: Claude 제안 "2층이면 2xx호처럼 실제 층을 따르고 … 일부러 틀린 번호는 나중에 이상 모듈이나 '바뀌는 문패' 방해 요소로"에 "ㅇㅋㅇㅋ 일단 그렇게 수정해주라."

## 한 일
- `FDeliveryWorldBand::MisplacedUnitChance`(라운드 구간 표)와 `UVillaGenerationDefinition::MisplacedUnitChance`를 추가했다. `MakeRoundDefinition`이 구간 값을 빌라 정의로 넘긴다.
- `AVillaLayoutGenerator::AssignDeliveryAddresses`
  - 주문 주소마다 확률을 뽑는다. 걸리면 라벨 층이 아닌, 빈 문이 남은 다른 층 아무 데나 고른다.
  - 의도한 어긋남은 "라벨 층에 문이 없음" 경고로 처리하지 않는다. 대신 `Villa: … placed on floor N on purpose` 로그를 남긴다.
  - 확률이 0이면 뽑기 자체를 하지 않는다. 그래서 같은 시드면 예전과 똑같은 빌라가 나온다(라운드 1~2).
  - 창고 라벨 없이 빌라만 생성할 때도 같은 확률로 문패 층이 어긋난다. 에디터 검증용이기도 하다.
  - 가짜 문(디코이) 번호는 그대로다.
- 데이터: `configure_misplaced_unit_chance.py`(새 파일)로 `DA_Round_Test` 구간 6개에 0 / 0.15 / 0.30 / 0.30 / 0.30 / 0.30을 넣었다. 구간마다 글자로 내보내 이 칸만 바꾸고, 다른 칸이 같은지 비교한 뒤 저장했다. `configure_delivery_world_bands.py`에도 같은 값을 넣어, 구간 표를 다시 써도 유지되게 했다.
- 검증: `verify_villa_misplaced_units.py`(새 파일, 읽기 전용).

## 결과
| 검증 | 결과 |
|---|---|
| 라운드 표 적용 | 1~2: 0.00, 3~4: 0.15, 5~6·7~8·9~10·11+: 0.30, SUCCESS |
| 어긋남, 확률 0 (빌라 2~3층, 주문 9개, 시드 30) | 주문 호수 0/270, 디코이 0/300, 결정론 불일치 0 |
| 어긋남, 확률 0.3 | 주문 호수 67/270(25%), 디코이 0/300, 결정론 불일치 0 |
| 어긋남, 확률 1 | 주문 호수 270/270(100%), 디코이 0/300, 결정론 불일치 0 |
| 기존 `verify_villa_determinism` | 60개 불일치 0 |
| 기존 `verify_villa_door_capacity` | 실패 0 |

- 0.3에서 25%로 조금 낮게 나오는 건, 걸려도 반층 문이 원래 층에 걸쳐 있는 경우를 "어긋남"으로 세지 않기 때문으로 보인다(추정).

## 사진
- 없음. 생성 규칙만 바뀌었고 결과는 검증 수치로 확인했다. 나중에 PIE나 렌더로 다른 층에 붙은 호수 문을 찍어 두면 좋다.

## 버린 시도
- 검증 스크립트 첫 실행이 오류로 끝났다. 언리얼 Python에서 `bHalfFloor`의 이름은 `half_floor`인데 `b_half_floor`로 썼다. 고쳐서 다시 돌렸다.

## 실제 게임 경로 확인 (라운드 5 자동 테스트, 진우: "확인해줘")
- 시작 라운드를 명령줄 `-WPStartRound=5`로 바꿀 수 있게 했다(`AWeirdPackageGameMode::InitGame`, BP의 `DebugStartRound`와 같은 동작). 빌라가 주문 호수마다 붙인 문의 층을 로그로 남긴다(`Villa unit 304 (Delivery_11): door on floor 3`, 다른 층이면 `[other floor]`).
- 2회 실행(라운드 5, 어긋남 30%). 마지막 배치 기준:
  - 1회차: 빌라 주문 9개 중 4개가 다른 층(306호 → 2층, 202호 → 1층, 205호 → 3층, 305호 → 1층).
  - 2회차: 8개 중 0개.
  - 합쳐서 4/17 = 24%.
- 배치 시도가 여러 번 로그에 찍힌다. 빌라 생성기는 디코이가 모자라면 다른 배치로 다시 시도하는데, 마지막 시도가 실제 배치다.
- 배송은 4/4와 3/3. 라운드가 끝나고 창고로 돌아오면 라운드 6이 됐다. 라운드 5의 큰 동네·방해 요소에서도 테스트 전체가 통과했다.

## 확인 안 된 것
- PIE로 진우가 확인하지 않았다.
- 플레이어가 어긋난 호수를 찾을 단서(층 안내 등)는 없다. 그대로 둘지는 진우가 정할 일이다.

## 관련 파일
- `Source/WeirdPackage/Core/Data/DeliveryWorldBand.h`, `Gameplay/Data/VillaGenerationDefinition.h`, `Gameplay/Villa/VillaLayoutGenerator.cpp`
- `Content/DA/DA_Round_Test.uasset`
- `Content/Python/configure_misplaced_unit_chance.py`, `configure_delivery_world_bands.py`, `verify_villa_misplaced_units.py`
