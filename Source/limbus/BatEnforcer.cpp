#include "BatEnforcer.h"
#include "CombatAudio.h"
#include "limbusCharacter.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ABatEnforcer::ABatEnforcer()
{
	CombatFeedback = CreateDefaultSubobject<UCombatFeedbackComponent>(TEXT("CombatFeedback"));
	WeaponEffects = CreateDefaultSubobject<UWeaponEffectsComponent>(TEXT("WeaponEffects"));
	StrikeStyles = {{EWeaponContact::Blunt,7.f}, {EWeaponContact::Blunt,8.f},
		{EWeaponContact::Pierce,7.f,false}, {EWeaponContact::Blunt,24.f}};
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCapsuleComponent()->InitCapsuleSize(36.f, 92.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/Enemies/Enforcer/SK_Enforcer_LH"));
	GetMesh()->SetSkeletalMesh(Model.Object);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,-92), FRotator(0,-90,0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Bat = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bat"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Weapon(TEXT("/Game/Enemies/Enforcer/SM_RibbedBat"));
	Bat->SetStaticMesh(Weapon.Object);
	Bat->SetupAttachment(GetMesh(), TEXT("weapon_l"));
	Bat->SetRelativeRotation(FRotator(0,-90,0));
	Bat->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Stagger = CreateDefaultSubobject<UEnemyStagger>(TEXT("Stagger"));
	CombatAudio = CreateDefaultSubobject<UCombatAudio>(TEXT("CombatAudio"));
	CombatAudio->ConfigureEnemy(false);
	// Lowest upper-body pose measured at 0.15 s in the 0.8 s bat reaction.
	Stagger->HoldFraction = .1875f;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Enemies/Enforcer/A_Bat_LH_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(TEXT("/Game/Enemies/Enforcer/A_Bat_LH_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Run(TEXT("/Game/Enemies/Enforcer/A_Bat_LH_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Sweep(TEXT("/Game/Enemies/Enforcer/A_Bat_LH_12"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Slam(TEXT("/Game/Enemies/Enforcer/A_Bat_LH_34"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Hit(TEXT("/Game/Enemies/Enforcer/A_Bat_LH_Hit"));
	Clips = {Idle.Object, Walk.Object, Run.Object, Sweep.Object, Slam.Object, Hit.Object};
}

AIronEnforcer::AIronEnforcer()
{
	Stagger->HoldFraction = 10.f/23.f;
	CombatAudio->ConfigureEnemy(true);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/Enemies/Iron/SK_Iron_RH_Combined"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Weapon(TEXT("/Game/Enemies/Iron/SM_IronBaton"));
	GetMesh()->SetSkeletalMesh(Model.Object);
	Bat->SetStaticMesh(Weapon.Object);
	Bat->SetupAttachment(GetMesh(), TEXT("weapon_r"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Enemies/Iron/A_Iron_RH_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(TEXT("/Game/Enemies/Iron/A_Iron_RH_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Run(TEXT("/Game/Enemies/Iron/A_Iron_RH_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Attack(TEXT("/Game/Enemies/Iron/A_Iron_RH_Attack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Hit(TEXT("/Game/Enemies/Iron/A_Iron_RH_Hit"));
	Clips = {Idle.Object, Walk.Object, Run.Object, Attack.Object, nullptr, Hit.Object};
	AttackRange = 122.f;
	FirstContactTime = .69f;
	bSingleStrike = true;
	StrikeStyles = {{EWeaponContact::Blunt,7.f}};
}

void ABatEnforcer::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorTransform();
	Play(EAction::Idle, true);
	Health = MaxHealth;
	Stagger->ResetLife(GetMesh());
}

void ABatEnforcer::Play(EAction Next, bool bRestart)
{
	if (!bRestart && Next == Action) return;
	WeaponEffects->EndSwing();
	Action = Next;
	if (Action==EAction::Sweep || Action==EAction::Slam) CombatAudio->BeginSwing();
	else if (Action!=EAction::Walk && Action!=EAction::Run) CombatAudio->StopSteps();
	const bool bLoop = Action == EAction::Idle || Action == EAction::Walk || Action == EAction::Run;
	if (Action != EAction::Walk && Action != EAction::Run)
	{
		ConsumeMovementInputVector();
		GetCharacterMovement()->StopMovementImmediately();
	}
	GetMesh()->PlayAnimation(Clips[static_cast<int32>(Action)], bLoop);
	PreviousTime = 0;
	PreviousBat = Bat->GetComponentTransform();
	bContact[0] = bContact[1] = false;
}

float ABatEnforcer::TakeDamage(float Damage, const FDamageEvent& Event, AController* Attacker, AActor* Source)
{
	if (Health <= 0 || Damage <= 0) return 0;
	const bool bAlreadyStaggered = IsStaggered();
	const float Multiplier = bAlreadyStaggered ? Stagger->DamageMultiplier : 1.f;
	const float Received = Super::TakeDamage(Damage, Event, Attacker, Source) * Multiplier;
	if (Received <= 0) return 0;

	const float PreviousHealth = Health;
	Health = FMath::Max(0.f, Health - Received);
	Stagger->RecordDamage(Received,bAlreadyStaggered);
	if (Health<=0)
	{
		CombatAudio->Died();
		Stagger->Release(GetMesh());
		Play(EAction::Hit,true);
		Wait = 4.f;
	}
	else
	{
		if (!bAlreadyStaggered)
		{
			Stagger->Release(GetMesh());
			Play(EAction::Hit,true);
			Wait = .95f;
		}
		AActor* InstigatorActor = Attacker && Attacker->GetPawn() ? Attacker->GetPawn() : Source;
		if (Stagger->Crossed(PreviousHealth,Health,MaxHealth,InstigatorActor))
		{
			// Play(Hit) discarded the swing and stopped movement. Invalidate both contact windows.
			bContact[0] = bContact[1] = true;
			Wait = 0.f;
			Stagger->UpdatePose(GetMesh(),Clips[static_cast<int32>(EAction::Hit)]->GetPlayLength());
		}
	}
	UE_LOG(LogTemp, Verbose, TEXT("%s HP %.0f"), *GetName(), Health);
	return Received;
}

void ABatEnforcer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Health>0 && Action==EAction::Hit)
		Stagger->UpdatePose(GetMesh(),Clips[static_cast<int32>(EAction::Hit)]->GetPlayLength());
	if (CombatFeedback->IsStopped()) return;
	Wait -= DeltaSeconds;
	const float Time = GetMesh()->GetPosition();
	if (Health <= 0)
	{
		if (Wait <= 0)
		{
			const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
			if (Pawn && FVector::DistSquared(Pawn->GetActorLocation(), Home.GetLocation()) < FMath::Square(100.f)) return;
			if (!TeleportTo(Home.GetLocation(), Home.Rotator())) return;
			Health = MaxHealth;
			Stagger->ResetLife(GetMesh());
			SetActorHiddenInGame(false);
			SetActorEnableCollision(true);
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Play(EAction::Idle);
			Wait = 1.f;
		}
		else if (Wait < 3.3f && !IsHidden())
		{
			GetCharacterMovement()->DisableMovement();
			SetActorEnableCollision(false);
			SetActorHiddenInGame(true);
		}
		return;
	}
	if (IsStaggered()) return;
	if (Action==EAction::Walk || Action==EAction::Run)
		CombatAudio->UpdateSteps(Clips[static_cast<int32>(Action)],Time,Action==EAction::Run);
	auto* Player = Cast<AlimbusCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Player || Player->GetHealth() <= 0)
	{
		Play(EAction::Idle);
		return;
	}
	if (Action == EAction::Sweep || Action == EAction::Slam || Action == EAction::Hit)
	{
		if (Action != EAction::Hit) CheckBat(Player, Time);
		if (CombatFeedback->IsStopped()) return;
		if (Time < Clips[static_cast<int32>(Action)]->GetPlayLength() - KINDA_SMALL_NUMBER) return;
		if (Action != EAction::Hit) Wait = .85f;
		Play(EAction::Idle);
	}
	if (Wait > 0) return;
	const FVector Offset = Player->GetActorLocation() - GetActorLocation();
	const float Range = Offset.Size2D();
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(BatSight), false, this);
	Sight.AddIgnoredActor(Player);
	if (Range > 1400 || GetWorld()->LineTraceTestByChannel(GetActorLocation(), Player->GetActorLocation(), ECC_Visibility, Sight))
	{
		Play(EAction::Idle);
		return;
	}
	const FVector Direction = Offset.GetSafeNormal2D();
	SetActorRotation(Direction.Rotation());
	if (Range <= AttackRange)
	{
		Play(bSlamNext ? EAction::Slam : EAction::Sweep);
		bSlamNext = !bSingleStrike && !bSlamNext;
		return;
	}
	const bool bRun = Range > 320.f;
	Play(bRun ? EAction::Run : EAction::Walk);
	GetCharacterMovement()->MaxWalkSpeed = bRun ? 395.f : 132.f;
	AddMovementInput(Direction, 1.f, true);
}

void ABatEnforcer::CheckBat(AlimbusCharacter* Player, float Time)
{
	if (IsStaggered() || Health<=0 || (Action!=EAction::Sweep && Action!=EAction::Slam) || Time <= PreviousTime) return;
	const FTransform Now = Bat->GetComponentTransform();
	const auto* Capsule = Player->GetCapsuleComponent();
	const FVector Center = Capsule->GetComponentLocation();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Half = FVector::UpVector * (Capsule->GetScaledCapsuleHalfHeight() - Radius);
	// Both weapons extend along local +X, with their origin inside the grip.
	const FBox Bounds = Bat->GetStaticMesh()->GetBoundingBox();
	const float WeaponRadius = Bounds.GetExtent().Y;
	const float Centers[] = {FirstContactTime, (Action == EAction::Sweep ? 43.f : 46.f) / 30.f};
	for (int32 Hit = 0; Hit < (bSingleStrike ? 1 : 2); ++Hit)
	{
		const int32 Index = (Action == EAction::Slam ? 2 : 0) + Hit;
		CombatAudio->Swing(0,Hit,Time,Centers[Hit],GetMesh()->GetPlayRate());
		const FStrikeStyle& Style = StrikeStyles[Index];
		const bool bSlam = Action == EAction::Slam && Hit == 1;
		const ECombatImpact Kind = bSlam ? SlamImpact : RegularImpact;
		WeaponEffects->SampleSwing(Style, Index, PreviousTime, Time, Centers[Hit], PreviousBat, Now,
			FVector(12,0,0), FVector(Bounds.Max.X,0,0), Kind != ECombatImpact::Normal);
		const float Start = FMath::Max(PreviousTime, Centers[Hit] - .13f);
		const float End = FMath::Min(Time, Centers[Hit] + .13f);
		if (bContact[Hit] || Start >= End) continue;
		for (int32 Step = 0; Step <= 8; ++Step)
		{
			const FVector Local(FMath::Lerp(12.f, float(Bounds.Max.X) - 1.f, Step / 8.f), 0, 0);
			const FVector A = PreviousBat.TransformPosition(Local);
			const FVector B = Now.TransformPosition(Local);
			FVector OnBat, OnPlayer;
			FMath::SegmentDistToSegmentSafe(FMath::Lerp(A,B,(Start-PreviousTime)/(Time-PreviousTime)),
				FMath::Lerp(A,B,(End-PreviousTime)/(Time-PreviousTime)), Center-Half, Center+Half, OnBat, OnPlayer);
			if (FVector::DistSquared(OnBat, OnPlayer) > FMath::Square(Radius + WeaponRadius)) continue;
			FCollisionQueryParams Sight(SCENE_QUERY_STAT(BatContact), false, this);
			Sight.AddIgnoredActor(Player);
			if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), Center, ECC_Visibility, Sight)) break;
			bContact[Hit] = true;
			UE_LOG(LogTemp, Verbose, TEXT("%s contact %d at %.2f"), *GetName(), Hit, Time);
			if (UGameplayStatics::ApplyDamage(Player, bSlam ? 20.f : 10.f, nullptr, this, nullptr) > 0.f)
			{
				CombatAudio->LandHit();
				const FVector Direction = (B-A).GetSafeNormal();
				const FVector Point = OnPlayer + (OnBat-OnPlayer).GetSafeNormal() * Radius;
				WeaponEffects->Impact(Style, Point, Direction, Kind != ECombatImpact::Normal);
				CombatFeedback->ConfirmHit(Player, Kind, Direction, Style.PushCm);
			}
			break;
		}
	}
	PreviousTime = Time;
	PreviousBat = Now;
}

