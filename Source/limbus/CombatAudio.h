#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatAudio.generated.h"

class USoundBase;
class USoundConcurrency;
class USoundAttenuation;
class UAudioComponent;
class UAnimSequence;

USTRUCT()
struct FCombatSound
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> Wave;
	UPROPERTY(EditAnywhere, Category="Audio",meta=(ClampMin="0"))
	float Volume = 1.f;
};

USTRUCT()
struct FKeywordSound : public FCombatSound
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Audio", meta=(ClampMin="0.01"))
	float Pitch=1.f;
	UPROPERTY(EditAnywhere, Category="Audio", meta=(ClampMin="1"))
	int32 MaxVoices=4;
	// Fade on voice stealing, and on status expiry for sustained sounds.
	UPROPERTY(EditAnywhere, Category="Audio", meta=(ClampMin="0"))
	float FadeOutSeconds=.05f;
};

USTRUCT()
struct FStepBank
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Audio")
	TArray<TObjectPtr<USoundBase>> Waves;
	UPROPERTY(EditAnywhere, Category="Audio",meta=(ClampMin="0"))
	float Volume = .25f;
	UPROPERTY(EditAnywhere, Category="Audio",meta=(ClampMin="0",ClampMax="1"))
	FVector2D ContactPhases = FVector2D(0,.5);
};

// All emitters in a world use the same voice budgets.
UCLASS()
class UCombatMix : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Steps;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Swings;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Hits;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Breaks;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Deaths;
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Close;
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Far;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Burns;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Tremors;
	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> Criticals;
	float BurstGain(USoundConcurrency* Group);
private:
	struct FBurstLevel
	{
		double Start = -1;
		float Scale = 1;
		int32 Count = 0;
	};
	TMap<USoundConcurrency*,FBurstLevel> Levels;
};

UCLASS(ClassGroup=(Combat),meta=(BlueprintSpawnableComponent))
class UCombatAudio : public UActorComponent
{
	GENERATED_BODY()
public:
	UCombatAudio();
	void ConfigurePlayer();
	void ConfigureEnemy(bool bIron);
	// Only used when constructing defaults, never during playback.
	static USoundBase* DefaultWave(const TCHAR* RelativePath);
	UPROPERTY(EditAnywhere, Category="Audio",meta=(ClampMin="0",ToolTip="Player component controls the entire combat mix."))
	float MasterVolume = 1;
	UPROPERTY(EditAnywhere, Category="Audio|Weapon")
	TArray<FCombatSound> Attacks;
	UPROPERTY(EditAnywhere, Category="Audio|Weapon",meta=(ClampMin="0"))
	TArray<float> PeakSeconds;
	UPROPERTY(EditAnywhere, Category="Audio|Weapon")
	FCombatSound Impact;
	UPROPERTY(EditAnywhere, Category="Audio")
	FCombatSound Death;
	UPROPERTY(EditAnywhere, Category="Audio")
	FCombatSound Dash;
	UPROPERTY(EditAnywhere, Category="Audio|Steps")
	FStepBank Walk;
	UPROPERTY(EditAnywhere, Category="Audio|Steps")
	FStepBank Run;

	UPROPERTY(EditAnywhere, Category="Audio|Keywords")
	FKeywordSound Burn;
	UPROPERTY(EditAnywhere, Category="Audio|Keywords")
	FKeywordSound TremorBurst;
	UPROPERTY(EditAnywhere, Category="Audio|Keywords")
	FKeywordSound PoiseCritical;
	void StartBurn();
	void EndBurn(bool bImmediate=false);
	void PlayTremorBurst();
	void PlayPoiseCritical();
	void BeginSwing();
	void Swing(int32 Index,int32 Window,float Time,float Center,float Rate);
	void LandHit();
	void Died();
	void Dashed();
	void UpdateSteps(UAnimSequence* Clip,float Time,bool bRun);
	void StopSteps();
	void Skill(USoundBase* Sound,float Volume,bool bCoffee);
	void FinishCoffee();
	void Break(USoundBase* Sound,float Volume);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	TWeakObjectPtr<UAudioComponent> BurnVoice;
	bool bBurnActive=false;
	float BurnFade=0;
	const UCombatAudio& KeywordSettings() const;
	void EmitKeyword(const FKeywordSound& Sound,USoundConcurrency* Group,bool bSustained=false);
	bool bLocal = false;
	uint32 PlayedMask = 0;
	TWeakObjectPtr<UAnimSequence> LastClip;
	float LastPhase = 0;
	FVector LastLocation = FVector::ZeroVector;
	TWeakObjectPtr<USoundBase> LastStep;
	TWeakObjectPtr<UAudioComponent> Coffee;
	TWeakObjectPtr<UAudioComponent> Rush;
	TWeakObjectPtr<UAudioComponent> StepVoice;
	float Gain(float Volume) const;
	UCombatMix* Mix() const;
	void Emit(USoundBase* Sound,float Volume,USoundConcurrency* Limit=nullptr);
};
