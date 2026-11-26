# 배송 일지·마감 확인 창: 클립보드 장부 (A)

날짜: 2026-11-26.

## 요청과 결정
> 진우: "다음 하자" → **일지 UI 송장 느낌으로**.

후보 목업(일지 + 마감 확인 창):

![](images/2026-11-26_paper-journal/mock_A.png)

![](images/2026-11-26_paper-journal/mock_B.png)

![](images/2026-11-26_paper-journal/mock_C.png)

> 진우: **A 클립보드 장부**

## 만든 것
- `PaperWidgetStyle.h`: 코드로 만드는 종이 UI 부품을 모았다. 색, 종이, 테두리 상자, 그림자, 선, 점선, 글꼴 글자, 빈 버튼.
- `UDeliveryJournalWidget`: 위젯 블루프린트 없이 쓰면 "배송 장부"를 그린다.
  - 클립보드, 요약 줄 "오늘의 주문 N건 · 필수 · 선택", 머리 줄, 스크롤되는 줄 목록, "[J] 닫기".
  - 기본 줄 클래스는 코드 줄이다.
- `UDeliveryJournalEntryWidget`: 코드 줄은 구분(필수 빨강 / 선택 파랑), 받는 분, 주소, 외부 표기, 상태 도장이다.
  - 도장 색: 완료 초록, 적재·택배함 파랑, 파손·파괴·분실 빨강, 미적재 회색.
  - 끝난 줄은 흐리게 한다.
  - 줄이 화면에 붙기 전에 값이 들어와도 나중에 채우도록 값을 들고 있는다.
  - 옛 WBP 동작(TXT_Status에 "필수 · 상태")은 그대로다.
- `UDeliveryRoundEndConfirmationWidget`: Abstract를 풀었다. 블루프린트 없이 쓰면 "오늘 배송 마감할까요?" 쪽지와 마감·아직 버튼, 빨간 "마감" 도장을 그린다.
- `configure_paper_journal.py`: 플레이어 컨트롤러의 일지·확인 창 클래스를 코드 클래스로 바꿨다. 옛 WBP는 남겨 두었다.
- 자동 테스트 `-WPJournalShot`: 일지를 열어 찍고, 마감 확인 창을 열어 찍는다.

## 실제 게임 화면
![](images/2026-11-26_paper-journal/game_journal.png)

![](images/2026-11-26_paper-journal/game_round_end_confirm.png)

- 2인 자동 테스트(일지·확인 창 열고 닫기 포함) 통과: 출발, 배달 2/2, 창고 복귀.
- 확인 못 한 것: 실제로 마감 지점에 들어가서 마우스로 마감·아직 누르기, 주문이 많을 때 스크롤.
