#pragma once

#include "CoreMinimal.h"
#include "CombatDamage.generated.h"

struct FDamageEvent;
struct FHitResult;

// Preserve the original serialized contact ordinals.
UENUM(BlueprintType)
enum class EWeaponContact : uint8 { Slash, Pierce, Blunt, None };

UENUM(BlueprintType)
enum class EResistanceGrade : uint8 { Resistant, Endured, Normal, Weak, Fatal };

UENUM(BlueprintType)
enum class ESinAffinity : uint8 { None, Wrath, Lust, Sloth, Gluttony, Gloom, Pride, Envy };

USTRUCT(BlueprintType)
struct FChargeSpend
{
	GENERATED_BODY()
	// Zero cost disables spending; -1 uses the component's default per-unit coefficient.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="0"))
	int32 Cost = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge",meta=(ClampMin="0"))
	int32 RequiredCharge=0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge",meta=(ClampMin="0"))
	float DamageMultiplier=1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="-1"))
	float PerUnit = -1.f;
};

struct FCombatNumber
{
	double Start;
	float Value;
	bool bEnhanced;
	EWeaponContact Type;
	static void Add(TArray<FCombatNumber>& List,double Now,float Value,bool bEnhanced,EWeaponContact Type);
};

USTRUCT(BlueprintType)
struct FCombatAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0"))
	float BaseDamage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(DisplayName="Physical Type"))
	EWeaponContact Contact = EWeaponContact::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage")
	ESinAffinity Sin = ESinAffinity::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage")
	FChargeSpend ChargeSpend;
	// Applied to the dealer only on confirmed direct hits. Uses the component's PoiseGrant.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage|Keywords")
	bool bGrantsPoise = false;
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Damage")
	bool bCanConsumeCharge=false;
	// Set only by the skill execution path, never by basic strike defaults.
	bool bSkill=false;
	bool bTrainingBurst=false;
	float CommittedScale=1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage",meta=(ClampMin="0"))
	int32 ChargeGain=0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage")
	bool bTremorBurst=false;

	FCombatAttack() = default;
	FCombatAttack(float Damage, EWeaponContact Type, ESinAffinity Affinity = ESinAffinity::None)
		: BaseDamage(Damage), Contact(Type), Sin(Affinity) {}
};

USTRUCT(BlueprintType)
struct FCombatDefense
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physical")
	EResistanceGrade SlashResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physical")
	EResistanceGrade PierceResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Physical")
	EResistanceGrade BluntResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade WrathResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade LustResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade SlothResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade GluttonyResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade GloomResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade PrideResistance = EResistanceGrade::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sin")
	EResistanceGrade EnvyResistance = EResistanceGrade::Normal;

	EResistanceGrade GetPhysicalResistance(EWeaponContact Type) const;
	EResistanceGrade GetSinResistance(ESinAffinity Sin) const;
};

namespace CombatDamage
{
	float Multiplier(EResistanceGrade Grade);
	float Apply(AActor* Target, const FCombatAttack& Attack, float Buff, AController* Instigator,
		AActor* Source, const FHitResult* Hit = nullptr, FVector Direction = FVector::ZeroVector);
	EWeaponContact Contact(const FDamageEvent& Event);
	bool IsStatus(const FDamageEvent& Event);
	float ApplyStatus(AActor* Target,float Amount,AActor* Source);
	float Resolve(const FDamageEvent& Event, float Accepted, const FCombatDefense& Defense,
		float StaggerFactor, const AActor* Source, const AActor* Target, float Incoming = 1.f);
}
