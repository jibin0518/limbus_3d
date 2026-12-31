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

void UEnemyStagger::RecordDamage(float Value, bool bEnhanced,EWeaponContact Type)
{
	FCombatNumber::Add(Numbers,GetWorld()->GetTimeSeconds(),Value,bEnhanced,Type);
	if (HitSound) UGameplayStatics::PlaySoundAtLocation(this,HitSound,GetOwner()->GetActorLocation());
}

float UEnemyStagger::Ratio(int32 Index,float Maximum) const
{
	return FMath::Clamp(Thresholds[Index]+(Raises.FindRef(Index)+TemporaryRaises.FindRef(Index))/FMath::Max(1.f,Maximum),0.f,1.f);
}

void UEnemyStagger::ClearTestRaise(USkeletalMeshComponent* Mesh)
{
	TemporaryRaises.Reset();
	for (int32 I : TestConsumed) Consumed.Remove(I);
	TestConsumed.Reset();
	if (bTestBreak) Release(Mesh);
}

int32 UEnemyStagger::NextLine() const
{
	int32 Best=INDEX_NONE;
	for (int32 I=0;I<Thresholds.Num();++I)
		if (Available(I) && Thresholds[I]>0 && (Best<0 || Thresholds[I]>Thresholds[Best])) Best=I;
	return Best;
}

bool UEnemyStagger::Crossed(float Previous,float Current,float Maximum,AActor* Source,float Raise,bool bTest)
{
	if (!bEnabled || Current<=0 || (Current>=Previous && Raise<=0) || Maximum<=0) return false;
	const int32 Next=NextLine();
	if (Raise>0 && Next!=INDEX_NONE)
	{
		float& Height=(bTest ? TemporaryRaises : Raises).FindOrAdd(Next);
		Height=FMath::Min(Maximum,Height+Raise);
	}
	bool bRaisedBreak=false;
	float Highest = 0;
	for (int32 I=0; I<Thresholds.Num(); ++I)
	{
		const float Line = Ratio(I,Maximum);
		const float Boundary = Maximum*Line;
		const float Original=Maximum*Thresholds[I];
		const bool Natural=Previous>=Original && Current<=Original && Previous>Current;
		if (Natural && TestConsumed.Remove(I)) continue;
		if (Available(I) && ((Raises.Contains(I) || TemporaryRaises.Contains(I)) ? Current<=Boundary : Natural))
		{
			if (!Natural && TemporaryRaises.Contains(I) && Current>Original+Raises.FindRef(I)) { TestConsumed.Add(I); bRaisedBreak=true; }
			Consumed.Add(I);
			Highest = FMath::Max(Highest,Line);
		}
	}
	if (Highest<=0 || Active()) return false;
	bTestBreak=bRaisedBreak;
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
	if (bHeld && Mesh) Mesh->SetPlayRate(1.f);
	bTestBreak=false;
	bHeld = false;
	Started = Ends = -1;
	if (IsValid(Burst)) Burst->DeactivateImmediate();
	Burst = nullptr;
}

void UEnemyStagger::ResetLife(USkeletalMeshComponent* Mesh)
{
	Release(Mesh);
	ClearTestRaise(Mesh);
	Raises.Reset();
	Consumed.Reset();
	Numbers.Reset();
}
