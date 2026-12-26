#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CombatVitalsHUD.generated.h"

UCLASS()
class ACombatVitalsHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	void DrawEnemyVitals();
};
