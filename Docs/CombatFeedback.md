# 전투 연출 1~6단계

## 에디터에서 조절하기

기본 맵에서 Play를 누르고 Shift + F1로 마우스를 풀어 준다. 아웃라이너에서 플레이어 또는 적을 선택하고 디테일 패널의 컴포넌트 목록에서 **CombatFeedback**을 선택한다. **Combat Feedback** 아래에 설정이 있다. 플레이 중 인스턴스를 바꾼 값은 종료 시 초기화된다. 플레이어의 기본값을 저장하려면 BP_ThirdPersonCharacter에서 상속된 컴포넌트를 선택해 변경하고 저장한다. 런타임에 생성되는 C++ 적의 기본값은 컴포넌트와 적 생성자에서 관리한다.

| 항목 | 기본값과 동작 |
|---|---|
| Hit Stop | Enable Hit Stop으로 각 캐릭터의 정지 여부를 조절한다. 공격자의 Normal Stop 0.05초, Heavy Stop 0.10초, Critical Stop 0.12초가 양측에 적용된다. |
| Flash | Enable Flash, Flash Color 흰색, Flash Opacity 1, Flash Seconds 0.07초, Flash Hold Fraction 0.25. 피격자의 설정을 사용한다. |
| Camera | Enable Shake, Enable Fov Kick, Reduce Motion Blur를 각각 켜거나 끈다. Motion Blur Amount 0.08, Shake Cycles 1.45, Fov Seconds 0.15초, Roll Ratio 0.45, Forward Pitch Ratio 0.5. |
| Impact | 아래의 각 카메라 반응을 독립적으로 조절한다. Fov Reduction은 기본 시야각에서 줄어드는 각도다. |

| 반응 | 진동 시간 | 회전 강도 | 위치 변화 | FOV 감소 |
|---|---:|---:|---:|---:|
| Normal | 0.09초 | 0.65° | 1.5cm | 0° |
| Heavy | 0.13초 | 1.25° | 3cm | 4° |
| Critical | 0.15초 | 1.5° | 3cm | 5° |
| Received | 0.11초 | 0.95° | 2.3cm | 0° |
| Received Heavy | 0.13초 | 1.45° | 3cm | 4° |

캐릭터 본체의 Player Tuning → Impact에서 First Impact, Second Impact, Finisher Impact를 선택한다. 기본값은 Normal, Normal, Heavy다. 적은 Combat → Impact에서 Regular Impact와 Slam Impact를 지정한다. 기존 적의 내려찍기만 Heavy다. 치명타 표현을 시험하려면 First Impact를 Critical로 바꾼다. 이 설정은 피해량과 치명타 확률에 영향을 주지 않는다.

## 동작과 검증

- 공격 애니메이션이 재생되는 동안 Shift 또는 Space를 누르면 대시가 가능할 때 즉시 공격과 예약 입력을 취소한다. 이미 입힌 피해는 유지된다. 대시 쿨타임 중에는 공격과 예약 입력을 유지한다.
- 적이 없는 방향으로 공격하면 정지, 플래시, 진동이 발생하지 않는다. 한 번 휘둘러 여럿을 맞히면 각 피해자에게 플래시와 정지가 적용되고 공격자 연출은 한 번만 발생한다.
- 피격 시 원래 머티리얼 슬롯은 유지된다. 오버레이는 캐릭터마다 한 번 생성해 재사용한다. 게임 시간 기준으로 만료 시점을 검사하므로 실제 화면의 지속시간은 프레임 간격에 따라 달라진다.
- 공격자와 피격자 각각의 이동 컴포넌트와 메시 애니메이션만 정지한다. 카메라는 매 프레임 기본 시점에 진동과 시야각 변화를 적용한다. 컨트롤러 회전값과 원래 FOV는 수정하지 않는다.

## 머티리얼과 확장

기본 에셋은 `/Game/Combat/Materials/M_CombatHitFlash`다. 재생성이 필요한 경우 Surface, Translucent, Unlit과 Used with Skeletal Mesh를 설정한다. Vector Parameter `FlashColor`의 RGB를 Emissive Color에, Scalar Parameter `FlashOpacity`를 Opacity에 연결한다. 기본값은 각각 흰색과 1이다.

새 ACharacter에 UCombatFeedbackComponent를 붙이고 실제 피해 반환값이 양수인 경우 공격자의 ConfirmHit를 호출한다. 인수는 피해자, ECombatImpact, 무기 진행 방향, 넉백 거리(cm), 이번 타의 첫 피해 대상 여부 순이다. 공격 애니메이션과 AI 갱신은 IsStopped 동안 건너뛴다. 플레이어는 Super::CalcCamera 이후 ApplyCamera를 호출한다. 미래의 치명타 판정이 확정되면 해당 공격에 ECombatImpact::Critical을 전달한다.


## 4~6단계 무기 연출과 넉백

기본 에셋과 컴포넌트는 C++ 생성자에 연결돼 있다. 수동 임포트나 블루프린트 노드 추가는 필요 없다.

### 타별 설정

플레이어 본체는 Player Tuning → Impact → Strike Styles, 적 본체는 Combat → Impact → Strike Styles를 사용한다. 배열 번호는 0부터 시작한다.

| 캐릭터 | 번호 | 모션 | Contact | Push Cm | Trail |
|---|---|---|---|---:|---|
| 플레이어 | 0, 1 | 내려베기, 올려베기 | Slash | 7, 7 | 켬 |
| 플레이어 | 2 | 공중 내려찍기 | Slash | 24 | 켬 |
| 배트 적 | 0, 1 | 좌우 휘두르기 | Blunt | 7, 8 | 켬 |
| 배트 적 | 2 | 찌르기 | Pierce | 7 | 끔 |
| 배트 적 | 3 | 내려찍기 | Blunt | 24 | 켬 |
| 금속 곤봉 적 | 0 | 단타 | Blunt | 7 | 켬 |

- Contact는 적중 연출 종류를 지정한다. 현재 피해량 계산은 기존 전투 코드가 담당한다.
- Lead와 Follow는 각 타의 타격 중심을 기준으로 궤적을 남길 앞뒤 시간이다. 기본값은 원본 애니메이션 시간으로 0.21초 전부터 0.18초 후까지다. 기존 판정 프레임은 유지한다. 애니메이션 재생 위치를 사용하므로 공격 속도를 바꾸면 함께 조절된다.
- Scale은 각 타의 적중 효과 크기다. Push Cm은 공격자가 설정하는 넉백 거리다. 0으로 설정하면 해당 타의 넉백이 사라진다.
- 피격자의 CombatFeedback → Knockback에서 Enable Knockback과 Push Seconds를 조절한다. 기본 0.13초에 걸쳐 감속하며 히트스톱 후에 시작한다. 충돌체에 막히면 남은 이동은 취소한다. 새로 피격되면 새 방향과 거리로 교체한다.

### WeaponEffects 컴포넌트

- Trail에서 Enable Trail과 Enable Niagara Edge를 개별 조절한다. Trail Life는 0.15초, 일반 및 강공격의 Width와 Heavy Width는 검 길이 대비 0.66과 0.83이다. Trail Color, Edge Color, Heavy Brightness로 농도를 조절한다.
- Impact에서 Enable Impact, Impact Life(0.23초), Flash Life(0.11초), Impact Scale, Heavy Scale, Fragment Count, Fragment Reach, Wave Radius, Slash Length와 색상을 조절한다. Camera Bias는 기본 0.33으로, 충돌 지점의 화면상 중심을 고정한 채 효과를 카메라 쪽으로 당겨 캐릭터에 가려지는 현상을 줄인다. 0이면 월드 충돌 지점에서 그린다.
- 무기마다 칼날 또는 타격부의 로컬 시작점과 끝점을 SampleSwing에 전달한다. EndSwing은 피격, 대시 취소, 다음 공격 시작 시 호출한다. 피해 반환값이 양수일 때만 Impact와 ConfirmHit를 호출한다.
- 나이아가라 컴포넌트와 절차적 메시를 캐릭터별로 재사용한다. 최근 적중 효과를 최대 8개까지 보관하고 효과가 끝나면 그리기 Tick을 중지한다.

### 생성된 에셋

- /Game/Combat/NS_CombatEdge는 기존 프로젝트의 NS_Jump_Trail을 복제해 무기 끝에 연결한 나이아가라 리본이다. Initialize Particle에서 Lifetime 0.15, Ribbon Width 2.4, Spawn Per Unit에서 Spawn Spacing 2, Max Movement Threshold 220을 사용한다.
- /Game/Combat/Materials/M_CombatInk는 반투명 검기 면과 적중 효과용 머티리얼이다. Surface, Translucent, Unlit, Two Sided를 사용하고 Vertex Color의 RGB를 Emissive Color, A를 Opacity에 연결한다. 검기 면의 폭과 투명도는 C++에서 무기 양 끝의 실제 이동과 경과 시간에 따라 계산한다.
