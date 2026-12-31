# 공통 키워드와 기본 인격 테스트

## 시작과 설정

Development 또는 에디터에서 게임 화면에 포커스를 두고 F8로 켜거나 끈다. 에디터 플레이(PIE)가 F8을 빙의 해제에 쓰는 경우 Ctrl + Alt + K로 같은 기능을 실행한다. Shipping에는 테스트 입력과 패널이 들어가지 않는다. 게임 시작 시 모드는 꺼져 있다.

콘텐츠 브라우저에서 /Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter를 열고 상속받은 **Keywords** 컴포넌트의 Details → Keywords에서 각 항목을 수정한다. 플레이 중 Shift + F1로 마우스를 풀고 플레이어 인스턴스를 선택해 실험할 수 있다. 영구 변경은 BP의 기본값에 저장한다.

- 1~7 키는 다음 표 순서대로 개별 부여를 켜고 끈다. 이미 부여한 효과는 자체 규칙에 따라 남는다.
- 8은 전체 활성화, 9는 테스트 위력과 활성화 선택 및 물리 유형을 초기화한다. 0은 참격 → 관통 → 타격 순환이다.
- `[` 키로 자신과 마지막으로 공격한 적을 전환한다. 선택한 키워드는 + 또는 -로 대상에게 직접 증감한다. 숫자 패드도 지원한다.
- 진동은 3을 켜고 기본 공격으로 부여한 후 E로 폭발시킨다. F10 강제 폭발은 제거했다. `]` 키는 해당 대상의 흐트러짐과 기준선을 초기화한다. F9와 F11은 엔진 스크린샷 및 전체화면에 할당되어 있다.
- 숫자 키의 ON/OFF는 공격 시 자동 부여를 제어한다. 적에게 호흡을 넣으려면 적을 먼저 때리고 `[`로 적을 선택한 다음 6을 누르고 +로 위력을 올린다.
- F8 종료는 테스트로 추가한 수치와 임시 기준선 상승을 제거한다. 실제로 받은 피해와 정상적으로 소모된 기준선은 되돌리지 않는다. 기존 각성, 스킬 쿨타임 등은 건드리지 않는다.

| 키 | 설정 그룹 | 기본값 및 필드 |
|---|---|---|
| 1 | Burn | Burn Grant 3, Max Burn 99, Burn Duration 5초, Burn Interval 1초, Burn Ticks 5회, Burn Factor 0.02 |
| 2 | Bleed | Bleed Grant 3, Max Bleed 99, 공격 행동 시작 시 피해 후 위력 1 감소, Bleed Factor 0.15 |
| 3 | Tremor | Tremor Grant 10, Max Tremor 99, Threshold Per Power 1 HP. 테스트 E 적중 시 전량 소비 |
| 4 | Rupture | Rupture Grant 3, Max Rupture 99, Rupture Threshold 4 이상이면 직접 적중당 1회 발동 후 위력 4 감소, Rupture Factor 0.30 |
| 5 | Sinking | Sinking Grant 1, Max Sinking 10, Sinking Duration 5초, Slow Per Stack 및 Vulnerability Per Stack 0.03, Max Slow 및 Max Vulnerability 0.30 |
| 6 | Poise | Poise Grant 2, Max Poise 20, Chance Per Power 0.05, Max Chance 1.0, Critical Multiplier 1.5 |
| 7 | Charge | Charge Grant 5, Max Charge 20, Test Sweep → Required Charge 10, Cost 10, Damage Multiplier 2 |

## 계산 및 관찰

기존 프로젝트에는 별도 공격력 스탯이 없으므로 상태를 마지막으로 부여한 타격의 기본 피해 × 당시 공격 버프 × 당시 가하는 피해 배율을 공격력으로 기록한다. 치명타, 충전, 대상 내성은 이 값에 넣지 않는다. 화상·출혈·파열은 기록한 공격력 × 위력 × 각 계수이며 현재 침잠과 흐트러짐을 추가로 적용한다. 상태 피해는 키워드를 다시 부여하지 않는다. 화상은 재부여해도 다음 회차 시각을 유지한다. 지속시간과 회수 중 먼저 끝나는 조건이 적용되므로 간격 × 회수가 지속시간보다 크면 일부 회차가 생략된다.

호흡 판정은 적중 직전의 위력으로 한다. 치명타가 발생하면 위력 1을 차감하고 나서 해당 타격의 신규 호흡을 부여한다. 호흡이 계속 부여되는 중에는 위력이 순증가할 수 있다. 충전은 스킬 사용 확정 시 한 번 소비한다. 빗나가도 소모되며 해당 스킬의 모든 대상에게 같은 배율을 쓴다.

## 기본 인격의 E 휩쓸기

PlayerSkills → Default Sweep에서 Attack Ratio(기본 2), Cooldown(5초), Radius(200cm), Arc Degrees(180도), Attack → Physical Type 및 Sin을 바꾼다. 기본 공격 1타 Base Damage에 Attack Ratio를 곱하고 기존 각성과 가하는 피해 배율을 한 번씩 적용한다. /Game/Player/Skills/Sweep/AM_E_Sweep의 SweepHit 노티파이 구간은 0.70~0.97초다. 몽타주의 루트 모션은 CharacterMovement로 이동한다.

테스트 모드에서 3은 기본 공격에 진동 10을 부여하고 E로 각 대상의 진동을 폭발시킨다. 7은 기본 공격 1~3타 적중 시 각각 충전 5를 얻고 E 사용 시 Keywords → Test Sweep의 요구량, 비용, 배율을 적용한다. 테스트를 끄면 기본 인격의 E는 진동을 폭발시키거나 충전을 소비하지 않는다. R은 기존 각성이며 다른 인격의 Skill E에서는 Recovery를 계속 쓸 수 있다.

HUD의 Keyword UI에서 Player/Enemy Icon Size, Gap, Offset을 조정한다. Keyword Icons는 0부터 위 표 순서다. 비어 있으면 지정 색상과 한글 한 글자를 표시한다. 화상과 침잠의 원형 게이지는 실제 남은 시간을 사용한다.

## 인격과 전투 객체 연결

각 전투 객체에 UCombatKeywords를 붙이고 BindVitals에 현재 HP, 최대 HP, 흐트러짐 진입 콜백을 제공한다. 흐트러짐은 UEnemyStagger, 공간 음향은 UCombatAudio, 시각 효과는 UWeaponEffectsComponent가 담당한다. 장착 시 SetWeapon으로 실제 메시와 로컬 시작점 및 끝점을 전달한다. 무기가 없으면 Fallback Socket을 지정한다.

- 공격 행동을 확정할 때 BeginStrike를 한 번 호출한다. 출혈로 사망하거나 흐트러지면 해당 공격을 중단한다. 직접 적중마다 CombatDamage::Apply를 사용한다. 스킬의 공격 데이터를 복사한 후 스킬 확정 시 CommitSkill을 한 번만 호출한다. 복사본의 Can Consume Charge, Charge Spend(Required Charge, Cost, Damage Multiplier), Tremor Burst를 각각 설정한다. 일반 공격에는 CommitSkill을 호출하지 않는다.
- Grant에는 부여자와 버프까지 적용한 공격력을 전달한다. 기본 인격의 가하는 피해 배율은 자동 반영한다. Reduce, Consume, Remove, ResetAll로 위력을 관리하고 OnChanged, OnTriggered 이벤트를 구독할 수 있다.
- Stagger → Thresholds는 비율 배열이다. 적의 기본은 2/3이고 기본 인격은 시작 시 비활성화하며 배열을 비운다. Duration, Damage Multiplier, Enabled, Reaction, Hold Fraction으로 조절한다. 새 생명 시작 시 ResetLife로 복구한다.
- Keywords → Presentation → Visuals에서 0부터 6까지 위 표 순서로 Niagara System, Tint와 Sizes를 지정한다. Sizes의 X는 위력, Y는 배율이며 X 오름차순으로 입력한다. 무기 효과의 밀도와 경로는 KeywordVisuals.cpp가 제어한다. 7개 에셋은 /Game/VFX/Keywords 아래에 있다.
- CombatAudio → Audio → Keywords에서 화상, 진동 폭발, 호흡 치명타의 사운드와 볼륨을 바꿀 수 있다.

## 피해 숫자 및 기본 인격

기본 인격 Class Defaults → Combat → Attack → Outgoing Damage Multiplier는 기본 인격이 가하는 직접 피해와 상태이상 피해를 0.5배로 줄이며 테스트를 꺼도 적용된다. 다른 클래스에는 1배가 적용된다. 회복은 피해 계산을 통과하지 않는다.

HUD의 Damage Numbers → Slash Icon / Pierce Icon / Blunt Icon, Icon Gap(4 px), Icon Scale(1)에서 아이콘을 설정한다. 기본 경로는 /Game/UI/AttributeIcons다. 공격 데이터의 실제 물리 유형에 따라 표시하며 무속성·상태 피해에는 아이콘을 붙이지 않는다.
