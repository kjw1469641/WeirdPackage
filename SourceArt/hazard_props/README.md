# 마당 방해 소품

- `build_yard_props.py`: 택배함, 덫, 로봇 잔디깎이를 만들고 정원 인형을 게임 크기로 맞춘다. 사용법은 파일 맨 위.
- 게임에 넣기: `--export SourceArt/hazard_props/output --box wood --mower old` → `Content/Python/run_yard_props_editor.py`(에디터 실행).
- 질감과 정원 인형: [Poly Haven](https://polyhaven.com) (CC0). `garden_gnome`, `weathered_planks`, `rusty_metal_02`. 다시 받을 때는 2k, `WP_POLYHAVEN` 폴더 아래 자료 이름별 폴더에 `Diffuse/nor_dx/arm.jpg`로 둔다.
- `build_yard_gates.py`: 흰 나무 대문, 손잡이 불꽃, 생울타리 조각 3종, 감지 센서. `--export SourceArt/hazard_props/output` → `Content/Python/run_yard_gates_editor.py`(에디터 실행). 받은 자료는 쓰지 않는다(시안 사진 `--shots`만 Poly Haven을 쓴다).
- `build_villa_floors.py`: 빌라 복도의 갈라진 바닥, 무너진 바닥(가장자리·판자·어둠), 젖은 바닥(웅덩이·천장 얼룩·표지판). 시안 `--shots`, `--export SourceArt/hazard_props/output` → `Content/Python/run_villa_floors_editor.py`(에디터 실행). Poly Haven `cracked_concrete`, `WetFloorSign_01`, `weathered_planks`, `rusty_metal_02`를 쓴다.
- `build_guard_dog.py`: 경비견(Fab Realistic Labrador를 줄이고 털 무늬를 구움), 목줄 3종, 동작, 개집. 시안 `--shots`, `--export SourceArt/hazard_props/output --parts mesh,bake,anims,kennel` → `Content/Python/run_guard_dog_editor.py`(에디터 실행). 받은 원본은 `E:/unreal/.wp-claude/downloads/labrador`에 두고 커밋하지 않는다(재배포 금지).
