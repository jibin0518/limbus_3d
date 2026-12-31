#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatDamage.h"
#include "TrainingDummy.generated.h"

UCLASS()
class ATrainingDummy : public AActor
{
	GENERATED_BODY()
public:
	ATrainingDummy();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Source) override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<class UCombatKeywords> Keywords;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UEnemyStagger> Stagger;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UCombatAudio> Audio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UWeaponEffectsComponent> FX;
	UPROPERTY(EditAnywhere,Category="Training",meta=(ClampMin="1")) float VirtualMax=1000;
	UPROPERTY(EditAnywhere,Category="Training",meta=(ClampMin="0.1")) float IdleSeconds=3;
	UPROPERTY(EditAnywhere,Category="Training") FCombatDefense Defense;
	const bool bInfiniteHealth=true;
	float VirtualHP=1000,LastDamage=0,Peak=0,Total=0;
	int32 DirectHits=0,StatusHits=0,Criticals=0;
	float DPS() const;
	void ResetTraining();
	void ResetThreshold();
private:
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	double First=-1,Last=-1,Elapsed=0;
	float SinceHit=5;
	bool bBroken=false;
};

