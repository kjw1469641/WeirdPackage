# A·B·C 로우폴리: 면 색 방식으로 맞추기 (2026-12-19~20)

> 진우: "음 그런거라면 지금처럼 면으로 가도 될 것 같은데? 왜 이걸 고민했냐면 아직도 풀이 버거워."
> 진우: "ㅇㅋㅇㅋ 면으로 하는걸로 하고 해줘."

D 때처럼 정점을 크게 줄이고, 색은 면마다 칠하는 방식이다. 단추와 리벳은 D처럼 뺐다.
D는 다른 분이 손으로 다시 짠 fix 파일이 있었지만 A·B·C는 없어서, 부위마다 **자동으로** 다시 짰다.

| | 원본(내보낼 때 기준) | 지금 게임에 들어간 것 | **새 로우폴리** |
|---|---|---|---|
| A | 191,563 | (예전 A1 그대로) | **17,020** |
| B | 662,646 | 94,432 | **16,835** |
| C | 351,732 | 120,319 | **16,798** |
| D(참고) | 302,082 | | 13,170 |

![A](images/2026-12-20_courier-abc-lowpoly/01_A_34.png)
![B](images/2026-12-20_courier-abc-lowpoly/02_B_34.png)
![C](images/2026-12-20_courier-abc-lowpoly/03_C_34.png)

## 부위마다 고른 방법 (`scratch/lp_abc/build_lp.py`)
| 방법 | 어디에 | 왜 |
|---|---|---|
| **QuadriFlow** (고른 사각형으로 다시 짜기) | 머리, 몸, 팔, 눈, 양말, 소매 끝단 등 둥근 덩어리 | 원본과 차이가 평균 0.1cm 이하이고 그물이 깔끔하다 |
| **정점 합치기**(Decimate) | 조끼, 깃, 챙, 주머니, 신발, 밑창 등 얇거나 각진 부위 | QuadriFlow는 얇은 테두리를 뭉개서 우툴두툴해졌다. 합치기는 테두리를 지킨다(차이 0.1cm 이하) |
| **원래 그물** | 모자 정수리(세 캐릭터 같은 모자) | A 파일에 쪼개기 전 그물(1,154정점)이 남아 있다. B·C 모자는 같은 그물을 머리에 맞춰 변형한 것이라, 같은 번호 정점 위치만 가져왔다. 크림색 판 경계가 그물 선과 딱 맞는다 |
| 그대로 | 다리, 모자 마크 | 다리는 원래 가볍고, 줄이면 무릎에서 구겨졌다 |

- 왼쪽·오른쪽 부위는 같은 방법을 쓴다.
- 조끼는 가장 눈에 띄는 옷이라 면을 2배로 줬다. 1배일 때는 목 뒤에 줄무늬가 생겼다.
- 신발은 처음엔 QuadriFlow였는데, 상판과 밑창 경계가 원본보다 각져서 합치기로 바꿨다. D 때 진우가 지적한 부분이다.
- **음영:** 원본의 노멀(표면 방향)을 로우폴리에 옮겼다. 그래서 길게 늘어난 삼각형이 있어도 원본처럼 매끈하게 보인다. B 머리는 원본이 안팎이 뒤집혀 있어서 노멀을 옮길 때도 뒤집었다.
- **가중치:** D와 같은 방식이다. 원본 표면에서 가장 가까운 점의 뼈 가중치를 섞었고, 뼈는 최대 4개다. 빈 정점은 0개다.
- **옛 메시:** 숨긴 컬렉션 `OLD_HighPoly`로 옮겼다. 내보낼 때는 빠진다.

![A 몸통](images/2026-12-20_courier-abc-lowpoly/04_A_torso.png)
![B 몸통](images/2026-12-20_courier-abc-lowpoly/05_B_torso.png)
![C 몸통](images/2026-12-20_courier-abc-lowpoly/06_C_torso.png)
![B 모자](images/2026-12-20_courier-abc-lowpoly/07_B_cap.png)
![B 신발](images/2026-12-20_courier-abc-lowpoly/08_B_feet.png)
![A 목 뒤](images/2026-12-20_courier-abc-lowpoly/09_A_neckback.png)

## 포즈 확인
걷기, 들기, 달리기, 던지기, 쓰러짐 포즈로 원본과 비교했다. 굽는 모양이 같다.

![A](images/2026-12-20_courier-abc-lowpoly/10_pose_A.png)
![B](images/2026-12-20_courier-abc-lowpoly/11_pose_B.png)
![C](images/2026-12-20_courier-abc-lowpoly/12_pose_C.png)

- C가 달릴 때 허벅지에 주름처럼 보이는 줄은 Blender 렌더러의 그림자 문제다. 그림자를 끄면 사라진다. 언리얼에서 다시 본다.

## 겪은 것
- **QuadriFlow가 작은 부위를 거부함:** 미터 단위로 작은 메시는 "manifold가 아니다"라며 거부했다. 100배로 키워 돌리고 다시 줄이면 된다.
- **Decimate 정점 그룹:** 그룹에 든 정점이 줄어드는 쪽이다. 색 경계 정점을 지키려면 그 정점들만 빼야 한다.
- **원본 조끼 안의 떠 있는 점:** A 조끼에는 면 없는 점이 1,328개 있었다. 이것 때문에 "11cm 빠짐"이 잘못 나왔다.
- **`materials.clear()`:** 메시를 만든 뒤에 부르면 면 재질 번호가 지워진다. 슬롯을 먼저 넣어야 한다.
- **`bmesh.ops.unsubdivide`:** 쪼개기를 원래 선과 어긋나게 되돌려서 색 경계가 톱니가 됐다. 그래서 모자는 원래 그물을 쓰는 방식으로 바꿨다.

## 파일
- `scratch/courier_a/Courier_A1_AnimSet_v04_lp.blend`: 원본은 `E:\ETC\Character\Courier_A1_BasicAnimations_v03.blend`. 이 파일에는 애니가 13개만 있다. 게임의 A1 애니는 언리얼에 따로 있다.
- `scratch/courier_b/Courier_B_AnimSet_v04_lp.blend`: 원본은 `Courier_B_AnimSet_v03.blend`.
- `scratch/courier_c/Courier_C_AnimSet_v10_lp.blend`: 원본은 `Courier_C_AnimSet_v09.blend`.
- 스크립트(`scratch/lp_abc/`):
  - `build_lp.py <X> <원본> <출력>`: 환경변수 `LP_MUL`(부위별 배수, 기본 `Vest=2`), `LP_NORMALS`
  - `render.py`: `RV_VIEWS`, `RV_ACTION`, `RV_NOSHADOW`
- 언리얼에는 아직 넣지 않았다.
