#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponEffectsComponent.h"
#include "PrideSlash.h"
#include "BladeClan.generated.h"

struct FPrideCast;
struct FPrideWave;

class AlimbusCharacter;
class UAnimSequence;
class USkeletalMesh;

UENUM(BlueprintType)
enum class EBladeIdentity : uint8 { Default, Salsu, Chief };

USTRUCT()
struct FBladeMove
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere,Category="Move") TObjectPtr<UAnimSequence> Clip;
	UPROPERTY(EditAnywhere,Category="Move") FStrikeStyle Strike;
	UPROPERTY(EditAnywhere,Category="Move") float Coefficient=1;
	UPROPERTY(EditAnywhere,Category="Move",meta=(ClampMin=".1")) float Rate=1;
	UPROPERTY(EditAnywhere,Category="Move") int32 First=0;
	UPROPERTY(EditAnywhere,Category="Move") int32 Last=0;
	UPROPERTY(EditAnywhere,Category="Move") float Radius=6;
	UPROPERTY(EditAnywhere,Category="Move") float ChainFrame=0;
	UPROPERTY() bool bExtractStep=false;
};

USTRUCT()
struct FBladeKit
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere,Category="Kit") TObjectPtr<USkeletalMesh> Body;
	UPROPERTY(EditAnywhere,Category="Kit") TMap<FName,FBladeMove> Moves;
	UPROPERTY(EditAnywhere,Category="Kit") float ECooldown=5;
	UPROPERTY(EditAnywhere,Category="Kit") float RCooldown=60;
	UPROPERTY(EditAnywhere,Category="Kit") float Advance=180;
	UPROPERTY(EditAnywhere,Category="Kit") float AttackSpeed=1;
	UPROPERTY(EditAnywhere,Category="Kit") float BufferSeconds=.4f;
	UPROPERTY(EditAnywhere,Category="Kit") float CancelFrame=0;
};

UCLASS(ClassGroup=Combat)
class UBladeClan : public UActorComponent
{
	GENERATED_BODY()
public:
	UBladeClan();
	UPROPERTY(EditAnywhere,Category="Blade|Ultimate") FPrideSlashSettings PrideSlash;
	virtual void TickComponent(float DeltaSeconds,ELevelTick TickType,FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditAnywhere,Category="Blade") FBladeKit Salsu;
	UPROPERTY(EditAnywhere,Category="Blade") FBladeKit Chief;
	UPROPERTY(EditAnywhere,Category="Blade|Guard",meta=(ClampMin=".01")) float Threshold=15;
	UPROPERTY(EditAnywhere,Category="Blade|Guard",meta=(ClampMin="0",ClampMax="1")) float Reduction=0;
	UPROPERTY(EditAnywhere,Category="Blade|Guard") float GuardDuration=5;
	UPROPERTY(EditAnywhere,Category="Blade|Guard",meta=(ClampMin="0",ClampMax=".15")) float BranchBlend=.08f;
	UPROPERTY(EditAnywhere,Category="Blade|Guard") float WaitLimit=0;
	UPROPERTY(EditAnywhere,Category="Blade|Pierce") FStrikeStyle Pull=FStrikeStyle(30,EWeaponContact::Pierce,0);
	UPROPERTY(EditAnywhere,Category="Blade|Pierce") float PullScale=1;
	UPROPERTY(EditAnywhere,Category="Blade|Pierce") float PullRange=240;
	UPROPERTY(VisibleAnywhere,Category="Blade") EBladeIdentity Identity=EBladeIdentity::Default;
	UFUNCTION(BlueprintCallable) bool AcquireSalsu();
	UFUNCTION(BlueprintCallable) bool Promote();
	void TestSelect(int32 Index);
	void Cursor(bool Show);
	void ToggleCursor();
	void Left();
	void Hold();
	void SelectDash();
	void Locomotion(float Speed);
	void Unhold(){Held=false;}
	void Skill(int32 Slot);
	void ReleaseR();
	void Cancel();
	void Received(float Amount);
	void Update();
	bool Active() const {return Identity!=EBladeIdentity::Default;}
	bool Boss() const {return Identity==EBladeIdentity::Chief;}
	bool Busy() const {return !Action.IsNone();}
	bool Guard() const;
	bool CanDash() const;
	bool Available(int32 Slot) const;
	FString Status() const;
	static constexpr int32 MaxCombo() {return 3;}
	bool Holding() const {return Held;}
	const FBladeKit& Kit() const {return Boss()?Chief:Salsu;}
	FName Action;
	bool Mouse=false,OldClicks=false;
private:
	UPROPERTY(Transient) FBladeKit Original;
	AlimbusCharacter* Hero() const;
	bool Switch(EBladeIdentity To);
	void Play(FName Name);
	void Counter();
	UAnimSequence* Motion(FName Key) const;
	FName Gait="Idle",Transition;
	FVector LastDirection=FVector::ZeroVector;
	bool DashBlend=false;
	void Sample(float From,float To,const FBladeMove& M);
	bool Apply(AActor* Target,FStrikeStyle Style,float Scale,FHitResult* Hit,FPrideWave* Wave=nullptr);
	void LoadSlashAssets();
	void BeginUltimate();
	void ArmSlash(FName Name,const FBladeMove& Move);
	void ReleaseSlash(float A,float B,float From,float To,const FTransform& Before,const FTransform& After);
	bool ClaimBladeHit(AActor* Target);
	void CloseUltimate();
	void ClearWaves();
	TSharedPtr<FPrideCast> CurrentCast;
	TArray<TSharedPtr<FPrideCast>> FlyingCasts;
	uint64 CastSerial=0;
	TWeakObjectPtr<AActor> Victim;
	int32 Combo=0,Count=0,PullIndex=0;
	bool Held=false,Buffered=false,Waiting=false,ThrustHit=false;
	double Deadline=0,QueuedUntil=-1,WaitStart=0;
	float Damage=0,Previous=0;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> BlendFrom;
	float SourceTime=0,BlendTime=0;
};
