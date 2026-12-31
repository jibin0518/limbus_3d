#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "SweepAnimInstance.generated.h"

// A native full-body slot for the character's single-node animation setup.
UCLASS(Transient)
class USweepAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> BaseClip;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> IdleClip;
	float BaseTime=0;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
