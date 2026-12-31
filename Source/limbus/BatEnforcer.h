#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyStagger.h"
#include "CombatKeywords.h"
#include "CombatFeedbackComponent.h"
#include "WeaponEffectsComponent.h"
#include "BatEnforcer.generated.h"

UCLASS()
class ABatEnforcer : public ACharacter
{
	GENERATED_BODY()
public:
	ABatEnforcer();
	UPROPERTY(VisibleAnywhere,Category="Combat")
	TObjectPtr<UCombatKeywords> Keywords;
	class UCombatAudio* GetCombatAudio() const { return CombatAudio.Get(); }
	void EnterStagger();
	void SetTrainingAI(bool Enabled);
	void ParkTraining(bool Pause);
	bool IsStaggered() const { return Stagger->Active(); }
	const UEnemyStagger* GetStagger() const { return Stagger; }
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Defense")
	FCombatDefense Defense;
	const FStrikeStyle* GetStrikeStyle(int32 Index) const
	{
		return StrikeStyles.IsValidIndex(Index) ? &StrikeStyles[Index] : nullptr;
	}
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* Attacker, AActor* Source) override;

protected:
	UPROPERTY(VisibleAnywhere, Category="Audio")
	TObjectPtr<class UCombatAudio> CombatAudio;
	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UEnemyStagger> Stagger;
	enum class EAction : uint8 { Idle, Walk, Run, Sweep, Slam, Hit };
	UPROPERTY()
	TArray<TObjectPtr<class UAnimSequence>> Clips;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<class UStaticMeshComponent> Bat;
	float AttackRange = 145.f;
	float FirstContactTime = 21.f / 30.f;
	bool bSingleStrike = false;
	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWeaponEffectsComponent> WeaponEffects;
	UPROPERTY(EditAnywhere, Category="Combat|Impact", EditFixedSize)
	TArray<FStrikeStyle> StrikeStyles;

private:
	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UCombatFeedbackComponent> CombatFeedback;
	UPROPERTY(EditAnywhere, Category="Combat|Impact")
	ECombatImpact RegularImpact = ECombatImpact::Normal;
	UPROPERTY(EditAnywhere, Category="Combat|Impact")
	ECombatImpact SlamImpact = ECombatImpact::Heavy;
	UPROPERTY(EditDefaultsOnly, Category="Combat", meta=(ClampMin="1"))
	float MaxHealth = 100.f;

	EAction Action = EAction::Idle;
	bool bSlamNext = false;
	bool bTrainingAI=true,bParked=false,bOldHidden=false,bOldCollision=false,bOldPause=false,bOldMove=false;
	double ParkTime=0;
	bool bContact[2] = {};
	float Health = 100.f;
	float Wait = 1.f;
	float PreviousTime = 0.f;
	FTransform Home;
	FTransform PreviousBat;
	void Play(EAction Next, bool bRestart = false);
	void CheckBat(class AlimbusCharacter* Player, float Time);
};

UCLASS()
class AIronEnforcer : public ABatEnforcer
{
	GENERATED_BODY()
public:
	AIronEnforcer();
};
