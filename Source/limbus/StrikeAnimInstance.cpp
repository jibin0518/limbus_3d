#include "StrikeAnimInstance.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "StrideBlendInstance.h"
#include "TwoBoneIK.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Components/SkeletalMeshComponent.h"

struct FStrikeAnimProxy final : FAnimSingleNodeInstanceProxy
{
	explicit FStrikeAnimProxy(UAnimInstance* Instance) : FAnimSingleNodeInstanceProxy(Instance) {}

	TArray<FTransform> Entry;
	float BlendIn = 0.f;
	float Length = 0.f;
	bool bStabilizeTurn = false;
	bool bMatchIdle = false;

	// In Salsu's spin the pivot is 4 cm in front of the ankle along an 11 cm
	// forefoot. Joint interpolation bows between the 30 Hz keys. Correct only
	// the planted leg between those keys, never the body, root or blade.
	static void StabilizeTurn(FPoseContext& Output, const UAnimSequence* Sequence, float Time)
	{
		const float Frame = Time*30.f;
		const int32 Key = FMath::FloorToInt(Frame);
		const float Alpha = Frame-Key;
		if (Alpha < .001f || Alpha > .999f || Key+1 > FMath::RoundToInt(Sequence->GetPlayLength()*30.f)) return;

		FPoseContext A(Output), B(Output);
		A.ResetToRefPose();
		B.ResetToRefPose();
		FAnimationPoseData DataA(A), DataB(B);
		Sequence->GetAnimationPose(DataA, FAnimExtractContext(Key/30., false));
		Sequence->GetAnimationPose(DataB, FAnimExtractContext((Key+1)/30., false));
		FCSPose<FCompactPose> First, Last, Live;
		First.InitPose(A.Pose);
		Last.InitPose(B.Pose);
		Live.InitPose(Output.Pose);
		const auto& Bones = Output.Pose.GetBoneContainer();
		for (const FName Name : { FName(TEXT("ball_l")), FName(TEXT("ball_r")) })
		{
			const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
			if (Index == INDEX_NONE) continue;
			const auto Toe = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
			if (!Toe.IsValid()) continue;
			const auto Foot = Bones.GetParentBoneIndex(Toe);
			const FVector AToe = First.GetComponentSpaceTransform(Toe).GetLocation();
			const FVector BToe = Last.GetComponentSpaceTransform(Toe).GetLocation();
			if (AToe.Z>3.1 || BToe.Z>3.1) continue;
			const FVector PivotA = FMath::Lerp(First.GetComponentSpaceTransform(Foot).GetLocation(), AToe, 4./11.);
			const FVector PivotB = FMath::Lerp(Last.GetComponentSpaceTransform(Foot).GetLocation(), BToe, 4./11.);
			auto Ankle = Live.GetComponentSpaceTransform(Foot);
			const FVector Pivot = FMath::Lerp(Ankle.GetLocation(), Live.GetComponentSpaceTransform(Toe).GetLocation(), 4./11.);
			const FVector Offset = (FMath::Lerp(PivotA, PivotB, double(Alpha))-Pivot).GetClampedToMaxSize(1.5);
			if (Offset.IsNearlyZero(.01)) continue;
			const auto Calf = Bones.GetParentBoneIndex(Foot);
			const auto Thigh = Bones.GetParentBoneIndex(Calf);
			auto Hip = Live.GetComponentSpaceTransform(Thigh);
			auto Knee = Live.GetComponentSpaceTransform(Calf);
			const FVector Goal = Ankle.GetLocation()+Offset;
			const FVector Pole = Knee.GetLocation();
			AnimationCore::SolveTwoBoneIK(Hip, Knee, Ankle, Pole, Goal, false, 1., 1.);
			Output.Pose[Thigh] = Hip.GetRelativeTransform(Live.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Thigh)));
			Output.Pose[Calf] = Knee.GetRelativeTransform(Hip);
			Output.Pose[Foot] = Ankle.GetRelativeTransform(Knee);
		}
	}

	static void BlendJoint(FTransform& Joint, const FTransform& Other, float Weight)
	{
		const FQuat Q = FQuat::Slerp(Joint.GetRotation(), Other.GetRotation(), Weight);
		Joint.BlendWith(Other, Weight);
		Joint.SetRotation(Q);
	}

	// v37 already animates the sheath relative to the hand all the way to
	// the boundary. Fade just the difference between that key and live idle.
	static void MatchJoint(FTransform& Joint, const FTransform& Boundary, const FTransform& Idle, float Weight)
	{
		const FQuat Offset = Idle.GetRotation() * Boundary.GetRotation().Inverse();
		Joint.SetRotation((FQuat::Slerp(FQuat::Identity, Offset, Weight) * Joint.GetRotation()).GetNormalized());
		Joint.AddToTranslation((Idle.GetTranslation() - Boundary.GetTranslation()) * Weight);
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!FAnimSingleNodeInstanceProxy::Evaluate(Output)) return false;
		const float Time = GetCurrentTime();
		if (bStabilizeTurn)
		{
			const auto* Instance = CastChecked<UStrikeAnimInstance>(GetAnimInstanceObject());
			if (const auto* Clip = Cast<UAnimSequence>(Instance->GetAnimationAsset()))
				StabilizeTurn(Output, Clip, Time);
			return true;
		}
		if (Time < BlendIn && !Entry.IsEmpty())
		{
			// The old movement clock and its sheath constraints are no longer active.
			const auto* Instance = CastChecked<UStrikeAnimInstance>(GetAnimInstanceObject());
			const auto* Attack = Cast<UAnimSequence>(Instance->GetAnimationAsset());
			if (!Attack) return true;
			// Rear carry and the wind-up can straddle 180 degrees. Use one
			// reference throughout the transition so the wrist cannot switch arcs.
			FPoseContext Reference(Output);
			Reference.ResetToRefPose();
			FAnimationPoseData Data(Reference);
			Attack->GetAnimationPose(Data, FAnimExtractContext(bMatchIdle ? 0. : BlendIn * .5, false));
			const float Weight = 1.f - FMath::SmoothStep(0.f, BlendIn, Time);
			for (const auto Bone : Output.Pose.ForEachBoneIndex())
			{
				const int32 Index = Output.Pose.GetBoneContainer().MakeMeshPoseIndex(Bone).GetInt();
				if (!Entry.IsValidIndex(Index)) continue;
				auto& Joint = Output.Pose[Bone];
				if (bMatchIdle)
				{
					MatchJoint(Joint, Reference.Pose[Bone], Entry[Index], Weight);
					continue;
				}
				FQuat From = Entry[Index].GetRotation(), To = Joint.GetRotation();
				From.EnforceShortestArcWith(Reference.Pose[Bone].GetRotation());
				To.EnforceShortestArcWith(Reference.Pose[Bone].GetRotation());
				Joint.BlendWith(Entry[Index], Weight);
				Joint.SetRotation(FQuat::SlerpFullPath(To, From, Weight));
			}
			UStrideBlendInstance::ClearSwordFloor(Output.Pose);
		}
		else if (Length > 0.f && Length-Time < 5.f/30.f)
		{
			// Only clips that actually recover use this fixed end pose. No idle
			// player or second attack runs between successive hits.
			const auto* Instance = CastChecked<UStrikeAnimInstance>(GetAnimInstanceObject());
			if (Instance->Rest)
			{
				FPoseContext Rest(Output);
				Rest.ResetToRefPose();
				FAnimationPoseData Data(Rest);
				Instance->Rest->GetAnimationPose(Data, FAnimExtractContext(0., false));
				const float Weight = 1.f - FMath::SmoothStep(0.f, 5.f/30.f, Length-Time);
				if (bMatchIdle)
				{
					const auto* Attack = CastChecked<UAnimSequence>(Instance->GetAnimationAsset());
					FPoseContext End(Output);
					End.ResetToRefPose();
					FAnimationPoseData EndData(End);
					Attack->GetAnimationPose(EndData, FAnimExtractContext(double(Length), false));
					for (const auto Bone : Output.Pose.ForEachBoneIndex())
						MatchJoint(Output.Pose[Bone], End.Pose[Bone], Rest.Pose[Bone], Weight);
				}
				else
				{
					for (const auto Bone : Output.Pose.ForEachBoneIndex())
						BlendJoint(Output.Pose[Bone], Rest.Pose[Bone], Weight);
				}
			}
		}
		return true;
	}
};

FAnimInstanceProxy* UStrikeAnimInstance::CreateAnimInstanceProxy()
{
	return new FStrikeAnimProxy(this);
}

void UStrikeAnimInstance::Start(USkeletalMeshComponent* Mesh, UAnimSequence* Attack, float Rate,
	float EntryFrames, UAnimSequence* RestPose, bool bStabilizeTurn, bool bMatchIdle)
{
	TArray<FTransform> Entry;
	if (EntryFrames > 0.f) Entry = Mesh->GetBoneSpaceTransforms();
	Mesh->SetAnimInstanceClass(StaticClass());
	auto* Node = Cast<UStrikeAnimInstance>(Mesh->GetAnimInstance());
	if (!Node)
	{
		Mesh->PlayAnimation(Attack, false);
		Mesh->SetPlayRate(Rate);
		return;
	}
	Node->SetAnimationAsset(Attack, false, Rate);
	Node->PlayAnim(false, Rate);
	Node->Rest = RestPose;
	auto& Proxy = Node->GetProxyOnGameThread<FStrikeAnimProxy>();
	Proxy.Entry = MoveTemp(Entry);
	Proxy.BlendIn = EntryFrames / 30.f;
	Proxy.Length = Attack->GetPlayLength();
	Proxy.bStabilizeTurn = bStabilizeTurn;
	Proxy.bMatchIdle = bMatchIdle;
	// Class changes can briefly publish the reference pose to sockets.
	Mesh->TickAnimation(0.f, false);
	Mesh->RefreshBoneTransforms();
}

