# 공격 속성과 내성

## 에디터에서 조정하기

플레이어는 BP_ThirdPersonCharacter의 Class Defaults에서, 적은 해당 적 클래스의 기본값이나 레벨에 배치한 인스턴스의 Details에서 조정한다. 실행 중에는 Shift + F1로 마우스를 풀고 아웃라이너에서 캐릭터를 선택한다. 실행 중 인스턴스 변경은 세션 종료 시 사라진다.

| 대상 | 설정 위치 | 배열 순서와 기본값 |
|---|---|---|
| 플레이어 | Player Tuning → Impact → Strike Styles | 0~2가 1~3타이며 모두 Slash, 20 / 20 / 30 |
| BatEnforcer | Combat → Impact → Strike Styles | 0~1은 Sweep, 2~3은 Slam이며 모두 Blunt, 10 / 10 / 10 / 20 |
| IronEnforcer | Combat → Impact → Strike Styles | 0이 단일 공격이며 Blunt, 10 |
| 스킬 | PlayerSkills → Skills → Skill E 또는 Skill R → Attack | 현재 두 스킬은 직접 피해가 없어 0, None, None |
| 각 캐릭터 | Combat → Defense | 물리 내성 3종과 죄악 내성 7종 |

각 타격의 Base Damage, Physical Type, Sin을 독립적으로 설정한다. Impact Visual Override가 None이면 물리 유형에 맞춰 적중 연출을 선택한다. 기존 배트 Slam의 첫 타는 관통형 연출을 유지하기 위해 이 값만 Pierce다. 실제 피해 유형은 Blunt다.

## 계산과 확인

기본 피해 × 공격자 배율 × 대상의 물리 내성 배율 × 피격 직전의 흐트러짐 배율을 float로 계산한다. Resistant 0.5, Endured 0.75, Normal 1, Weak 1.5, Fatal 2이며 공통 배율은 CombatDamage.cpp의 Multiplier에서 조정한다. 물리 None 또는 기존 무유형 피해 이벤트에는 물리 배율 1이 적용된다. 죄악 속성과 죄악 내성은 조회할 수 있고 피해에는 관여하지 않는다. 회복은 이 계산을 거치지 않는다.

개발용 실행 중 Output Log의 명령 입력란에 `limbus.DebugDamage 1`을 입력하고 `CombatDamage Source=`로 검색한다. `limbus.DebugDamage 0`으로 끈다. Final은 체력 하한을 적용하기 전의 피해량이다. 예를 들어 HP 60에 80 피해가 들어오면 로그에는 80이 찍히고 체력은 0이 된다. 기존 UI는 정수로 반올림해서 표시한다.

## C++ 확장

- 새 인격이나 적 클래스에서 Defense와 StrikeStyles 기본값을 설정한다. 부모와 동일한 기본값을 공유해도 인스턴스마다 독립적으로 저장한다. 새 공격을 추가할 때는 기존 공격 실행 코드와 StrikeStyles 인덱스를 맞춘다.
- GetStrikeStyle(Index)는 잘못된 인덱스에 nullptr를 반환한다. Contact와 Sin을 읽고, Defense.GetPhysicalResistance(Type) 또는 Defense.GetSinResistance(Sin)으로 해당 단계를 조회한다. 스킬은 PlayerSkills의 Spec(0) 또는 Spec(1)의 Attack을 사용한다.
- 새 직접 공격은 적중한 지점에서 CombatDamage::Apply를 호출한다. 원본 FCombatAttack과 공격자 배율을 각각 전달한다. 검처럼 충돌 정보가 있으면 Hit와 Direction을 함께 전달해 기존 포인트 피해 이벤트를 유지한다.
- 독립적인 새 피격 클래스는 TakeDamage에서 흐트러짐 상태를 먼저 저장하고 Super::TakeDamage의 반환값을 CombatDamage::Resolve에 한 번만 전달한다. 현재 플레이어나 경호원을 상속할 때는 부모의 피해 처리를 그대로 사용한다.
