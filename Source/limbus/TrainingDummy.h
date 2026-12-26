#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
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

private:
	UPROPERTY()
	TObjectPtr<class UTextRenderComponent> Label;
	UPROPERTY()
	TObjectPtr<USceneComponent> Body;
	float Health = 100.f;
	float LastDamage = 0.f;
	float SinceHit = 5.f;
	void UpdateLabel();
};

