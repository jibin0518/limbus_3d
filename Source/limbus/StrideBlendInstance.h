#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "StrideBlendInstance.generated.h"

enum class EBladeIdentity : uint8;
class UAnimSequence;

// Temporary only: ordinary loops use the existing single-node player.
UCLASS(Transient)
class UStrideBlendInstance final : public UAnimInstance
{
	GENERATED_BODY()
public:
	static float Position(USkeletalMeshComponent* Mesh);
	static void ClearSwordFloor(struct FCompactPose& Pose);
	static void Begin(USkeletalMeshComponent* Mesh, EBladeIdentity Identity,
		UAnimSequence* OldClip, UAnimSequence* NewClip, bool MatchFeet, bool Loop, float StartPhase, float PivotSeconds=0.f);
	void Advance(float Delta, float Rate);

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;

private:
	friend struct FStrideBlendProxy;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Source;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Target;
	TArray<FTransform> Snapshot;
	EBladeIdentity Character;
	bool bLoop=false;
	FName SupportToe;
	float Time=0.f;
	float Elapsed=0.f;
	float Duration=.14f;
};
