#include "EnemyStagger.h"
#include "CombatAudio.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

UEnemyStagger::UEnemyStagger()
{
	Thresholds.Add(2.f/3.f);
	BreakSound=UCombatAudio::DefaultWave(TEXT("Common/Stagger"));
	Camera.ShakeSeconds = .14f;
	Camera.ShakeDegrees = 1.6f;
	Camera.OffsetCm = 3.f;
}

bool UEnemyStagger::Active() const
{
	return bEnabled && Ends>0 && GetWorld()->GetTimeSeconds()<Ends;
}

void UEnemyStagger::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsValid(Burst)) Burst->DeactivateImmediate();
	Super::EndPlay(Reason);
}

float UEnemyStagger::RemainingFraction() const
{
	return Active() ? (Ends-GetWorld()->GetTimeSeconds())/(Ends-Started) : 0.f;
}

void UEnemyStagger::RecordDamage(float Value, bool bEnhanced)
{
	const double Now = GetWorld()->GetTimeSeconds();
	Numbers.RemoveAll([Now](const FEnemyDamageNumber& N){ return Now-N.Start>=.72; });
	if (Numbers.Num()>=6) Numbers.RemoveAt(0);
	Numbers.Add({Now,Value,bEnhanced});
	if (HitSound) UGameplayStatics::PlaySoundAtLocation(this,HitSound,GetOwner()->GetActorLocation());
}

bool UEnemyStagger::Crossed(float Previous,float Current,float Maximum,AActor* Source)
{
	if (!bEnabled || Current<=0 || Current>=Previous || Maximum<=0) return false;
	float Highest = 0;
	for (int32 I=0; I<Thresholds.Num(); ++I)
	{
		const float Ratio = FMath::Clamp(Thresholds[I],0.f,1.f);
		const float Boundary = Maximum*Ratio;
		if (Available(I) && Previous>=Boundary && Current<Boundary)
		{
			Consumed.Add(I);
			Highest = FMath::Max(Highest,Ratio);
		}
	}
	if (Highest<=0 || Active()) return false;
	BrokenRatio = Highest;
	Started = GetWorld()->GetTimeSeconds();
	Ends = Started+FMath::Max(.01f,Duration);
	const FVector Center = GetOwner()->GetActorLocation();
	if (auto* Audio=GetOwner()->FindComponentByClass<UCombatAudio>()) Audio->Break(BreakSound,BreakVolume);
	if (Effect) Burst = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Effect,Center);
	if (Source)
	{
		if (auto* Feedback = Source->FindComponentByClass<UCombatFeedbackComponent>())
			Feedback->PlayStaggerPulse(Camera);
	}
	return true;
}

void UEnemyStagger::UpdatePose(USkeletalMeshComponent* Mesh,float ClipLength)
{
	if (Ends<0) return;
	if (!Active())
	{
		Release(Mesh);
		return;
	}
	// Hit stop owns bPauseAnims. Holding the single-node playback rate is independent.
	const float HoldAt = ClipLength*HoldFraction;
	if (!bHeld && Mesh->GetPosition()>=HoldAt)
	{
		Mesh->SetPosition(HoldAt,false);
		Mesh->SetPlayRate(0.f);
		bHeld = true;
	}
}

void UEnemyStagger::Release(USkeletalMeshComponent* Mesh)
{
	if (bHeld) Mesh->SetPlayRate(1.f);
	bHeld = false;
	Started = Ends = -1;
	if (IsValid(Burst)) Burst->DeactivateImmediate();
	Burst = nullptr;
}

void UEnemyStagger::ResetLife(USkeletalMeshComponent* Mesh)
{
	Release(Mesh);
	Consumed.Reset();
	Numbers.Reset();
}
