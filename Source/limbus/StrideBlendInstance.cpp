#include "StrideBlendInstance.h"
#include "BladeClan.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
FCompactPoseBoneIndex FindBone(const FCompactPose& Pose, FName Name)
{
	const auto& Bones=Pose.GetBoneContainer();
	const int32 Index=Bones.GetPoseBoneIndexForBoneName(Name);
	return Index==INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
}

FTransform InMesh(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
{
	FTransform T=FTransform::Identity;
	for (; Bone.IsValid(); Bone=Pose.GetBoneContainer().GetParentBoneIndex(Bone))
		T*=Pose[Bone];
	return T;
}

// On a sharp pivot the capsule rotates faster than the stance foot can roll.
// Take a short step with just that leg and keep the ankle orientation.
void Replant(FCompactPose& Pose, float Weight)
{
	const auto Right=FindBone(Pose,TEXT("foot_r"));
	const auto Left=FindBone(Pose,TEXT("foot_l"));
	if (!Left.IsValid() || !Right.IsValid()) return;
	const auto Foot=InMesh(Pose,Right).GetTranslation().Z < InMesh(Pose,Left).GetTranslation().Z ? Right : Left;
	auto Ankle=InMesh(Pose,Foot);
	Weight*=1.f-FMath::SmoothStep(8.f,14.f,float(Ankle.GetTranslation().Z));
	if (Weight<=KINDA_SMALL_NUMBER) return;
	const auto& Bones=Pose.GetBoneContainer();
	const auto Calf=Bones.GetParentBoneIndex(Foot);
	const auto Thigh=Bones.GetParentBoneIndex(Calf);
	auto Hip=InMesh(Pose,Thigh);
	auto Knee=InMesh(Pose,Calf);
	FVector Step=(Hip.GetTranslation()-Ankle.GetTranslation()).GetClampedToMaxSize2D(16.)*.18;
	Step.Z=4.5;
	const FVector Goal=Ankle.GetTranslation()+Weight*Step;
	const FVector Pole=Knee.GetTranslation();
	AnimationCore::SolveTwoBoneIK(Hip,Knee,Ankle,Pole,Goal,false,1.,1.);
	Pose[Thigh]=Hip.GetRelativeTransform(InMesh(Pose,Bones.GetParentBoneIndex(Thigh)));
	Pose[Calf]=Knee.GetRelativeTransform(Hip);
	Pose[Foot]=Ankle.GetRelativeTransform(Knee);
}

// Interpolating two arm chains in local space can pull the blade out of the scabbard.
// Preserve the supplied pelvis-relative key, without driving either wrist with IK.
void Anchor(FCompactPose& Pose, FCompactPoseBoneIndex Bone, FCompactPoseBoneIndex Pelvis, const FTransform& Relative)
{
	const auto Parent=Pose.GetBoneContainer().GetParentBoneIndex(Bone);
	Pose[Bone]=(Relative*InMesh(Pose,Pelvis)).GetRelativeTransform(InMesh(Pose,Parent));
}

// Front carry to rear carry can sweep through the floor between two valid poses.
// Raise the entire arm along the shortest arc, keeping the wrist and grip unchanged.
void ClearFloor(FCompactPose& Pose, FCompactPoseBoneIndex Weapon)
{
	const auto Arm=FindBone(Pose,TEXT("upperarm_r"));
	if (!Arm.IsValid() || !Weapon.IsValid()) return;
	const FVector Tip=InMesh(Pose,Weapon).TransformPosition(FVector(0,-104.7,0));
	constexpr double Clearance=3.;
	if (Tip.Z>=Clearance) return;
	const FTransform Shoulder=InMesh(Pose,Arm);
	const FVector Ray=Tip-Shoulder.GetTranslation();
	const double Z=Clearance-Shoulder.GetTranslation().Z;
	const double RadiusSq=Ray.SizeSquared()-Z*Z;
	if (RadiusSq<=0.) return;
	FVector Horizontal=Ray.GetSafeNormal2D();
	if (Horizontal.IsNearlyZero()) Horizontal=-FVector::ForwardVector;
	const FVector Raised=Horizontal*FMath::Sqrt(RadiusSq)+FVector::UpVector*Z;
	const FQuat Parent=InMesh(Pose,Pose.GetBoneContainer().GetParentBoneIndex(Arm)).GetRotation();
	const FQuat Delta=FQuat::FindBetweenVectors(Ray,Raised);
	Pose[Arm].SetRotation((Parent.Inverse()*Delta*Shoulder.GetRotation()).GetNormalized());
}
}

void UStrideBlendInstance::ClearSwordFloor(FCompactPose& Pose)
{
	ClearFloor(Pose,FindBone(Pose,TEXT("weapon_r")));
}

struct FStrideBlendProxy final : FAnimInstanceProxy
{
	explicit FStrideBlendProxy(UAnimInstance* Instance):FAnimInstanceProxy(Instance){}
	// Copy the mutable clock on the game thread before parallel pose evaluation.
	double TargetTime=0.;
	float Alpha=0.f;
	float StepWeight=0.f;
	virtual void PreUpdate(UAnimInstance* Owner,float Delta) override
	{
		FAnimInstanceProxy::PreUpdate(Owner,Delta);
		const auto* Blend=CastChecked<UStrideBlendInstance>(Owner);
		TargetTime=Blend->Time;
		Alpha=FMath::SmoothStep(0.f,Blend->Duration,Blend->Elapsed);
		StepWeight=FMath::SmoothStep(0.f,.065f,Blend->Elapsed) *
			FMath::SmoothStep(0.f,.1f,Blend->Duration-Blend->Elapsed);
	}

	virtual bool Evaluate(FPoseContext& Out) override
	{
		const auto* Blend=CastChecked<UStrideBlendInstance>(GetAnimInstanceObject());
		Out.ResetToRefPose();
		if (!Blend->Target) return true;
		if (Blend->Source==Blend->Target)
		{
			FAnimationPoseData Pose(Out);
			Blend->Target->GetAnimationPose(Pose,FAnimExtractContext(TargetTime,false));
			Replant(Out.Pose,StepWeight);
			return true;
		}
		FPoseContext Next(Out);
		Next.ResetToRefPose();
		FAnimationPoseData A(Out), B(Next);
		Blend->Target->GetAnimationPose(B,FAnimExtractContext(TargetTime,false));
		if (Blend->Source)
		{
			// All nine loops land right at 0 and left at 0.5, but have different periods.
			const double Phase=TargetTime/Blend->Target->GetPlayLength();
			Blend->Source->GetAnimationPose(A,FAnimExtractContext(Phase*Blend->Source->GetPlayLength(),false));
		}
		else
		{
			for (const auto Bone:Out.Pose.ForEachBoneIndex())
			{
				const int32 Index=Out.Pose.GetBoneContainer().MakeMeshPoseIndex(Bone).GetInt();
				if (Blend->Snapshot.IsValidIndex(Index)) Out.Pose[Bone]=Blend->Snapshot[Index];
			}
		}
		const auto Pelvis=FindBone(Out.Pose,TEXT("pelvis"));
		const auto L=FindBone(Out.Pose,TEXT("weapon_l"));
		const auto R=FindBone(Out.Pose,TEXT("weapon_r"));
		const bool Clan=Blend->Character!=EBladeIdentity::Default;
		FTransform Sheath=FTransform::Identity;
		if (Clan && L.IsValid() && Pelvis.IsValid())
		{
			const FTransform From=InMesh(Out.Pose,L).GetRelativeTransform(InMesh(Out.Pose,Pelvis));
			const FTransform To=InMesh(Next.Pose,L).GetRelativeTransform(InMesh(Next.Pose,Pelvis));
			Sheath.Blend(From,To,Alpha);
		}
		// The two sword carries can differ by almost 170 degrees. Use spherical
		// interpolation so the grip does not accelerate sharply at the midpoint.
		const auto Hand=FindBone(Out.Pose,TEXT("hand_r"));
		const auto Grip=Hand.IsValid()?Out.Pose[Hand].GetRotation():FQuat::Identity;
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(A,B,1.f-Alpha);
		if (Hand.IsValid()) Out.Pose[Hand].SetRotation(FQuat::Slerp(Grip,Next.Pose[Hand].GetRotation(),Alpha));
		// The idle stance is wider than the stride. Let it narrow, but match the
		// planted toe in forward/vertical axes without moving the capsule or root.
		if (!Blend->SupportToe.IsNone() && Pelvis.IsValid())
		{
			const auto Toe=FindBone(Out.Pose,Blend->SupportToe);
			if (Toe.IsValid())
			{
				FVector Shift=InMesh(Next.Pose,Toe).GetTranslation()-InMesh(Out.Pose,Toe).GetTranslation();
				Shift.X=0;
				const auto Parent=Out.Pose.GetBoneContainer().GetParentBoneIndex(Pelvis);
				Out.Pose[Pelvis].AddToTranslation(InMesh(Out.Pose,Parent).InverseTransformVector(Shift));
			}
		}
		if (Clan && L.IsValid() && Pelvis.IsValid()) Anchor(Out.Pose,L,Pelvis,Sheath);
		if (Blend->Character==EBladeIdentity::Salsu)
		{
			if (R.IsValid() && Pelvis.IsValid())
				Anchor(Out.Pose,R,Pelvis,InMesh(Next.Pose,R).GetRelativeTransform(InMesh(Next.Pose,Pelvis)));
		}
		else ClearFloor(Out.Pose,R);
		return true;
	}
};

FAnimInstanceProxy* UStrideBlendInstance::CreateAnimInstanceProxy() { return new FStrideBlendProxy(this); }
void UStrideBlendInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }

float UStrideBlendInstance::Position(USkeletalMeshComponent* Mesh)
{
	if (auto* Blend=Cast<UStrideBlendInstance>(Mesh->GetAnimInstance())) return Blend->Time;
	return Mesh->GetPosition();
}

void UStrideBlendInstance::Begin(USkeletalMeshComponent* Mesh, EBladeIdentity Identity,
	UAnimSequence* OldClip, UAnimSequence* NewClip, bool MatchFeet, bool Loop, float StartPhase, float PivotSeconds)
{
	const bool Interrupted=Cast<UStrideBlendInstance>(Mesh->GetAnimInstance())!=nullptr;
	const bool Launch=StartPhase>0.f && !Interrupted;
	const bool LeftForward=Identity==EBladeIdentity::Default;
	const float Phase=MatchFeet ? Position(Mesh)/OldClip->GetPlayLength() :
		Launch ? StartPhase+(LeftForward?.5f:0.f) : 0.f;
	TArray<FTransform> Held;
	if (!MatchFeet || Interrupted) Held=Mesh->GetBoneSpaceTransforms();
	Mesh->SetAnimInstanceClass(StaticClass());
	auto* Blend=Cast<UStrideBlendInstance>(Mesh->GetAnimInstance());
	if (!Blend)
	{
		Mesh->PlayAnimation(NewClip,Loop);
		return;
	}
	Blend->Character=Identity;
	Blend->Source=MatchFeet && !Interrupted ? OldClip : nullptr;
	Blend->Target=NewClip;
	Blend->Snapshot=MoveTemp(Held);
	Blend->Time=FMath::Fmod(Phase,1.f)*NewClip->GetPlayLength();
	Blend->Elapsed=0.f;
	Blend->Duration=PivotSeconds>0.f ? FMath::Clamp(PivotSeconds+.04f,.16f,.4f) :
		Identity==EBladeIdentity::Salsu ? .12f : .23f;
	Blend->bLoop=Loop;
	Blend->SupportToe=Launch?FName(LeftForward?TEXT("ball_l"):TEXT("ball_r")):NAME_None;
	// Setting the anim class initializes it before the clips are assigned. Publish
	// the outgoing pose now so sockets never see the skeleton's reference pose.
	if (!Interrupted)
	{
		Mesh->TickAnimation(0.f,false);
		Mesh->RefreshBoneTransforms();
	}
}

void UStrideBlendInstance::Advance(float Delta, float Rate)
{
	auto* Mesh=GetSkelMeshComponent();
	if (Elapsed+Delta>=Duration)
	{
		// Single-node playback advances once during this frame's mesh tick.
		const float Start=Time;
		Mesh->PlayAnimation(Target,bLoop);
		Mesh->SetPosition(Start,false);
		Mesh->SetPlayRate(Rate);
		return;
	}
	Elapsed+=Delta;
	Time+=Delta*Rate;
	const float Period=Target->GetPlayLength();
	Time=bLoop?FMath::Fmod(Time,Period):FMath::Min(Time,Period);
}
