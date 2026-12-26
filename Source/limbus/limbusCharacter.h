// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CombatFeedbackComponent.h"
#include "WeaponEffectsComponent.h"
#include "Logging/LogMacros.h"
#include "limbusCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AlimbusCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AlimbusCharacter();	
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	virtual bool IsMoveInputIgnored() const override;
	class UPlayerSkills* GetSkills() const { return Skills; }
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* Attacker, AActor* Source) override;

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

private:
	friend class UPlayerSkills;
	UPROPERTY(VisibleAnywhere, Category="Audio")
	TObjectPtr<class UCombatAudio> CombatAudio;
	UPROPERTY(VisibleAnywhere, Category="Skills")
	TObjectPtr<class UPlayerSkills> Skills;
	UPROPERTY(VisibleAnywhere, Category="Skills")
	TObjectPtr<USkeletalMeshComponent> CoffeeCup;
	UPROPERTY(EditDefaultsOnly, Category="Player Tuning", meta=(ClampMin="1"))
	float MaxHealth = 100.f;
	void UseE();
	void UseR();
	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UCombatFeedbackComponent> CombatFeedback;
	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWeaponEffectsComponent> WeaponEffects;
	UPROPERTY(EditAnywhere, Category="Player Tuning|Impact", EditFixedSize)
	TArray<FStrikeStyle> StrikeStyles;
	UPROPERTY(EditAnywhere, Category="Player Tuning|Impact")
	ECombatImpact FirstImpact = ECombatImpact::Normal;
	UPROPERTY(EditAnywhere, Category="Player Tuning|Impact")
	ECombatImpact SecondImpact = ECombatImpact::Normal;
	UPROPERTY(EditAnywhere, Category="Player Tuning|Impact")
	ECombatImpact FinisherImpact = ECombatImpact::Heavy;
	bool bStrikeConnected = false;
	float Health = 100.f;
	float RespawnDelay = 0.f;
	FTransform StartPose;
	UPROPERTY(EditDefaultsOnly, Category="Player")
	TObjectPtr<class USkeletalMesh> PlayerMesh;
	UPROPERTY(EditDefaultsOnly, Category="Player")
	TObjectPtr<class UAnimSequence> Idle;
	UPROPERTY(EditDefaultsOnly, Category="Player")
	TObjectPtr<UAnimSequence> Walk;
	UPROPERTY(EditDefaultsOnly, Category="Player")
	TObjectPtr<UAnimSequence> Run;
	UPROPERTY(EditDefaultsOnly, Category="Player")
	TObjectPtr<UAnimSequence> Dash;

	/** Distance for the next dash in centimeters. */
	UPROPERTY(EditAnywhere, Category="Player Tuning", meta=(ClampMin="0", UIMax="1000", Units="cm"))
	float DashDistance = 200.f;

	/** Multiplier applied to run speed at the start of each dash. */
	UPROPERTY(EditAnywhere, Category="Player Tuning", meta=(ClampMin="1", UIMax="3", Delta="0.05"))
	float DashSpeedMultiplier = 1.4f;

	/** Shared delay after a dash ends, in seconds. */
	UPROPERTY(EditAnywhere, Category="Player Tuning", meta=(ClampMin="0", UIMax="5", Units="s"))
	float DashCooldown = 0.8f;

	/** Playback multiplier for all three strikes, including their hit and combo timing. */
	UPROPERTY(EditAnywhere, Category="Player Tuning", meta=(ClampMin="0.1", ClampMax="3", Delta="0.05"))
	float AttackSpeed = 1.56f;

	UPROPERTY(EditAnywhere, Category="Player Tuning", meta=(ClampMin="0", UIMax="1000"))
	float WalkSpeed = 180.f;

	UPROPERTY(EditAnywhere, Category="Player Tuning", meta=(ClampMin="0", UIMax="1500"))
	float RunSpeed = 500.f;

	double LastDashEnd = -1.0;
	bool bRunning = false;
	void StartDash();

	UAnimSequence* CurrentClip = nullptr;
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Strikes;
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UStaticMeshComponent> Sword;

	int32 StrikeIndex = INDEX_NONE;
	int32 QueuedHits = 0;
	FTransform PreviousBlade;
	float PreviousPosition = 0.f;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	void Attack();
	void StartStrike(int32 Index);
	void TraceBlade(float Position, float HitTime);

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	// The template Blueprint still calls these from its touch interface.
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoJumpStart() {}
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoJumpEnd() {}

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};


