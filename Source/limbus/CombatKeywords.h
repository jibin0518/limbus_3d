#pragma once
#include "CoreMinimal.h"
#include "CombatDamage.h"
#include "Components/ActorComponent.h"
#include "CombatKeywords.generated.h"

class UEnemyStagger;
class UNiagaraSystem;
UENUM(BlueprintType)
enum class ECombatKeyword : uint8 { Burn, Bleed, Tremor, Rupture, Sinking, Poise, Charge, Num UMETA(Hidden) };

struct FKeywordState
{
	int32 Power=0;
	float Attack=0;
	double End=0, Next=0;
	int32 Pulses=0;
	TWeakObjectPtr<AActor> Source;
};

USTRUCT()
struct FKeywordVisual
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere) TObjectPtr<UNiagaraSystem> System;
	UPROPERTY(EditAnywhere) FLinearColor Tint=FLinearColor::White;
	UPROPERTY(EditAnywhere) TArray<FVector2D> Sizes;
	float Scale(int32 Power) const;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FKeywordEvent,ECombatKeyword,int32);
UCLASS(ClassGroup=(Combat),meta=(BlueprintSpawnableComponent))
class UCombatKeywords : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Keywords|Burn", meta=(ClampMin="0"))
	int32 MaxBurn = 99;
	UPROPERTY(EditAnywhere, Category="Keywords|Burn", meta=(ClampMin=".01"))
	float BurnDuration = 5.f;
	UPROPERTY(EditAnywhere, Category="Keywords|Burn", meta=(ClampMin=".01"))
	float BurnInterval = 1.f;
	UPROPERTY(EditAnywhere, Category="Keywords|Burn", meta=(ClampMin="1"))
	int32 BurnTicks = 5;
	UPROPERTY(EditAnywhere, Category="Keywords|Burn", meta=(ClampMin="0"))
	float BurnFactor = .02f;
	UPROPERTY(EditAnywhere, Category="Keywords|Burn", meta=(ClampMin="0"))
	int32 BurnGrant = 3;

	UPROPERTY(EditAnywhere, Category="Keywords|Bleed", meta=(ClampMin="0"))
	int32 MaxBleed = 99;
	UPROPERTY(EditAnywhere, Category="Keywords|Bleed", meta=(ClampMin="0"))
	float BleedFactor = .15f;
	UPROPERTY(EditAnywhere, Category="Keywords|Bleed", meta=(ClampMin="0"))
	int32 BleedGrant = 3;

	UPROPERTY(EditAnywhere, Category="Keywords|Tremor", meta=(ClampMin="0"))
	int32 MaxTremor = 99;
	UPROPERTY(EditAnywhere, Category="Keywords|Tremor", meta=(ClampMin="0"))
	float ThresholdPerPower = 1.f;
	UPROPERTY(EditAnywhere, Category="Keywords|Tremor", meta=(ClampMin="0"))
	int32 TremorGrant = 10;

	UPROPERTY(EditAnywhere, Category="Keywords|Rupture", meta=(ClampMin="0"))
	int32 MaxRupture = 99;
	UPROPERTY(EditAnywhere, Category="Keywords|Rupture", meta=(ClampMin="1"))
	int32 RuptureThreshold = 4;
	UPROPERTY(EditAnywhere, Category="Keywords|Rupture", meta=(ClampMin="0"))
	float RuptureFactor = .30f;
	UPROPERTY(EditAnywhere, Category="Keywords|Rupture", meta=(ClampMin="0"))
	int32 RuptureGrant = 3;

	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin="0"))
	int32 MaxSinking = 10;
	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin=".01"))
	float SinkingDuration = 5.f;
	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin="0", ClampMax="1"))
	float SlowPerStack = .03f;
	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin="0"))
	float VulnerabilityPerStack = .03f;
	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin="0", ClampMax="1"))
	float MaxSlow = .30f;
	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin="0"))
	float MaxVulnerability = .30f;
	UPROPERTY(EditAnywhere, Category="Keywords|Sinking", meta=(ClampMin="0"))
	int32 SinkingGrant = 1;

	UPROPERTY(EditAnywhere, Category="Keywords|Poise", meta=(ClampMin="0"))
	int32 MaxPoise = 20;
	UPROPERTY(EditAnywhere, Category="Keywords|Poise", meta=(ClampMin="0", ClampMax="1"))
	float ChancePerPower = .05f;
	UPROPERTY(EditAnywhere, Category="Keywords|Poise", meta=(ClampMin="0", ClampMax="1"))
	float MaxChance = 1.f;
	UPROPERTY(EditAnywhere, Category="Keywords|Poise", meta=(ClampMin="1"))
	float CriticalMultiplier = 1.5f;
	UPROPERTY(EditAnywhere, Category="Keywords|Poise", meta=(ClampMin="0"))
	int32 PoiseGrant = 2;

	UPROPERTY(EditAnywhere, Category="Keywords|Charge", meta=(ClampMin="0"))
	int32 MaxCharge = 20;
	UPROPERTY(EditAnywhere, Category="Keywords|Charge", meta=(ClampMin="0"))
	int32 ChargeGrant = 5;
	UPROPERTY(EditAnywhere, Category="Keywords|Charge", meta=(ClampMin="0"))
	float DefaultPerCharge = .1f;
	UPROPERTY(EditAnywhere, Category="Keywords|Charge")
	FChargeSpend TestSweep;
	virtual void BeginPlay() override;
	struct FIcon { FString Text; double Increased=-1; int32 Value=0; };
	FIcon Icons[7];
	uint8 IconMask=0;
	void UpdateIcon(ECombatKeyword Key,int32 Value);
	float ChargePreview(const FCombatAttack& Data) const;
	void CommitSkill(FCombatAttack& Data);
	int32 LastSpent=0,LastBurst=0;

	UCombatKeywords();
	void BindKeys(UInputComponent* Input);
	void HandleKey(FKey Key);
	void PressKey(FKey Key);
	void ReleaseKey(FKey Key) { HeldKeys.Remove(Key); }
	TSet<FKey> HeldKeys;
	void ToggleTest();
	UPROPERTY(EditAnywhere,Category="Training",meta=(ClampMin="120")) float SpawnDistance=400;
	UPROPERTY(EditAnywhere,Category="Training",meta=(ClampMin="110")) float SpawnSpacing=160;
	bool bTrainingAI=true,bDummyBreak=true;
	TArray<TWeakObjectPtr<AActor>> Spawned;
	AActor* TrainingSelection() const;
	void PauseTrainingClock(bool Pause,double Delay);
	void Plus() { HandleKey(EKeys::Add); }
	void ResetTest();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	bool Active() const { return bTesting; }
	bool Enabled(ECombatKeyword Key) const { return bTesting && (Mask & (1u<<int32(Key))); }
	EWeaponContact Type(EWeaponContact Original) const { return bTesting && Override!=EWeaponContact::None ? Override : Original; }
	float Chance() const;
	bool WasCritical() const { return bCritical; }
	UFUNCTION(BlueprintCallable) void BeginStrike();
	float StrikeScale(const FCombatAttack& Data);
	void Hit(AActor* Target,float Damage,float Attack,const FCombatAttack& Data);
	void DirectHit();

	void BindVitals(TFunction<float()> HP,TFunction<float()> Max,TFunction<void()> OnBreak);
	TFunction<float()> Health,MaxHealth;
	TFunction<void()> EnterBreak;
	UPROPERTY(EditAnywhere,Category="Keywords|Presentation") TArray<FKeywordVisual> Visuals;
	UPROPERTY(EditAnywhere,Category="Keywords|Presentation") FName FallbackSocket=TEXT("hand_r");
	void SetWeapon(USceneComponent* Component,FVector Start,FVector Tip);
	UPROPERTY(EditAnywhere,Category="Keywords|Defense",meta=(ClampMin="0")) float Incoming=1.f;
	UFUNCTION(BlueprintCallable) void Grant(ECombatKeyword Key,int32 Amount,AActor* Source,float Attack);
	UFUNCTION(BlueprintCallable) void Reduce(ECombatKeyword Key,int32 Amount);
	UFUNCTION(BlueprintCallable) bool Consume(ECombatKeyword Key,int32 Amount);
	UFUNCTION(BlueprintCallable) void Remove(ECombatKeyword Key);
	UFUNCTION(BlueprintCallable) void ResetAll();
	UFUNCTION(BlueprintPure) int32 Power(ECombatKeyword Key) const;
	UFUNCTION(BlueprintPure) int32 Maximum(ECombatKeyword Key) const;
	UFUNCTION(BlueprintPure) bool Has(ECombatKeyword Key) const { return Power(Key)>0; }
	UFUNCTION(BlueprintPure) float Remaining(ECombatKeyword Key) const;
	UFUNCTION(BlueprintPure) AActor* Applier(ECombatKeyword Key) const;
	float Slow() const;
	float Vulnerability() const;
	float IncomingScale() const;
	float StatusDamage(ECombatKeyword Key) const;
	float Size(ECombatKeyword Key) const;
	FKeywordEvent OnTriggered,OnChanged;
	UCombatKeywords* SelectedTarget() const;
	ECombatKeyword Selected=ECombatKeyword::Burn;
	float LastDirect=0,LastBonus=0;
	private:
	void BurstInternal(bool bTest);
	FKeywordState States[7];
	FTimerHandle Clock;
	TArray<TWeakObjectPtr<class ABatEnforcer>> Parked;
	void TrainingMode(bool Enter);
	void TrainingKey(FKey Key);
	void SpawnTraining(UClass* Kind);
	void RemoveTraining(AActor* Only);
	void Schedule();
	void UpdateTimed();
	void Deal(ECombatKeyword Key);
	void Trigger(ECombatKeyword Key,int32 Value);
	void RefreshWeapon(ECombatKeyword Key);
	TWeakObjectPtr<USceneComponent> Weapon;
	FVector Base=FVector::ZeroVector,EndPoint=FVector(45,0,0);
	bool bTesting=false,bCritical=false,bAwarded=false,bSelf=true;
	uint32 Mask=0;
	EWeaponContact Override=EWeaponContact::None;
	TWeakObjectPtr<UCombatKeywords> LastTarget;
	TMap<TWeakObjectPtr<UCombatKeywords>,uint32> Targets;
	void TestGrant(UCombatKeywords* To,ECombatKeyword Key,int32 Amount,float Attack);
};
