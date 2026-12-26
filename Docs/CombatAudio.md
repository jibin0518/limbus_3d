# 전투 효과음

/Game/Audio/SFX에 반복을 끈 SoundWave 22개를 저장했다. ZIP의 SFX 하위 경로를 유지하며 적 무기 4개는 방향감을 위해 좌우 채널을 평균 낸 모노로 임포트했다. 다른 파일은 원본 채널 수를 유지한다. 추출본과 모노 변환본은 Saved/CombatSFX에 있고 게임은 Content의 에셋만 참조한다.

## 에디터에서 조절하기

BP_ThirdPersonCharacter의 상속 컴포넌트 또는 레벨에 배치된 BatEnforcer, IronEnforcer의 컴포넌트를 선택한다. 플레이 중 Shift + F1을 누르고 아웃라이너에서 선택한 인스턴스도 수정할 수 있다. 플레이 중 바꾼 값은 세션 종료 시 사라진다.

| 위치 | 기본 에셋 | 볼륨과 조건 |
|---|---|---|
| 플레이어 CombatAudio → Master Volume | 전체 | 1.0. 이후 재생되는 모든 전투음에 적용. 적의 같은 필드는 그 적만 추가 조절 |
| CombatAudio → Attacks[0..2] → Wave / Volume | Attack_01, Attack_02, Attack_03 | 1 / 1 / 1.1. 각 휘두르기 1회. 별도 적중음 없음 |
| PlayerSkills → Skill E → Sound / Sound Volume | E_Coffee | 0.8. 시전 시작부터 재생. 취소 시 0.05초 페이드 |
| PlayerSkills → Skill R → Sound / Sound Volume | R_Rush | 1.0. 실제 발동 1회 |
| 적 CombatAudio → Attacks[0] | Bat_Swing, Iron_Swing | 0.7. 배트는 두 번, 아이언은 한 번 |
| 적 CombatAudio → Impact | Bat_Hit, Iron_Hit | 1.0. 플레이어에게 피해가 들어온 판정만 |
| 적 Stagger → Break Sound / Break Volume | Stagger | 1.1. 기준선 통과 후 생존해 새로 진입할 때 |
| CombatAudio → Death | Dead | 1.0. 사망 위치에서 독립 재생. 플레이어는 2D |
| 플레이어 CombatAudio → Dash | Dash_01 | 0.8. 대시 성공 시 한 번 |
| CombatAudio → Walk / Run → Waves / Volume | Marble_Walk_01~04, Marble_Run_01~06 | 플레이어 0.25 / 0.35, 적 0.15 / 0.2 |

적 Stagger의 기존 Hit Sound는 비워 둔다. 기본 공격음에 타격음이 포함되어 있다. 에셋을 교체할 때도 Looping을 끄고, Peak Seconds에 WAV 시작부터 강한 소리까지의 초를 입력한다. 기본값은 플레이어 0.12 / 0.08 / 0.20초, 배트와 아이언은 최초 충돌 가능 시점보다 이른 0.15초다. 실제 재생 위치와 현재 공격 배속으로 시작 프레임을 계산하고 피치는 1로 유지한다.

Contact Phases는 한 주기에서 두 발이 닿는 위치다. foot_l, foot_r의 높이를 30 FPS로 측정해 걷기는 2/30, 17/30 지점, 달리기는 1/18, 10/18 지점으로 설정했다. 이동 애니메이션이 반복될 때도 위치가 바뀌고 지상 이동 중인 경우에만 직전 소리를 제외하고 선택한다.

UCombatMix는 월드별로 감쇠와 동시 재생 그룹을 공유한다. 적 발소리는 350~1200 cm, 나머지 적 효과음은 500~2400 cm 구간에서 감쇠한다. 발소리 5, 적 휘두르기 5, 명중 4, 흐트러짐 3, 적 사망 4개가 동시 재생 상한이다. 사망음은 이미 재생 중인 소리의 끝을 보존한다. 플레이어 자신의 공격, 스킬, 대시, 사망음은 적의 동시 재생 제한과 분리했다.

