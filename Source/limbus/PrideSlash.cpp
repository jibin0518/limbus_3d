#include "PrideSlash.h"
#include "BladeClan.h"
#include "BladeClanSlash.h"
#include "limbusCharacter.h"
#include "CombatAudio.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GenericTeamAgentInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

namespace Arc = BladeClanSlash;
namespace
{
TAutoConsoleVariable<int32> DebugPride(TEXT("limbus.DebugPride"),0,
	TEXT("Log Blade Clan cast, release, impact and travel. 2 includes individual wave samples."));

FVector WorldPoint(Arc::Point P) {return {P.x,P.y,P.z};}

Arc::Params GetWaveParams(const FPrideSlashSettings& S)
{
	Arc::Params P;
	P.startRadiusCm=FMath::Max(1.f,S.StartRadius);
	P.travelCm=FMath::Max(1.f,S.Travel);
	P.speedCmSec=FMath::Max(1.f,S.Speed);
	P.maxStepCm=FMath::Max(5.f,S.StepLimit);
	P.normalToleranceCm=FMath::Max(2.f,S.RimThickness);
	P.halfAngle=FMath::DegreesToRadians(FMath::Clamp(double(S.ArcDegrees),5.,90.)*.5);
	P.echoNear=FMath::Max(0.f,S.EchoOffset1);
	P.echoFar=FMath::Max(0.f,S.EchoOffset2);
	return P;
}

bool ValidEnemy(AlimbusCharacter* Player,AActor* Target)
{
	if (!IsValid(Target) || Target==Player || Target->IsA<AlimbusCharacter>() ||
		Target->IsHidden() || !Target->CanBeDamaged() || !Target->GetActorEnableCollision() ||
		Target->ActorHasTag(TEXT("Ally"))) return false;
	const auto Team=FGenericTeamId::GetTeamIdentifier(Player);
	if (Team!=FGenericTeamId::NoTeam && Team==FGenericTeamId::GetTeamIdentifier(Target)) return false;
	auto* K=Target->FindComponentByClass<UCombatKeywords>();
	return K && (!K->Health || K->Health()>0);
}

FCollisionObjectQueryParams CoverObjects()
{
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	return Types;
}

bool Cover(const FHitResult& H)
{
	const auto* C=H.GetComponent();
	return C && C->GetCollisionObjectType()!=ECC_Pawn &&
		(C->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block || C->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
}

bool Blocked(AlimbusCharacter* Player,FVector From,FVector To,AActor* Ignore=nullptr)
{
	TArray<FHitResult> Hits;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(PrideLOS),false,Player);
	if (Ignore) Q.AddIgnoredActor(Ignore);
	Player->GetWorld()->LineTraceMultiByObjectType(Hits,From,To,CoverObjects(),Q);
	return Hits.ContainsByPredicate([](const FHitResult& H){return Cover(H) && H.ImpactNormal.Z<.68;});
}
}

// Per-strike snapshots outlive the clip. Never read a later combo's position,
// damage, affiliation or HitActors list when resolving an earlier rim.
struct FPrideWave
{
	Arc::Move Move=Arc::Move::RGuard;
	FStrikeStyle Style;
	float Coefficient=1;
	FVector Origin=FVector::ZeroVector,Forward=FVector::ForwardVector,Tangent=FVector::RightVector;
	FVector GroundNormal=FVector::UpVector;
	double GroundDistance=0,NextMote=0,NextSpark=0;
	bool bHeavy=false,bConfirmed=false,bActive=false,bStopped=false;
	TWeakObjectPtr<UStaticMeshComponent> Rings[3];
	TArray<TWeakObjectPtr<UNiagaraComponent>> Particles;

	double Height(const FVector& P) const {return (P|GroundNormal)-GroundDistance;}

	void Stop()
	{
		for (auto& Ring:Rings) if (Ring.IsValid()) Ring->DestroyComponent();
		for (auto& Burst:Particles) if (Burst.IsValid()) Burst->DestroyComponent();
		Particles.Reset();
		bActive=false;
	}

	void Burst(UWorld* World,UNiagaraSystem* System,FVector At,FVector Direction)
	{
		if (!System || World->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
		const auto Facing=FRotationMatrix::MakeFromXZ(Direction,Forward^Tangent).Rotator();
		if (auto* FX=UNiagaraFunctionLibrary::SpawnSystemAtLocation(World,System,At,Facing))
			Particles.Add(FX);
	}

	void Show(AlimbusCharacter* Player,const FPrideSlashSettings& FX,const Arc::Params& Params,const Arc::Visual& View)
	{
		if (Player->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
		const double R=View.radiusCm;
		const double Age=(R-Params.startRadiusCm)/Params.speedCmSec;
		const float Reveal=FMath::Clamp(float(Age)/FMath::Max(.001f,FX.RevealSeconds),0.f,1.f);
		const double Scales[]={View.meshScale,View.echoScale1,View.echoScale2};
		const float Glow[]={1.f,FX.EchoBrightness1,FX.EchoBrightness2};
		for (int32 I=0;FX.Arc && I<3;++I)
		{
			if (Scales[I]<=0 || Glow[I]<=0) continue;
			auto* Mesh=Rings[I].Get();
			if (!Mesh)
			{
				Mesh=NewObject<UStaticMeshComponent>(Player);
				Rings[I]=Mesh;
				Mesh->SetStaticMesh(FX.Arc);
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Mesh->SetGenerateOverlapEvents(false);
				Mesh->SetCanEverAffectNavigation(false);
				Mesh->SetCastShadow(false);
				Mesh->SetWorldLocationAndRotation(Origin,FRotationMatrix::MakeFromXY(Forward,Tangent).ToQuat());
				Mesh->SetTranslucentSortPriority(3-I);
				Mesh->RegisterComponent();
				for (int32 J=0;J<Mesh->GetNumMaterials();++J)
				{
					if (auto* Mat=Mesh->CreateDynamicMaterialInstance(J))
					{
						Mat->SetVectorParameterValue(TEXT("GroundNormal"),FLinearColor(GroundNormal.X,GroundNormal.Y,GroundNormal.Z,1));
						Mat->SetScalarParameterValue(TEXT("GroundDistance"),GroundDistance);
						Mat->SetScalarParameterValue(TEXT("ArcFraction"),Params.halfAngle/(UE_DOUBLE_PI*.25));
					}
				}
			}
			// At a grazing camera angle the FBX's 0.26 cm core is subpixel.
			// Thicken along the plane normal only. Forward and lateral scale stay identical.
			const double Profile=FX.ProfileScale*FMath::Sqrt(Scales[I]);
			Mesh->SetWorldScale3D(FVector(Scales[I],Scales[I],Profile));
			Mesh->SetScalarParameterValueOnMaterials(TEXT("Fade"),FX.Brightness*Glow[I]*View.opacity);
			Mesh->SetScalarParameterValueOnMaterials(TEXT("Reveal"),Reveal);
		}

		// Lay each burst on the current rim. Only the leading edge emits particles.
		if (R>=NextMote && View.opacity>.18)
		{
			const double U=FMath::Fmod(.19+Age*11.7,1.)*Reveal;
			const double Angle=Params.halfAngle*(2.*U-1.);
			const auto Ray=Forward*FMath::Cos(Angle)+Tangent*FMath::Sin(Angle);
			const auto Point=Origin+Ray*R;
			if (Height(Point)>1.) Burst(Player->GetWorld(),FX.Motes,Point,Ray);
			NextMote=R+54.;
		}
		const double Tilt=Tangent|GroundNormal;
		if (R>=NextSpark && FMath::Abs(Tilt)>.01 && View.opacity>.12)
		{
			// Intersect the circular rim with the launch surface, including sloped ground.
			const double Slope=Forward|GroundNormal;
			const double D=Height(Origin)/(R*FMath::Sqrt(Slope*Slope+Tilt*Tilt));
			if (FMath::Abs(D)<=1.)
			{
				const double Sign=FMath::Sign(Tilt);
				const double Angle=FMath::Asin(-D*Sign)-FMath::Atan2(Slope*Sign,FMath::Abs(Tilt));
				if (FMath::Abs(Angle)<=Params.halfAngle && Angle<=(2.*Reveal-1.)*Params.halfAngle)
				{
					const auto Point=WorldPoint(View.pose.Along(R*FMath::Cos(Angle),R*FMath::Sin(Angle)));
					Burst(Player->GetWorld(),FX.Sparks,Point+2*GroundNormal,GroundNormal+Forward*.65);
					NextSpark=R+65.;
				}
			}
		}
	}
};

struct FPrideCast
{
	const Arc::Id Id;
	const Arc::Params Params;
	Arc::Ultimate Ultimate;
	const Arc::Release* Marker=nullptr;
	FPrideWave Waves[4];
	TArray<TWeakObjectPtr<AActor>> Targets;

	FPrideCast(uint64 Serial,bool Boss,const FPrideSlashSettings& FX)
		: Id(Serial),Params(GetWaveParams(FX)),Ultimate(Id,Boss?Arc::Role::Chief:Arc::Role::Salsu,Params) {}

	Arc::Id TargetId(AActor* Target) { return 1+Targets.AddUnique(TWeakObjectPtr<AActor>(Target)); }
	FPrideWave& At(Arc::Move Move) {return Waves[Arc::Slot(Move)];}
};

void UBladeClan::LoadSlashAssets()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArcMesh(TEXT("/Game/VFX/BladeClan/Pride/SM_BladeClan_Radial90"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Flash(TEXT("/Game/VFX/BladeClan/Pride/NS_PrideFlash"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Motes(TEXT("/Game/VFX/BladeClan/Pride/NS_PrideMotes"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Sparks(TEXT("/Game/VFX/BladeClan/Pride/NS_PrideSparks"));
	PrideSlash.Arc=ArcMesh.Object;
	PrideSlash.Flash=Flash.Object;
	PrideSlash.Motes=Motes.Object;
	PrideSlash.Sparks=Sparks.Object;
}

void UBladeClan::BeginUltimate()
{
	CloseUltimate();
	CurrentCast=MakeShared<FPrideCast>(++CastSerial,Boss(),PrideSlash);
}

void UBladeClan::ArmSlash(FName Name,const FBladeMove& Move)
{
	auto& CastData=*CurrentCast;
	if (Name=="R_Ready") CastData.Ultimate.ResolveChief(CastData.Id,Arc::Route::Chain);
	if (Name=="R_Instant")
	{
		CastData.Ultimate.ResolveChief(CastData.Id,Arc::Route::Single);
		CastData.Marker=&Arc::ChiefInstantV19;
	}
	else if (Name=="R_Draw") CastData.Marker=&Arc::SalsuV34;
	else if (Count>=1 && Count<=4 && Name.ToString().StartsWith(TEXT("R_Counter")))
		CastData.Marker=&Arc::ChiefIndividualV19[Count-1];
	else CastData.Marker=nullptr;
	if (!CastData.Marker) return;
	auto& W=CastData.At(CastData.Marker->move);
	W.Move=CastData.Marker->move;
	W.Style=Move.Strike;
	W.Style.Contact=EWeaponContact::Slash;
	W.Coefficient=Move.Coefficient;
	W.bHeavy=Count==4 || Name=="R_Draw" || Name=="R_Instant";
}

void UBladeClan::CloseUltimate()
{
	if (CurrentCast) CurrentCast->Ultimate.FinishInputs(CurrentCast->Id);
	CurrentCast.Reset();
}

void UBladeClan::ClearWaves()
{
	CloseUltimate();
	for (auto& Session:FlyingCasts)
	{
		Session->Ultimate.Cancel(Session->Id);
		for (auto& W:Session->Waves) W.Stop();
	}
	FlyingCasts.Reset();
	SetComponentTickEnabled(false);
}

void UBladeClan::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearWaves();
	Super::EndPlay(Reason);
}

void UBladeClan::ReleaseSlash(float A,float B,float From,float To,const FTransform& Before,const FTransform& After)
{
	auto& C=*CurrentCast;
	if (!C.Marker || C.Ultimate.HasFired(C.Marker->move)) return;
	const auto& Mark=*C.Marker;
	// All active R clips are individual 30 Hz sequences. Work in source frames
	// here, even when a low render rate traverses the entire window at once.
	if (A>=Mark.localFrame || B<Mark.localFrame || To<=From) return;
	auto* P=Hero();
	FTransform Mesh;
	Mesh.Blend(Before,After,(Mark.localFrame-A)/(B-A));
	const FVector F=P->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right=FVector::UpVector^F;
	const auto Tip=[&](float Frame)
	{
		return P->BladePose(Frame,Mesh,true).TransformPosition(FVector(0,-100,0));
	};
	const FVector D=Tip(Mark.localFrame+1.5)-Tip(Mark.localFrame-1.5);
	const FVector Projected=D-F*(D|F);
	Arc::Cut Cut{Projected|Right,Projected.Z};
	if (Projected.ContainsNaN() || Projected.SizeSquared()<1.) Cut=Arc::Reference(Mark.move);
	// Use the interpolated capsule location at release, not the end of this tick.
	const FVector Body=P->GetActorLocation()+Mesh.GetLocation()-After.GetLocation();
	const FVector Feet=Body-FVector::UpVector*P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Center=Feet+F*PrideSlash.PivotForward+FVector::UpVector*PrideSlash.PivotHeight;
	const Arc::Pose Pose{{Center.X,Center.Y,Center.Z},FMath::Atan2(F.Y,F.X),Cut};
	if (!C.Ultimate.Cross(C.Id,Mark.move,Mark,From/Mark.sourceFps,To/Mark.sourceFps,Pose)) return;
	C.Ultimate.DelayFirstStep(Mark.move,GetWorld()->GetDeltaSeconds()*(Mark.localFrame-From)/(To-From));
	FPrideWave& W=C.At(Mark.move);
	W.Origin=Center;
	W.Forward=F;
	W.Tangent=(Right*Cut.right+FVector::UpVector*Cut.up).GetSafeNormal();
	W.bActive=true;
	W.bStopped=Blocked(P,Body,Center);
	W.GroundDistance=Feet.Z;
	TArray<FHitResult> Floors;
	GetWorld()->LineTraceMultiByObjectType(Floors,Body,Feet-FVector::UpVector*55,CoverObjects(),
		FCollisionQueryParams(SCENE_QUERY_STAT(PrideFloor),false,P));
	for (const auto& H:Floors)
	{
		if (!Cover(H) || H.ImpactNormal.Z<.68) continue;
		W.GroundNormal=H.ImpactNormal;
		W.GroundDistance=W.GroundNormal|H.ImpactPoint;
		break;
	}
	FlyingCasts.AddUnique(CurrentCast);
	SetComponentTickEnabled(true);
	if (!W.bStopped) W.Burst(GetWorld(),PrideSlash.Flash,Tip(Mark.localFrame),W.Tangent);
	if (DebugPride.GetValueOnGameThread())
		UE_LOG(LogTemp,Display,TEXT("PRIDE_FIRE cast=%llu move=%s frame=%.2f interval=%.3f,%.3f cut=%.2f,%.2f slope=%.2f origin=%s forward=%s live=%d"),
			C.Id,*Action.ToString(),Mark.localFrame,From,To,Cut.right,Cut.up,
			FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Cut.up),FMath::Abs(Cut.right))),
			*Center.ToString(),*F.ToString(),int32(C.Ultimate.IsFlying()));
}

bool UBladeClan::ClaimBladeHit(AActor* Target)
{
	if (!CurrentCast || !CurrentCast->Marker) return true;
	auto& C=*CurrentCast;
	const auto Kind=C.Marker->move;
	if (!C.Ultimate.Claim(C.Id,Kind,C.TargetId(Target))) return false;
	C.At(Kind).bConfirmed=true;
	return true;
}

bool UBladeClan::Apply(AActor* Target,FStrikeStyle Style,float Scale,FHitResult* Hit,FPrideWave* Wave)
{
	auto* P=Hero();
	if (!ValidEnemy(P,Target)) return false;
	const FVector Pos=Hit?Hit->ImpactPoint:Target->GetComponentsBoundingBox(false).GetCenter();
	if (!Wave)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(BladeWall),false,P);
		Query.AddIgnoredActor(Target);
		if (GetWorld()->LineTraceTestByChannel(P->GetActorLocation(),Pos,ECC_Visibility,Query)) return false;
		if (!ClaimBladeHit(Target)) return false;
		Style.Contact=P->Keywords->Type(Style.Contact);
	}
	const FVector Dir=(Pos-(Wave?Wave->Origin:P->GetActorLocation())).GetSafeNormal();
	if (CombatDamage::Apply(Target,Style,Scale,P->GetController(),P,Hit,Dir)<=0) return false;
	const bool Heavy=Wave ? Wave->bHeavy : Combo==3 || Count==4 || Action=="R_Draw" || Action=="R_Instant";
	P->WeaponEffects->Impact(Style,Pos,Dir,Heavy);
	P->CombatAudio->LandHit();
	const bool First=Wave ? !Wave->bConfirmed : !Hit || P->HitActors.IsEmpty();
	if (Wave) Wave->bConfirmed=true;
	P->CombatFeedback->ConfirmHit(Target,P->Keywords->WasCritical()?ECombatImpact::Critical:Heavy?ECombatImpact::Heavy:ECombatImpact::Normal,Dir,Style.PushCm,First);
	if (DebugPride.GetValueOnGameThread())
		UE_LOG(LogTemp,Display,TEXT("PRIDE_HIT source=%s target=%s base=%.2f pride=%d poise=%d power=%d crit=%d"),
			Wave?TEXT("rim"):TEXT("blade"),*GetNameSafe(Target),Style.BaseDamage,int(Style.Sin==ESinAffinity::Pride),
			int(Style.bGrantsPoise),P->Keywords->Power(ECombatKeyword::Poise),int(P->Keywords->WasCritical()));
	return true;
}

namespace
{
// Intersections are limited to the moving rim, not the area behind it.
// The UE object sweep includes non-blocking pawn overlaps and both endpoints.
TArray<Arc::Contact> QueryRim(AlimbusCharacter* P,FPrideCast& CastData,const Arc::Sweep& Segment,TMap<Arc::Id,FHitResult>& Closest)
{
	auto& W=CastData.At(Segment.strike);
	const auto& Params=CastData.Params;
	TArray<Arc::Contact> Contacts;
	Closest.Reset();
	const bool First=Segment.fromRadiusCm<=Params.startRadiusCm;
	const double Thickness=Segment.normalToleranceCm;
	const double Half=Params.halfAngle;
	// Spacing below the probe diameter ensures even a thin barrier cannot
	// slip between adjacent rays. Always include zero and both end angles.
	const int32 Steps=FMath::Max(1,FMath::CeilToInt(Half*Segment.toRadiusCm/(Thickness*1.4)));
	const FCollisionShape Shape=FCollisionShape::MakeSphere(Thickness);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PrideArc),false,P);
	auto Types=CoverObjects();
	Types.AddObjectTypesToQuery(ECC_Pawn);
	TArray<FHitResult> Hits;
	double Stop=W.bStopped ? 0. : 2.;
	for (int32 I=-Steps;I<=Steps && Stop>0.;++I)
	{
		const double Angle=I*Half/Steps;
		const FVector Start=WorldPoint(Segment.At(Segment.fromRadiusCm,Angle));
		const FVector End=WorldPoint(Segment.At(Segment.toRadiusCm,Angle));
		const double H0=W.Height(Start),H1=W.Height(End);
		if (H0<0 && H1<0) continue;
		const double Lo=H0<0 ? H0/(H0-H1) : 0.;
		const double Hi=H1<0 ? H0/(H0-H1) : 1.;
		const FVector A=FMath::Lerp(Start,End,Lo),B=FMath::Lerp(Start,End,Hi);
		const auto Wall=[&](const FHitResult& H)
		{
			if (!Cover(H) || H.ImpactNormal.Z>=.68) return false;
			// A probe grazing the floor can start penetrating that floor.
			return !H.bStartPenetrating || W.Height(H.Location)>Thickness+.5 || W.Height(H.ImpactPoint)>1.;
		};
		if (First)
		{
			P->GetWorld()->SweepMultiByObjectType(Hits,W.Origin,A,FQuat::Identity,CoverObjects(),Shape,Query);
			if (Hits.ContainsByPredicate(Wall)) {Stop=0;break;}
		}
		P->GetWorld()->SweepMultiByObjectType(Hits,A,B,FQuat::Identity,Types,Shape,Query);
		for (auto H:Hits)
		{
			const double T=FMath::Lerp(Lo,Hi,double(H.Time));
			if (Wall(H)) {Stop=FMath::Min(Stop,T);continue;}
			auto* Target=H.GetActor();
			if (!H.GetComponent() || H.GetComponent()->GetCollisionObjectType()!=ECC_Pawn ||
				T>=Stop || !ValidEnemy(P,Target) || W.Height(H.ImpactPoint)<-1.) continue;
			const auto Id=CastData.TargetId(Target);
			auto* Best=Closest.Find(Id);
			if (Best && Best->Time<=T) continue;
			H.Time=T;
			Closest.Add(Id,H);
		}
	}
	if (Stop<=1.)
	{
		Contacts.Add({0,Stop,true});
		W.bStopped=true;
	}
	for (const auto& Pair:Closest)
	{
		const auto& H=Pair.Value;
		if (H.Time<Stop && !Blocked(P,W.Origin,H.ImpactPoint,H.GetActor()))
			Contacts.Add({Pair.Key,H.Time,false});
	}
	return Contacts;
}
}

void UBladeClan::TickComponent(float DeltaSeconds,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaSeconds,TickType,TickFunction);
	auto* P=Hero();
	if (!Active() || P->GetHealth()<=0) { ClearWaves();return; }
	TMap<Arc::Id,FHitResult> Closest;
	for (int32 I=FlyingCasts.Num()-1;I>=0;--I)
	{
		auto Session=FlyingCasts[I];
		auto& C=*Session;
		C.Ultimate.Advance(DeltaSeconds,
			[&](const Arc::Sweep& Step){return QueryRim(P,C,Step,Closest);},
			[&](Arc::Move Kind,Arc::Id Id,Arc::Tags)
			{
				auto& W=C.At(Kind);
				auto& Hit=Closest.FindChecked(Id);
				Apply(Hit.GetActor(),W.Style,W.Coefficient,&Hit,&W);
			});
		for (auto& W:C.Waves)
		{
			if (!W.bActive) continue;
			const auto View=C.Ultimate.View(W.Move);
			const bool Live=C.Ultimate.IsFlying(W.Move);
			if (Live) W.Show(P,PrideSlash,C.Params,View);
			else W.Stop();
			if (DebugPride.GetValueOnGameThread()>(Live?1:0))
				UE_LOG(LogTemp,Display,TEXT("PRIDE_RIM cast=%llu slot=%d radius=%.2f live=%d wall=%d origin=%s echo=%.2f,%.2f"),
					C.Id,Arc::Slot(W.Move),View.radiusCm,int(Live),int(W.bStopped),*W.Origin.ToString(),View.echoScale1,View.echoScale2);
		}
		if (!C.Ultimate.IsFlying()) FlyingCasts.RemoveAtSwap(I);
	}
	if (FlyingCasts.IsEmpty()) SetComponentTickEnabled(false);
}
