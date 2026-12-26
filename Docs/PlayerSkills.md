# 플레이어 스킬 설정

콘텐츠 브라우저에서 /Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter를 열고 상속된 PlayerSkills 컴포넌트를 선택한다. Details → Skills에서 Skill E와 Skill R을 각각 펼친다. 인격별로 플레이어 자식 클래스의 컴포넌트 기본값을 다르게 저장할 수 있다. 플레이 중에는 Shift + F1로 마우스를 풀고 아웃라이너에서 플레이어를 선택한다. 플레이 중 변경은 다음 발동부터 반영되며 세션 종료 시 사라진다.

| 필드 | 커피 한 잔 | 각성 |
|---|---|---|
| Effect | Recovery | Awakening |
| Cooldown | 20초 | 60초 |
| Duration | 2.5초 | 15초 |
| Animation | A_Coffee_LH | 선택 사항. 대기 중 발동할 때 한 번 재생 |
| Sound | E_Coffee를 시전 시작과 동시에 재생 | R_Rush를 발동 시 한 번 재생 |
| Cup | SK_Coffee_LH | 사용하지 않음 |
| Heal Fraction | 0.30 | 사용하지 않음 |
| Drink Start / End | 0.80초 / 1.77초 | 사용하지 않음 |
| Blend Seconds | 0.12초 | 사용하지 않음 |
| Move / Attack / Damage Multiplier | 사용하지 않음 | 1.3 / 1.4 / 1.5 |
| Camera | 사용하지 않음 | 0.14초, 1도, FOV 4도 감소 |

회복 애니메이션은 기존 플레이어와 동일한 스켈레톤의 전신 시퀀스를 사용한다. Duration에 맞춰 클립 전체를 한 번 재생하므로 원속도를 유지하려면 클립 길이와 일치시킨다. Drink Start와 End는 시전 시작 기준이며 0 ≤ Start < End ≤ Duration으로 지정한다. 대시가 쿨타임 등으로 거부되면 시전은 유지된다. 회복 중 피격이나 대시로 취소해도 쿨타임은 유지된다.

컵과 클립은 /Game/Player/Skills/Coffee에 있다. 컵은 메시 원점에서 Leader Pose로 동기화한다. 별도 손 소켓, 정적 컵, 애니메이션 블루프린트가 필요 없다. 수증기는 weapon_l 본 기준이다. Skills → Presentation에서 연출과 잔상을 켜거나 끄고 잔상 수명과 불투명도를 조절한다.

두 슬롯은 같은 효과 유형을 선택할 수 있지만 동일 유형은 동시에 중첩되지 않는다. 새 효과 유형은 PlayerSkills.h의 EPlayerSkillEffect 및 PlayerSkills.cpp의 발동 조건, 실행, 종료 처리와 CombatVitalsHUD.cpp의 아이콘을 함께 확장한다. 기존 공격은 애니메이션 위치를 기준으로 판정하므로 별도의 판정 시간 배율은 적용하지 않는다.

