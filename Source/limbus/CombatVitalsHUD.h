#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CombatDamage.h"
#include "CombatVitalsHUD.generated.h"

UCLASS()
class ACombatVitalsHUD : public AHUD
{
	GENERATED_BODY()
public:
	ACombatVitalsHUD();
	virtual void NotifyHitBoxClick(FName BoxName) override;
	UPROPERTY(EditAnywhere, Category="Damage Numbers")
	TObjectPtr<class UTexture2D> SlashIcon;
	UPROPERTY(EditAnywhere, Category="Damage Numbers")
	TObjectPtr<class UTexture2D> PierceIcon;
	UPROPERTY(EditAnywhere, Category="Damage Numbers")
	TObjectPtr<class UTexture2D> BluntIcon;
	UPROPERTY(EditAnywhere, Category="Damage Numbers",meta=(ClampMin="0"))
	float IconGap=4.f;
	UPROPERTY(EditAnywhere, Category="Damage Numbers",meta=(ClampMin="0"))
	float IconScale=1.f;

	// Burn, Bleed, Tremor, Rupture, Sinking, Poise, Charge
	UPROPERTY(EditAnywhere,EditFixedSize,Category="Keyword UI") TArray<TObjectPtr<UTexture2D>> KeywordIcons;
	UPROPERTY(EditAnywhere,Category="Keyword UI",meta=(ClampMin="12")) float PlayerIconSize=32;
	UPROPERTY(EditAnywhere,Category="Keyword UI",meta=(ClampMin="12")) float EnemyIconSize=22;
	UPROPERTY(EditAnywhere,Category="Keyword UI") float PlayerGap=5;
	UPROPERTY(EditAnywhere,Category="Keyword UI") float EnemyGap=3;
	UPROPERTY(EditAnywhere,Category="Keyword UI") FVector2D PlayerOffset=FVector2D(0,5);
	UPROPERTY(EditAnywhere,Category="Keyword UI") FVector2D EnemyOffset=FVector2D(8,0);
	virtual void DrawHUD() override;
private:
	TArray<FBox2D,TInlineAllocator<8>> Nameplates;
	void DrawEnemyVitals();
	void DrawTraining(const class UCombatKeywords& K);
	void DrawStatusRow(const class UCombatKeywords& K,FVector2D TopLeft,float Size,float Gap);
	void DrawNumbers(const TArray<FCombatNumber>& Numbers,FVector2D Anchor,FLinearColor Gold);
	void DrawKeywords(const class AlimbusCharacter& Player);
};
