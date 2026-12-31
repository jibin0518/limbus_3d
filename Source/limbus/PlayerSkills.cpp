#include "PlayerSkills.h"
#include "StrideBlendInstance.h"
#include "limbusCharacter.h"
#include "AnimSequencerInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "CombatAudio.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UPlayerSkills::UPlayerSkills()
{
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> Clip(TEXT("/Game/Player/Skills/Coffee/A_Coffee_LH"));
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> Cup(TEXT("/Game/Player/Skills/Coffee/SK_Coffee_LH"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Shade(TEXT("/Game/Combat/Materials/M_CombatHitFlash"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimMontage> Sweep(TEXT("/Game/GripPack/Player/AM_E_Sweep"));
	DefaultSweep.Effect=EPlayerSkillEffect::Sweep;
	DefaultSweep.Montage=Sweep.Get();
	DefaultSweep.Cooldown=5;
	DefaultSweep.Duration=DefaultSweep.Montage ? DefaultSweep.Montage->GetPlayLength() : 52.f/30.f;
	DefaultSweep.Attack=FCombatAttack(0,EWeaponContact::Slash);
	SkillE.Animation = Clip.Get();
	SkillE.Sound = UCombatAudio::DefaultWave(TEXT("Player/Skill/E_Coffee"));
	SkillE.SoundVolume = .8f;
	SkillR.Sound = UCombatAudio::DefaultWave(TEXT("Player/Skill/R_Rush"));
	SkillE.Cup = Cup.Get();
	GhostMaterial = Shade.Get();
	SkillR.Effect = EPlayerSkillEffect::Awakening;
	SkillR.Duration = 15;
	SkillR.Cooldown = 60;
	SkillR.Camera.ShakeSeconds = .14f;
	SkillR.Camera.ShakeDegrees = 1;
	SkillR.Camera.FovReduction = 4;
}

void UPlayerSkills::BeginPlay()
{
	Super::BeginPlay();
	Player = Cast<AlimbusCharacter>(GetOwner());
	bDefault=Player && Player->IsDefaultIdentity();
}

void UPlayerSkills::EndPlay(const EEndPlayReason::Type Reason)
{
	for (auto& Ghost : Ghosts) if (IsValid(Ghost)) Ghost->DestroyComponent();
	Super::EndPlay(Reason);
}

float UPlayerSkills::CooldownLeft(int32 Slot) const
{
	return Player && Slot>=0 && Slot<2 ? FMath::Max(0., Ready[Slot]-GetWorld()->GetTimeSeconds()) : 0;
}

float UPlayerSkills::ActiveLeft(int32 Slot) const
{
	if (!Player || Slot<0) return 0;
	const double End = Slot==BuffSlot ? BuffStart+Buff.Duration : Slot==CastSlot ? CastStart+CastSpec.Duration : 0;
	return FMath::Max(0.,End-GetWorld()->GetTimeSeconds());
}

bool UPlayerSkills::CanUse(int32 Slot) const
{
	if (!Player || Player->Stunned() || !Player->CurrentClip || Player->Health<=0 || Slot<0 || Slot>1 ||
		CooldownLeft(Slot)>0 || Slot==BuffSlot || Slot==CastSlot) return false;
	if (Spec(Slot).Effect==EPlayerSkillEffect::Awakening) return BuffSlot==INDEX_NONE;
	const bool Sweep=Spec(Slot).Effect==EPlayerSkillEffect::Sweep;
	return !Casting() && (Sweep ? Spec(Slot).Montage!=nullptr : Player->Health<Player->MaxHealth) && Player->StrikeIndex==INDEX_NONE &&
		Player->CurrentClip!=Player->Dash && !Player->CombatFeedback->IsStopped() &&
		Player->GetCharacterMovement()->IsMovingOnGround();
}

bool UPlayerSkills::PlayingIntro() const
{
	return Awakened() && Buff.Animation && Player->CurrentClip==Buff.Animation;
}

void UPlayerSkills::Use(int32 Slot)
{
	if (!CanUse(Slot)) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const auto& Config = Spec(Slot);
	if (Config.Effect==EPlayerSkillEffect::Sweep) { BeginSweep(Slot,Config); return; }
	Ready[Slot] = Now + Config.Cooldown;
	auto* Mesh = Player->GetMesh();
	const auto* Body = Mesh->GetSkeletalMeshAsset();
	const bool Compatible = Body && Config.Animation && Body->GetSkeleton()==Config.Animation->GetSkeleton();
	if (Config.Effect==EPlayerSkillEffect::Awakening)
	{
		Buff = Config;
		BuffSlot = Slot;
		BuffStart = NextGhostTime = Now;
		if (Compatible && !Casting() && Player->CurrentClip==Player->Idle && Config.Animation!=Player->Idle &&
			Config.Animation!=Player->Dash && Config.Animation!=Player->Walk && Config.Animation!=Player->Jog && Config.Animation!=Player->Run)
		{
			Player->CurrentClip = Config.Animation;
			Mesh->PlayAnimation(Config.Animation,false);
			Mesh->SetPlayRate(1);
		}
		Player->CombatAudio->Skill(Buff.Sound,Buff.SoundVolume,false);
		if (bEnableVisuals) Player->CombatFeedback->PlaySkillPulse(Buff.Camera);
		Update();
		return;
	}

	if (!Player->CoffeeCup)
	{
		auto* Cup=NewObject<USkeletalMeshComponent>(Player);
		Cup->SetupAttachment(Mesh);
		Cup->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cup->SetGenerateOverlapEvents(false);
		Cup->SetCanEverAffectNavigation(false);
		Cup->SetVisibility(false);
		Cup->RegisterComponent();
		Cup->SetLeaderPoseComponent(Mesh);
		Player->CoffeeCup=Cup;
	}
	CastSpec = Config;
	CastStart = Now;
	CastSlot = Slot;
	Granted = 0;
	Player->CombatAudio->Skill(CastSpec.Sound,CastSpec.SoundVolume,true);
	Player->ConsumeMovementInputVector();
	Player->GetCharacterMovement()->StopMovementImmediately();
	Player->bRunning = false;
	BeforeCast = Player->CurrentClip;
	BeforePosition = UStrideBlendInstance::Position(Mesh);
	if (Compatible)
	{
		Mesh->SetAnimInstanceClass(UAnimSequencerInstance::StaticClass());
		if (CastSpec.Cup && CastSpec.Cup->GetSkeleton()==Body->GetSkeleton())
		{
			Player->CoffeeCup->SetSkeletalMesh(CastSpec.Cup);
			Player->CoffeeCup->SetLeaderPoseComponent(Mesh,true);
			Player->CoffeeCup->SetVisibility(true);
		}
	}
	else
	{
		Player->CurrentClip = Player->Idle;
		Mesh->PlayAnimation(Player->Idle,true);
		Mesh->SetPlayRate(1);
	}
	Update();
}

void UPlayerSkills::AdvanceDrink(float Elapsed)
{
	// Apply differences of the integral so even a frame crossing both boundaries pays exactly once.
	const float A = CastSpec.DrinkStart;
	const float B = FMath::Min(CastSpec.DrinkEnd,CastSpec.Duration);
	if (B<=A || Elapsed<A) return;
	const double Total = Player->MaxHealth * double(CastSpec.HealFraction) * FMath::Clamp((Elapsed-A)/(B-A),0.f,1.f);
	const float Old = Player->Health;
	Player->Health = FMath::Min(Player->MaxHealth,float(Old + (Total-Granted)));
	Granted += Player->Health - Old;
}

void UPlayerSkills::Interrupt()
{
	if (!Casting()) return;
	if (!Sweeping()) AdvanceDrink(GetWorld()->GetTimeSeconds()-CastStart);
	FinishCast();
}

void UPlayerSkills::FinishCast()
{
	if (Sweeping())
	{
		SweepHits.Reset();
		Player->WeaponEffects->EndSwing();
		Player->GetCharacterMovement()->bOrientRotationToMovement=true;
		Player->GetCharacterMovement()->StopMovementImmediately();
	}
	else
	{
		if (Player->CoffeeCup) Player->CoffeeCup->SetVisibility(false);
		Player->CombatAudio->FinishCoffee();
	}
	CastSlot = INDEX_NONE;
	auto* Mesh = Player->GetMesh();
	Mesh->SetAnimInstanceClass(nullptr);
	Player->CurrentClip = Player->Idle;
	Mesh->PlayAnimation(Player->Idle,true);
	Mesh->SetPlayRate(1);
	Player->WeaponEffects->SetSkillVisuals(false,false,bEnableVisuals && Awakened());
}

void UPlayerSkills::FinishBuff()
{
	BuffSlot = INDEX_NONE;
	for (auto& Ghost : Ghosts) Ghost->SetVisibility(false);
	for (double& Time : GhostTimes) Time = -1;
	Player->WeaponEffects->SetSkillVisuals(bEnableVisuals && Casting() && !Sweeping() && Player->CoffeeCup && Player->CoffeeCup->IsVisible(),false,false);
}

void UPlayerSkills::ResetSkills()
{
	if (Casting()) FinishCast();
	if (BuffSlot!=INDEX_NONE) FinishBuff();
	Ready[0] = Ready[1] = 0;
}

void UPlayerSkills::Update()
{
	if (!Casting() && BuffSlot==INDEX_NONE) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (BuffSlot!=INDEX_NONE && !Awakened()) FinishBuff();
	if (Awakened()) UpdateGhosts(Now);
	if (Sweeping()) { UpdateSweep(); return; }
	const float T = float(Now-CastStart);
	if (Casting())
	{
		AdvanceDrink(T);
		if (T>=CastSpec.Duration) FinishCast();
		else if (auto* Seq = Cast<UAnimSequencerInstance>(Player->GetMesh()->GetAnimInstance()))
		{
			const float Blend = FMath::Min(CastSpec.BlendSeconds,CastSpec.Duration*.5f);
			const float In = Blend>0 ? FMath::SmoothStep(0.f,Blend,T) : 1.f;
			const float Out = Blend>0 ? FMath::SmoothStep(0.f,Blend,CastSpec.Duration-T) : 1.f;
			Seq->UpdateAnimTrack(BeforeCast,0,BeforePosition,1-In,false);
			Seq->UpdateAnimTrack(CastSpec.Animation,1,T*CastSpec.Animation->GetPlayLength()/CastSpec.Duration,In*Out,false);
			Seq->UpdateAnimTrack(Player->Idle,2,0.f,1-Out,false);
		}
	}
	const bool Heal = Casting() && T>=CastSpec.DrinkStart && T<CastSpec.DrinkEnd && Player->Health<Player->MaxHealth;
	Player->WeaponEffects->SetSkillVisuals(bEnableVisuals && Casting() && !Sweeping() && Player->CoffeeCup && Player->CoffeeCup->IsVisible(),
		bEnableVisuals && Heal,bEnableVisuals && Awakened());
}

void UPlayerSkills::UpdateGhosts(double Now)
{
	if (!GhostMaterial || GetNetMode()==NM_DedicatedServer) return;
	auto* Mesh = Player->GetMesh();
	if (bEnableVisuals && bAfterimages && Now>=NextGhostTime && Player->GetVelocity().SizeSquared2D()>900)
	{
		const int32 I = NextGhost;
		if (!Ghosts.IsValidIndex(I))
		{
			auto* G = NewObject<UPoseableMeshComponent>(Player);
			G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			G->SetCanEverAffectNavigation(false);
			G->SetCastShadow(false);
			G->SetSkinnedAssetAndUpdate(Mesh->GetSkeletalMeshAsset());
			auto* MID = UMaterialInstanceDynamic::Create(GhostMaterial,this);
			MID->SetVectorParameterValue(TEXT("FlashColor"),FLinearColor(.008f,0,.002f));
			for (int32 J=0;J<G->GetNumMaterials();++J) G->SetMaterial(J,MID);
			G->RegisterComponent();
			Ghosts.Add(G);
			GhostMaterials.Add(MID);
		}
		Ghosts[I]->SetWorldTransform(Mesh->GetComponentTransform());
		Ghosts[I]->CopyPoseFromSkeletalComponent(Mesh);
		Ghosts[I]->SetVisibility(true);
		GhostTimes[I] = Now;
		NextGhost = (I+1)%3;
		NextGhostTime = Now+GhostLife/3;
	}
	for (int32 I=0;I<Ghosts.Num();++I)
	{
		if (GhostTimes[I]<0) continue;
		const float Fade = 1-(Now-GhostTimes[I])/GhostLife;
		if (Fade<=0)
		{
			Ghosts[I]->SetVisibility(false);
			GhostTimes[I]=-1;
		}
		else GhostMaterials[I]->SetScalarParameterValue(TEXT("FlashOpacity"),GhostOpacity*Fade);
	}
}
