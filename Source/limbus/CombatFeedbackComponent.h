#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatFeedbackComponent.generated.h"

class ACharacter;
class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FMinimalViewInfo;

UENUM(BlueprintType)
enum class ECombatImpact : uint8 { Normal, Heavy, Critical };

USTRUCT(BlueprintType)
struct FImpactResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", Units="s"))
	float ShakeSeconds = .09f;
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", Units="deg"))
	float ShakeDegrees = .65f;
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", Units="cm"))
	float OffsetCm = 1.5f;
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", Units="deg"))
	float FovReduction = 0.f;
};

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class UCombatFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UCombatFeedbackComponent();

	// Call after a positive damage result. Only the first target kicks the attacker's camera.
	void ConfirmHit(AActor* Target, ECombatImpact Kind, FVector Direction, float PushCm, bool bFirstTarget = true);
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Knockback")
	bool bEnableKnockback = true;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Knockback", meta=(ClampMin="0.01", Units="s"))
	float PushSeconds = .13f;
	bool IsStopped() const { return bStopped; }
	void ReleaseStop();
	void ApplyCamera(FMinimalViewInfo& View) const;
	void PlaySkillPulse(const FImpactResponse& Response) { Kick(Response, GetOwner()->GetActorForwardVector()); }
	void PlayStaggerPulse(const FImpactResponse& Response);
	UMaterialInterface* GetFlashMaterial() const { return FlashMaterial; }
	virtual void TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Function) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, Category="Combat Feedback|Hit Stop")
	bool bEnableHitStop = true;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Hit Stop", meta=(ClampMin="0", Units="s"))
	float NormalStop = .05f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Hit Stop", meta=(ClampMin="0", Units="s"))
	float HeavyStop = .1f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Hit Stop", meta=(ClampMin="0", Units="s"))
	float CriticalStop = .12f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Impact")
	FImpactResponse Normal;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Impact")
	FImpactResponse Heavy;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Impact")
	FImpactResponse Critical;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Impact")
	FImpactResponse Received;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Impact")
	FImpactResponse ReceivedHeavy;

	UPROPERTY(EditAnywhere, Category="Combat Feedback|Flash")
	bool bEnableFlash = true;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Flash")
	TObjectPtr<UMaterialInterface> FlashMaterial;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Flash")
	FLinearColor FlashColor = FLinearColor::White;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Flash", meta=(ClampMin="0", ClampMax="1"))
	float FlashOpacity = 1.f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Flash", meta=(ClampMin="0", Units="s"))
	float FlashSeconds = .07f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Flash", meta=(ClampMin="0", ClampMax="0.95"))
	float FlashHoldFraction = .25f;

	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera")
	bool bEnableShake = true;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera")
	bool bEnableFovKick = true;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera")
	bool bReduceMotionBlur = true;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera", meta=(ClampMin="0", ClampMax="1"))
	float MotionBlurAmount = .08f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera", meta=(ClampMin="0"))
	float ShakeCycles = 1.45f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera", meta=(ClampMin="0.01", Units="s"))
	float FovSeconds = .15f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera", meta=(ClampMin="0", ClampMax="1"))
	float RollRatio = .45f;
	UPROPERTY(EditAnywhere, Category="Combat Feedback|Camera", meta=(ClampMin="0", ClampMax="1"))
	float ForwardPitchRatio = .5f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlashMID;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> PreviousOverlay;

	bool bStopped = false;
	bool bMovementWasEnabled = false;
	bool bWasPaused = false;
	double StopUntil = 0;
	double FlashStart = -1;
	double ShakeStart = -1;
	double PriorityShakeUntil = -1;
	double FovStart = -1;
	float Zoom = 0;
	FVector Impulse = FVector::ZeroVector;
	FImpactResponse ActiveShake;
	FVector PushOffset = FVector::ZeroVector;
	float PushProgress = 1.f;

	void StopFor(float Seconds);
	void Flash();
	void RestoreOverlay();
	void Kick(const FImpactResponse& Response, FVector Direction);
};

