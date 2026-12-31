#include "WeaponEffectsComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

UWeaponEffectsComponent::UWeaponEffectsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/Combat/Materials/M_CombatInk"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Ribbon(TEXT("/Game/Combat/NS_CombatEdge"));
	Ink = Material.Object;
	EdgeSystem = Ribbon.Object;
}

void UWeaponEffectsComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) return;
	Canvas = NewObject<UProceduralMeshComponent>(GetOwner());
	Canvas->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Canvas->SetGenerateOverlapEvents(false);
	Canvas->SetCanEverAffectNavigation(false);
	Canvas->SetCastShadow(false);
	Canvas->SetMaterial(0, Ink);
	Canvas->SetTranslucentSortPriority(2);
	Canvas->RegisterComponent();
	// Keep the history in world space even when the actor turns or dashes.
	History.Reserve(48);
	Bursts.Reserve(8);
	if (EdgeSystem)
	{
		Edge = NewObject<UNiagaraComponent>(GetOwner());
		Edge->SetAutoActivate(false);
		Edge->SetAsset(EdgeSystem);
		Edge->SetAutoDestroy(false);
		Edge->RegisterComponent();
	}
}

void UWeaponEffectsComponent::EndSwing()
{
	if (ActiveSwing == INDEX_NONE) return;
	ActiveSwing = INDEX_NONE;
	if (Edge) Edge->Deactivate();
}

void UWeaponEffectsComponent::SampleSwing(const FStrikeStyle& Style, int32 Index, float Previous, float Position,
	float Center, const FTransform& OldPose, const FTransform& Pose, FVector Base, FVector Tip, bool bHeavy)
{
	if (!Canvas || !bEnableTrail || !Style.bTrail || Position <= Previous) return;
	const float Start = FMath::Max(Previous, Center - Style.Lead);
	const float End = FMath::Min(Position, Center + Style.Follow);
	if (Start >= End)
	{
		if (Index == ActiveSwing) EndSwing();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bNew = ActiveSwing != Index;
	if (bNew)
	{
		EndSwing();
		ActiveSwing = Index;
		++StripId;
	}
	const float Delta = Position - Previous;
	// Subdivide fast arcs by rotation, so the tip follows a curve instead of a chord.
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(OldPose.GetRotation().AngularDistance(Pose.GetRotation()) / .21),1,8);
	for (int32 I = bNew ? 0 : 1; I <= Steps; ++I)
	{
		const float T = float(I) / Steps;
		FTransform Sample;
		Sample.Blend(OldPose,Pose,(FMath::Lerp(Start,End,T)-Previous)/Delta);
		const FVector A = Sample.TransformPosition(Base);
		const FVector B = Sample.TransformPosition(Tip);
		if (!bNew && !History.IsEmpty() && FVector::DistSquared(B, History.Last().Tip) < .04) continue;
		const double Stamp = Now - (1.-T) * GetWorld()->GetDeltaSeconds();
		History.Add(FSlice{A,B,Stamp,StripId,bHeavy});
	}
	if (History.IsEmpty()) return;
	LastSample = Now;
	if (Edge && bEnableNiagaraEdge)
	{
		Edge->SetWorldLocation(History.Last().Tip);
		if (bNew)
		{
			Edge->SetVariableLinearColor(TEXT("User.Color"),bRage ? FLinearColor(.85f,.008f,.02f) : EdgeColor);
			Edge->SetCustomTimeDilation(.15f / FMath::Max(.01f,TrailLife));
			Edge->Activate(true);
		}
	}
	SetComponentTickEnabled(true);
}

void UWeaponEffectsComponent::Impact(const FStrikeStyle& Style, FVector Point, FVector Direction, bool bHeavy)
{
	if (!Canvas || !bEnableImpact) return;
	if (!Direction.Normalize()) Direction = GetOwner()->GetActorForwardVector();
	if (Bursts.Num() >= 8) Bursts.RemoveAt(0,1,EAllowShrinking::No);
	const auto Visual = Style.ImpactVisualOverride==EWeaponContact::None ? Style.Contact : Style.ImpactVisualOverride;
	Bursts.Add(FBurst{Point,Direction,GetWorld()->GetTimeSeconds(),Visual,
		Style.Scale * ImpactScale * (bHeavy ? HeavyScale : 1.f),++Seed});
	SetComponentTickEnabled(true);
}

void UWeaponEffectsComponent::Triangle(FVector A, FVector B, FVector C, FLinearColor CA, FLinearColor CB, FLinearColor CC)
{
	Vertices.Add(A-Origin); Vertices.Add(B-Origin); Vertices.Add(C-Origin);
	Colors.Add(CA); Colors.Add(CB); Colors.Add(CC);
}

void UWeaponEffectsComponent::Diamond(FVector Center, FVector Axis, FVector Across, FLinearColor Color, float Bias)
{
	const FVector Mid = Center + Axis * Bias;
	FLinearColor Tail = Color;
	Tail.A *= .12f;
	Triangle(Center-Axis, Mid+Across, Mid-Across, Tail, Color, Color);
	Triangle(Center+Axis, Mid-Across, Mid+Across, Tail, Color, Color);
}

void UWeaponEffectsComponent::DrawTrail(double Now)
{
	for (int32 I = 1; I < History.Num(); ++I)
	{
		const FSlice& A = History[I-1];
		const FSlice& B = History[I];
		if (A.Strip != B.Strip) continue;
		auto Section = [&](const FSlice& S, FVector* Points, FLinearColor* Tints)
		{
			const float Life = FMath::Clamp(1.f - float(Now-S.Stamp)/TrailLife,0.f,1.f);
			const float W = (S.Heavy ? HeavyWidth : Width) * FMath::Sqrt(Life);
			const float Alpha = Life * (S.Heavy ? HeavyBrightness : 1.f);
			const float Bands[] = {1.f,.28f,.095f,.04f,0.f};
			const float Opacity[] = {0.f,.34f,.76f,1.f,.16f};
			for (int32 J=0; J<5; ++J)
			{
				Points[J] = FMath::Lerp(S.Tip,S.Root,W * Bands[J]);
				Tints[J] = bRage ? (J>=3 ? FLinearColor(.85f,.008f,.02f) : FLinearColor(.09f,0,.005f)) : (J>=3 ? EdgeColor : TrailColor);
				Tints[J].A = FMath::Min(1.f,Tints[J].A * Opacity[J] * Alpha);
			}
		};
		FVector P[5],Q[5];
		FLinearColor C[5],D[5];
		Section(A,P,C); Section(B,Q,D);
		for (int32 J=0; J<4; ++J)
		{
			Triangle(P[J],Q[J],Q[J+1],C[J],D[J],D[J+1]);
			Triangle(P[J],Q[J+1],P[J+1],C[J],D[J+1],C[J+1]);
		}
	}
}

void UWeaponEffectsComponent::DrawBurst(const FBurst& Burst, double Now, FVector Eye)
{
	const float Age = Now - Burst.Stamp;
	const float T = FMath::Clamp(Age / ImpactLife,0.f,1.f);
	const float Fade = 1.f - T*T;
	// Project toward the eye along the contact ray so a close-up silhouette cannot hide the burst.
	// Compensate its size and keep the center locked to the actual hit in screen space.
	const float Bias = FMath::Min(CameraBias, 180.f / FMath::Max(1.f, float(FVector::Dist(Eye,Burst.Point))));
	const float S = Burst.Scale * (1.f-Bias);
	const FVector P = FMath::Lerp(Burst.Point,Eye,Bias);
	const FVector N = (Eye - P).GetSafeNormal();
	const FVector R = FVector::CrossProduct(N,FVector::UpVector).GetSafeNormal();
	const FVector U = FVector::CrossProduct(R,N);
	const bool bBlunt = Burst.Type == EWeaponContact::Blunt;
	const bool bPierce = Burst.Type == EWeaponContact::Pierce;
	FVector D = Burst.Direction;
	FVector Projected = FVector::VectorPlaneProject(D,N);
	if (Projected.SizeSquared() < .04) Projected = R;
	Projected.Normalize();
	if (!bPierce && FMath::Abs(Projected.Z) < .32)
		Projected = (Projected + U*.55).GetSafeNormal();
	const FVector Across = FVector::CrossProduct(N,Projected);
	const float Pulse = FMath::Max(0.f, 1.f - Age / FlashLife);
	if (Pulse > 0)
	{
		FLinearColor White = Flash;
		White.A *= FMath::Sqrt(Pulse);
		const FVector Axis = bPierce ? (D+Projected*.32f).GetSafeNormal() : Projected;
		const FVector Streak = Axis * (S * (bBlunt ? 21.f : SlashLength*.5f) * (1.2f - Pulse*.25f));
		const FVector Stroke = Across * (S*3.3f*Pulse);
		if (!bBlunt)
		{
			FLinearColor Under = Dark;
			Under.A *= Pulse;
			Diamond(P-Stroke*.5f,Streak*1.1,Stroke*1.42f,Under);
		}
		Diamond(P,Streak,Stroke,White);
		Diamond(P,Across * (S*16.f*Pulse),Projected * (S*1.6f*Pulse),White);
		if (!bBlunt)
			Diamond(P+Across*4,Axis*(S*31.f),Across*(.85f*S*Pulse),White,.25f);
	}
	if (bBlunt)
	{
		const float Radius = S * (5.f + WaveRadius * (1.f - FMath::Square(1.f-T)));
		FLinearColor Tint = Flash;
		Tint.A *= .68f * FMath::Square(1.f-T);
		for (int32 I=0; I<32; ++I)
		{
			auto Ring = [&](int32 J) { const float A = J * PI / 16.f; return R*FMath::Cos(A)+U*FMath::Sin(A); };
			const FVector A = Ring(I), B = Ring(I+1);
			const float Inner = Radius - S*2.6f*(1.f-T);
			Triangle(P+A*Radius,P+B*Radius,P+A*Inner,Tint,Tint,Tint);
			Triangle(P+B*Radius,P+B*Inner,P+A*Inner,Tint,Tint,Tint);
		}
	}
	FRandomStream Random(Burst.Seed);
	for (int32 I=0; I<FragmentCount; ++I)
	{
		const float Angle = Random.FRandRange(-PI,PI);
		const FVector Radial = R*FMath::Cos(Angle)+U*FMath::Sin(Angle);
		const float Spread = Random.FRandRange(.4f,1.25f);
		const FVector Travel = bBlunt ? Radial : (D + Radial * Spread * (bPierce ? .44f : 1.25f)).GetSafeNormal();
		const float Length = Random.FRandRange(.32f,1.f)*FragmentReach*S;
		const FVector Center = P + Travel * (Length * (.18f + T*(1.55f - .65f*T))) - U * (T*T*S*15.f);
		const FVector Side = FVector::CrossProduct(N,Travel).GetSafeNormal();
		const bool bSmall = I % 3 == 0;
		FLinearColor Tint = bBlunt ? (bSmall ? Flash : Spark) : (bSmall ? Dark : Blood);
		Tint.A *= Fade;
		const float Half = S * Random.FRandRange(5.f,15.f) * (bSmall ? .34f : 1.f);
		const float Thickness = S * Random.FRandRange(1.f,2.8f);
		Diamond(Center, Travel*(Half*Fade), Side*Thickness, Tint,.62f);
		if (bBlunt && bSmall)
		{
			FLinearColor Smoke = Dust;
			Smoke.A *= Fade;
			const FVector Cloud = P + Radial*(Length*.57f*T);
			const float Size = S*(4.f+10.f*T);
			Diamond(Cloud,Radial*Size,FVector::CrossProduct(N,Radial)*Size,Smoke);
		}
	}
}

void UWeaponEffectsComponent::TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Delta,Type,Function);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bEnableTrail || Now-LastSample > Delta*1.5f) EndSwing();
	History.RemoveAll([&](const FSlice& V) { return !bEnableTrail || Now-V.Stamp >= TrailLife; });
	Bursts.RemoveAll([&](const FBurst& V) { return !bEnableImpact || Now-V.Stamp >= FMath::Max(ImpactLife,FlashLife); });
	if (Effects.IsEmpty() && History.IsEmpty() && Bursts.IsEmpty() && !bDrinking && !bHealing && !bRage)
	{
		EndSwing();
		Canvas->SetVisibility(false);
		SetComponentTickEnabled(false);
		return;
	}
	Origin = GetOwner()->GetActorLocation();
	Canvas->SetWorldLocation(Origin);
	Vertices.Reset();
	Colors.Reset();
	DrawTrail(Now);
	const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
	if (!Effects.IsEmpty()) DrawKeywords(Now,Camera ? Camera->GetCameraLocation() : Origin+FVector(100,0,0));
	if (Camera && (bDrinking || bHealing || bRage)) DrawSkills(Now,Camera->GetCameraLocation());
	if (Camera)
		for (const FBurst& V : Bursts) DrawBurst(V,Now,Camera->GetCameraLocation());

	// Grow the reusable triangle buffer in blocks. Collapse unused triangles at the origin.
	const bool bGrow = Vertices.Num() > Indices.Num();
	if (bGrow)
	{
		const int32 Capacity = FMath::DivideAndRoundUp(Vertices.Num(),384)*384;
		for (int32 I=Indices.Num(); I<Capacity; ++I) Indices.Add(I);
	}
	Canvas->SetVisibility(!Vertices.IsEmpty());
	if (Vertices.IsEmpty()) return;
	Vertices.AddZeroed(Indices.Num()-Vertices.Num());
	Colors.AddZeroed(Indices.Num()-Colors.Num());
	if (bGrow) Canvas->CreateMeshSection_LinearColor(0,Vertices,Indices,{}, {},Colors,{},false,false);
	else Canvas->UpdateMeshSection_LinearColor(0,Vertices,{}, {},Colors,{},false);
}

void UWeaponEffectsComponent::SetSkillVisuals(bool Drink, bool Heal, bool Rage)
{
	if (!Canvas || !Ink) return;
	if (Rage && !bRage) RageStart = GetWorld()->GetTimeSeconds();
	if (Rage!=bRage && Edge && ActiveSwing!=INDEX_NONE)
		Edge->SetVariableLinearColor(TEXT("User.Color"),Rage ? FLinearColor(.85f,.008f,.02f) : EdgeColor);
	bDrinking=Drink;
	bHealing=Heal;
	bRage=Rage;
	if (Drink || Heal || Rage) SetComponentTickEnabled(true);
}

void UWeaponEffectsComponent::DrawSkills(double Now,FVector Eye)
{
	const auto* Character = Cast<ACharacter>(GetOwner());
	if (!Character) return;
	const FVector Up = FVector::UpVector;
	const FVector Side = FVector::CrossProduct(Up,Eye-Origin).GetSafeNormal();
	const FVector Feet = Origin-Up*(Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-6);
	auto Radial = [](double Angle) { return FVector(FMath::Cos(Angle),FMath::Sin(Angle),0); };
	if (bDrinking)
	{
		const FVector Cup = Character->GetMesh()->GetSocketLocation(TEXT("weapon_l"))+Up*7;
		for (int32 I=0; I<14; ++I)
		{
			const double P=FMath::Frac(Now*1.3+I/14.);
			const double X=(I%2 ? 2. : -2.)+FMath::Sin(P*7+Now*4)*1.5;
			Diamond(Cup+Up*(P*23)+Side*X,Up*4,Side*(.8+P),FLinearColor(.93f,.89f,.84f,(1-P)*.32));
		}
	}
	if (bHealing)
	{
		for (int32 I=0; I<23; ++I)
		{
			const double P=FMath::Frac(Now*1.2+I*.618);
			const FVector C=Feet+Radial(I*2.4+Now)*(38+I%4*4)+Up*(14+P*155);
			const FLinearColor Mint(.32f,1,.49f,.85*FMath::Sin(P*PI));
			Diamond(C,Up*6,Side*1.7,Mint);
			if (I%3==0) Diamond(C,Side*4,Up*1.4,Mint);
		}
	}
	if (!bRage) return;
	const double Age=Now-RageStart;
	for (int32 I=0; I<28; ++I)
	{
		const double P=FMath::Frac(Age*(1.1+I%4*.16)+I*.618);
		const FVector D=Radial(I*2.4+Age*1.4);
		const FVector C=Feet+D*(46-P*13+I%5*3)+Up*(P*(118+I%4*20));
		Diamond(C,(Up-D*.21)*(12+I%6*2),Side*(2+I%4),
			FLinearColor(I%3 ? .26f : .009f,0,.006f,.56*FMath::Sin(P*PI)),.2f);
	}
	if (Age>=.4) return;
	const double Fade=FMath::Square(1-Age/.4);
	const double Radius=40+210*(1-Fade);
	const FLinearColor Red(.74f,0,.012f,Fade), InnerTint(.01f,0,0,Fade*.7);
	for (int32 I=0; I<64; ++I)
	{
		const FVector A=Radial(I*PI/32), B=Radial((I+1)*PI/32);
		const double Inner=Radius-24*Fade;
		Triangle(Feet+A*Radius,Feet+B*Radius,Feet+A*Inner,Red,Red,InnerTint);
		Triangle(Feet+B*Radius,Feet+B*Inner,Feet+A*Inner,Red,InnerTint,InnerTint);
	}
}
