# 몸 단면 파일을 프로젝트 안으로 (2026-11-24)

## 한 줄 요약
걷기·팔 애니를 만드는 스크립트가 임시 폴더(`E:\unreal\.wp-claude\scratch\body_profile.json`)의 몸 단면 파일을 읽고 있었다. 이 파일을 프로젝트 안 `Content/Python/data/body_profile.json`으로 옮겨, 임시 폴더를 지워도 스크립트를 다시 돌릴 수 있게 했다.

## 진우의 말 (원문)
> "body_profile 옮기기" (열린 문제 중 다음 작업으로 고름)

## 한 일
- `Content/Python/data/body_profile.json`: 복사했다. SHA-1이 원본과 같다(`2c46467…`). git 제외 대상이 아니다.
- `courier_anim_lib.py`: `load_body_profile()`의 기본 경로를 스크립트 옆 `data/body_profile.json`으로 바꿨다(`BODY_PROFILE_PATH`).
- `blender_courier_body_profile.py`: 설명에 출력 위치를 이 경로로 적었다.
- `verify_body_profile.py`(새 파일, 읽기 전용): 새 경로에서 읽는지와, 대기 자세 팔이 몸 밖에 있는지(걷기·팔 스크립트가 쓰는 검사)를 확인한다.

## 결과
- `[BodyProfile] path=E:\unreal\WeirdPackage\Content\Python\data\body_profile.json slices=83 z=1..169`
- 대기 자세 팔이 몸 안으로 들어간 깊이: 좌우 모두 위팔 0.00, 아래팔 0.00cm. `SUCCESS`.
- 파일 내용이 같아서 걷기·팔 클립을 다시 만들어도 결과는 같다.

## 사진
- 없음(파일 위치만 바뀜).

## 확인 안 된 것
- 임시 폴더의 원본은 지우지 않고 남겨 두었다. 스크립트는 더 이상 그 파일을 읽지 않는다.

## 관련 파일
- `Content/Python/data/body_profile.json`, `Content/Python/courier_anim_lib.py`, `Content/Python/blender_courier_body_profile.py`, `Content/Python/verify_body_profile.py`
- `Docs/Claude/history/README.md`("새로 드러난 것" 3번을 해결로 표시)
