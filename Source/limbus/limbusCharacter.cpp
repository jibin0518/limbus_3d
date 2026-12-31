// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "limbusCharacter.h"
#include "PlayerSkills.h"
#include "EnemyStagger.h"
#include "CombatAudio.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "StrikeAnimInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "BatEnforcer.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "limbus.h"

AlimbusCharacter::AlimbusCharacter()
{
	Stagger=CreateDefaultSubobject<UEnemyStagger>(TEXT("Stagger"));
	Keywords = CreateDefaultSubobject<UCombatKeywords>(TEXT("Keywords"));
	Clan = CreateDefaultSubobject<UBladeClan>(TEXT("BladeClan"));
	Skills = CreateDefaultSubobject<UPlayerSkills>(TEXT("PlayerSkills"));
	CombatAudio = CreateDefaultSubobject<UCombatAudio>(TEXT("CombatAudio"));
	CombatAudio->ConfigurePlayer();
	CombatFeedback = CreateDefaultSubobject<UCombatFeedbackComponent>(TEXT("CombatFeedback"));
	WeaponEffects = CreateDefaultSubobject<UWeaponEffectsComponent>(TEXT("WeaponEffects"));
	StrikeStyles = {{20.f,EWeaponContact::Slash,7.f}, {20.f,EWeaponContact::Slash,7.f}, {30.f,EWeaponContact::Slash,24.f}};
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanJump = false;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/GripPack/Player/SK_Stickman_Slant_Grip11"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAsset(TEXT("/Game/GripPack/Player/A_Idle_Longsword_Slant"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAsset(TEXT("/Game/GripPack/Player/v39/A_Walk_Longsword_Slant_v39"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAsset(TEXT("/Game/GripPack/Player/v39/A_Run_Longsword_Slant_v39"));
	PlayerMesh = Model.Object;
	Idle = IdleAsset.Object;
	Walk = WalkAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> JogAsset(TEXT("/Game/GripPack/Player/v39/A_Jog_Longsword_Slant_v39"));
	Jog = JogAsset.Object;
	Run = RunAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DashAsset(TEXT("/Game/GripPack/Player/A_Dash_SinglePush_Slant"));
	Dash = DashAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> First(TEXT("/Game/GripPack/Player/A_Longsword_Strike01_Slant"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Second(TEXT("/Game/GripPack/Player/A_Longsword_Strike02_Slant"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Third(TEXT("/Game/GripPack/Player/A_Longsword_Strike03_Slant"));
	Strikes = {First.Object, Second.Object, Third.Object};
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Blade(TEXT("/Game/GripPack/Player/SM_Longsword"));
	Sword = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sword"));
	Sword->SetupAttachment(GetMesh(), TEXT("weapon_r"));
	Sword->SetStaticMesh(Blade.Object);
	// The supplied blade is in cm and its local +X points down weapon_r -Y.
	Sword->SetRelativeRotation(FRotator(0,-90,0));
	Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AlimbusCharacter::BeginPlay()
{
	Super::BeginPlay();
	Keywords->BindVitals([this]{return Health;},[this]{return MaxHealth;},[this]{EnterStagger();});
	Keywords->SetWeapon(Sword,FVector(13,0,0),FVector(104.7,0,0));
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanJump = false;
	GetCharacterMovement()->JumpZVelocity = 0.f;
	if (!ensure(PlayerMesh && Idle && Walk && Jog && Run)) return;

	// Override the template Blueprint's mannequin and animation class together.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetAnimInstanceClass(nullptr);
	GetMesh()->SetSkeletalMesh(PlayerMesh);
	Health = MaxHealth;
	if (IsDefaultIdentity())
	{
		Stagger->bEnabled=false;
		Stagger->Thresholds.Reset();
	}
	GetMesh()->SetRelativeLocationAndRotation(
		FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0, -90, 0));
	CurrentClip = Idle;
	GetMesh()->PlayAnimation(CurrentClip, true);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	if (HasAuthority() && GetWorld()->GetMapName().EndsWith(TEXT("Lvl_ThirdPerson")))
	{
		TArray<AActor*> Existing;
		UGameplayStatics::GetAllActorsOfClass(this, ABatEnforcer::StaticClass(), Existing);
		auto SpawnEnemy = [this, &Existing](UClass* EnemyClass, float Angle)
		{
			for (AActor* Enemy : Existing)
				if (Enemy->GetClass() == EnemyClass) return;
			const FVector Direction = GetActorForwardVector().RotateAngleAxis(Angle, FVector::UpVector);
			const FVector Ahead = GetActorLocation() + Direction * 550.f;
			FHitResult Floor;
			if (GetWorld()->LineTraceSingleByChannel(Floor, Ahead, Ahead - FVector::UpVector * 300.f, ECC_Visibility))
				GetWorld()->SpawnActor<ABatEnforcer>(EnemyClass, Floor.ImpactPoint + FVector::UpVector * 94.f, (-Direction).Rotation());
		};
		SpawnEnemy(ABatEnforcer::StaticClass(), 0.f);
		SpawnEnemy(AIronEnforcer::StaticClass(), 45.f);
	}
	StartPose = GetActorTransform();
}

bool AlimbusCharacter::IsDefaultIdentity() const
{
	return TrainingPlayer() && (!Clan || !Clan->Active());
}

bool AlimbusCharacter::TrainingPlayer() const
{
	// Only the existing default Blueprint gets the training controls and damage reduction.
	static const FName DefaultPath(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
	return GetClass()->GetOutermost()->GetFName()==DefaultPath;
}

bool AlimbusCharacter::Stunned() const { return Stagger && Stagger->Active(); }

void AlimbusCharacter::EnterStagger()
{
	if (Health<=0 || bInReaction) return;
	if (Clan->Busy()) Clan->Cancel();
	Skills->Interrupt();
	WeaponEffects->EndSwing();
	CombatAudio->StopSteps();
	StrikeIndex=INDEX_NONE;
	Clan->Unhold();
	QueuedHits=0;
	HitActors.Reset();
	bRunning=false;
	if (CurrentClip==Dash) LastDashEnd=GetWorld()->GetTimeSeconds();
	auto* MoveComp=GetCharacterMovement();
	MoveComp->RemoveRootMotionSource(TEXT("ForwardDash"));
	MoveComp->bOrientRotationToMovement=true;
	MoveComp->StopMovementImmediately();
	ConsumeMovementInputVector();
	bInReaction=true;
	RestRotation=GetMesh()->GetRelativeRotation();
	CurrentClip=Stagger->Reaction ? Stagger->Reaction.Get() : Idle.Get();
	GetMesh()->PlayAnimation(CurrentClip,false);
	GetMesh()->SetPlayRate(1);
	if (!Stagger->Reaction) GetMesh()->SetRelativeRotation(RestRotation+FRotator(0,0,-16));
}

void AlimbusCharacter::FinishStagger()
{
	if (!bInReaction) return;
	bInReaction=false;
	Stagger->Release(GetMesh());
	GetMesh()->SetRelativeRotation(RestRotation);
	CurrentClip=Idle;
	GetMesh()->PlayAnimation(Idle,true);
	GetMesh()->SetPlayRate(1);
}

float AlimbusCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* Attacker, AActor* Source)
{
	if (Health <= 0 || Damage <= 0) return 0;
	const float Accepted = Super::TakeDamage(Damage, Event, Attacker, Source);
	const float Before=Health;
	const float Received = CombatDamage::Resolve(Event,Accepted,Defense,Stunned()?Stagger->DamageMultiplier:1.f,Source,this,Keywords->Incoming*(1+Keywords->Vulnerability())*(Clan->Guard()?1-FMath::Clamp(Clan->Reduction,0.f,1.f):1.f));
	if (Received > 0.f)
	{
		FCombatNumber::Add(DamageNumbers,GetWorld()->GetTimeSeconds(),Received,Stunned(),CombatDamage::Contact(Event));
		Skills->Interrupt();
		CombatAudio->StopSteps();
	}
	Health = FMath::Max(0.f, Health - Received);
	if (Health<=0 && Clan->Active()) Clan->Cancel();
	else if (Before>Health && Clan->Busy()) Clan->Received(Before-Health);
	UE_LOG(LogTemp, Verbose, TEXT("Player HP %.0f"), Health);
	if (Health <= 0)
	{
		FinishStagger();
		Stagger->Release(GetMesh());
		Keywords->ResetAll();
		CombatAudio->Died();
		Skills->ResetSkills();
		WeaponEffects->EndSwing();
		StrikeIndex = INDEX_NONE;
		Clan->Unhold();
		QueuedHits = 0;
		bRunning = false;
		GetCharacterMovement()->RemoveRootMotionSource(TEXT("ForwardDash"));
		GetCharacterMovement()->bOrientRotationToMovement = true;
		GetCharacterMovement()->DisableMovement();
		CurrentClip = Idle;
		GetMesh()->PlayAnimation(Idle, true);
		GetMesh()->SetPlayRate(1.f);
		RespawnDelay = 2.f;
	}
	else if (Stagger->Crossed(Before,Health,MaxHealth,Source)) EnterStagger();
	return Received;
}

void AlimbusCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	CombatFeedback->ApplyCamera(OutResult);
}

void AlimbusCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Skills->Update();
	if (Clan->Busy())
	{
		if (!CombatFeedback->IsStopped() || Clan->Guard()) Clan->Update();
		return;
	}
	if (Stunned())
	{
		if (CurrentClip) Stagger->UpdatePose(GetMesh(),CurrentClip->GetPlayLength());
		return;
	}
	FinishStagger();
	if (!CurrentClip || Skills->Casting() || CombatFeedback->IsStopped()) return;
	if (Health <= 0)
	{
		RespawnDelay -= DeltaSeconds;
		if (RespawnDelay <= 0 && TeleportTo(StartPose.GetLocation(), StartPose.Rotator()))
		{
			Health = MaxHealth;
			Stagger->ResetLife(GetMesh());
			Skills->ResetSkills();
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		return;
	}

	if (StrikeIndex != INDEX_NONE)
	{
		// Grip v11: Strike02 and Strike03 start in the preceding clip's frame-30 pose.
		const float Rate = AttackSpeed * Skills->AttackFactor();
		if (!FMath::IsNearlyEqual(GetMesh()->GetPlayRate(), Rate))
			GetMesh()->SetPlayRate(Rate);
		constexpr float HitFrames[] = {21, 21, 19};
		constexpr float ChainTime = 30.f / 30.f;
		const float Position = GetMesh()->GetPosition();
		TraceBlade(Position, HitFrames[StrikeIndex] / 30.f);
		if (CombatFeedback->IsStopped()) return;
		if ((QueuedHits > 0 || Clan->Holding()) && StrikeIndex+1 < Strikes.Num() && Position+KINDA_SMALL_NUMBER >= ChainTime)
		{
			if (QueuedHits > 0) --QueuedHits;
			StartStrike(StrikeIndex + 1);
			return;
		}
		if (Position < CurrentClip->GetPlayLength() - KINDA_SMALL_NUMBER) return;
		StrikeIndex = INDEX_NONE;
		QueuedHits = 0;
		Clan->Unhold();
		WeaponEffects->EndSwing();
		GetMesh()->SetPlayRate(1.f);
	}

	const FVector Input = GetLastMovementInputVector().GetSafeNormal2D();
	if (CurrentClip == Dash)
	{
		if (GetMesh()->GetPosition() < Dash->GetPlayLength() - KINDA_SMALL_NUMBER) return;
		LastDashEnd = GetWorld()->GetTimeSeconds();
		GetMesh()->SetPlayRate(1.f);
		GetCharacterMovement()->bOrientRotationToMovement = true;
		bRunning = !Input.IsNearlyZero();
		if (GetCharacterMovement()->IsMovingOnGround())
		{
			GetCharacterMovement()->Velocity = Input * RunSpeed * Skills->MoveFactor()*(1.f-Keywords->Slow());
		}
	}
	if (Input.IsNearlyZero()) bRunning = false;
	GetCharacterMovement()->MaxWalkSpeed = (bRunning ? RunSpeed : WalkSpeed) * Skills->MoveFactor()*(1.f-Keywords->Slow());
	const float Speed = GetVelocity().Size2D();
	if (Skills->PlayingIntro() && Speed < 5.f && GetMesh()->GetPosition() < CurrentClip->GetPlayLength() - KINDA_SMALL_NUMBER) return;
	Clan->Locomotion(Speed);
}

void AlimbusCharacter::UseE() { if (Clan->Active()) Clan->Skill(0); else Skills->Use(0); }
void AlimbusCharacter::UseR() { if (Clan->Active()) Clan->Skill(1); else Skills->Use(1); }

bool AlimbusCharacter::IsMoveInputIgnored() const
{
	return (Clan && Clan->Busy()) || Stunned() || (Skills && Skills->Casting()) || Super::IsMoveInputIgnored();
}

void AlimbusCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		Keywords->BindKeys(PlayerInputComponent);
		PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, Clan.Get(), &UBladeClan::Hold);
		PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, Clan.Get(), &UBladeClan::Unhold);
		PlayerInputComponent->BindKey(EKeys::R, IE_Released, Clan.Get(), &UBladeClan::ReleaseR);
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
		PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, Clan.Get(), &UBladeClan::ToggleCursor);
#endif
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AlimbusCharacter::Attack);
		PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AlimbusCharacter::UseE);
		PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &AlimbusCharacter::UseR);
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &AlimbusCharacter::StartDash);
		PlayerInputComponent->BindKey(EKeys::RightShift, IE_Pressed, this, &AlimbusCharacter::StartDash);
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AlimbusCharacter::StartDash);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AlimbusCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AlimbusCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AlimbusCharacter::Look);
	}
	else
	{
		UE_LOG(Loglimbus, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AlimbusCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AlimbusCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AlimbusCharacter::DoMove(float Right, float Forward)
{
	if (Clan->Busy() || Stunned() || Health <= 0 || Skills->Casting() || StrikeIndex != INDEX_NONE || CombatFeedback->IsStopped()) return;
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AlimbusCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AlimbusCharacter::StartDash()
{
	auto* Movement = GetCharacterMovement();
	if (LastDashEnd >= 0.0 && GetWorld()->GetTimeSeconds() - LastDashEnd < DashCooldown) return;
	if (Stunned() || !CurrentClip || !Dash || CurrentClip == Dash || Health <= 0 ||
		!Clan->CanDash() || (CombatFeedback->IsStopped() && StrikeIndex == INDEX_NONE && !Clan->Busy()) ||
		!Movement->IsMovingOnGround() || Dash->GetPlayLength() <= 0.f) return;

	// Keep steering input available for the transition, but lock the dash heading.
	TSharedPtr<FRootMotionSource_ConstantForce> Motion = MakeShared<FRootMotionSource_ConstantForce>();
	Motion->InstanceName = TEXT("ForwardDash");
	Motion->AccumulateMode = ERootMotionAccumulateMode::Override;
	const float DashSpeed = RunSpeed * DashSpeedMultiplier;
	if (DashSpeed <= 0.f || DashDistance <= 0.f) return;
	Skills->Interrupt();
	if (Clan->Busy()) {CombatFeedback->ReleaseStop(); Clan->Cancel();}
	// Only cancel once the dash has passed all eligibility checks.
	if (StrikeIndex != INDEX_NONE)
	{
		CombatFeedback->ReleaseStop();
		WeaponEffects->EndSwing();
		StrikeIndex = INDEX_NONE;
		Clan->Unhold();
		QueuedHits = 0;
		HitActors.Reset();
		PreviousPosition = 0.f;
	}
	// Attacks suppress movement input, so read the held keys at dash start.
	FVector LocalDirection = FVector::ZeroVector;
	if (const auto* PC = Cast<APlayerController>(GetController()))
	{
		LocalDirection.X = int32(PC->IsInputKeyDown(EKeys::W)) - int32(PC->IsInputKeyDown(EKeys::S));
		LocalDirection.Y = int32(PC->IsInputKeyDown(EKeys::D)) - int32(PC->IsInputKeyDown(EKeys::A));
	}
	if (LocalDirection.IsNearlyZero()) LocalDirection = FVector::ForwardVector;
	const FRotator ViewYaw(0, GetControlRotation().Yaw, 0);
	const FVector DashDirection = ViewYaw.RotateVector(LocalDirection.GetSafeNormal());
	SetActorRotation(DashDirection.Rotation());
	Motion->Duration = DashDistance / DashSpeed;
	Motion->Force = DashDirection * DashSpeed;
	Motion->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Motion->FinishVelocityParams.ClampVelocity = RunSpeed;
	Movement->ApplyRootMotionSource(Motion);
	Movement->bOrientRotationToMovement = false;
	if (Clan->Active()) Clan->SelectDash();
	bRunning = false;
	CurrentClip = Dash;
	CombatAudio->Dashed();
	GetMesh()->PlayAnimation(CurrentClip, false);
	GetMesh()->SetPlayRate(Dash->GetPlayLength() / Motion->Duration);
}

void AlimbusCharacter::Attack()
{
	if (Clan->Mouse) return;
	if (Clan->Active()) {Clan->Left();return;}
	if (Stunned() || !CurrentClip || Skills->Casting() || CurrentClip == Dash || Health <= 0 || !GetCharacterMovement()->IsMovingOnGround()) return;
	if (StrikeIndex != INDEX_NONE)
	{
		QueuedHits = FMath::Min(QueuedHits + 1, 2 - StrikeIndex);
		return;
	}
	if (CombatFeedback->IsStopped()) return;
	if (!ensure(Strikes.Num() == 3 && Strikes[0] && Strikes[1] && Strikes[2])) return;
	ConsumeMovementInputVector();
	bRunning = false;
	GetCharacterMovement()->StopMovementImmediately();
	StartStrike(0);
}

void AlimbusCharacter::StartStrike(int32 Index)
{
	WeaponEffects->EndSwing();
	// Sample on the actual combo transition, even if the input was queued earlier.
	SetActorRotation(FRotator(0, GetControlRotation().Yaw, 0));
	Keywords->BeginStrike();
	if (Stunned() || Health<=0) return;
	StrikeIndex = Index;
	CombatAudio->BeginSwing();
	bStrikeConnected = false;
	HitActors.Reset();
	PreviousPosition = 0.f;
	CurrentClip = Strikes[Index];
	UStrikeAnimInstance::Start(GetMesh(), CurrentClip, AttackSpeed * Skills->AttackFactor(), Index == 0 ? 8.f : 0.f, Idle);
}


// Sample the authored skeleton in local clip time, even across a skipped window.
FTransform AlimbusCharacter::BladePose(float Frame,const FTransform& World,bool bLockStep) const
{
	const auto* A=CurrentClip;
	const auto& Ref=A->GetSkeleton()->GetReferenceSkeleton();
	FTransform Out=FTransform::Identity;
	const FAnimExtractContext Context(double(Frame)/30.,false);
	for (int32 I=Ref.FindBoneIndex(TEXT("weapon_r"));I!=INDEX_NONE;I=Ref.GetParentIndex(I))
	{
		FTransform Local;
		A->GetBoneTransform(Local,FSkeletonPoseBoneIndex(I),Context,false);
		// The step root is locked in the rendered pose and already applied to the capsule.
		if (I==0 && bLockStep)
			Local.SetTranslation(FVector::ZeroVector);
		Out*=Local;
	}
	return Out*World;
}

void AlimbusCharacter::TraceBlade(float Position, float HitTime)
{
	CombatAudio->Swing(StrikeIndex,0,Position,HitTime,GetMesh()->GetPlayRate());
	const ECombatImpact Impacts[] = {FirstImpact, SecondImpact, FinisherImpact};
	const ECombatImpact Kind = Impacts[StrikeIndex];
	FStrikeStyle Style = StrikeStyles[StrikeIndex];
	Style.Contact=Keywords->Type(Style.Contact);
	const float From = PreviousPosition;
	PreviousPosition = Position;
	const float Start = FMath::Max(From, HitTime - .14f);
	const float End = FMath::Min(Position, HitTime + .14f);
	const float BeginTrail = FMath::Max(From, HitTime - FMath::Max(.14f,Style.Lead));
	const float EndTrail = FMath::Min(Position, HitTime + FMath::Max(.14f,Style.Follow));
	if (EndTrail <= BeginTrail) return;

	// Evaluate the mounted longsword along its actual arc, including when the
	// attack speed or a slow game frame skips several source samples.
	const FTransform World = GetMesh()->GetComponentTransform();
	auto At = [&](float Time) { return Sword->GetRelativeTransform() * BladePose(Time*30.f,World,false); };
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BladeSweep), false, this);
	const FCollisionObjectQueryParams Objects(ECC_Pawn);
	TArray<FHitResult> Contacts;
	FTransform Before = At(BeginTrail);
	for (float T=BeginTrail; T<EndTrail;)
	{
		const float Next=FMath::Min(EndTrail,T+1.f/60.f);
		const FTransform After=At(Next);
		WeaponEffects->SampleSwing(Style, StrikeIndex, T, Next, HitTime,
			Before, After, FVector(13,0,0), FVector(104.7,0,0), Kind != ECombatImpact::Normal);
		if (Start<End && T<End && Next>Start)
		{
			const float Lo=(FMath::Max(Start,T)-T)/(Next-T);
			const float Hi=(FMath::Min(End,Next)-T)/(Next-T);
			for (int32 Sample = 0; Sample <= 16; ++Sample)
			{
				const FVector Point(FMath::Lerp(13.,104.7,Sample / 16.0),0,0);
				const FVector A = Before.TransformPosition(Point);
				const FVector B = After.TransformPosition(Point);
				GetWorld()->SweepMultiByObjectType(Contacts, FMath::Lerp(A, B, Lo), FMath::Lerp(A, B, Hi),
					FQuat::Identity, Objects, FCollisionShape::MakeSphere(3.5f), Query);
				for (const FHitResult& Contact : Contacts)
				{
					AActor* Target = Contact.GetActor();
					if (!IsValid(Target) || HitActors.Contains(Target)) continue;
					FCollisionQueryParams Sight(SCENE_QUERY_STAT(BladeVisibility), false, this);
					Sight.AddIgnoredActor(Target);
					if (GetWorld()->LineTraceTestByChannel(GetActorLocation(), Contact.ImpactPoint, ECC_Visibility, Sight)) continue;
					HitActors.Add(Target);
					const FVector Direction = (B - A).GetSafeNormal();
					const float Applied = CombatDamage::Apply(Target,Style,Skills->DamageFactor(),
						GetController(),this,&Contact,Direction);
					if (Applied > 0.f)
					{
						WeaponEffects->Impact(Style, Contact.ImpactPoint, Direction, Kind != ECombatImpact::Normal);
						CombatAudio->LandHit();
						CombatFeedback->ConfirmHit(Target, Kind, Direction, Style.PushCm, !bStrikeConnected);
						bStrikeConnected = true;
					}
				}
			}
		}
		Before=After;
		T=Next;
	}
	if (Position>=HitTime+Style.Follow) WeaponEffects->EndSwing();
}
