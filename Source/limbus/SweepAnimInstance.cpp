#include "SweepAnimInstance.h"
#include "StrideBlendInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "PlayerSkills.h"
#include "limbusCharacter.h"
#include "CombatAudio.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"

namespace
{
struct FSweepProxy final : FAnimInstanceProxy
{
	explicit FSweepProxy(UAnimInstance* Owner):FAnimInstanceProxy(Owner){}
	const FName Slot=TEXT("DefaultSlot");
	float Weight=0,Source=1,Total=0;
	bool bReturning=false;
	virtual void Initialize(UAnimInstance* Instance) override
	{
		FAnimInstanceProxy::Initialize(Instance);
		RegisterSlotNodeWithAnimInstance(Slot);
	}
	virtual void Update(float Delta) override
	{
		GetSlotWeight(Slot,Weight,Source,Total);
		UpdateSlotNodeWeight(Slot,Weight,1);
		bReturning|=Weight>.99f;
	}
	virtual bool Evaluate(FPoseContext& Out) override
	{
		const auto* Instance=CastChecked<USweepAnimInstance>(GetAnimInstanceObject());
		FPoseContext Base(Out);
		Base.ResetToRefPose();
		auto* Clip=bReturning ? Instance->IdleClip.Get() : Instance->BaseClip.Get();
		FAnimationPoseData Pose(Base),Result(Out);
		if (Clip) Clip->GetAnimationPose(Pose,FAnimExtractContext(bReturning ? 0. : double(Instance->BaseTime),false));
		SlotEvaluatePose(Slot,Pose,Source,Result,Weight,Total);
		return true;
	}
};
}
FAnimInstanceProxy* USweepAnimInstance::CreateAnimInstanceProxy() { return new FSweepProxy(this); }
void USweepAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }

FCombatAttack UPlayerSkills::SweepAttack(int32 Slot) const
{
	FCombatAttack Data=Spec(Slot).Attack;
	Data.bSkill=true;
	if (!Player) return Data;
	const auto* First=Player->GetStrikeStyle(0);
	Data.BaseDamage=(First ? First->BaseDamage : 0)*Spec(Slot).AttackRatio;
	if (bDefault && Slot==0)
	{
		auto& K=*Player->Keywords;
		Data.bTremorBurst=Data.bTrainingBurst=K.Enabled(ECombatKeyword::Tremor);
		Data.bCanConsumeCharge=K.Enabled(ECombatKeyword::Charge);
		Data.ChargeSpend=K.TestSweep;
		Data.ChargeGain=0;
	}
	return Data;
}

void UPlayerSkills::BeginSweep(int32 Slot,const FPlayerSkillSpec& Config)
{
	auto* Mesh=Player->GetMesh();
	auto* Montage=Config.Montage.Get();
	if (!Montage || !Montage->HasRootMotion() || !Mesh->GetSkeletalMeshAsset() ||
		Montage->GetSkeleton()!=Mesh->GetSkeletalMeshAsset()->GetSkeleton()) return;
	WindowStart=.7f;
	WindowEnd=.97f;
	// Sample the authored notify state as an interval so a slow frame cannot skip a hit.
	for (const FAnimNotifyEvent& Event:Montage->Notifies)
		if (Event.NotifyStateClass && Event.GetDuration()>0)
		{
			WindowStart=Event.GetTriggerTime();
			WindowEnd=WindowStart+Event.GetDuration();
			break;
		}
	Player->Keywords->BeginStrike();
	if (Player->Health<=0 || Player->Stunned()) return;
	BeforeCast=Player->CurrentClip;
	BeforePosition=UStrideBlendInstance::Position(Mesh);
	Mesh->SetAnimInstanceClass(USweepAnimInstance::StaticClass());
	auto* Anim=Cast<USweepAnimInstance>(Mesh->GetAnimInstance());
	if (Anim)
	{
		Anim->BaseClip=BeforeCast;
		Anim->BaseTime=BeforePosition;
		Anim->IdleClip=Player->Idle;
		Anim->SetRootMotionMode(ERootMotionMode::RootMotionFromMontagesOnly);
	}
	SweepRate=(bDefault && Slot==0) ? FMath::Max(.1f,SweepSkillPlayRate) : 1.f;
	// UE blends use wall-clock seconds. Scale them on a per-cast copy so the same
	// portion of the authored root motion is blended at every play rate.
	if (!FMath::IsNearlyEqual(SweepRate,1.f))
	{
		auto* Runtime=DuplicateObject<UAnimMontage>(Montage,GetTransientPackage());
		Runtime->ClearFlags(RF_Public | RF_Standalone);
		Runtime->SetFlags(RF_Transient);
		Runtime->BlendIn.SetBlendTime(Montage->BlendIn.GetBlendTime()/SweepRate);
		Runtime->BlendOut.SetBlendTime(Montage->BlendOut.GetBlendTime()/SweepRate);
		Montage=Runtime;
	}
	if (!Anim || Anim->Montage_Play(Montage,SweepRate)<=0)
	{
		Mesh->SetAnimInstanceClass(nullptr);
		Mesh->PlayAnimation(BeforeCast,true);
		return;
	}
	CastSpec=Config;
	CastSpec.Montage=Montage;
	CastSpec.Duration=Montage->GetPlayLength()/SweepRate;
	CastSpec.Attack=SweepAttack(Slot);
	CastSlot=Slot;
	CastStart=GetWorld()->GetTimeSeconds();
	Ready[Slot]=CastStart+Config.Cooldown;
	Player->Keywords->CommitSkill(CastSpec.Attack);
	Player->ConsumeMovementInputVector();
	Player->GetCharacterMovement()->StopMovementImmediately();
	Player->GetCharacterMovement()->bOrientRotationToMovement=false;
	Player->SetActorRotation(FRotator(0,Player->GetControlRotation().Yaw,0));
	SweepForward=Player->GetActorForwardVector();
	Player->bRunning=false;
	Player->QueuedHits=0;
	Player->CombatAudio->BeginSwing();
	Player->WeaponEffects->EndSwing();
	SweepHits.Reset();
	LastTime=0;
	SweptAngle=-CastSpec.ArcDegrees*.5f;
	LastSword=Player->Sword->GetComponentTransform();
}

void UPlayerSkills::UpdateSweep()
{
	auto* Anim=Player->GetMesh()->GetAnimInstance();
	auto* Montage=CastSpec.Montage.Get();
	if (!Anim || !Anim->Montage_IsActive(Montage)) { FinishCast(); return; }
	const float Time=Anim->Montage_GetPosition(Montage);
	if (Time<=LastTime) return;
	const float Center=(WindowStart+WindowEnd)*.5f;
	Player->CombatAudio->Swing(2,0,Time,Center,SweepRate);
	const FTransform Sword=Player->Sword->GetComponentTransform();
	FStrikeStyle Style;
	static_cast<FCombatAttack&>(Style)=CastSpec.Attack;
	Style.Lead=Style.Follow=(WindowEnd-WindowStart)*.5f;
	Player->WeaponEffects->SampleSwing(Style,3,LastTime,Time,Center,LastSword,Sword,
		FVector(13,0,0),FVector(104.7,0,0),true);
	if (Time>=WindowStart && LastTime<WindowEnd)
	{
		const FVector Origin=Player->GetActorLocation();
		const FVector Right=FVector::UpVector^SweepForward;
		const float Half=CastSpec.ArcDegrees*.5f;
		const FVector Tip=Sword.TransformPosition(FVector(104.7,0,0));
		const FVector OldTip=LastSword.TransformPosition(FVector(104.7,0,0));
		auto Angle=[&](FVector D){return FMath::RadiansToDegrees(FMath::Atan2(D|Right,D|SweepForward));};
		// Before the blade enters the forward hemisphere its bearing can wrap at +/-180.
		// Limit one-frame pose lag with the measured left-to-right arc, never sweep backwards.
		const double Phase=FMath::Clamp((Time-WindowStart)/(WindowEnd-WindowStart),0.f,1.f);
		const double Guide=Half*(2*FMath::SmoothStep(.08, .88,Phase)-1);
		const double BearingNow=Angle(Tip-Origin);
		const double From=SweptAngle;
		const double To=Time>=WindowEnd ? Half : FMath::Max(From,FMath::Clamp(BearingNow,Guide-24,Guide+24));
		SweptAngle=To;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SweepArea),false,Player);
		TArray<FOverlapResult> Hits;
		GetWorld()->OverlapMultiByObjectType(Hits,Origin,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeSphere(CastSpec.Radius),Query);
		for (const auto& Hit:Hits)
		{
			auto* Target=Hit.GetActor();
			if (!IsValid(Target) || SweepHits.Contains(Target) || !Target->FindComponentByClass<UCombatKeywords>()) continue;
			const FVector P=Target->IsA<ACharacter>() ? Target->GetActorLocation() : Target->GetComponentsBoundingBox(false).GetCenter();
			const FVector Delta=P-Origin;
			const double Bearing=Angle(Delta);
			if (Delta.SizeSquared2D()>FMath::Square(CastSpec.Radius) || FMath::Abs(Bearing)>Half ||
				Bearing<FMath::Min(From,To)-15 || Bearing>FMath::Max(From,To)+15) continue;
			FCollisionQueryParams Sight=Query;
			Sight.AddIgnoredActor(Target);
			if (GetWorld()->LineTraceTestByChannel(Origin,P,ECC_Visibility,Sight)) continue;
			const bool First=SweepHits.IsEmpty();
			SweepHits.Add(Target);
			const FVector Dir=(Tip-OldTip).GetSafeNormal();
			const FVector Point=P-Delta.GetSafeNormal2D()*28;
			FHitResult Contact(Target,Hit.GetComponent(),Point,-Dir);
			if (CombatDamage::Apply(Target,Style,DamageFactor(),Player->GetController(),Player,&Contact,Dir)>0)
			{
				Player->CombatAudio->LandHit();
				Player->WeaponEffects->Impact(Style,Point,Dir,true);
				Player->CombatFeedback->ConfirmHit(Target,ECombatImpact::Heavy,Dir,Style.PushCm,First);
			}
		}
	}
	LastTime=Time;
	LastSword=Sword;
}

