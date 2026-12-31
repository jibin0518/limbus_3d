#include "WeaponEffectsComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"

void UWeaponEffectsComponent::ClearKeywordEffects()
{
	for (auto& V:Effects) if (V.Trail.IsValid()) V.Trail->DestroyComponent();
	Effects.Reset();
	Bursts.Reset();
}

void UWeaponEffectsComponent::KeywordBurst(int32 Id,UNiagaraSystem* System,FLinearColor Color,float Size)
{
	if (!Canvas) return;
	BeginKeyword(Id,System,Color,Size);
}

void UWeaponEffectsComponent::WeaponAura(int32 Id,UNiagaraSystem* System,FLinearColor Color,float Strength,
	USceneComponent* Weapon,FVector Base,FVector Tip,FName Socket)
{
	if (!Canvas) return;
	for (int32 I=0;I<Effects.Num();++I)
	{
		auto& V=Effects[I];
		if (V.Id!=Id) continue;
		if (Strength<=0 || V.Anchor.Get()!=Weapon)
		{
			if (V.Trail.IsValid()) V.Trail->DestroyComponent();
			Effects.RemoveAtSwap(I);
			break;
		}
		V.Size=Strength;
		V.Base=Base;
		V.Tip=Tip;
		V.Color=Color;
		if (V.Trail.IsValid()) V.Trail->SetVariableLinearColor(TEXT("User.Color"),Color*(.6f+Strength));
		return;
	}
	if (Strength<=0) return;
	BeginKeyword(Id,System,Color,Strength);
	auto& V=Effects.Last();
	V.Anchor=Weapon;
	V.Base=Base;
	V.Tip=Tip;
	V.Socket=Socket;
}

void UWeaponEffectsComponent::BeginKeyword(int32 Id,UNiagaraSystem* System,FLinearColor Color,float Size)
{
	auto& V=Effects.AddDefaulted_GetRef();
	V.Id=Id;
	V.Size=Size;
	V.Color=Color;
	V.Start=GetWorld()->GetTimeSeconds();
	V.Center=GetOwner()->GetActorLocation();
	if (!GetOwner()->IsA<ACharacter>()) V.Center=GetOwner()->GetComponentsBoundingBox(false).GetCenter();
	V.Seed=++Seed;
	if (System)
	{
		auto* Trail=NewObject<UNiagaraComponent>(GetOwner());
		Trail->SetAutoActivate(false);
		Trail->SetAsset(System);
		Trail->SetAutoDestroy(false);
		Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Trail->RegisterComponent();
		Trail->SetVariableLinearColor(TEXT("User.Color"),Id>=5 ? Color*(.6f+Size) : Color);
		Trail->SetCustomTimeDilation(Id==6 ? 1.8f : 1.f);
		V.Trail=Trail;
	}
	SetComponentTickEnabled(true);
}

void UWeaponEffectsComponent::DrawKeywords(double Now,FVector Eye)
{
	for (int32 I=Effects.Num()-1;I>=0;--I)
	{
		auto& V=Effects[I];
		const double T=Now-V.Start;
		const int32 Id=V.Id;
		const bool Aura=Id>=5;
		const double Life=Id==0?.5:Id==1?.4:Id==4?.48:.29;
		if ((!Aura && T>=Life) || V.Anchor.IsStale())
		{
			if (V.Trail.IsValid()) V.Trail->DestroyComponent();
			Effects.RemoveAtSwap(I);
			continue;
		}
		const double S=V.Size;
		const FVector N=(Eye-V.Center).GetSafeNormal();
		FVector R,U;
		N.FindBestAxisVectors(R,U);
		const FVector Z=FVector::UpVector;
		FVector Head=V.Center;
		FLinearColor C=V.Color;
		if (Aura)
		{
			auto* W=V.Anchor.Get();
			if (!W) W=GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
			if (!W) W=GetOwner()->GetRootComponent();
			const FTransform X=V.Anchor.IsValid()? W->GetComponentTransform():W->GetSocketTransform(V.Socket);
			const FVector A=X.TransformPosition(V.Base)+N*6, B=X.TransformPosition(V.Tip)+N*6;
			const FVector D=B-A;
			V.Center=(A+B)*.5;
			const FVector Side=(D^N).GetSafeNormal();
			C*=float(.65+S*1.4);
			const bool Bolt=Id==6;
			const double Phase=T*(Bolt? 3+S*5 : 1.3+S);
			FRandomStream Noise(V.Seed+int32(Phase*3));
			FVector Prev=A;
			for (int32 J=1;J<=11;++J)
			{
				const double P=J/11.;
				const FVector Q=A+D*P+Side*(Bolt ? Noise.FRandRange(-8,8) : 3*FMath::Sin(Phase*6+P*5));
				FLinearColor Tint=C;
				Tint.A=Bolt?.86f:.25f;
				if (!Bolt || FMath::Frac(Phase)<.42+S*.5)
					Diamond((Prev+Q)*.5,(Q-Prev)*.72,Side*(Bolt?1.6:2.1),Tint);
				Prev=Q;
			}
			for (int32 J=0;J<3+S*12;++J)
			{
				const double P=FMath::Frac(Phase+J*.618);
				const FVector Q=A+D*P+Side*(FMath::Sin(J+P*7)*6);
				C.A=FMath::Sin(P*PI)*.82;
				Diamond(Q,Bolt ? Side*3 : D*.095,Bolt ? D*.013 : Side*2,C);
			}
			Head=A+D*FMath::Frac(Phase)+Side*(Bolt?Noise.FRandRange(-8,8):3);
		}
		else
		{
			const double P=T/Life;
			FRandomStream Noise(V.Seed);
			if (Id==2)
			{
				const double Radius=(6+62*FMath::Sqrt(P))*S;
				C.A=1-P;
				for (int32 J=0;J<36;++J)
				{
					const double A=J*PI/18;
					const FVector Rad=R*FMath::Cos(A)+U*FMath::Sin(A);
					Diamond(V.Center+Rad*Radius,(N^Rad)*Radius*.15,Rad*(1-P)*4*S,C);
				}
				Diamond(V.Center,R*30*(1-P)*S,U*8*(1-P)*S,C);
			}
			for (int32 J=0;J<17;++J)
			{
				const double L=Life*Noise.FRandRange(.4f,1.f);
				const double F=FMath::Min(1.,T/L);
				const FVector Ray=Noise.VRand();
				const double Reach=Noise.FRandRange(30,72);
				FVector Travel=Ray*Reach*F;
				if (Id==0) Travel=Ray*(12+F*19)+Z*Reach*F;
				if (Id==1) Travel+=Z*(35*F-80*F*F);
				if (Id==4) Travel=Ray*(16+F*17)-Z*Reach*F;
				const FVector Q=V.Center+Travel*S+N*12;
				if (J==0) Head=Q;
				const FVector Axis=Travel.GetSafeNormal();
				FLinearColor Tint=V.Color;
				Tint.A=1-F;
				double ShardWidth=Id==1?2.6:1.7;
				if (Id==4 && J%2) { Tint*=.28f; ShardWidth=11; }
				Diamond(Q,Axis*(Id==3?19.:8.)*(1-F)*S,(Axis^N)*ShardWidth*(1-F)*S,Tint);
			}
		}
		if (auto* Trail=V.Trail.Get())
		{
			Trail->SetWorldLocation(Head);
			if (!Trail->IsActive()) Trail->Activate(true);
		}
	}
}

