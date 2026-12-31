#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "StrikeAnimInstance.generated.h"

class UAnimSequence;

// Keeps the regular single-node clock, including play rate, pause and hit-stop.
// Only the wind-up and the end of the recovery can blend with another pose.
UCLASS(Transient)
class UStrikeAnimInstance final : public UAnimSingleNodeInstance
{
	GENERATED_BODY()
public:
	static void Start(USkeletalMeshComponent* Mesh, UAnimSequence* Attack, float Rate,
		float EntryFrames, UAnimSequence* RestPose, bool bStabilizeTurn=false, bool bMatchIdle=false);

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	friend struct FStrikeAnimProxy;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Rest;
};

