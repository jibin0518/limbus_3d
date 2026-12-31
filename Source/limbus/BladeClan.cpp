#include "BladeClan.h"
#include "BladeClanSlash.h"
#include "StrideBlendInstance.h"
#include "StrikeAnimInstance.h"
#include "limbusCharacter.h"
#include "CombatAudio.h"
#include "PlayerSkills.h"
#include "AnimSequencerInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// First, Last and ChainFrame are zero-based samples of the individual FBX.
// Only the shared sword sampler, blend presets and dash setting use 30 Hz units.
float SourceFPS(const FBladeMove& Move)
{
	const FFrameRate Rate=Move.Clip->GetSamplingFrameRate();
	return Rate.IsValid()?float(Rate.AsDecimal()):30.f;
}

void ClanAttack(FStrikeStyle& Style,bool Leader,BladeClanSlash::Move Move)
{
	using namespace BladeClanSlash;
	const auto Info=Describe(Leader?Role::Chief:Role::Salsu,Move);
	Style.Sin=Info.sin==Sin::Pride ? ESinAffinity::Pride : ESinAffinity::None;
	Style.bGrantsPoise=Info.keyword==Keyword::Poise;
	Style.Contact=Info.physical==Physical::Pierce ? EWeaponContact::Pierce : EWeaponContact::Slash;
}

FName Numbered(const TCHAR* Prefix,int32 Index)
{
	return FName(*FString::Printf(TEXT("%s%02d"),Prefix,Index));
}
}

UBladeClan::UBladeClan()
{
	PrimaryComponentTick.bCanEverTick=true;
	PrimaryComponentTick.bStartWithTickEnabled=false;
	PrimaryComponentTick.TickGroup=TG_PostPhysics;
	LoadSlashAssets();
	for (bool Leader:{false,true})
	{
		auto& Data=Leader?Chief:Salsu;
		FString Who=Leader?TEXT("Chief"):TEXT("Salsu");
		FString Folder=TEXT("/Game/GripPack/")+Who+TEXT("/");
		FString BodyPath=Folder+(Leader?TEXT("SK_Chief_Grip_v8"):TEXT("SK_Salsu_Equipped_Grip11"));
		Data.Body=ConstructorHelpers::FObjectFinder<USkeletalMesh>(*BodyPath).Object;
		auto Add=[&](const TCHAR* Name,int Start=0,int End=0,float Power=0,bool Pierce=false,bool LocomotionClip=false)
		{
			const FName MoveName(Name);
			FString Path=Folder+TEXT("A_")+Who+TEXT("_")+Name;
			if (LocomotionClip && (MoveName=="Walk" || MoveName=="Jog" || MoveName=="Run"))
				Path=Folder+(Leader?TEXT("v38/A_Chief_"):TEXT("v39/A_Salsu_"))+Name+(Leader?TEXT("_v38"):TEXT("_v39"));
			else if (LocomotionClip)
				Path=Folder+(Leader?TEXT("v25/A_Chief_"):TEXT("v22/A_Salsu_"))+Name+(Leader?TEXT("_v25"):TEXT("_v22"));
			auto& M=Data.Moves.Add(MoveName);
			const FString Key(Name);
			const bool Attack=!LocomotionClip && Key.StartsWith(TEXT("Attack"));
			const bool Return=!LocomotionClip && Key.StartsWith(TEXT("Return"));
			const bool Draw=!Leader && MoveName=="R_Draw";
			M.bExtractStep=Attack || Draw || (Leader && End>0 && !Pierce);
			// "Skill" is part of the v37 source name only. Keep AttackNN as the
			// gameplay key so these moves never acquire E events or skill tags.
			if (Attack || Return)
				Path=Folder+(Leader?TEXT("Basic/v37/A_Chief_Skill_"):TEXT("v32/A_Salsu_"))+Key+(Leader?TEXT("_v37"):TEXT("_v32"));
			else if (Draw)
				Path=Folder+TEXT("v34/A_Salsu_Ultimate_v34");
			else if (!LocomotionClip && End>0 && !Pierce)
				Path=TEXT("/Game/GripPack/Clan20/")+Who+TEXT("/A_")+Who+TEXT("_")+Key+(Leader?TEXT("_v19"):TEXT("_v20"));
			M.Clip=ConstructorHelpers::FObjectFinder<UAnimSequence>(*Path).Object;
			M.First=Start;
			M.Last=End;
			M.Strike=FStrikeStyle(Power,Pierce?EWeaponContact::Pierce:EWeaponContact::Slash,Pierce?0:7);
			M.Strike.bSkill=Name[1]=='_';
			if (End>0)
			{
				using Cut=BladeClanSlash::Move;
				auto Kind=Attack ? Cut::Basic : Pierce ? Cut::EThrust : Draw ? Cut::SalsuR : Cut::Instant;
				for (int32 I=0;I<4;++I)
					if (MoveName==Numbered(TEXT("R_Counter"),I+1)) Kind=BladeClanSlash::ChiefIndividualV19[I].move;
				ClanAttack(M.Strike,Leader,Kind);
			}
			if (M.Clip) M.ChainFrame=M.Clip->GetPlayLength()*SourceFPS(M);
		};
		{
			for (auto Name:{TEXT("Idle"), TEXT("Walk"), TEXT("Jog"), TEXT("Run"), TEXT("WalkStart"), TEXT("WalkToJog"), TEXT("WalkToRun"), TEXT("JogToRun"), TEXT("JogStop"), TEXT("RunStop"), TEXT("TurnL"), TEXT("TurnR"), TEXT("Dash"), TEXT("RunToDash"), TEXT("DashStop"), TEXT("DashToRun"), TEXT("DashToAttack"), TEXT("AttackReturn")})
				Add(Name,0,0,0,false,true);
		}
		Add(TEXT("Return01"));
		Add(TEXT("Return02"));
		Add(TEXT("Return03"));
		Add(TEXT("Attack01"),Leader?24:16,Leader?28:16,20);
		Add(TEXT("Attack02"),Leader?52:12,Leader?58:13,20);
		Add(TEXT("Attack03"),Leader?27:20,Leader?30:20,30);
		if (Leader)
		{
			Add(TEXT("E_Pierce"),6,8,30,true);
			for (auto Name:{TEXT("R_GuardIn"),TEXT("R_GuardLoop"),TEXT("R_Ready"),TEXT("R_ReadyLoop")}) Add(Name);
			Add(TEXT("R_Instant"),14,22,60);
			Add(TEXT("R_Counter01"),6,13,25);
			Add(TEXT("R_Counter02"),7,13,25);
			Add(TEXT("R_Counter03"),6,14,30);
			Add(TEXT("R_Counter04"),7,16,40);
		}
		else
		{
			Add(TEXT("E_Thrust"),17,20,40,true);
			Add(TEXT("R_Draw"),31,32,90);
		}
	}
	ClanAttack(Pull,true,BladeClanSlash::Move::EWithdraw);
	Pull.bSkill=true;
}

AlimbusCharacter* UBladeClan::Hero() const { return CastChecked<AlimbusCharacter>(GetOwner()); }
bool UBladeClan::AcquireSalsu(){return !Active() && Switch(EBladeIdentity::Salsu);}
bool UBladeClan::Promote(){return Identity==EBladeIdentity::Salsu && Switch(EBladeIdentity::Chief);}

void UBladeClan::TestSelect(int32 Index)
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	if (!Hero()->Keywords->Active()) return;
	if (Index==3) Promote();
	else if (Index>=0 && Index<=2) Switch(EBladeIdentity(Index));
#endif
}

void UBladeClan::ToggleCursor(){if (Hero()->Keywords->Active()) Cursor(!Mouse);}
void UBladeClan::Cursor(bool Show)
{
	if (Mouse==Show) return;
	Mouse=Show;
	Held=false;
	if (auto* PC=Cast<APlayerController>(Hero()->GetController()))
	{
		if (Mouse) OldClicks=PC->bEnableClickEvents;
		PC->bEnableClickEvents=Mouse || OldClicks;
		PC->bShowMouseCursor=Mouse;
		if (Mouse) PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
		else PC->SetInputMode(FInputModeGameOnly());
	}
}

bool UBladeClan::Switch(EBladeIdentity To)
{
	auto* P=Hero();
	if (To==Identity || P->Health<=0 || P->Stunned()) return false;
	if (!Original.Body)
	{
		Original.Body=P->PlayerMesh;
		Original.Moves.Add("Idle").Clip=P->Idle;
		Original.Moves.Add("Walk").Clip=P->Walk;
		Original.Moves.Add("Jog").Clip=P->Jog;
		Original.Moves.Add("Run").Clip=P->Run;
		Original.Moves.Add("Dash").Clip=P->Dash;
	}
	const auto& Data=To==EBladeIdentity::Default?Original:To==EBladeIdentity::Chief?Chief:Salsu;
	if (!Data.Body) return false;
	for (const auto& Pair:Data.Moves) if (!Pair.Value.Clip) return false;
	P->Skills->Interrupt();
	if (P->Skills->BuffSlot!=INDEX_NONE) P->Skills->FinishBuff();
	P->CombatFeedback->ReleaseStop();
	P->CombatAudio->StopSteps();
	P->WeaponEffects->ClearKeywordEffects();
	P->WeaponEffects->ClearBladeTrail();
	P->GetCharacterMovement()->RemoveRootMotionSource(TEXT("ForwardDash"));
	if (P->CurrentClip==P->Dash) P->LastDashEnd=GetWorld()->GetTimeSeconds();
	P->GetCharacterMovement()->StopMovementImmediately();
	P->StrikeIndex=INDEX_NONE;
	P->QueuedHits=0;
	P->bRunning=false;
	ClearWaves();
	Identity=To;
	auto* Mesh=P->GetMesh();
	Mesh->SetAnimInstanceClass(nullptr);
	Mesh->EmptyOverrideMaterials();
	Mesh->SetSkeletalMesh(Data.Body);
	P->Sword->SetVisibility(!Active());
	P->Idle=Data.Moves.FindChecked("Idle").Clip;
	P->Walk=Data.Moves.FindChecked("Walk").Clip;
	P->Jog=Data.Moves.FindChecked("Jog").Clip;
	P->Run=Data.Moves.FindChecked("Run").Clip;
	P->Dash=Data.Moves.FindChecked("Dash").Clip;
	P->Keywords->FallbackSocket=Active()?TEXT("weapon_r"):TEXT("hand_r");
	if (Active()) P->Keywords->SetWeapon(nullptr,FVector(0,-10,0),FVector(0,-100,0));
	else P->Keywords->SetWeapon(P->Sword,FVector(13,0,0),FVector(104.7,0,0));
	Cancel();
	return true;
}

UAnimSequence* UBladeClan::Motion(FName Key) const
{
	return Kit().Moves.FindChecked(Key).Clip;
}

void UBladeClan::SelectDash()
{
	auto* P=Hero();
	P->Dash=Motion(P->bRunning && P->GetVelocity().Size2D()>P->WalkSpeed ? "RunToDash":"Dash");
}

void UBladeClan::Locomotion(float Speed)
{
	auto* P=Hero();
	auto* Mesh=P->GetMesh();
	auto* Out=P->CurrentClip;
	const bool AfterDash=Out==P->Dash;
	const FVector Input=P->GetLastMovementInputVector();
	const FVector Direction=Input.GetSafeNormal2D();
	const bool Clan=Active();
	const bool FromTransition=Clan && !Transition.IsNone() && Out && Out==Motion(Transition);
	const bool LeavingStop=FromTransition && (Transition=="DashStop" || Transition=="JogStop" || Transition=="RunStop")
		&& UStrideBlendInstance::Position(Mesh)>=Out->GetPlayLength()-.08f;
	const bool Turning= Transition!="TurnL" && Transition!="TurnR" &&
		!Direction.IsNearlyZero() && !LastDirection.IsNearlyZero() && (Direction|LastDirection)<.5;
	const bool Braking=Direction.IsNearlyZero();

	// Speed thresholds only select a pose. Full normal input (180 cm/s) is Jog;
	// light analog input is Walk and only the existing sprint can select Run.
	const bool Slow=Speed<(Gait=="Walk"?145.f:125.f) && Input.SizeSquared2D()<.81;
	const bool Sprint=P->bRunning && (Speed>=(Gait=="Run"?420.f:460.f) ||
		(Gait=="Run" && Clan && (Turning || Transition=="TurnL" || Transition=="TurnR")));
	FName Next="Idle";
	if (Speed>=5.f && !Braking) Next=Sprint?"Run":Slow?"Walk":"Jog";
	FName Start;
	if (Clan)
	{
		if (AfterDash) Start=Next=="Idle"?"DashStop":"DashToRun";
		else if (Turning && Next!="Idle") Start=(LastDirection^Direction).Z<0?"TurnL":"TurnR";
		else if (Next=="Idle" && Gait=="Run") Start="RunStop";
		else if (Next=="Idle" && Gait=="Jog") Start="JogStop";
	}
	if (!Start.IsNone()) Transition=Start;
	else if (Next!=Gait || !FromTransition ||
		UStrideBlendInstance::Position(Mesh)>=Out->GetPlayLength()-KINDA_SMALL_NUMBER)
		Transition=NAME_None;
	// Only the default body lacks authored pivot clips. Follow the existing
	// capsule turn with a short replant, without changing the movement or clock.
	const float PivotSeconds=(!Clan && Turning && (Next=="Jog" || Next=="Run"))
		? FMath::RadiansToDegrees(FMath::Acos(float(Direction|LastDirection))) /
			FMath::Max(1.f,float(P->GetCharacterMovement()->RotationRate.Yaw)) : 0.f;
	LastDirection=Direction;
	Gait=Next;
	const bool Loop=Transition.IsNone();
	const bool Moving=Loop && Next!="Idle";
	// The three identities share the authored reference speeds, not the clips.
	UAnimSequence* Clip=P->Idle;
	float Rate=1.f;
	if (!Loop) Clip=Motion(Transition);
	else if (Next=="Walk") { Clip=P->Walk; Rate=Speed/112.5f; }
	else if (Next=="Jog") { Clip=P->Jog; Rate=Speed/425.3f; }
	else if (Next=="Run") { Clip=P->Run; Rate=Speed/592.f; }
	if (!Clip) return;
	if (Out!=Clip)
	{
		const bool FromStride=Out==P->Walk || Out==P->Jog || Out==P->Run;
		// Keep combat and dash playback outside the sheathed locomotion blend.
		if (FromStride || (Moving && (Out==P->Idle || FromTransition || (!Clan && AfterDash))))
		{
			// First planted toe is ~24 cm forward in Idle. Enter the matching
			// contact in these 64/36-frame loops instead of swapping support feet.
			const float StartPhase=Out!=P->Idle && !LeavingStop ? 0.f : Next=="Walk" ? 8.7f/64.f : Next=="Jog" ? 2.65f/36.f : 0.f;
			UStrideBlendInstance::Begin(Mesh,Identity,Out,Clip,FromStride && Moving,Loop,StartPhase);
		}
		else Mesh->PlayAnimation(Clip,Loop);
		P->CurrentClip=Clip;
	}
	else if (PivotSeconds>0.f && !Cast<UStrideBlendInstance>(Mesh->GetAnimInstance()))
		UStrideBlendInstance::Begin(Mesh,Identity,Clip,Clip,true,true,0.f,PivotSeconds);
	if (auto* Blend=Cast<UStrideBlendInstance>(Mesh->GetAnimInstance()))
		Blend->Advance(GetWorld()->GetDeltaSeconds(),Rate);
	else if (!FMath::IsNearlyEqual(Mesh->GetPlayRate(),Rate)) Mesh->SetPlayRate(Rate);

	if (Moving) P->CombatAudio->UpdateSteps(Clip,UStrideBlendInstance::Position(Mesh),Next!="Walk");
	else P->CombatAudio->StopSteps();
}

void UBladeClan::Cancel()
{
	auto* P=Hero();
	if (P->GetHealth()<=0) ClearWaves();
	else CloseUltimate();
	Gait="Idle";
	Transition=NAME_None;
	LastDirection=FVector::ZeroVector;
	DashBlend=false;
	Action=NAME_None;
	BlendFrom=nullptr;
	Held=Waiting=Buffered=ThrustHit=false;
	Combo=Count=PullIndex=0;
	Deadline=WaitStart=Damage=Previous=0;
	QueuedUntil=-1;
	Victim.Reset();
	P->WeaponEffects->EndSwing();
	P->HitActors.Reset();
	P->GetCharacterMovement()->bOrientRotationToMovement=true;
	P->CurrentClip=P->Idle;
	P->GetMesh()->PlayAnimation(P->Idle,true);
	P->GetMesh()->SetPlayRate(1);
}

bool UBladeClan::Guard() const {return Action=="R_GuardIn" || Action=="R_GuardLoop";}
bool UBladeClan::CanDash() const
{
	return !Busy() || Previous*30.f/SourceFPS(Kit().Moves.FindChecked(Action))>=Kit().CancelFrame;
}
bool UBladeClan::Available(int32 Slot) const
{
	auto* P=Hero();
	return Active() && !Busy() && P->Health>0 && !P->Stunned() && !P->CombatFeedback->IsStopped()
		&& P->CurrentClip!=P->Dash && P->GetCharacterMovement()->IsMovingOnGround() && P->Skills->CooldownLeft(Slot)<=0;
}
void UBladeClan::Skill(int32 Slot)
{
	if (Mouse || !Available(Slot)) return;
	const double Now=GetWorld()->GetTimeSeconds();
	Hero()->Skills->Ready[Slot]=Now+(Slot?Kit().RCooldown:Kit().ECooldown);
	if (Slot) BeginUltimate();
	if (Slot && Boss()) Deadline=Now+FMath::Clamp(GuardDuration,.01f,5.f);
	Play(Slot?(Boss()?"R_GuardIn":"R_Draw"):(Boss()?"E_Pierce":"E_Thrust"));
}

void UBladeClan::ReleaseR(){if (Guard()) Play("R_Instant");}
void UBladeClan::Received(float Amount)
{
	if (Guard())
	{
		if (GetWorld()->GetTimeSeconds()>=Deadline) { ReleaseR();return; }
		Damage+=Amount;
		if (Damage>=FMath::Max(Threshold,.01f)) Play("R_Ready");
	}
	else if (Action=="E_Thrust" || Action=="E_Pierce") Cancel();
}

void UBladeClan::Counter()
{
	if (Count>=4) return;
	Waiting=Buffered=false;
	Play(Numbered(TEXT("R_Counter"),++Count));
}

void UBladeClan::Hold()
{
	if (Mouse || (Busy() && (!Combo || Combo>=MaxCombo()))) return;
	if (!Active())
	{
		auto* P=Hero();
		if (P->StrikeIndex==INDEX_NONE) P->Attack();
		Held=P->StrikeIndex!=INDEX_NONE;
		return;
	}
	if (!Busy()) Left();
	Held=Combo>0;
}

void UBladeClan::Left()
{
	auto* P=Hero();
	if (Mouse || P->Health<=0 || P->Stunned() || P->CurrentClip==P->Dash) return;
	if (Action=="R_Ready") {Buffered=true;return;}
	if (Waiting || Action=="R_ReadyLoop") {Counter();return;}
	if (Combo && Combo<MaxCombo()) {QueuedUntil=GetWorld()->GetTimeSeconds()+Kit().BufferSeconds;return;}
	if (Busy() || !P->GetCharacterMovement()->IsMovingOnGround() || P->CombatFeedback->IsStopped()) return;
	Combo=1;
	Play("Attack01");
}

void UBladeClan::Play(FName Name)
{
	auto* P=Hero();
	const auto* M=Kit().Moves.Find(Name);
	if (!M || !M->Clip) {Cancel();return;}
	const bool Begin=!Busy();
	// The v25 DashToAttack starts at the very end of the dash. Once DashToRun
	// has advanced, rewinding to it twists the wrist. Blend v37 from the live pose.
	const bool MatchIdle=Boss() && (Name!="Attack01" || P->CurrentClip==P->Idle);
	DashBlend=!Boss() && Name=="Attack01" && (Transition=="DashStop" || Transition=="DashToRun")
		&& P->CurrentClip==Motion(Transition);
	Transition=NAME_None;
	const bool BlendGuard=Guard() && (Name=="R_Instant" || Name=="R_Ready") && BranchBlend>0;
	Action=Name;
	if (CurrentCast) ArmSlash(Name,*M);
	Previous=0;
	P->HitActors.Reset();
	P->WeaponEffects->EndSwing();
	if (Begin || M->Last>0)
	{
		P->ConsumeMovementInputVector();
		P->bRunning=false;
		P->GetCharacterMovement()->StopMovementImmediately();
		P->GetCharacterMovement()->bOrientRotationToMovement=false;
		P->SetActorRotation(FRotator(0,P->GetControlRotation().Yaw,0));
	}
	if (M->Last>0)
	{
		P->Keywords->BeginStrike();
		if (P->Health<=0 || Action!=Name) return;
		P->CombatAudio->BeginSwing();
	}
	// A tap may branch before the sword reaches the scabbard. Crossfade only the
	// pre-strike frames, then hand the same local time back to single-node playback.
	if (BlendGuard || DashBlend)
	{
		auto* Mesh=P->GetMesh();
		BlendFrom=DashBlend?Motion("DashToAttack"):P->CurrentClip;
		SourceTime=DashBlend?0.f:Mesh->GetPosition();
		BlendTime=0;
		Mesh->SetAnimInstanceClass(UAnimSequencerInstance::StaticClass());
		if (auto* Seq=Cast<UAnimSequencerInstance>(Mesh->GetAnimInstance()))
		{
			Seq->UpdateAnimTrack(BlendFrom,0,SourceTime,1.f,false);
			if (DashBlend)
			{
				Mesh->TickAnimation(0.f,false);
				Mesh->RefreshBoneTransforms();
			}
			P->CurrentClip=M->Clip;
			return;
		}
		BlendFrom=nullptr;
	}
	P->CurrentClip=M->Clip;
	const float Rate=FMath::Max(.1f,M->Rate*(Combo?Kit().AttackSpeed:1.f));
	const bool Spin=!Boss() && Name=="Attack03";
	if (Name=="Attack01" || Name=="R_Draw" || Spin || Name=="Return01" || Name=="Return02" || Name=="Return03")
	{
		const float Entry=Name=="Attack01" || Name=="R_Draw" ? FMath::Min(6.f,M->First*30.f/SourceFPS(*M)) : 0.f;
		UStrikeAnimInstance::Start(P->GetMesh(),M->Clip,Rate,Entry,Combo?nullptr:P->Idle.Get(),Spin,MatchIdle);
	}
	else
	{
		P->GetMesh()->PlayAnimation(M->Clip,Name=="R_GuardLoop" || Name=="R_ReadyLoop");
		P->GetMesh()->SetPlayRate(Rate);
	}
	if (Combo || Name=="R_Draw")
	{
		if (auto* Node=P->GetMesh()->GetSingleNodeInstance()) Node->SetPlaying(false);
	}
}



void UBladeClan::Sample(float From,float To,const FBladeMove& M)
{
	auto* P=Hero();
	const bool E=Action=="E_Pierce" || Action=="E_Thrust";
	const bool Pierce=Action=="E_Pierce";
	const float End=Pierce?8.f:20.f;
	const float FPS=SourceFPS(M);
	const float Center=(M.First+M.Last)/(2.f*FPS);
	// A single frame is a half-frame on either side of its sample.
	// A zero-width interval would never enter the sword sweep (Salsu 1 and 3).
	const float Half=M.First==M.Last ? .5f : 0.f;
	const float First=M.First-Half, Last=M.Last+Half;
	const int32 Index=Combo?Combo-1:2;
	const float Rate=Combo?FMath::Max(.1f,M.Rate*Kit().AttackSpeed):P->GetMesh()->GetPlayRate();
	// The last downward strike reaches the floor at the end of its sweep.
	const float Peak=Boss() && Combo==3 ? Last/FPS : Center;
	P->CombatAudio->Swing(Index,0,To/FPS,Peak,Rate);
	FStrikeStyle Style=M.Strike;
	Style.Lead=Style.Follow=(Last-First)/(2.f*FPS);
	const FVector Base(0,-10,0),Tip(0,-100,0);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BladeArc),false,P);
	TArray<FHitResult> Results;
	// Split the advance at the same sample boundaries as the sword path.
	const float Limit=M.bExtractStep?To:FMath::Min(To,E?FMath::Max(End,Last):Last);
	// Single-node full-body clips: consume the FBX root directly, without a second montage or CSV displacement.
	auto RootAt=[&](float Frame)
	{
		return M.Clip->ExtractRootTrackTransform(FAnimExtractContext(double(Frame)/FPS,false),nullptr).GetTranslation();
	};
	auto* Movement=P->GetCharacterMovement();
	FVector Root=M.bExtractStep?RootAt(From):FVector::ZeroVector;
	for (float A=From; A<Limit;)
	{
		const float B=FMath::Min(Limit,A+.5f);
		const FTransform Before=P->GetMesh()->GetComponentTransform();
		if (M.bExtractStep)
		{
			const FVector NextRoot=RootAt(B);
			const FVector Delta=Before.TransformVectorNoScale(NextRoot-Root);
			Root=NextRoot;
			if (Movement->IsMovingOnGround() && !Delta.IsNearlyZero())
			{
				FHitResult Block;
				Movement->SafeMoveUpdatedComponent(FVector(Delta.X,Delta.Y,0),P->GetActorQuat(),true,Block);
			}
		}
		else if (E && A<End)
		{
			auto Phase=[Pierce](float F)
			{
				if (!Pierce) return FMath::Clamp((F-14.f)/6.f,0.f,1.f);
				return FMath::SmoothStep(4.f,8.f,F);
			};
			const float Step=Kit().Advance*(Phase(B)-Phase(A));
			if (Step>0) P->AddActorWorldOffset(P->GetActorForwardVector()*Step,true);
		}
		if (CurrentCast) ReleaseSlash(A,B,From,To,Before,P->GetMesh()->GetComponentTransform());
		if (B>First && A<Last)
		{
			const float Start=FMath::Max(A,First),Stop=FMath::Min(B,Last);
			FTransform X,Y;
			X.Blend(Before,P->GetMesh()->GetComponentTransform(),(Start-A)/(B-A));
			Y.Blend(Before,P->GetMesh()->GetComponentTransform(),(Stop-A)/(B-A));
			const auto Old=P->BladePose(Start*30.f/FPS,X,M.bExtractStep);
			const auto Now=P->BladePose(Stop*30.f/FPS,Y,M.bExtractStep);
			P->WeaponEffects->SampleSwing(Style,Index,Start/FPS,Stop/FPS,Center,Old,Now,Base,Tip,Combo==3 || !Combo);
			for (int I=0;I<=16 && !(E && ThrustHit);++I)
			{
				const auto V=FMath::Lerp(Base,Tip,I/16.);
				GetWorld()->SweepMultiByObjectType(Results,Old.TransformPosition(V),Now.TransformPosition(V),FQuat::Identity,
					FCollisionObjectQueryParams(ECC_Pawn),FCollisionShape::MakeSphere(FMath::Max(1.f,M.Radius)),Q);
				for (auto& H:Results)
				{
					auto* T=H.GetActor();
					if (P->HitActors.Contains(T) || !Apply(T,Style,M.Coefficient,&H)) continue;
					P->HitActors.Add(T);
					if (E) {ThrustHit=true; if (Boss()) Victim=T; break;}
				}
			}
		}
		A=B;
	}
	if (To>=Last) P->WeaponEffects->EndSwing();
	if (Pierce && Victim.IsValid())
	{
		auto* T=Victim.Get();
		if (FVector::Dist2D(T->GetActorLocation(),P->GetActorLocation())>PullRange) {Victim.Reset();return;}
		constexpr int32 PullFrames[]={12,15,18};
		while (PullIndex<UE_ARRAY_COUNT(PullFrames) && To+.0001f>=PullFrames[PullIndex])
		{
			auto Piece=Pull;
			const float Third=Pull.BaseDamage/3;
			Piece.BaseDamage=++PullIndex==3?Pull.BaseDamage-2*Third:Third;
			if (!Apply(T,Piece,PullScale,nullptr)) {Victim.Reset();break;}
		}
	}
}

void UBladeClan::Update()
{
	const double Now=GetWorld()->GetTimeSeconds();
	if (Guard() && Now>=Deadline) {ReleaseR();return;}
	if (Waiting || Action=="R_ReadyLoop")
	{
		if (WaitLimit>0 && Now-WaitStart>=WaitLimit) Cancel();
		return;
	}
	if (Action=="R_GuardLoop") return;
	auto* P=Hero();
	const auto& Move=Kit().Moves.FindChecked(Action);
	const float FPS=SourceFPS(Move);
	const float End=Move.Clip->GetPlayLength()*FPS;
	const bool Stepping=Combo || Action=="R_Draw";
	if (BlendFrom)
	{
		auto* Mesh=P->GetMesh();
		const float Rate=FMath::Max(.1f,Move.Rate*(DashBlend?Kit().AttackSpeed:1.f));
		BlendTime+=GetWorld()->GetDeltaSeconds()*Rate;
		const float Duration=DashBlend?FMath::Min(BlendFrom->GetPlayLength(),Move.First/FPS):FMath::Min(.15f,BranchBlend);
		if (auto* Seq=Cast<UAnimSequencerInstance>(Mesh->GetAnimInstance()); Seq && BlendTime<Duration)
		{
			const float Weight=FMath::SmoothStep(0.f,Duration,BlendTime);
			Seq->UpdateAnimTrack(BlendFrom,0,DashBlend?BlendTime:SourceTime,1-Weight,false);
			Seq->UpdateAnimTrack(Move.Clip,1,BlendTime,Weight,false);
			if (DashBlend)
			{
				// The root advances even during the wind-up. Consume each interval once.
				Sample(Previous,BlendTime*FPS,Move);
				Previous=BlendTime*FPS;
			}
			return;
		}
		BlendFrom=nullptr;
		Mesh->PlayAnimation(Move.Clip,false);
		Mesh->SetPosition(FMath::Min(BlendTime,Move.Clip->GetPlayLength()),false);
		Mesh->SetPlayRate(Rate);
	}
	// For stepping attacks the capsule and the displayed skeleton must consume
	// the same interval. The normal mesh tick would otherwise lead by one frame.
	if (Stepping)
	{
		const float Rate=FMath::Max(.1f,Move.Rate*(Combo?Kit().AttackSpeed:1.f));
		if (auto* Node=P->GetMesh()->GetSingleNodeInstance())
		{
			Node->SetPlaying(false);
			Node->SetPlayRate(Rate);
			Node->SetPosition(Previous/FPS+GetWorld()->GetDeltaSeconds()*Rate,false);
		}
	}
	const float Frame=P->GetMesh()->GetPosition()*FPS;
	if (Move.Last>0 && Frame>Previous) Sample(Previous,Frame,Move);
	Previous=Frame;
	if (Stepping && P->CombatFeedback->IsStopped())
	{
		// Publish the contact pose before the paused animation tick.
		P->GetMesh()->RefreshBoneTransforms();
		return;
	}
	if (Combo && Combo<MaxCombo() && Frame+.001f>=FMath::Min(End,FMath::Max(float(Move.Last),Move.ChainFrame)) && (Held || Now<=QueuedUntil))
	{
		QueuedUntil=-1;
		Play(Numbered(TEXT("Attack"),++Combo));
		return;
	}
	if (Frame+.001f<End) return;
	if (Combo)
	{
		Held=false;
		QueuedUntil=-1;
		const auto Return=Numbered(TEXT("Return"),Combo);
		Combo=0;
		Play(Return);
	}
	else if (Action=="R_GuardIn") Play("R_GuardLoop");
	else if (Action=="R_Ready")
	{
		WaitStart=Now;
		if (Buffered) Counter(); else Play("R_ReadyLoop");
	}
	else if (Count && Count<4)
	{
		Waiting=true;
		WaitStart=Now;
		P->GetMesh()->SetPlayRate(0);
	}
	else Cancel();
}

FString UBladeClan::Status() const
{
	if (Guard()) return FString::Printf(TEXT("가드  %.1fs     누적 %.1f / %.1f"),FMath::Max(0.,Deadline-GetWorld()->GetTimeSeconds()),Damage,Threshold);
	if (Count || Action=="R_Ready" || Action=="R_ReadyLoop")
		return FString::Printf(TEXT("반격  %s    남은 %d타"),Waiting || !Count?TEXT("좌클릭"):TEXT("진행 중"),4-Count);
	if (Action=="R_Instant") return TEXT("즉발 베기");
	if (Action=="R_Draw") return TEXT("발도");
	if (Action=="E_Pierce" || Action=="E_Thrust") return TEXT("찌르기");
	return Boss()?TEXT("검계 우두머리"):Active()?TEXT("검계 살수"):TEXT("기본 인격");
}
