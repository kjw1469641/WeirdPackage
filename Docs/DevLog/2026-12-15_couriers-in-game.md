# B·C·D를 게임에: 창고 옷장에서 고르기 (2026-12-15)

> 진우: (B·C·D 다음 할 일로) "게임에 연결"
> 진우: (캐릭터 정하는 방식) "창고에서 직접 고르기", (1인칭 팔) "캐릭터마다 만들기"
> 진우: (빌드) "너가 해줘"

## 한 줄 요약
창고 입구 벽의 옷장에서 [E]를 누를 때마다 택배원 A(A1)→B→C→D 순서로 바뀐다. 몸, 애니메이션, 래그돌, 1인칭 팔, 어깨 위치가 함께 바뀐다. 고른 캐릭터는 다른 플레이어에게도 보이고, 맵을 옮기거나 실패해도 유지된다. 매점 염색도 바뀐 몸에 다시 입혀진다.

![정면 A1, B](images/2026-12-15_couriers-in-game/01_front_A1_B.png)
![정면 C, D](images/2026-12-15_couriers-in-game/02_front_C_D.png)

자동 테스트 `-WPLookShot`: 게임에서 네 캐릭터를 차례로 입고 파랗게 염색해 정면에서 찍었다. 오른쪽에 옷장과 "옷장" 안내판이 보인다.

![1인칭 A1, B](images/2026-12-15_couriers-in-game/03_fp_A1_B.png)
![1인칭 C, D](images/2026-12-15_couriers-in-game/04_fp_C_D.png)

같은 테스트의 1인칭 화면이다. 팔은 캐릭터마다 자기 것이다.

## 어떻게 되어 있나
| 부분 | 내용 | 위치 |
|---|---|---|
| 캐릭터 데이터 | 메시(물리 에셋 포함), 1인칭 팔, 어깨, 클립 26개, 걷기·달리기 클립 속도 | `Player/CourierLookDefinition.h`, `Content/Character/CourierLooks/DA_CourierLook_<X>` |
| 목록 | `BP_DeliveryCharacter.CourierLooks` = A1, B, C, D | `AWeirdPackageCharacter::CourierLooks` |
| 고른 번호 | `FCourierUpgradeState::CourierLook`: 매점 상태와 같이 복제되고 맵을 옮겨도 남는다. 실패해도 유니폼 색처럼 남는다 | `CourierUpgradeState.h`, `UCourierStatsComponent::SetCourierLook` |
| 바꾸기 | 메시를 바꾸면 애니 인스턴스가 새로 시작하고, 그 캐릭터 클립을 읽는다(같은 뼈대일 때만). 재질 덮어쓰기를 비운 뒤 염색을 다시 입힌다 | `AWeirdPackageCharacter::ApplyCourierLook`, `UCourierAnimInstance::ApplyLookClips` |
| 옷장 | [E]로 다음 캐릭터. 안내 문구는 "택배원 B(으)로 바꾸기 [E]"이고 서버에서 처리한다 | `Gameplay/Shop/CourierWardrobe.h/.cpp`, 맵의 `CW_Wardrobe`·`CW_Sign` |
| 물리 에셋 | 뼈마다 캡슐, B 18개·C·D 20개 | `configure_courier_bcd_physics.py` |
| 1인칭 팔 | 원본 Blender에서 팔·소매 오브젝트만 몸과 같은 설정으로 내보냄(B 2.8만, C·D 3만 정점) | `scratch/ue_export/export_courier_fparms.py`, `run_courier_bcd_fparms_editor.py` |

B·C·D를 다시 가져오면(`run_courier_bcd_import_editor.py`) 재질, 물리 에셋, 1인칭 팔이 자동으로 다시 만들어진다. 데이터 에셋과 옷장은 `configure_courier_looks.py`가 만든다.

## 캐릭터마다 잰 값
| | 걷기/달리기 발 속도 | 클립 속도(A1 비율 1.75배/1.5배) | 어깨(메시 공간, cm) |
|---|---|---|---|
| A1 | 97/208 | 170/310 | (0, 32, 119.5) |
| B | 127/308 | 222/459 | (0, 16.1, 97.9) |
| C | 105/259 | 184/386 | (-1.7, 28.8, 95.0) |
| D | 120/295 | 210/440 | (2.1, 36.0, 106.0) |

## 아직 확인 못 한 것
- 게임에서 걷기, 들기, 던지기, 넘어지기(래그돌)를 B·C·D로 해 보지 않았다. 대기 자세와 1인칭 대기 팔만 봤다.
- 멀티플레이 복제는 코드상으로는 매점 상태와 같은 길이지만 두 명으로 해 보지는 않았다.
- 카메라 높이, 들기 거리, 손 IK 수치는 A1 값 그대로다. D의 1인칭 손이 커 보인다.
