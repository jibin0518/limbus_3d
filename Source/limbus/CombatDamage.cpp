#include "CombatDamage.h"
#include "limbusCharacter.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "HAL/IConsoleManager.h"

namespace
{
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<int32> DebugDamage(TEXT("limbus.DebugDamage"), 0,
		TEXT("Log damage factors on each hit (0 off, 1 on)."));
#endif

	// Per-hit data travels with the normal UE event, including nested hits on the same frame.
	template<typename TBase, int32 Id>
	struct TCombatEvent final : TBase
	{
		static constexpr int32 ClassID = Id;
		FCombatAttack Attack;
		float Buff;

		template<typename... TArgs>
		TCombatEvent(const FCombatAttack& Data, float Scale, TArgs&&... Args)
			: TBase(Forward<TArgs>(Args)...), Attack(Data), Buff(Scale) {}

		virtual int32 GetTypeID() const override { return ClassID; }
		virtual bool IsOfType(int32 Type) const override { return Type==ClassID || TBase::IsOfType(Type); }
	};
	using FStatusHit = TCombatEvent<FDamageEvent, 0x4C430003>;
	using FDirectHit = TCombatEvent<FDamageEvent, 0x4C430001>;
	using FWeaponHit = TCombatEvent<FPointDamageEvent, 0x4C430002>;
}

EResistanceGrade FCombatDefense::GetPhysicalResistance(EWeaponContact Type) const
{
	switch (Type)
	{
	case EWeaponContact::Slash: return SlashResistance;
	case EWeaponContact::Pierce: return PierceResistance;
	case EWeaponContact::Blunt: return BluntResistance;
	default: return EResistanceGrade::Normal;
	}
}

EResistanceGrade FCombatDefense::GetSinResistance(ESinAffinity Sin) const
{
	switch (Sin)
	{
	case ESinAffinity::Wrath: return WrathResistance;
	case ESinAffinity::Lust: return LustResistance;
	case ESinAffinity::Sloth: return SlothResistance;
	case ESinAffinity::Gluttony: return GluttonyResistance;
	case ESinAffinity::Gloom: return GloomResistance;
	case ESinAffinity::Pride: return PrideResistance;
	case ESinAffinity::Envy: return EnvyResistance;
	default: return EResistanceGrade::Normal;
	}
}

float CombatDamage::Multiplier(EResistanceGrade Grade)
{
	switch (Grade)
	{
	case EResistanceGrade::Resistant: return .5f;
	case EResistanceGrade::Endured: return .75f;
	case EResistanceGrade::Weak: return 1.5f;
	case EResistanceGrade::Fatal: return 2.f;
	default: return 1.f;
	}
}

float CombatDamage::Apply(AActor* Target, const FCombatAttack& Attack, float Buff,
	AController* Instigator, AActor* Source, const FHitResult* Hit, FVector Direction)
{
	if (!IsValid(Target) || Attack.BaseDamage*Buff<=0.f) return 0.f;
	auto* Victim=Target->FindComponentByClass<UCombatKeywords>();
	if (Victim && Victim->Health && Victim->Health()<=0) return 0;
	auto* Dealer=IsValid(Source) ? Source->FindComponentByClass<UCombatKeywords>() : nullptr;
	const float Power=Attack.BaseDamage*Buff;
	if (Dealer && Victim) Buff*=Dealer->StrikeScale(Attack);
	const float Amount=Attack.BaseDamage*Buff;
	auto Confirm=[&](float Applied)
	{
		if (Applied>0 && IsValid(Target) && IsValid(Victim))
		{
			if (IsValid(Dealer)) Dealer->Hit(Target,Applied,Power,Attack);
			Victim->DirectHit();
		}
		return Applied;
	};
	const TSubclassOf<UDamageType> Type = UDamageType::StaticClass();
	if (Hit)
	{
		const FWeaponHit Event(Attack,Buff,Amount,*Hit,Direction,Type);
		return Confirm(Target->TakeDamage(Amount,Event,Instigator,Source));
	}
	const FDirectHit Event(Attack,Buff,Type);
	return Confirm(Target->TakeDamage(Amount,Event,Instigator,Source));
}

void FCombatNumber::Add(TArray<FCombatNumber>& List,double Now,float Value,bool bEnhanced,EWeaponContact Type)
{
	List.RemoveAll([Now](const FCombatNumber& N){ return Now-N.Start>=.72; });
	if (List.Num()>=6) List.RemoveAt(0);
	List.Add({Now,Value,bEnhanced,Type});
}

EWeaponContact CombatDamage::Contact(const FDamageEvent& Event)
{
	if (Event.GetTypeID()==FWeaponHit::ClassID) return static_cast<const FWeaponHit&>(Event).Attack.Contact;
	if (Event.GetTypeID()==FDirectHit::ClassID) return static_cast<const FDirectHit&>(Event).Attack.Contact;
	return EWeaponContact::None;
}

bool CombatDamage::IsStatus(const FDamageEvent& Event)
{
	return Event.GetTypeID()==FStatusHit::ClassID;
}

float CombatDamage::ApplyStatus(AActor* Target,float Amount,AActor* Source)
{
	if (!IsValid(Target) || Amount<=0) return 0;
	const FStatusHit Event(FCombatAttack(Amount,EWeaponContact::None),1.f,UDamageType::StaticClass());
	return Target->TakeDamage(Amount,Event,nullptr,Source);
}

float CombatDamage::Resolve(const FDamageEvent& Event, float Accepted, const FCombatDefense& Defense,
	float StaggerFactor, const AActor* Source, const AActor* Target, float Incoming)
{
	// Accepted already includes the attacker's buffs and any adjustment by Super::TakeDamage.
	FCombatAttack Data(Accepted,EWeaponContact::None);
	float Buff = 1.f;
	if (Event.GetTypeID()==FWeaponHit::ClassID)
	{
		const auto& Hit = static_cast<const FWeaponHit&>(Event);
		Data = Hit.Attack;
		Buff = Hit.Buff;
	}
	else if (Event.GetTypeID()==FDirectHit::ClassID)
	{
		const auto& Hit = static_cast<const FDirectHit&>(Event);
		Data = Hit.Attack;
		Buff = Hit.Buff;
	}

	const EResistanceGrade Grade = Defense.GetPhysicalResistance(Data.Contact);
	const float Physical = Data.Contact==EWeaponContact::None ? 1.f : Multiplier(Grade);
	const auto* Attacker = Cast<AlimbusCharacter>(Source);
	const float Outgoing = Attacker && !IsStatus(Event) ? Attacker->OutgoingScale() : 1.f;
	const float FinalDamage = Accepted * Physical * StaggerFactor * Incoming * Outgoing;
#if !UE_BUILD_SHIPPING
	if (DebugDamage.GetValueOnGameThread()!=0)
	{
		UE_LOG(LogTemp, Display, TEXT("CombatDamage Source=%s Target=%s Base=%.3f Buff=%.3f Type=%s Sin=%s Grade=%s Physical=%.3f Stagger=%.3f Incoming=%.3f Outgoing=%.3f Final=%.3f"),
			*GetNameSafe(Source),*GetNameSafe(Target),Data.BaseDamage,Buff,
			*StaticEnum<EWeaponContact>()->GetNameStringByValue(int64(Data.Contact)),
			*StaticEnum<ESinAffinity>()->GetNameStringByValue(int64(Data.Sin)),
			*StaticEnum<EResistanceGrade>()->GetNameStringByValue(int64(Grade)),Physical,StaggerFactor,Incoming,Outgoing,FinalDamage);
	}
#endif
	return FinalDamage;
}
