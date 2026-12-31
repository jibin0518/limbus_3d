#include "CombatKeywords.h"
#include "CombatAudio.h"
#include "EnemyStagger.h"
#include "WeaponEffectsComponent.h"
#include "NiagaraSystem.h"
#include "PlayerSkills.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
using EK=ECombatKeyword;
#include "limbusCharacter.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"

UCombatKeywords::UCombatKeywords()
{
	TestSweep.RequiredCharge=10;
	TestSweep.Cost=10;
	TestSweep.DamageMultiplier=2;
	const TCHAR* Names[]={TEXT("Burn"),TEXT("Bleed"),TEXT("Tremor"),TEXT("Rupture"),TEXT("Sinking"),TEXT("Poise"),TEXT("Charge")};
	const TCHAR* Hex[]={TEXT("FF2828"),TEXT("FF731A"),TEXT("FFD52A"),TEXT("42FF69"),TEXT("285BFF"),TEXT("FFFFFF"),TEXT("50DEFF")};
	Visuals.SetNum(7);
	for (int32 I=0;I<7;++I)
	{
		const FString Path=FString::Printf(TEXT("/Game/VFX/Keywords/NS_Keyword_%s"),Names[I]);
		ConstructorHelpers::FObjectFinderOptional<UNiagaraSystem> Asset(*Path);
		Visuals[I].System=Asset.Get();
		Visuals[I].Tint=FLinearColor::FromSRGBColor(FColor::FromHex(Hex[I]));
	}
	Visuals[2].Sizes={{1,.7},{5,1},{10,1.3},{20,1.6},{50,2},{99,2.5}};
	Visuals[3].Sizes={{4,1},{8,1.3},{12,1.5},{20,1.8},{50,2.2},{99,2.5}};
	Visuals[4].Sizes={{1,.7},{3,1},{5,1.3},{7,1.6},{10,2}};
}

void UCombatKeywords::BeginPlay()
{
	Super::BeginPlay();
	OnChanged.AddUObject(this,&UCombatKeywords::UpdateIcon);
	for (int32 I=0;I<7;++I) if (Has(EK(I))) UpdateIcon(EK(I),Power(EK(I)));
}
void UCombatKeywords::UpdateIcon(EK Key,int32 Value)
{
	const int32 I=int32(Key);
	auto& Icon=Icons[I];
	if (Icon.Value==Value) return;
	if (Value>Icon.Value) Icon.Increased=GetWorld()->GetTimeSeconds();
	Icon.Value=Value;
	Icon.Text=Value ? FString::FromInt(Value) : FString();
	if (Value) IconMask|=1<<I;
	else IconMask&=~(1<<I);
}

void UCombatKeywords::BindKeys(UInputComponent* Input)
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	const auto* Player=Cast<AlimbusCharacter>(GetOwner());
	if (!Player || !Player->TrainingPlayer()) return;
	for (const FKey& Key : {EKeys::Z,EKeys::X,EKeys::C,EKeys::V,EKeys::U,EKeys::I,EKeys::O,EKeys::P,EKeys::J,EKeys::H,EKeys::N,EKeys::F6,EKeys::F7,EKeys::F8,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
		EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::Equals,EKeys::Hyphen,EKeys::Add,EKeys::Subtract,EKeys::LeftBracket,EKeys::RightBracket})
	{
		Input->BindKey(Key,IE_Pressed,this,&UCombatKeywords::PressKey).bConsumeInput=false;
		Input->BindKey(Key,IE_Released,this,&UCombatKeywords::ReleaseKey).bConsumeInput=false;
	}
	Input->BindKey(FInputChord(EKeys::Equals,true,false,false,false),IE_Pressed,this,&UCombatKeywords::Plus);
	// PIE reserves F8 for eject. This chord also works in a focused PIE viewport.
	Input->BindKey(FInputChord(EKeys::K,false,true,true,false),IE_Pressed,this,&UCombatKeywords::ToggleTest);
#endif
}

void UCombatKeywords::PressKey(FKey Key)
{
	if (HeldKeys.Contains(Key)) return;
	HeldKeys.Add(Key);
	HandleKey(Key);
}

void UCombatKeywords::ToggleTest()
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	const auto* Player=Cast<AlimbusCharacter>(GetOwner());
	if (!Player || !Player->TrainingPlayer()) return;
	bTesting=!bTesting;
	ResetTest();
	TrainingMode(bTesting);
	if (!bTesting) Player->Clan->Cursor(false);
	UE_LOG(LogTemp,Display,TEXT("Keyword test %s"),bTesting ? TEXT("ON") : TEXT("OFF"));
#endif
}

void UCombatKeywords::HandleKey(FKey Key)
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	if (Key==EKeys::F8) { ToggleTest(); return; }
	if (!bTesting) return;
	const FKey Choices[]={EKeys::Z,EKeys::X,EKeys::C,EKeys::V};
	for (int32 I=0;I<4;++I) if (Key==Choices[I]) { CastChecked<AlimbusCharacter>(GetOwner())->Clan->TestSelect(I); return; }
	TrainingKey(Key);
	const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
	for (int32 I=0;I<UE_ARRAY_COUNT(Keys);++I)
	{
		if (Key==Keys[I]) { Selected=EK(I); Mask^=1u<<I; return; }
	}
	if (Key==EKeys::LeftBracket) bSelf=!bSelf;
	if (auto* T=SelectedTarget(); T && T->Health && T->Health()>0)
	{
		if (Key==EKeys::RightBracket)
			if (auto* S=T->GetOwner()->FindComponentByClass<UEnemyStagger>())
				S->ResetLife(T->GetOwner()->FindComponentByClass<USkeletalMeshComponent>());
		if (Key==EKeys::Hyphen || Key==EKeys::Subtract) T->Reduce(Selected,1);
		if (Key==EKeys::Equals || Key==EKeys::Add)
		{
			auto* Player=CastChecked<AlimbusCharacter>(GetOwner());
			const auto* Data=Player->GetStrikeStyle(0);
			if (Data) TestGrant(T,Selected,1,Data->BaseDamage*Player->GetSkills()->DamageFactor());
		}
	}
	if (Key==EKeys::Eight) Mask=(1u<<int32(ECombatKeyword::Num))-1;
	if (Key==EKeys::Nine) ResetTest();
	if (Key==EKeys::Zero)
	{
		const auto* Style=CastChecked<AlimbusCharacter>(GetOwner())->GetStrikeStyle(0);
		const auto Old=Type(Style ? Style->Contact : EWeaponContact::Slash);
		Override=Old==EWeaponContact::Slash ? EWeaponContact::Pierce :
			Old==EWeaponContact::Pierce ? EWeaponContact::Blunt : EWeaponContact::Slash;
	}
#endif
}

UCombatKeywords* UCombatKeywords::SelectedTarget() const
{
	if (bSelf) return const_cast<UCombatKeywords*>(this);
	AActor* Target=TrainingSelection();
	return Target ? Target->FindComponentByClass<UCombatKeywords>() : nullptr;
}

void UCombatKeywords::TestGrant(UCombatKeywords* To,EK Key,int32 Amount,float Attack)
{
	Targets.FindOrAdd(To)|=1u<<int32(Key);
	To->Grant(Key,Amount,GetOwner(),Attack);
}

void UCombatKeywords::ResetTest()
{
	for (auto& Pair:Targets)
		if (auto* T=Pair.Key.Get())
		{
			for (int32 I=0;I<7;++I)
				if ((Pair.Value&(1u<<I)) && T->Applier(EK(I))==GetOwner()) T->Remove(EK(I));
			if (Pair.Value&4)
				if (auto* S=T->GetOwner()->FindComponentByClass<UEnemyStagger>())
					S->ClearTestRaise(T->GetOwner()->FindComponentByClass<USkeletalMeshComponent>());
		}
	LastSpent=LastBurst=0;
	Targets.Reset();
	LastTarget.Reset();
	Mask=0;
	bSelf=true;
	Override=EWeaponContact::None;
}

void UCombatKeywords::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bTesting && Reason==EEndPlayReason::Destroyed) TrainingMode(false);
	ResetAll();
	OnChanged.RemoveAll(this);
	Super::EndPlay(Reason);
}

void UCombatKeywords::BindVitals(TFunction<float()> HP,TFunction<float()> Max,TFunction<void()> OnBreak)
{
	Health=MoveTemp(HP);
	MaxHealth=MoveTemp(Max);
	EnterBreak=MoveTemp(OnBreak);
}

int32 UCombatKeywords::Maximum(EK Key) const
{
	const int32 Caps[]={MaxBurn,MaxBleed,MaxTremor,MaxRupture,MaxSinking,MaxPoise,MaxCharge};
	return Key<EK::Num ? FMath::Max(0,Caps[int32(Key)]) : 0;
}
int32 UCombatKeywords::Power(EK Key) const { return Key<EK::Num ? States[int32(Key)].Power : 0; }
AActor* UCombatKeywords::Applier(EK Key) const { return Key<EK::Num ? States[int32(Key)].Source.Get() : nullptr; }
float UCombatKeywords::Remaining(EK Key) const
{
	return Has(Key) ? FMath::Max(0.,States[int32(Key)].End-GetWorld()->GetTimeSeconds()) : 0.f;
}

float FKeywordVisual::Scale(int32 P) const
{
	if (Sizes.IsEmpty()) return 1;
	if (P<=Sizes[0].X) return Sizes[0].Y;
	for (int32 I=1;I<Sizes.Num();++I)
		if (P<=Sizes[I].X)
			return FMath::GetMappedRangeValueClamped(FVector2D(Sizes[I-1].X,Sizes[I].X),FVector2D(Sizes[I-1].Y,Sizes[I].Y),double(P));
	return Sizes.Last().Y;
}
float UCombatKeywords::Size(EK Key) const
{
	return Visuals.IsValidIndex(int32(Key)) && Has(Key) ? Visuals[int32(Key)].Scale(Power(Key)) : 0;
}

void UCombatKeywords::SetWeapon(USceneComponent* Component,FVector Start,FVector Tip)
{
	Weapon=Component;
	Base=Start;
	EndPoint=Tip;
	for (auto K:{EK::Poise,EK::Charge}) RefreshWeapon(K);
}

void UCombatKeywords::RefreshWeapon(EK Key)
{
	auto* FX=GetOwner()->FindComponentByClass<UWeaponEffectsComponent>();
	if (!FX || !Visuals.IsValidIndex(int32(Key))) return;
	const auto& V=Visuals[int32(Key)];
	FX->WeaponAura(int32(Key),V.System,V.Tint,Power(Key)/float(FMath::Max(1,Maximum(Key))),Weapon.Get(),Base,EndPoint,FallbackSocket);
}

void UCombatKeywords::Trigger(EK Key,int32 Value)
{
	if (Key<EK::Poise && Visuals.IsValidIndex(int32(Key)))
		if (auto* FX=GetOwner()->FindComponentByClass<UWeaponEffectsComponent>())
		{
			const auto& V=Visuals[int32(Key)];
			FX->KeywordBurst(int32(Key),V.System,V.Tint,V.Scale(Value));
		}
	OnTriggered.Broadcast(Key,Value);
}

void UCombatKeywords::Grant(EK Key,int32 Amount,AActor* Source,float Attack)
{
	if (Amount<=0 || !Maximum(Key) || (Health && Health()<=0)) return;
	if (Key==EK::Burn && Has(Key) && States[0].Next<=GetWorld()->GetTimeSeconds()) UpdateTimed();
	if (Health && Health()<=0) return;
	auto& S=States[int32(Key)];
	const int32 Old=S.Power;
	S.Power=FMath::Min<int64>(Maximum(Key),int64(Old)+Amount);
	S.Source=Source;
	const auto* Player=Cast<AlimbusCharacter>(Source);
	S.Attack=FMath::Max(0.f,Attack)*(Player ? Player->OutgoingScale() : 1.f);
	const double Now=GetWorld()->GetTimeSeconds();
	if (Key==EK::Burn)
	{
		if (!Old)
		{
			S.Next=Now+BurnInterval;
			if (auto* Audio=GetOwner()->FindComponentByClass<UCombatAudio>()) Audio->StartBurn();
		}
		S.End=Now+BurnDuration;
		S.Pulses=BurnTicks;
		Schedule();
	}
	if (Key==EK::Sinking)
	{
		S.End=Now+SinkingDuration;
		Schedule();
		if (S.Power>Old) Trigger(Key,S.Power);
	}
	if (Key>=EK::Poise) RefreshWeapon(Key);
	OnChanged.Broadcast(Key,S.Power);
}

void UCombatKeywords::Remove(EK Key)
{
	if (!Has(Key)) return;
	States[int32(Key)]={};
	if (Key==EK::Burn)
		if (auto* Audio=GetOwner()->FindComponentByClass<UCombatAudio>()) Audio->EndBurn();
	if (Key==EK::Burn || Key==EK::Sinking) Schedule();
	if (Key>=EK::Poise) RefreshWeapon(Key);
	OnChanged.Broadcast(Key,0);
}
void UCombatKeywords::Reduce(EK Key,int32 Amount)
{
	if (Amount<=0 || !Has(Key)) return;
	if (Amount>=Power(Key)) { Remove(Key); return; }
	States[int32(Key)].Power-=Amount;
	if (Key>=EK::Poise) RefreshWeapon(Key);
	OnChanged.Broadcast(Key,Power(Key));
}
bool UCombatKeywords::Consume(EK Key,int32 Amount)
{
	if (Amount<=0 || Power(Key)<Amount) return false;
	Reduce(Key,Amount);
	return true;
}
void UCombatKeywords::ResetAll()
{
	for (int32 I=0;I<7;++I) Remove(EK(I));
	GetWorld()->GetTimerManager().ClearTimer(Clock);
	bCritical=bAwarded=false;
	LastSpent=LastBurst=0;
	LastBonus=LastDirect=0;
}

void UCombatKeywords::Schedule()
{
	auto& Timers=GetWorld()->GetTimerManager();
	Timers.ClearTimer(Clock);
	const auto& B=States[0];
	double Due=B.Power ? (B.Pulses>0 ? FMath::Min(B.Next,B.End) : B.End) : DBL_MAX;
	if (Has(EK::Sinking)) Due=FMath::Min(Due,States[4].End);
	if (Due<DBL_MAX) Timers.SetTimer(Clock,this,&UCombatKeywords::UpdateTimed,FMath::Max(.0001,Due-GetWorld()->GetTimeSeconds()),false);
}

void UCombatKeywords::UpdateTimed()
{
	const double Now=GetWorld()->GetTimeSeconds()+.00001;
	if (Has(EK::Sinking) && Now>=States[4].End) Remove(EK::Sinking);
	auto& B=States[0];
	while (B.Power && B.Pulses>0 && B.Next<=FMath::Min(Now,B.End+.00001))
	{
		--B.Pulses;
		B.Next+=BurnInterval;
		Deal(EK::Burn);
	}
	if (B.Power && Now>=B.End) Remove(EK::Burn);
	Schedule();
}

float UCombatKeywords::Slow() const { return FMath::Min(MaxSlow,Power(EK::Sinking)*SlowPerStack); }
float UCombatKeywords::Vulnerability() const { return FMath::Min(MaxVulnerability,Power(EK::Sinking)*VulnerabilityPerStack); }
float UCombatKeywords::IncomingScale() const
{
	const auto* S=GetOwner()->FindComponentByClass<UEnemyStagger>();
	return Incoming*(1+Vulnerability())*(S && S->Active() ? S->DamageMultiplier : 1.f);
}
float UCombatKeywords::StatusDamage(EK Key) const
{
	const float Factor=Key==EK::Burn ? BurnFactor : Key==EK::Bleed ? BleedFactor : Key==EK::Rupture ? RuptureFactor : 0.f;
	return Has(Key) ? States[int32(Key)].Attack*Power(Key)*Factor : 0;
}
void UCombatKeywords::Deal(EK Key)
{
	const int32 Value=Power(Key);
	const float Applied=CombatDamage::ApplyStatus(GetOwner(),StatusDamage(Key),Applier(Key));
	if (Applied>0)
	{
		LastBonus=Applied;
		Trigger(Key,Value);
	}
}


void UCombatKeywords::BurstInternal(bool bTest)
{
	if (!Has(EK::Tremor)) return;
	const int32 Value=Power(EK::Tremor);
	const float Amount=Value*ThresholdPerPower;
	auto* S=GetOwner()->FindComponentByClass<UEnemyStagger>();
	if (S && Health && MaxHealth && Health()>0 && Amount>0 && S->NextLine()!=INDEX_NONE)
	{
		if (S->Crossed(Health(),Health(),MaxHealth(),Applier(EK::Tremor),Amount,bTest) && EnterBreak) EnterBreak();
		if (auto* Audio=GetOwner()->FindComponentByClass<UCombatAudio>()) Audio->PlayTremorBurst();
		Trigger(EK::Tremor,Value);
	}
	Remove(EK::Tremor);
}

float UCombatKeywords::Chance() const { return FMath::Min(MaxChance,Power(EK::Poise)*ChancePerPower); }
float UCombatKeywords::ChargePreview(const FCombatAttack& Data) const
{
	const auto& Cost=Data.ChargeSpend;
	return Data.bSkill && Data.bCanConsumeCharge && Cost.Cost>0 &&
		Power(EK::Charge)>=FMath::Max(Cost.RequiredCharge,Cost.Cost) ? Cost.DamageMultiplier : 1.f;
}

void UCombatKeywords::CommitSkill(FCombatAttack& Data)
{
	LastSpent=LastBurst=0;
	Data.bSkill=true;
	Data.CommittedScale=ChargePreview(Data);
	const auto& Cost=Data.ChargeSpend;
	if (Data.bCanConsumeCharge && Power(EK::Charge)>=Cost.RequiredCharge && Consume(EK::Charge,Cost.Cost))
	{
		LastSpent=Cost.Cost;
		Trigger(EK::Charge,LastSpent);
	}
}

void UCombatKeywords::BeginStrike()
{
	bAwarded=bCritical=false;
	if (Has(EK::Bleed))
	{
		Deal(EK::Bleed);
		Reduce(EK::Bleed,1);
	}
}
float UCombatKeywords::StrikeScale(const FCombatAttack& Data)
{
	const float Probability=Chance();
	bCritical=Probability>0 && (Probability>=1 || FMath::FRand()<Probability);
	return (Data.bSkill ? Data.CommittedScale : 1.f)*(bCritical ? CriticalMultiplier : 1.f);
}

void UCombatKeywords::Hit(AActor* Target,float Damage,float Attack,const FCombatAttack& Data)
{
	if (Damage<=0 || !Target) return;
	if (bCritical)
	{
		Trigger(EK::Poise,Power(EK::Poise));
		Reduce(EK::Poise,1);
		if (auto* Audio=Target->FindComponentByClass<UCombatAudio>()) Audio->PlayPoiseCritical();
	}
	if (Data.bGrantsPoise) Grant(EK::Poise,PoiseGrant,GetOwner(),Attack);
	else if (Enabled(EK::Poise)) TestGrant(this,EK::Poise,PoiseGrant,Attack);
	if (!bAwarded && Data.ChargeGain>0)
	{
		Grant(EK::Charge,Data.ChargeGain,GetOwner(),Attack);
		bAwarded=true;
	}
	if (Enabled(EK::Charge) && !Data.bSkill && !bAwarded)
	{
		TestGrant(this,EK::Charge,ChargeGrant,Attack);
		bAwarded=true;
	}
	auto* T=Target->FindComponentByClass<UCombatKeywords>();
	if (!T) return;
	LastTarget=T;
	T->LastDirect=Damage;
	T->LastBonus=0;
	if (T->Health && T->Health()<=0) return;
	if (bTesting)
	{
		const int32 Grants[]={BurnGrant,BleedGrant,TremorGrant,RuptureGrant,SinkingGrant};
		for (int32 I=0;I<5;++I) if ((!Data.bSkill || EK(I)!=EK::Tremor) && Enabled(EK(I))) TestGrant(T,EK(I),Grants[I],Attack);
	}
	if (Data.bSkill && Data.bTremorBurst && (!Data.bTrainingBurst || bTesting) && T->Has(EK::Tremor))
	{
		LastBurst=T->Power(EK::Tremor);
		T->BurstInternal(Data.bTrainingBurst);
	}
}
void UCombatKeywords::DirectHit()
{
	if ((!Health || Health()>0) && Power(EK::Rupture)>=RuptureThreshold)
	{
		Deal(EK::Rupture);
		Reduce(EK::Rupture,RuptureThreshold);
	}
}
