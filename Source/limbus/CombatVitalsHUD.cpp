#include "CombatVitalsHUD.h"
#include "BatEnforcer.h"
#include "EngineUtils.h"
#include "PlayerSkills.h"
#include "limbusCharacter.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void ACombatVitalsHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Player = Cast<AlimbusCharacter>(GetOwningPawn());
	if (!Player || !Canvas) return;
	DrawEnemyVitals();
	const float HP = Player->GetHealth();
	const float Y = Canvas->SizeY - 76.f;
	DrawRect(FLinearColor(.012f,.012f,.016f,.88f), 32, Y, 244, 46);
	DrawRect(FLinearColor(.19f,.14f,.14f), 44, Y+28, 220, 7);
	DrawRect(FLinearColor(.88f,.16f,.07f), 44, Y+28, 220*HP/FMath::Max(1.f,Player->GetMaxHealth()), 7);
	DrawText(HP > 0 ? FString::Printf(TEXT("HP   %.0f / %.0f"), HP,Player->GetMaxHealth()) : FString(TEXT("K.O.   /   RESPAWNING")),
		FLinearColor::White, 44, Y+5, nullptr, 1.2f);
	const auto* Skills = Player->GetSkills();
	for (int32 I=0; I<2; ++I)
	{
		const auto& Spec = Skills->Spec(I);
		const float Left = Skills->CooldownLeft(I);
		const float Active = Skills->ActiveLeft(I);
		const bool Ready = Skills->CanUse(I);
		const bool Coffee = Spec.Effect==EPlayerSkillEffect::Recovery;
		const bool Rage = !Coffee && Active>0;
		const FVector2D C(Canvas->SizeX-158+I*90,Canvas->SizeY-78);
		const FLinearColor Black(.009f,.007f,.012f,.94f), Ivory(.99f,.84f,.64f), Red(.94f,.018f,.035f);
		const FLinearColor Accent = Coffee ? Ivory : Red;
		const FLinearColor Icon = Ready ? Accent : FLinearColor(Accent.R*.29f,Accent.G*.29f,Accent.B*.29f);
		auto IconPoint = [&](FVector2D P)
		{
			return Left>0 ? P*.72+FVector2D(0,-9) : P;
		};
		auto Line = [&](FVector2D A,FVector2D B,FLinearColor Color,float Width)
		{
			A=IconPoint(A);
			B=IconPoint(B);
			DrawLine(C.X+A.X,C.Y+A.Y,C.X+B.X,C.Y+B.Y,Color,Width);
		};
		auto Label = [&](FString Text,float Offset,float Scale,FLinearColor Color)
		{
			float W,H;
			GetTextSize(Text,W,H,nullptr,Scale);
			DrawText(Text,Color,C.X-W*.5,C.Y+Offset-H*.5,nullptr,Scale);
		};
		auto Ray = [](int32 N) { return FVector2D(FMath::Sin(N*PI/32),-FMath::Cos(N*PI/32)); };
		Canvas->K2_DrawPolygon(nullptr,C,{36,36},64,Black);
		if (Coffee)
		{
			for (int32 J=0;J<16;++J) Line({-16+J*.24,J-4.},{10-J*.24,J-4.},Icon,1.6f);
			for (int32 J=0;J<32;++J) Line(FVector2D(10,2)+Ray(J)*7,FVector2D(10,2)+Ray(J+1)*7,Icon,3);
			Line({-17,15},{13,15},Icon,2);
			for (int32 J=-1;J<=1;++J)
			{
				Line({J*8.,-8},{J*8.+2,-13},Icon,2);
				Line({J*8.+2,-13},{J*8.-1,-19},Icon,2);
			}
		}
		else
		{
			TArray<FCanvasUVTri> Tris;
			auto Fan = [&](FVector2D Pivot,TArray<FVector2D> Points,FLinearColor Color)
			{
				for (int32 J=1; J<Points.Num(); ++J)
				{
					FCanvasUVTri& T=Tris.AddDefaulted_GetRef();
					T.V0_Pos=C+IconPoint(Pivot); T.V1_Pos=C+IconPoint(Points[J-1]); T.V2_Pos=C+IconPoint(Points[J]);
					T.V0_Color=T.V1_Color=T.V2_Color=Color;
				}
			};
			Fan({0,6},{{0,19},{-11,15},{-16,5},{-13,-10},{-9,0},{-2,-12},{-5,-24},{7,-14},{11,-3},{15,-8},{16,6},{11,15},{0,19}},Icon);
			Fan({0,12},{{0,18},{-6,13},{-5,5},{-2,8},{3,-3},{7,10},{5,16},{0,18}},Ready ? FLinearColor(1,.4f,.09f) : Black);
			Canvas->K2_DrawTriangle(nullptr,Tris);
		}
		const float Fraction=FMath::Clamp(Left/FMath::Max(.001f,Spec.Cooldown),0.f,1.f);
		TArray<FCanvasUVTri> Ring;
		Ring.Reserve(320);
		auto Slice = [&](FVector2D A,FVector2D B,FVector2D D,FLinearColor Tint)
		{
			FCanvasUVTri& T=Ring.AddDefaulted_GetRef();
			T.V0_Pos=C+A; T.V1_Pos=C+B; T.V2_Pos=C+D;
			T.V0_Color=T.V1_Color=T.V2_Color=Tint;
		};
		for (int32 J=0;J<64;++J)
		{
			const bool Pending=J<64*Fraction;
			const FVector2D A=Ray(J), B=Ray(J+1);
			auto Arc = [&](float R,FLinearColor Tint)
			{
				Slice(A*R,B*R,A*(R-3),Tint);
				Slice(B*R,B*(R-3),A*(R-3),Tint);
			};
			Arc(35,Pending || (!Ready && Left<=0) ? FLinearColor(.11f,.09f,.09f) : Accent);
			if (Rage) Arc(40,Red);
		}
		Canvas->K2_DrawTriangle(nullptr,Ring);
		if (Left>0) Label(FString::FromInt(FMath::CeilToInt(Left)),13,1.35f,FLinearColor::White);
		DrawRect(Black,C.X-12,C.Y+26,24,21);
		Label(I ? TEXT("R") : TEXT("E"),36,1.15f,Ivory);
		if (Rage)
		{
			DrawRect(Black,C.X-25,C.Y-65,50,20);
			Label(FString::Printf(TEXT("%.1fs"),Active),-55,1.2f,FLinearColor(1,.18f,.13f));
		}
	}
}

void ACombatVitalsHUD::DrawEnemyVitals()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FLinearColor Ink(.012f,.008f,.009f,.94f);
	FVector2D Head;
	const bool bHasHead = PlayerOwner->ProjectWorldLocationToScreen(
		GetOwningPawn()->GetActorLocation()+FVector::UpVector*100,Head,true);
	TArray<FVector2D,TInlineAllocator<8>> Placed;
	for (TActorIterator<ABatEnforcer> It(GetWorld()); It; ++It)
	{
		const auto* Enemy = *It;
		if (Enemy->IsHidden()) continue;
		FVector2D Pos;
		if (!PlayerOwner->ProjectWorldLocationToScreen(Enemy->GetActorLocation()+FVector::UpVector*119,Pos,true)) continue;
		if (Pos.X < -100 || Pos.X > Canvas->SizeX+100 || Pos.Y < -100 || Pos.Y > Canvas->SizeY+100) continue;
		const auto* State = Enemy->GetStagger();
		const bool Active = State->Active();
		const float X = FMath::RoundToFloat(Pos.X);
		float Y = FMath::RoundToFloat(Pos.Y);
		if (bHasHead && FMath::Abs(X-Head.X)<101 && Y>Head.Y-24 && Y<Head.Y+200)
			Y=Head.Y-27;
		// Stack nearby nameplates above one another without obscuring the player's head.
		for (int32 Row=0; Row<Placed.Num(); ++Row)
		{
			if (!Placed.ContainsByPredicate([&](FVector2D P){ return FMath::Abs(P.X-X)<128 && FMath::Abs(P.Y-Y)<62; })) break;
			Y-=63;
		}
		Y=FMath::Max(45.f,Y);
		Placed.Add(FVector2D(X,Y));
		const float HP = Enemy->GetHealth();
		const float Max = Enemy->GetMaxHealth();
		const float Width = 116;
		const float L = X-Width*.5f;
		auto Label = [&](FString Text,float CX,float CY,FLinearColor Color,float Scale)
		{
			float W,H;
			GetTextSize(Text,W,H,nullptr,Scale);
			DrawText(Text,Ink,CX-W*.5f+1,CY-H*.5f+1,nullptr,Scale);
			DrawText(Text,Color,CX-W*.5f,CY-H*.5f,nullptr,Scale);
		};
		DrawRect(Ink,L-4,Y-22,Width+8,Active ? 40 : 34);
		DrawRect(Active ? State->LineColor : FLinearColor(.24f,.19f,.16f),L-2,Y-2,Width+4,10);
		DrawRect(FLinearColor(.07f,.025f,.019f),L,Y,Width,6);
		DrawRect(FLinearColor(.82f,.08f,.04f),L,Y,Width*HP/Max,6);
		Label(FString::Printf(TEXT("HP %.0f / %.0f"),HP,Max),X,Y-13,
			HP<=.3f*Max ? FLinearColor(1,.23f,.14f) : FLinearColor::White,1);
		for (int32 I=0; HP>0 && I<State->Thresholds.Num(); ++I)
		{
			if (!State->Available(I)) continue;
			const float Mark = L+Width*State->Thresholds[I];
			DrawRect(Ink,Mark-2,Y-5,4,16);
			DrawRect(State->LineColor,Mark-1,Y-4,2,14);
		}
		if (Active)
		{
			DrawRect(Ink,X-42,Y-43,84,21);
			Label(TEXT("흐트러짐"),X,Y-33,State->TextColor,1.18f);
			DrawRect(State->LineColor,L,Y+11,Width*State->RemainingFraction(),3);
			const float T = (Now-State->Started)/.36f;
			if (State->bFlash && T<1)
			{
				const float Fade = 1-T;
				FLinearColor Gold = State->LineColor;
				Gold.A = Fade;
				const FVector2D Break(L+Width*State->BrokenRatio,Y+3);
				DrawRect(Gold,L,Y,Width,6);
				for (int32 J=0;J<14;++J)
				{
					const FVector2D D(FMath::Cos(J*2.4),FMath::Sin(J*2.4));
					const FVector2D P = Break+D*((1-Fade*Fade)*(28+J%4*10));
					const FVector2D Q = P+D*(14*Fade);
					DrawLine(P.X,P.Y,Q.X,Q.Y,Gold,2);
				}
				const FVector Center = Project(Enemy->GetActorLocation());
				for (int32 J=0; J<8;++J)
				{
					const FVector2D D(FMath::Cos(J*PI/4),FMath::Sin(J*PI/4));
					const float R = (J%2 ? 38 : 74);
					DrawLine(Center.X+D.X*R*T,Center.Y+D.Y*R*T,Center.X+D.X*R,Center.Y+D.Y*R,Gold,4*Fade);
				}
			}
		}
		int32 Index = 0;
		for (const auto& N : State->Numbers)
		{
			const float Age = (Now-N.Start)/.72f;
			if (Age>=1) continue;
			FLinearColor Tint = N.bEnhanced ? State->TextColor : FLinearColor::White;
			Tint.A = FMath::Min(1.f,(1-Age)*4);
			Label(FString::Printf(TEXT("%.0f"),N.Value),X+(Index%2 ? -1 : 1)*(80+Index*4),Pos.Y+48-Age*64,
				Tint,N.bEnhanced ? 1.7f : 1.35f);
			++Index;
		}
	}
}
