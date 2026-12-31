#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatFeedbackComponent.h"
#include "CombatDamage.h"
#include "EnemyStagger.generated.h"

// The owner supplies its existing hit sequence and AI gate. No separate tick or timer.
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class UEnemyStagger : public UActorComponent
{
	GENERATED_BODY()
public:
	UEnemyStagger();

	UPROPERTY(EditAnywhere, Category="Stagger")
	bool bEnabled = true;
	void DelayTraining(double Delta) { if (Ends>=0) { Started+=Delta; Ends+=Delta; } }
	UPROPERTY(EditAnywhere, Category="Stagger", meta=(ClampMin="0",ClampMax="1"))
	TArray<float> Thresholds;
	UPROPERTY(EditAnywhere, Category="Stagger", meta=(ClampMin="0.01",Units="s"))
	float Duration = 3.f;
	UPROPERTY(EditAnywhere, Category="Stagger", meta=(ClampMin="0"))
	float DamageMultiplier = 2.f;
	UPROPERTY(EditAnywhere, Category="Stagger", meta=(ClampMin="0",ClampMax="1"))
	float HoldFraction = .4f;
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	FLinearColor LineColor = FLinearColor(1.f,.57f,.028f);
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	FLinearColor TextColor = FLinearColor(1.f,.69f,.09f);
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	bool bFlash = true;
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	TObjectPtr<class UNiagaraSystem> Effect;
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	TObjectPtr<class USoundBase> BreakSound;
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation", meta=(ClampMin="0"))
	float BreakVolume = 1.1f;
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	TObjectPtr<class USoundBase> HitSound;
	UPROPERTY(EditAnywhere, Category="Stagger|Presentation")
	FImpactResponse Camera;

	int32 NextLine() const;
	UPROPERTY(EditAnywhere,Category="Stagger") TObjectPtr<class UAnimSequence> Reaction;
	bool Active() const;
	float RemainingFraction() const;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	bool Available(int32 Index) const { return bEnabled && !Consumed.Contains(Index); }
	bool Crossed(float Previous, float Current, float Maximum, AActor* Source, float Raise=0,bool bTest=false);
	float Ratio(int32 Index,float Maximum) const;
	void ClearTestRaise(USkeletalMeshComponent* Mesh);
	void RecordDamage(float Value, bool bEnhanced, EWeaponContact Type);
	void UpdatePose(USkeletalMeshComponent* Mesh,float ClipLength);
	void Release(USkeletalMeshComponent* Mesh);
	void ResetLife(USkeletalMeshComponent* Mesh);
	double Started = -1;
	float BrokenRatio = 0;
	TArray<FCombatNumber> Numbers;

private:
	TSet<int32> Consumed;
	TSet<int32> TestConsumed;
	TMap<int32,float> Raises,TemporaryRaises;
	bool bTestBreak=false;
	double Ends = -1;
	bool bHeld = false;
	UPROPERTY(Transient)
	TObjectPtr<class UNiagaraComponent> Burst;
};
