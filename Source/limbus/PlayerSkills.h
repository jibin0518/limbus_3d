#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatFeedbackComponent.h"
#include "CombatDamage.h"
#include "PlayerSkills.generated.h"

class AlimbusCharacter;
class UAnimSequence;
class USoundBase;

UENUM(BlueprintType)
enum class EPlayerSkillEffect : uint8 { Recovery, Awakening, Sweep };

USTRUCT(BlueprintType)
struct FPlayerSkillSpec
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Skill")
	EPlayerSkillEffect Effect = EPlayerSkillEffect::Recovery;
	// Metadata for direct skill attacks. Recovery and Awakening do not inflict hits.
	UPROPERTY(EditAnywhere, Category="Skill")
	FCombatAttack Attack;
	UPROPERTY(EditAnywhere,Category="Sweep") TObjectPtr<class UAnimMontage> Montage;
	UPROPERTY(EditAnywhere,Category="Sweep", meta=(ClampMin="0")) float AttackRatio=2.f;
	UPROPERTY(EditAnywhere,Category="Sweep", meta=(ClampMin="1",Units="cm")) float Radius=200.f;
	UPROPERTY(EditAnywhere,Category="Sweep", meta=(ClampMin="1",ClampMax="360")) float ArcDegrees=180.f;
	UPROPERTY(EditAnywhere, Category="Skill", meta=(ClampMin="0",Units="s"))
	float Cooldown = 20.f;
	UPROPERTY(EditAnywhere, Category="Skill", meta=(ClampMin="0.01",Units="s"))
	float Duration = 2.5f;
	UPROPERTY(EditAnywhere, Category="Skill")
	TObjectPtr<UAnimSequence> Animation;
	UPROPERTY(EditAnywhere, Category="Skill")
	TObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, Category="Skill", meta=(ClampMin="0"))
	float SoundVolume = 1.f;
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin="0",ClampMax="1"))
	float HealFraction = .30f;
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin="0",Units="s"))
	float DrinkStart = .80f;
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin="0",Units="s"))
	float DrinkEnd = 1.77f;
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin="0",Units="s"))
	float BlendSeconds = .12f;
	UPROPERTY(EditAnywhere, Category="Recovery")
	TObjectPtr<class USkeletalMesh> Cup;
	UPROPERTY(EditAnywhere, Category="Awakening", meta=(ClampMin="0"))
	float MoveMultiplier = 1.3f;
	UPROPERTY(EditAnywhere, Category="Awakening", meta=(ClampMin="0.1"))
	float AttackMultiplier = 1.4f;
	UPROPERTY(EditAnywhere, Category="Awakening", meta=(ClampMin="0"))
	float DamageMultiplier = 1.5f;
	UPROPERTY(EditAnywhere, Category="Awakening")
	FImpactResponse Camera;
};

UCLASS(ClassGroup=(Combat),meta=(BlueprintSpawnableComponent))
class UPlayerSkills : public UActorComponent
{
	GENERATED_BODY()
public:
	UPlayerSkills();
	UPROPERTY(EditAnywhere, Category="Skills")
	FPlayerSkillSpec SkillE;
	UPROPERTY(EditAnywhere,Category="Skills")
	FPlayerSkillSpec DefaultSweep;
	UPROPERTY(EditAnywhere,Category="Skills|Sweep",meta=(ClampMin="0.1",ClampMax="5"))
	float SweepSkillPlayRate=1.5f;
	float SweepRate=1.f;
	bool Sweeping() const { return Casting() && CastSpec.Effect==EPlayerSkillEffect::Sweep; }
	FCombatAttack SweepAttack(int32 Slot=0) const;
	UPROPERTY(EditAnywhere, Category="Skills")
	FPlayerSkillSpec SkillR;
	UPROPERTY(EditAnywhere, Category="Skills|Presentation")
	bool bEnableVisuals = true;
	UPROPERTY(EditAnywhere, Category="Skills|Presentation")
	bool bAfterimages = true;
	UPROPERTY(EditAnywhere, Category="Skills|Presentation",meta=(ClampMin="0.01"))
	float GhostLife = .18f;
	UPROPERTY(EditAnywhere, Category="Skills|Presentation",meta=(ClampMin="0",ClampMax="1"))
	float GhostOpacity = .19f;

	const FPlayerSkillSpec& Spec(int32 Slot) const { return Slot == 0 ? (bDefault ? DefaultSweep : SkillE) : SkillR; }
	void Use(int32 Slot);
	bool CanUse(int32 Slot) const;
	float CooldownLeft(int32 Slot) const;
	float ActiveLeft(int32 Slot) const;
	bool Casting() const { return CastSlot != INDEX_NONE; }
	bool Awakened() const { return BuffSlot != INDEX_NONE && ActiveLeft(BuffSlot)>0.f; }
	float MoveFactor() const { return Awakened() ? Buff.MoveMultiplier : 1.f; }
	float AttackFactor() const { return Awakened() ? Buff.AttackMultiplier : 1.f; }
	float DamageFactor() const { return Awakened() ? Buff.DamageMultiplier : 1.f; }
	void Update();
	void Interrupt();
	void ResetSkills();
	bool PlayingIntro() const;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AlimbusCharacter> Player;
	UPROPERTY(Transient)
	FPlayerSkillSpec CastSpec;
	UPROPERTY(Transient)
	FPlayerSkillSpec Buff;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> BeforeCast;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UPoseableMeshComponent>> Ghosts;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> GhostMaterials;
	UPROPERTY()
	TObjectPtr<class UMaterialInterface> GhostMaterial;
	double GhostTimes[3] = {-1,-1,-1};
	int32 NextGhost = 0;
	double NextGhostTime = 0;
	int32 CastSlot = INDEX_NONE;
	int32 BuffSlot = INDEX_NONE;
	friend class UBladeClan;
	double Ready[2] = {};
	double CastStart = 0;
	double BuffStart = 0;
	double Granted = 0;
	float BeforePosition = 0;
	bool bDefault=false;
	float LastTime=0,WindowStart=0,WindowEnd=0,SweptAngle=0;
	FVector SweepForward;
	FTransform LastSword;
	TSet<TWeakObjectPtr<AActor>> SweepHits;
	void BeginSweep(int32 Slot,const FPlayerSkillSpec& Config);
	void UpdateSweep();
	void AdvanceDrink(float Elapsed);
	void FinishCast();
	void FinishBuff();
	void UpdateGhosts(double Now);
};
