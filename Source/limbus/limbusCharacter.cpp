// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "limbusCharacter.h"
#include "PlayerSkills.h"
#include "CombatAudio.h"
#include "Animation/AnimSequence.h"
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
	Skills = CreateDefaultSubobject<UPlayerSkills>(TEXT("PlayerSkills"));
	CombatAudio = CreateDefaultSubobject<UCombatAudio>(TEXT("CombatAudio"));
	CombatAudio->ConfigurePlayer();
	CoffeeCup = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CoffeeCup"));
	CoffeeCup->SetupAttachment(GetMesh());
	CoffeeCup->SetRelativeTransform(FTransform::Identity);
	CoffeeCup->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoffeeCup->SetGenerateOverlapEvents(false);
	CoffeeCup->SetSimulatePhysics(false);
	CoffeeCup->SetVisibility(false);
	CoffeeCup->SetCanEverAffectNavigation(false);
	CombatFeedback = CreateDefaultSubobject<UCombatFeedbackComponent>(TEXT("CombatFeedback"));
	WeaponEffects = CreateDefaultSubobject<UWeaponEffectsComponent>(TEXT("WeaponEffects"));
	StrikeStyles = {{EWeaponContact::Slash,7.f}, {EWeaponContact::Slash,7.f}, {EWeaponContact::Slash,24.f}};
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
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/Player/Grip/SK_Stickman_Grip"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAsset(TEXT("/Game/Player/A_Idle_Longsword"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAsset(TEXT("/Game/Player/A_Walk_Longsword"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAsset(TEXT("/Game/Player/A_Run_Longsword"));
	PlayerMesh = Model.Object;
	Idle = IdleAsset.Object;
	Walk = WalkAsset.Object;
	Run = RunAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DashAsset(TEXT("/Game/Player/A_Dash_SinglePush"));
	Dash = DashAsset.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> First(TEXT("/Game/Player/JumpCombo/A_Longsword_Strike01_Slant"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Second(TEXT("/Game/Player/JumpCombo/A_Longsword_Strike02_Slant"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Third(TEXT("/Game/Player/JumpCombo/A_Longsword_Strike03_Slant"));
	Strikes = {First.Object, Second.Object, Third.Object};
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Blade(TEXT("/Game/Player/SM_ChainBlade"));
	Sword = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sword"));
	Sword->SetupAttachment(GetMesh(), TEXT("weapon_r"));
	Sword->SetStaticMesh(Blade.Object);
	// The preview blade uses meters, while the character uses centimeters.
	Sword->SetRelativeScale3D(FVector(100.f));
	Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AlimbusCharacter::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanJump = false;
	GetCharacterMovement()->JumpZVelocity = 0.f;
	if (!ensure(PlayerMesh && Idle && Walk && Run)) return;

	// Override the template Blueprint's mannequin and animation class together.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetAnimInstanceClass(nullptr);
	GetMesh()->SetSkeletalMesh(PlayerMesh);
	Health = MaxHealth;
	CoffeeCup->SetLeaderPoseComponent(GetMesh());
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

float AlimbusCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* Attacker, AActor* Source)
{
	if (Health <= 0 || Damage <= 0) return 0;
	const float Received = Super::TakeDamage(Damage, Event, Attacker, Source);
	if (Received > 0.f)
	{
		Skills->Interrupt();
		CombatAudio->StopSteps();
	}
	Health = FMath::Max(0.f, Health - Received);
	UE_LOG(LogTemp, Verbose, TEXT("Player HP %.0f"), Health);
	if (Health <= 0)
	{
		CombatAudio->Died();
		Skills->ResetSkills();
		WeaponEffects->EndSwing();
		StrikeIndex = INDEX_NONE;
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
	if (!CurrentClip || Skills->Casting() || CombatFeedback->IsStopped()) return;
	if (Health <= 0)
	{
		RespawnDelay -= DeltaSeconds;
		if (RespawnDelay <= 0 && TeleportTo(StartPose.GetLocation(), StartPose.Rotator()))
		{
			Health = MaxHealth;
			Skills->ResetSkills();
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		return;
	}

	if (StrikeIndex != INDEX_NONE)
	{
		// Chain_Timing.csv uses zero-based frames at 30 fps.
		const float Rate = AttackSpeed * Skills->AttackFactor();
		if (!FMath::IsNearlyEqual(GetMesh()->GetPlayRate(), Rate))
			GetMesh()->SetPlayRate(Rate);
		constexpr float HitFrames[] = {18, 11, 41};
		constexpr float ChainFrames[] = {25, 22};
		const float Position = GetMesh()->GetPosition();
		TraceBlade(Position, HitFrames[StrikeIndex] / 30.f);
		if (CombatFeedback->IsStopped()) return;
		if (QueuedHits > 0 && StrikeIndex < 2 && Position >= ChainFrames[StrikeIndex] / 30.f)
		{
			--QueuedHits;
			StartStrike(StrikeIndex + 1);
			return;
		}
		if (Position < CurrentClip->GetPlayLength() - KINDA_SMALL_NUMBER) return;
		StrikeIndex = INDEX_NONE;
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
			GetCharacterMovement()->Velocity = Input * RunSpeed * Skills->MoveFactor();
		}
	}
	if (Input.IsNearlyZero()) bRunning = false;
	GetCharacterMovement()->MaxWalkSpeed = (bRunning ? RunSpeed : WalkSpeed) * Skills->MoveFactor();
	const float Speed = GetVelocity().Size2D();
	if (Skills->PlayingIntro() && Speed < 5.f && GetMesh()->GetPosition() < CurrentClip->GetPlayLength() - KINDA_SMALL_NUMBER) return;
	UAnimSequence* Next = Speed < 5.f ? Idle.Get() : (bRunning ? Run.Get() : Walk.Get());
	if (Next != CurrentClip)
	{
		CurrentClip = Next;
		GetMesh()->PlayAnimation(CurrentClip, true);
	}
	const float LocomotionRate = Next == Idle ? 1.f : Skills->MoveFactor();
	if (!FMath::IsNearlyEqual(GetMesh()->GetPlayRate(), LocomotionRate)) GetMesh()->SetPlayRate(LocomotionRate);
	if (Next==Walk || Next==Run) CombatAudio->UpdateSteps(Next,GetMesh()->GetPosition(),Next==Run);
	else CombatAudio->StopSteps();
}

void AlimbusCharacter::UseE() { Skills->Use(0); }
void AlimbusCharacter::UseR() { Skills->Use(1); }

bool AlimbusCharacter::IsMoveInputIgnored() const
{
	return (Skills && Skills->Casting()) || Super::IsMoveInputIgnored();
}

void AlimbusCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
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
	if (Health <= 0 || Skills->Casting() || StrikeIndex != INDEX_NONE || CombatFeedback->IsStopped()) return;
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
	if (!CurrentClip || !Dash || CurrentClip == Dash || Health <= 0 ||
		(CombatFeedback->IsStopped() && StrikeIndex == INDEX_NONE) ||
		!Movement->IsMovingOnGround() || Dash->GetPlayLength() <= 0.f) return;

	// Keep steering input available for the transition, but lock the dash heading.
	TSharedPtr<FRootMotionSource_ConstantForce> Motion = MakeShared<FRootMotionSource_ConstantForce>();
	Motion->InstanceName = TEXT("ForwardDash");
	Motion->AccumulateMode = ERootMotionAccumulateMode::Override;
	const float DashSpeed = RunSpeed * DashSpeedMultiplier;
	if (DashSpeed <= 0.f || DashDistance <= 0.f) return;
	Skills->Interrupt();
	// Only cancel once the dash has passed all eligibility checks.
	if (StrikeIndex != INDEX_NONE)
	{
		CombatFeedback->ReleaseStop();
		WeaponEffects->EndSwing();
		StrikeIndex = INDEX_NONE;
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
	bRunning = false;
	CurrentClip = Dash;
	CombatAudio->Dashed();
	GetMesh()->PlayAnimation(CurrentClip, false);
	GetMesh()->SetPlayRate(Dash->GetPlayLength() / Motion->Duration);
}

void AlimbusCharacter::Attack()
{
	if (!CurrentClip || Skills->Casting() || CurrentClip == Dash || Health <= 0 || !GetCharacterMovement()->IsMovingOnGround()) return;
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
	StrikeIndex = Index;
	CombatAudio->BeginSwing();
	bStrikeConnected = false;
	HitActors.Reset();
	PreviousBlade = Sword->GetComponentTransform();
	PreviousPosition = 0.f;
	CurrentClip = Strikes[Index];
	GetMesh()->PlayAnimation(CurrentClip, false);
	GetMesh()->SetPlayRate(AttackSpeed * Skills->AttackFactor());
}


void AlimbusCharacter::TraceBlade(float Position, float HitTime)
{
	CombatAudio->Swing(StrikeIndex,0,Position,HitTime,GetMesh()->GetPlayRate());
	const FTransform Blade = Sword->GetComponentTransform();
	const ECombatImpact Impacts[] = {FirstImpact, SecondImpact, FinisherImpact};
	const ECombatImpact Kind = Impacts[StrikeIndex];
	const FStrikeStyle& Style = StrikeStyles[StrikeIndex];
	WeaponEffects->SampleSwing(Style, StrikeIndex, PreviousPosition, Position, HitTime,
		PreviousBlade, Blade, FVector(0,-.13,0), FVector(0,-1.02,0), Kind != ECombatImpact::Normal);
	// Clip the swept interval to the swing, excluding wind-up and recovery.
	const float Start = FMath::Max(PreviousPosition, HitTime - 0.14f);
	const float End = FMath::Min(Position, HitTime + 0.14f);
	if (End > Start)
	{
		const float Duration = Position - PreviousPosition;
		const float From = (Start - PreviousPosition) / Duration;
		const float To = (End - PreviousPosition) / Duration;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(BladeSweep), false, this);
		const FCollisionObjectQueryParams Objects(ECC_Pawn);
		TArray<FHitResult> Contacts;
		// The blade extends down local -Y from the guard to the tip.
		for (int32 Sample = 0; Sample <= 16; ++Sample)
		{
			const FVector Point(0, -FMath::Lerp(0.13, 1.02, Sample / 16.0), 0);
			const FVector A = PreviousBlade.TransformPosition(Point);
			const FVector B = Blade.TransformPosition(Point);
			GetWorld()->SweepMultiByObjectType(Contacts, FMath::Lerp(A, B, From), FMath::Lerp(A, B, To),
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
				const float Applied = UGameplayStatics::ApplyPointDamage(Target, (StrikeIndex == 2 ? 30.f : 20.f) * Skills->DamageFactor(),
					Direction, Contact, GetController(), this, nullptr);
				if (Applied > 0.f)
				{
					WeaponEffects->Impact(Style, Contact.ImpactPoint, Direction, Kind != ECombatImpact::Normal);
					CombatFeedback->ConfirmHit(Target, Kind, Direction, Style.PushCm, !bStrikeConnected);
					bStrikeConnected = true;
				}
			}
		}
	}
	PreviousBlade = Blade;
	PreviousPosition = Position;
}
