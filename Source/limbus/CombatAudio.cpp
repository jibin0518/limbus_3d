#include "CombatAudio.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

void UCombatMix::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	auto Budget = [this](int32 Count,float Duck)
	{
		auto* Asset=NewObject<USoundConcurrency>(this);
		auto& Settings=Asset->Concurrency;
		Settings.MaxCount=Count;
		Settings.ResolutionRule=EMaxConcurrentResolutionRule::StopFarthestThenPreventNew;
		Levels.Add(Asset).Scale=Duck;
		return Asset;
	};
	Burns=Budget(4,.75f);
	Tremors=Budget(2,.65f);
	Criticals=Budget(5,.8f);
	for (USoundConcurrency* Group : {Burns.Get(),Tremors.Get(),Criticals.Get()})
		Group->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopOldest;
	Steps=Budget(5,.77f);
	Swings=Budget(5,.79f);
	Hits=Budget(4,.71f);
	Breaks=Budget(3,.53f);
	Deaths=Budget(4,.5f);
	Deaths->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::PreventNew;
	auto Range = [this](float Radius,float Falloff)
	{
		auto* Asset=NewObject<USoundAttenuation>(this);
		auto& A=Asset->Attenuation;
		A.bAttenuate=true;
		A.bSpatialize=true;
		A.AttenuationShape=EAttenuationShape::Sphere;
		A.AttenuationShapeExtents=FVector(Radius,0,0);
		A.FalloffDistance=Falloff;
		A.StereoSpread=0;
		return Asset;
	};
	Close=Range(350,850);
	Far=Range(500,1900);
}

float UCombatMix::BurstGain(USoundConcurrency* Group)
{
	auto* Level=Levels.Find(Group);
	if (!Level) return 1;
	const double Now=GetWorld()->GetTimeSeconds();
	if (Now-Level->Start>.08)
	{
		Level->Start=Now;
		Level->Count=0;
	}
	const int32 Rank=FMath::Min(Level->Count++,Group->Concurrency.MaxCount-1);
	return FMath::Pow(Level->Scale,float(Rank));
}

USoundBase* UCombatAudio::DefaultWave(const TCHAR* RelativePath)
{
	const FString Path=FString(TEXT("/Game/Audio/SFX/"))+RelativePath;
	ConstructorHelpers::FObjectFinderOptional<USoundWave> Asset(*Path);
	return Asset.Get();
}

UCombatAudio::UCombatAudio()
{
	Burn.Wave=DefaultWave(TEXT("Keywords/SFX_Burn"));
	Burn.Volume=.55f;
	Burn.FadeOutSeconds=.15f;
	TremorBurst.Wave=DefaultWave(TEXT("Keywords/SFX_Tremor_Burst"));
	TremorBurst.Volume=.85f;
	TremorBurst.MaxVoices=2;
	PoiseCritical.Wave=DefaultWave(TEXT("Keywords/SFX_Poise_Critical"));
	PoiseCritical.Volume=.75f;
	PoiseCritical.MaxVoices=5;
	Death.Wave=DefaultWave(TEXT("Common/Dead"));
	for (int32 I=1;I<=6;++I)
	{
		if (I<=4) Walk.Waves.Add(DefaultWave(*FString::Printf(TEXT("Movement/Marble/Marble_Walk_%02d"),I)));
		Run.Waves.Add(DefaultWave(*FString::Printf(TEXT("Movement/Marble/Marble_Run_%02d"),I)));
	}
	// First grounded frames sampled from foot_l / foot_r in the six 30 Hz clips.
	Walk.ContactPhases=FVector2D(2./30,17./30);
	Run.ContactPhases=FVector2D(1./18,10./18);
}

void UCombatAudio::ConfigurePlayer()
{
	bLocal=true;
	// v38/v39: right and left contact are half a cycle apart for all three gaits.
	Walk.ContactPhases=Run.ContactPhases=FVector2D(0,.5);
	Dash.Wave=DefaultWave(TEXT("Movement/Dash/Dash_01"));
	Dash.Volume=.8f;
	Walk.Volume=.25f;
	Run.Volume=.35f;
	Attacks.SetNum(3);
	for (int32 I=0;I<3;++I)
	{
		Attacks[I].Wave=DefaultWave(*FString::Printf(TEXT("Player/Attack/Attack_%02d"),I+1));
		Attacks[I].Volume=I==2 ? 1.1f : 1.f;
	}
	PeakSeconds={.12f,.08f,.20f};
}

void UCombatAudio::ConfigureEnemy(bool bIron)
{
	Walk.Volume=.15f;
	Run.Volume=.2f;
	Attacks.SetNum(1);
	Attacks[0].Wave=DefaultWave(bIron ? TEXT("Enemy/Iron/Iron_Swing") : TEXT("Enemy/Bat/Bat_Swing"));
	Attacks[0].Volume=.7f;
	Impact.Wave=DefaultWave(bIron ? TEXT("Enemy/Iron/Iron_Hit") : TEXT("Enemy/Bat/Bat_Hit"));
	// Start both before the earliest possible collision (center minus 0.13 s).
	PeakSeconds={.15f};
}

UCombatMix* UCombatAudio::Mix() const
{
	return GetWorld()->GetSubsystem<UCombatMix>();
}

float UCombatAudio::Gain(float Volume) const
{
	if (bLocal) return MasterVolume*Volume;
	const APawn* Player=UGameplayStatics::GetPlayerPawn(this,0);
	const auto* Main=Player ? Player->FindComponentByClass<UCombatAudio>() : nullptr;
	return Volume*MasterVolume*(Main ? Main->MasterVolume : 1.f);
}

void UCombatAudio::Emit(USoundBase* Sound,float Volume,USoundConcurrency* Limit)
{
	if (!Sound || !Mix() || Gain(Volume)<=0) return;
	const float Level=Gain(Volume)*Mix()->BurstGain(Limit);
	if (bLocal) UGameplayStatics::PlaySound2D(this,Sound,Level,1,0,Limit,nullptr,false);
	else UGameplayStatics::PlaySoundAtLocation(this,Sound,GetOwner()->GetActorLocation(),Level,1,0,Mix()->Far,Limit);
	UE_LOG(LogTemp,VeryVerbose,TEXT("SFX %s %s %.2f"),*GetOwner()->GetName(),*Sound->GetName(),Level);
}

const UCombatAudio& UCombatAudio::KeywordSettings() const
{
	const APawn* Player=UGameplayStatics::GetPlayerPawn(this,0);
	const auto* Main=Player ? Player->FindComponentByClass<UCombatAudio>() : nullptr;
	return Main ? *Main : *this;
}

void UCombatAudio::EmitKeyword(const FKeywordSound& Sound,USoundConcurrency* Group,bool bSustained)
{
	const float Level=Gain(Sound.Volume);
	if (!Sound.Wave || !Group || Level<=0 || !GetOwner()) return;
	Group->Concurrency.MaxCount=FMath::Max(1,Sound.MaxVoices);
	Group->Concurrency.VoiceStealReleaseTime=Sound.FadeOutSeconds;
	const float Volume=Level*Mix()->BurstGain(Group);
	if (bSustained)
	{
		BurnFade=Sound.FadeOutSeconds;
		BurnVoice=UGameplayStatics::SpawnSoundAttached(Sound.Wave,GetOwner()->GetRootComponent(),
			NAME_None,FVector::ZeroVector,EAttachLocation::KeepRelativeOffset,true,
			Volume,Sound.Pitch,0,Mix()->Far,Group,true);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(this,Sound.Wave,GetOwner()->GetActorLocation(),
			Volume,Sound.Pitch,0,Mix()->Far,Group);
	}
	UE_LOG(LogTemp,VeryVerbose,TEXT("KeywordAudio %s %s volume=%.2f pitch=%.2f max=%d active=%d"),
		*GetOwner()->GetName(),*Sound.Wave->GetName(),Volume,Sound.Pitch,Sound.MaxVoices,
		!bSustained || (BurnVoice.IsValid() && BurnVoice->IsPlaying()));
}

void UCombatAudio::StartBurn()
{
	if (bBurnActive || !Mix()) return;
	EndBurn(true); // stop a previous fade before a fresh application
	bBurnActive=true;
	EmitKeyword(KeywordSettings().Burn,Mix()->Burns,true);
}

void UCombatAudio::EndBurn(bool bImmediate)
{
	if (!bBurnActive && !bImmediate) return;
	bBurnActive=false;
	if (BurnVoice.IsValid())
	{
		if (!bImmediate && BurnFade>0) BurnVoice->FadeOut(BurnFade,0);
		else BurnVoice->Stop();
		UE_LOG(LogTemp,VeryVerbose,TEXT("KeywordAudio EndBurn fade=%.2f"),bImmediate ? 0.f : BurnFade);
	}
	if (bImmediate) BurnVoice.Reset();
}

void UCombatAudio::PlayTremorBurst()
{
	if (Mix()) EmitKeyword(KeywordSettings().TremorBurst,Mix()->Tremors);
}

void UCombatAudio::PlayPoiseCritical()
{
	if (Mix()) EmitKeyword(KeywordSettings().PoiseCritical,Mix()->Criticals);
}

void UCombatAudio::BeginSwing()
{
	StopSteps();
	PlayedMask=0;
}

void UCombatAudio::Swing(int32 Index,int32 Window,float Time,float Center,float Rate)
{
	if (!Attacks.IsValidIndex(Index) || Window<0 || Window>=32 || (PlayedMask & (1u<<Window))) return;
	// Align the transient in real seconds with the contact frame, without pitching the wave.
	const float Lead=PeakSeconds.IsValidIndex(Index) ? PeakSeconds[Index] : .1f;
	if (Time<KINDA_SMALL_NUMBER || Time<Center-Lead*Rate) return;
	PlayedMask |= 1u<<Window;
	Emit(Attacks[Index].Wave,Attacks[Index].Volume,bLocal ? nullptr : Mix()->Swings.Get());
	UE_LOG(LogTemp,VeryVerbose,TEXT("SFXSYNC %s window%d %.3f center%.3f rate%.3f"),*GetOwner()->GetName(),Window,Time,Center,Rate);
}

void UCombatAudio::LandHit()
{
	Emit(Impact.Wave,Impact.Volume,Mix()->Hits);
}

void UCombatAudio::Break(USoundBase* Sound,float Volume)
{
	Emit(Sound,Volume,Mix()->Breaks);
}

void UCombatAudio::Dashed()
{
	StopSteps();
	Emit(Dash.Wave,Dash.Volume);
}

void UCombatAudio::Died()
{
	EndBurn(true);
	StopSteps();
	FinishCoffee();
	if (Rush.IsValid()) Rush->FadeOut(.05f,0);
	Rush.Reset();
	// Detached playback survives hiding, destroying or respawning the pawn.
	Emit(Death.Wave,Death.Volume,bLocal ? nullptr : Mix()->Deaths.Get());
}

void UCombatAudio::Skill(USoundBase* Sound,float Volume,bool bCoffee)
{
	if (bCoffee) StopSteps();
	if (!Sound || Gain(Volume)<=0) return;
	auto& Voice=bCoffee ? Coffee : Rush;
	Voice=UGameplayStatics::SpawnSound2D(this,Sound,Gain(Volume));
	UE_LOG(LogTemp,VeryVerbose,TEXT("SFXSKILL %s active=%d"),*Sound->GetName(),Voice.IsValid() && Voice->IsPlaying());
}

void UCombatAudio::FinishCoffee()
{
	if (Coffee.IsValid())
	{
		Coffee->FadeOut(.05f,0);
		UE_LOG(LogTemp,VeryVerbose,TEXT("SFXCOFFEE fade 0.05"));
	}
	Coffee.Reset();
}

void UCombatAudio::StopSteps()
{
	LastClip.Reset();
	if (StepVoice.IsValid()) StepVoice->FadeOut(.025f,0);
	StepVoice.Reset();
}

void UCombatAudio::UpdateSteps(UAnimSequence* Clip,float Time,bool bRun)
{
	const auto* Pawn=Cast<ACharacter>(GetOwner());
	if (!Pawn || !Clip || Clip->GetPlayLength()<=0 || !Pawn->GetCharacterMovement()->IsMovingOnGround())
	{
		StopSteps();
		return;
	}
	const FVector P=Pawn->GetActorLocation();
	const float Phase=Time/Clip->GetPlayLength();
	const bool Moved=LastClip.Get()==Clip && FVector::DistSquared2D(P,LastLocation)>.01 && Pawn->GetVelocity().SizeSquared2D()>25;
	const float From=LastPhase;
	LastLocation=P;
	LastClip=Clip;
	LastPhase=Phase;
	if (!Moved || Phase==From) return;
	const auto& Bank=bRun ? Run : Walk;
	auto Passed=[From,Phase](double Mark)
	{
		return Phase<From ? Mark>From || Mark<=Phase : Mark>From && Mark<=Phase;
	};
	if (!Passed(Bank.ContactPhases.X) && !Passed(Bank.ContactPhases.Y)) return;
	// Reservoir sample from valid alternatives, excluding the preceding asset.
	int32 Count=0;
	USoundBase* Choice=nullptr;
	for (const auto& Wave : Bank.Waves)
		if (Wave && Wave!=LastStep.Get() && FMath::RandHelper(++Count)==0) Choice=Wave;
	if (!Choice && Bank.Waves.Num()==1) Choice=Bank.Waves[0];
	const float Level=Gain(Bank.Volume);
	if (!Choice || Level<=0) return;
	LastStep=Choice;
	StepVoice=bLocal ? UGameplayStatics::SpawnSound2D(this,Choice,Level,1,0,Mix()->Steps)
		: UGameplayStatics::SpawnSoundAtLocation(this,Choice,P,FRotator::ZeroRotator,Level,1,0,Mix()->Close,Mix()->Steps);
	UE_LOG(LogTemp,VeryVerbose,TEXT("SFXSTEP %s %s phase%.3f speed%.1f active%d"),*Pawn->GetName(),*Choice->GetName(),Phase,Pawn->GetVelocity().Size2D(),StepVoice.IsValid() && StepVoice->IsPlaying());
}

void UCombatAudio::EndPlay(const EEndPlayReason::Type Reason)
{
	EndBurn(true);
	StopSteps();
	FinishCoffee();
	if (Rush.IsValid()) Rush->Stop();
	Super::EndPlay(Reason);
}
