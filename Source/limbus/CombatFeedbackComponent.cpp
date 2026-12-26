#include "CombatFeedbackComponent.h"
#include "Camera/CameraTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UCombatFeedbackComponent::UCombatFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Overlay(TEXT("/Game/Combat/Materials/M_CombatHitFlash"));
	FlashMaterial = Overlay.Object;
	Heavy.ShakeSeconds = .13f;
	Heavy.ShakeDegrees = 1.25f;
	Heavy.OffsetCm = 3.f;
	Heavy.FovReduction = 4.f;
	Critical = Heavy;
	Critical.ShakeSeconds = .15f;
	Critical.ShakeDegrees = 1.5f;
	Critical.FovReduction = 5.f;
	Received.ShakeSeconds = .11f;
	Received.ShakeDegrees = .95f;
	Received.OffsetCm = 2.3f;
	ReceivedHeavy = Heavy;
	ReceivedHeavy.ShakeDegrees = 1.45f;
}

void UCombatFeedbackComponent::ConfirmHit(AActor* Target, ECombatImpact Kind, FVector Direction, float PushCm, bool bFirstTarget)
{
	if (!IsValid(Target) || Target == GetOwner()) return;
	const bool bCritical = Kind == ECombatImpact::Critical;
	const bool bHeavy = Kind != ECombatImpact::Normal;
	const float Seconds = bCritical ? CriticalStop : (bHeavy ? HeavyStop : NormalStop);
	if (!Direction.Normalize()) Direction = GetOwner()->GetActorForwardVector();
	if (bFirstTarget)
	{
		StopFor(Seconds);
		Kick(bCritical ? Critical : (bHeavy ? Heavy : Normal), Direction);
	}
	if (auto* Victim = Target->FindComponentByClass<UCombatFeedbackComponent>())
	{
		Victim->StopFor(Seconds);
		Victim->Flash();
		Victim->Kick(bHeavy ? Victim->ReceivedHeavy : Victim->Received, -Direction);
		if (Victim->bEnableKnockback && PushCm > 0.f)
		{
			Victim->PushOffset = (Target->GetActorLocation()-GetOwner()->GetActorLocation()).GetSafeNormal2D() * PushCm;
			Victim->PushProgress = 0.f;
			Victim->SetComponentTickEnabled(true);
		}
	}
}

void UCombatFeedbackComponent::StopFor(float Seconds)
{
	auto* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !bEnableHitStop || Seconds <= 0.f) return;
	StopUntil = FMath::Max(StopUntil, GetWorld()->GetTimeSeconds() + double(Seconds));
	if (bStopped) return;

	// Pause pose evaluation without changing the clip, its rate or root motion sources.
	auto* Movement = Character->GetCharacterMovement();
	bMovementWasEnabled = Movement->IsComponentTickEnabled();
	bWasPaused = Character->GetMesh()->bPauseAnims;
	bStopped = true;
	Character->GetMesh()->bPauseAnims = true;
	Movement->SetComponentTickEnabled(false);
	SetComponentTickEnabled(true);
}

void UCombatFeedbackComponent::ReleaseStop()
{
	if (!bStopped) return;
	bStopped = false;
	StopUntil = 0;
	if (auto* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetMesh()->bPauseAnims = bWasPaused;
		Character->GetCharacterMovement()->SetComponentTickEnabled(bMovementWasEnabled);
	}
}

void UCombatFeedbackComponent::Flash()
{
	auto* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !bEnableFlash || !FlashMaterial || FlashSeconds <= 0.f) return;
	auto* Mesh = Character->GetMesh();
	if (FlashStart < 0) PreviousOverlay = Mesh->GetOverlayMaterial();
	if (!FlashMID || FlashMID->Parent != FlashMaterial)
		FlashMID = UMaterialInstanceDynamic::Create(FlashMaterial, this);
	FlashMID->SetVectorParameterValue(TEXT("FlashColor"), FlashColor);
	FlashMID->SetScalarParameterValue(TEXT("FlashOpacity"), FlashOpacity);
	if (Mesh->GetOverlayMaterial() != FlashMID) Mesh->SetOverlayMaterial(FlashMID);
	FlashStart = GetWorld()->GetTimeSeconds();
	SetComponentTickEnabled(true);
}

void UCombatFeedbackComponent::RestoreOverlay()
{
	if (FlashStart < 0) return;
	if (auto* Character = Cast<ACharacter>(GetOwner()))
	{
		auto* Mesh = Character->GetMesh();
		if (Mesh && Mesh->GetOverlayMaterial() == FlashMID) Mesh->SetOverlayMaterial(PreviousOverlay);
	}
	PreviousOverlay = nullptr;
	FlashStart = -1;
}

void UCombatFeedbackComponent::TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Delta, Type, Function);
	const double Now = GetWorld()->GetTimeSeconds();
	if (bStopped && (!bEnableHitStop || Now + 0.000001 >= StopUntil)) ReleaseStop();
	if (FlashStart >= 0)
	{
		const float Elapsed = Now - FlashStart;
		if (!bEnableFlash || Elapsed >= FlashSeconds) RestoreOverlay();
		else
		{
			const float Fade = FMath::SmoothStep(FlashHoldFraction, 1.f, Elapsed / FlashSeconds);
			FlashMID->SetScalarParameterValue(TEXT("FlashOpacity"), FlashOpacity * (1.f - Fade));
		}
	}
	// Apply only the incremental displacement after hit stop. Sweep the existing capsule.
	if (!bEnableKnockback) PushProgress = 1.f;
	if (!bStopped && PushProgress < 1.f && Delta > 0.f)
	{
		const float Next = FMath::Min(1.f, PushProgress + Delta / FMath::Max(.01f,PushSeconds));
		const float Step = FMath::Square(1.f-PushProgress) - FMath::Square(1.f-Next);
		FHitResult Block;
		GetOwner()->AddActorWorldOffset(PushOffset * Step, true, &Block);
		PushProgress = Block.bBlockingHit ? 1.f : Next;
	}
	if (!bStopped && FlashStart < 0 && PushProgress >= 1.f) SetComponentTickEnabled(false);
}

void UCombatFeedbackComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	RestoreOverlay();
	ReleaseStop();
	Super::EndPlay(Reason);
}

void UCombatFeedbackComponent::PlayStaggerPulse(const FImpactResponse& Response)
{
	if (Response.ShakeDegrees <= 0) return;
	PlaySkillPulse(Response);
	PriorityShakeUntil = GetWorld()->GetTimeSeconds()+Response.ShakeSeconds;
}

void UCombatFeedbackComponent::Kick(const FImpactResponse& Response, FVector Direction)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsPlayerControlled()) return;
	const double Now = GetWorld()->GetTimeSeconds();
	// Replace the impulse instead of layering independent shakes.
	if (bEnableShake && Response.ShakeSeconds > 0 && Now>=PriorityShakeUntil)
	{
		ShakeStart = Now;
		Impulse = Direction;
		ActiveShake = Response;
	}
	if (bEnableFovKick && Response.FovReduction > 0)
	{
		FovStart = Now;
		Zoom = Response.FovReduction;
	}
}

void UCombatFeedbackComponent::ApplyCamera(FMinimalViewInfo& View) const
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bReduceMotionBlur)
	{
		View.PostProcessSettings.bOverride_MotionBlurAmount = true;
		View.PostProcessSettings.MotionBlurAmount = MotionBlurAmount;
	}
	if (bEnableFovKick && FovStart >= 0 && Now - FovStart < FovSeconds)
	{
		const float T = (Now - FovStart) / FovSeconds;
		View.FOV = FMath::Max(1.f, View.FOV - Zoom * (1.f - FMath::SmoothStep(0.f, 1.f, T)));
	}
	if (!bEnableShake || ShakeStart < 0 || Now - ShakeStart >= ActiveShake.ShakeSeconds) return;
	const float T = (Now - ShakeStart) / ActiveShake.ShakeSeconds;
	const float Wave = FMath::Cos(T * 2.f * PI * ShakeCycles) * FMath::Square(1.f - T);
	const FVector Local = View.Rotation.UnrotateVector(Impulse);
	const float Angle = Wave * ActiveShake.ShakeDegrees;
	View.Location += Impulse * (Wave * ActiveShake.OffsetCm);
	View.Rotation += FRotator((Local.Z + Local.X * ForwardPitchRatio) * Angle, Local.Y * Angle, -Local.Y * Angle * RollRatio);
}
