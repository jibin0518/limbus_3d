#include "CombatVitalsHUD.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"
#include "BatEnforcer.h"
#include "EngineUtils.h"
#include "PlayerSkills.h"
#include "limbusCharacter.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

ACombatVitalsHUD::ACombatVitalsHUD()
{
	static ConstructorHelpers::FObjectFinderOptional<UTexture2D> Slash(TEXT("/Game/UI/AttributeIcons/Slash"));
	static ConstructorHelpers::FObjectFinderOptional<UTexture2D> Pierce(TEXT("/Game/UI/AttributeIcons/Pierce"));
	static ConstructorHelpers::FObjectFinderOptional<UTexture2D> Blunt(TEXT("/Game/UI/AttributeIcons/Blunt"));
	KeywordIcons.SetNum(7);
	const TCHAR* Images[]={TEXT("Burn"),TEXT("Bleed"),TEXT("Tremor"),TEXT("Rupture"),TEXT("Sinking"),TEXT("Poise"),TEXT("Charge")};
	static_assert(UE_ARRAY_COUNT(Images)==int32(ECombatKeyword::Num));
	for (int32 I=0;I<7;++I)
	{
		const FString Path=FString::Printf(TEXT("/Game/UI/Icons/Keywords/T_Keyword_%s"),Images[I]);
		ConstructorHelpers::FObjectFinderOptional<UTexture2D> Image(*Path);
		KeywordIcons[I]=Image.Get();
		if (!KeywordIcons[I]) UE_LOG(LogTemp,Error,TEXT("Missing keyword Texture2D %s"),*Path);
	}
	SlashIcon=Slash.Get();
	PierceIcon=Pierce.Get();
	BluntIcon=Blunt.Get();
}

void ACombatVitalsHUD::DrawNumbers(const TArray<FCombatNumber>& Numbers,FVector2D Anchor,FLinearColor Gold)
{
	const double Now=GetWorld()->GetTimeSeconds();
	int32 Index=0;
	float LastY[2]={-UE_BIG_NUMBER,-UE_BIG_NUMBER};
	for (const FCombatNumber& N : Numbers)
	{
		const float Age=(Now-N.Start)/.72f;
		if (Age>=1) continue;
		FLinearColor Tint=N.bEnhanced ? Gold : FLinearColor::White;
		Tint.A=FMath::Min(1.f,(1-Age)*4);
		const float Scale=N.bEnhanced ? 1.7f : 1.35f;
		const float X=Anchor.X+(Index%2 ? -1 : 1)*(80+Index*4);
		// Keep simultaneous hits in the same lane readable.
		float& PreviousY=LastY[Index%2];
		const float Y=FMath::Max(float(Anchor.Y)+48-Age*64,PreviousY+26.f);
		PreviousY=Y;
		++Index;
		FString Text=FString::Printf(TEXT("%.2f"),N.Value);
		while (Text.EndsWith(TEXT("0"))) Text.LeftChopInline(1);
		if (Text.EndsWith(TEXT("."))) Text.LeftChopInline(1);
		float W,H;
		GetTextSize(Text,W,H,nullptr,Scale);
		const float Left=X-W*.5f;
		DrawText(Text,FLinearColor(.012f,.008f,.009f,.94f*Tint.A),Left+1,Y-H*.5f+1,nullptr,Scale);
		DrawText(Text,Tint,Left,Y-H*.5f,nullptr,Scale);
		UTexture2D* Icon=nullptr;
		if (N.Type==EWeaponContact::Slash) Icon=SlashIcon;
		if (N.Type==EWeaponContact::Pierce) Icon=PierceIcon;
		if (N.Type==EWeaponContact::Blunt) Icon=BluntIcon;
		if (Icon)
		{
			const float Size=H*IconScale;
			DrawTexture(Icon,Left-IconGap-Size,Y-Size*.5f,Size,Size,0,0,1,1,FLinearColor(1,1,1,Tint.A));
		}
	}
}

void ACombatVitalsHUD::DrawStatusRow(const UCombatKeywords& K,FVector2D TopLeft,float Size,float Gap)
{
	if (!K.IconMask) return;
	const double Now=GetWorld()->GetTimeSeconds();
	for (int32 I=0;I<7;++I)
	{
		if (!(K.IconMask & (1<<I))) continue;
		const auto& Icon=K.Icons[I];
		const float Age=Now-Icon.Increased;
		const float S=Size*(Age<.19f ? 1+.14f*FMath::Sin(PI*Age/.19f) : 1);
		const FVector2D C=TopLeft+FVector2D(Size/2,Size/2);
		const float X=C.X-S/2,Y=C.Y-S/2;
		auto* Texture=KeywordIcons.IsValidIndex(I)?KeywordIcons[I].Get():nullptr;
		if (!Texture) continue;
		const float Fit=S/FMath::Max(1,FMath::Max(Texture->GetSizeX(),Texture->GetSizeY()));
		const float WIcon=Fit*Texture->GetSizeX(), HIcon=Fit*Texture->GetSizeY();
		DrawTexture(Texture,C.X-WIcon*.5,C.Y-HIcon*.5,WIcon,HIcon,0,0,1,1,FLinearColor::White);
		if (I==0 || I==4)
		{
			const float Left=K.Remaining(ECombatKeyword(I))/(I==0 ? K.BurnDuration : K.SinkingDuration);
			const int32 Steps=FMath::CeilToInt(32*Left);
			FVector2D P=C-FVector2D(0,S*.50);
			for (int32 J=1;J<=Steps;++J)
			{
				const float A=2*PI*FMath::Min(J/32.f,Left);
				const FVector2D Q=C+FVector2D(FMath::Sin(A),-FMath::Cos(A))*S*.50;
				DrawLine(P.X,P.Y,Q.X,Q.Y,FLinearColor(1,1,1,.8f),S*.055);
				P=Q;
			}
		}
		float W,H;
		const float FontScale=FMath::Max(.82f,S/25.f);
		GetTextSize(Icon.Text,W,H,nullptr,FontScale);
		const FVector2D TextPos(X+S-W,Y+S-H+1);
		for (int32 J=-1;J<=1;++J)
			for (int32 L=-1;L<=1;++L)
				if (J || L) DrawText(Icon.Text,FLinearColor::Black,TextPos.X+J,TextPos.Y+L,nullptr,FontScale);
		DrawText(Icon.Text,FLinearColor::White,TextPos.X,TextPos.Y,nullptr,FontScale);
		TopLeft.X+=Size+Gap;
	}
}

void ACombatVitalsHUD::DrawKeywords(const AlimbusCharacter& Player)
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	const auto& K=*Player.Keywords;
	if (!K.Active()) return;
	const float Scale=FMath::Min3(1.07f,(Canvas->SizeY-110.f)/390.f,Canvas->SizeX/835.f);
	if (Scale<=0) return;
	const float L=16, W=345*Scale;
	float Y=16;
	const FLinearColor Header(1,.71f,.24f), White(.96f,.94f,.89f), Muted(.38f,.38f,.4f);
	const FLinearColor Colors[]={{1,.18f,.08f},{1.f,.36f,.07f},{1,.83f,.09f},{.16f,.96f,.36f},
		{.26f,.78f,1},FLinearColor::White,{.32f,.87f,1}};
	DrawRect(FLinearColor(.005f,.005f,.008f,.83f),L,Y,W,373*Scale);
	auto Row=[&](const FString& Text,FLinearColor Color)
	{
		DrawText(Text,Color,L+10*Scale,Y+5*Scale,nullptr,Scale);
		Y+=18*Scale;
	};
	auto Heading=[&](const FString& Text)
	{
		DrawRect(FLinearColor(.28f,.17f,.08f,.44f),L,Y,W,21*Scale);
		Row(Text,Header);
		Y+=4*Scale;
	};
	const int32 Index=FMath::Max(0,Player.CurrentStrike());
	const auto* Data=Player.GetStrikeStyle(Index);
	if (!Data) return;
	const auto Type=K.Type(Data->Contact);
	const TCHAR* Name=Type==EWeaponContact::Slash ? TEXT("참격") : Type==EWeaponContact::Pierce ? TEXT("관통") :
		Type==EWeaponContact::Blunt ? TEXT("타격") : TEXT("무속성");
	Heading(TEXT("KEYWORD TEST MODE                              F8"));
	Row(FString::Printf(TEXT("[0] %s   공격력 %.1f   주는 피해 ×%.2f"),Name,
		Data->BaseDamage*Player.GetSkills()->DamageFactor(),Player.OutgoingScale()),White);
	const TCHAR* Names[]={TEXT("화상"),TEXT("출혈"),TEXT("진동"),TEXT("파열"),TEXT("침잠"),TEXT("호흡"),TEXT("충전")};
	for (int32 I=0;I<7;++I)
	{
		const bool On=K.Enabled(static_cast<ECombatKeyword>(I));
		DrawText(FString::Printf(TEXT("[%d] %s  %s"),I+1,Names[I],On?TEXT("ON"):TEXT("OFF")),
			On ? Colors[I] : Muted,L+(10+118*(I%3))*Scale,Y+(6+18*(I/3))*Scale,nullptr,Scale);
	}
	Y+=54*Scale;
	DrawText(TEXT("[8] 전체 ON       [9] 초기화"),Muted,L+128*Scale,Y-12*Scale,nullptr,Scale);
	Y+=6*Scale;
	if (Player.Clan->Active())
	{
		Row(Player.Clan->Boss()?TEXT("E 관통 · 회수   R 가드 · 반격"):TEXT("E 찌르기   R 발도"),Header);
		Row(Player.Clan->Status(),White);
	}
	else
	{
	const auto Sweep=Player.GetSkills()->SweepAttack();
	const auto& Cost=Sweep.ChargeSpend;
	const bool Charged=Sweep.bCanConsumeCharge && Cost.Cost>0 && K.Power(ECombatKeyword::Charge)>=FMath::Max(Cost.RequiredCharge,Cost.Cost);
	Row(FString::Printf(TEXT("E 휩쓸기   진동 %s   충전 %s   %d / 필요 %d"),
		Sweep.bTremorBurst?TEXT("ON"):TEXT("OFF"),Sweep.bCanConsumeCharge?TEXT("ON"):TEXT("OFF"),
		K.Power(ECombatKeyword::Charge),Cost.RequiredCharge),Header);
	Row(FString::Printf(TEXT("강화 %s   ×%.2f     최근 폭발 %d   소비 %d"),
		Charged?TEXT("가능"):TEXT("불가"),K.ChargePreview(Sweep)*Player.GetSkills()->Spec(0).AttackRatio,K.LastBurst,K.LastSpent),White);
	}
	const auto* T=K.SelectedTarget();
	Heading(FString::Printf(TEXT("[ 대상  %s    +/-  %s"),T ? (T==&K ? TEXT("플레이어") : *T->GetOwner()->GetName()) : TEXT("적을 공격하세요"),Names[int32(K.Selected)]));
	if (!T || !T->Health || !T->MaxHealth) return;
	const float Factor=T->IncomingScale();
	Row(FString::Printf(TEXT("HP %.1f / %.1f     받는 피해 ×%.2f"),T->Health(),T->MaxHealth(),Factor),White);
	using E=ECombatKeyword;
	for (int32 I=0;I<7;++I)
	{
		const E Key=E(I);
		FString Info;
		if (I==0 || I==1 || I==3) Info=FString::Printf(TEXT("피해 %.2f"),T->StatusDamage(Key)*Factor);
		if (I==2) Info=FString::Printf(TEXT("기준선 +%.1f"),T->Power(Key)*T->ThresholdPerPower);
		if (I==4) Info=FString::Printf(TEXT("속도 -%.0f%% 피해 +%.0f%%"),100*T->Slow(),100*T->Vulnerability());
		if (I==5) Info=FString::Printf(TEXT("치명 %.0f%%   ×%.2f"),100*T->Chance(),T->CriticalMultiplier);
		if (I==6) Info=TEXT("스킬 자원");
		if (I==0 || I==4) Info+=FString::Printf(TEXT("   %.1fs"),T->Remaining(Key));
		Row(FString::Printf(TEXT("%s %d/%d   %s   FX ×%.2f"),Names[I],T->Power(Key),T->Maximum(Key),*Info,T->Size(Key)),T->Has(Key)?Colors[I]:Muted);
	}
	if (const auto* St=T->GetOwner()->FindComponentByClass<UEnemyStagger>())
	{
		FString Lines=St->bEnabled && !St->Thresholds.IsEmpty() ? TEXT("") : TEXT(" 없음");
		for (int32 I=0;I<St->Thresholds.Num();++I)
			Lines+=FString::Printf(TEXT(" %.1f%s"),St->Ratio(I,T->MaxHealth())*T->MaxHealth(),St->Available(I)?TEXT(""):TEXT("(소모)"));
		Row(TEXT("기준선")+Lines,Header);
		Row(FString::Printf(TEXT("흐트러짐 %s  %.2fs    ] 복구"),St->Active()?TEXT("ON"):TEXT("OFF"),St->RemainingFraction()*St->Duration),White);
	}
	Row(FString::Printf(TEXT("최근 직접 피해 %.2f    상태 피해 %.2f"),T->LastDirect,T->LastBonus),White);
#endif
}

void ACombatVitalsHUD::NotifyHitBoxClick(FName BoxName)
{
	Super::NotifyHitBoxClick(BoxName);
	if (auto* P=Cast<AlimbusCharacter>(GetOwningPawn()); P && P->Clan->Mouse)
		for (int32 I=0; I<4; ++I) if (BoxName==FName(TEXT("ClanSelect"),I+1)) P->Clan->TestSelect(I);
}

void ACombatVitalsHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Player = Cast<AlimbusCharacter>(GetOwningPawn());
	if (!Player || !Canvas) return;
	DrawEnemyVitals();
	FVector2D PlayerPos;
	if (PlayerOwner->ProjectWorldLocationToScreen(Player->GetActorLocation(),PlayerPos,true))
		DrawNumbers(Player->DamageNumbers,PlayerPos,FLinearColor::White);
	DrawKeywords(*Player);
	if (Player->Keywords->Active()) DrawTraining(*Player->Keywords);
	const float HP = Player->GetHealth();
	const float Y = Canvas->SizeY - FMath::Max(76.f,56.f+PlayerIconSize+PlayerOffset.Y);
	if (HP>0) DrawStatusRow(*Player->Keywords,FVector2D(32,Y+46)+PlayerOffset,PlayerIconSize,PlayerGap);
	DrawRect(FLinearColor(.012f,.012f,.016f,.88f), 32, Y, 244, 46);
	DrawRect(FLinearColor(.19f,.14f,.14f), 44, Y+28, 220, 7);
	DrawRect(FLinearColor(.88f,.16f,.07f), 44, Y+28, 220*HP/FMath::Max(1.f,Player->GetMaxHealth()), 7);
	const auto* St=Player->Stagger.Get();
	for (int32 I=0;I<St->Thresholds.Num();++I)
		if (St->Available(I)) DrawRect(FLinearColor(1,.92f,.14f),43+220*St->Ratio(I,Player->GetMaxHealth()),Y+24,2,15);
	if (St->Active()) DrawText(FString::Printf(TEXT("흐트러짐 %.1fs"),St->RemainingFraction()*St->Duration),St->TextColor,155,Y+5);
	DrawText(HP > 0 ? FString::Printf(TEXT("HP   %.0f / %.0f"), HP,Player->GetMaxHealth()) : FString(TEXT("K.O.   /   RESPAWNING")),
		FLinearColor::White, 44, Y+5, nullptr, 1.2f);
	const auto* Skills = Player->GetSkills();
	const auto* ClanUI=Player->Clan.Get();
	const FLinearColor Gold(1,.76f,.32f);
	if (ClanUI->Active())
	{
		DrawRect(FLinearColor(.01f,.01f,.02f,.85f),Canvas->SizeX-246,Canvas->SizeY-154,228,24);
		DrawText(ClanUI->Status(),Gold,Canvas->SizeX-238,Canvas->SizeY-151);
	}
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	if (Player->Keywords->Active())
	{
		const float L=Canvas->SizeX-252;
		DrawRect(FLinearColor(.01f,.01f,.02f,.9f),L,194,240,122);
		DrawText(FString::Printf(TEXT("%s   ·   승급 %s"),ClanUI->Boss()?TEXT("검계 우두머리"):ClanUI->Active()?TEXT("검계 살수"):TEXT("기본 인격"),
			ClanUI->Active()&&!ClanUI->Boss()?TEXT("가능"):TEXT("불가")),Gold,L+10,200);
		const TCHAR* Titles[]={TEXT("Z  기본"),TEXT("X  살수"),TEXT("C  우두머리"),TEXT("V  승급")};
		for (int32 J=0;J<4;++J)
		{
			const FVector2D At(L+9+(J%2)*113,223+(J/2)*27);
			DrawRect(int32(ClanUI->Identity)==J?FLinearColor(.39f,.22f,.05f):FLinearColor(.065f,.07f,.085f),At.X,At.Y,109,24);
			DrawText(Titles[J],FLinearColor::White,At.X+8,At.Y+4);
			if (ClanUI->Mouse) AddHitBox(At,FVector2D(109,24),FName(TEXT("ClanSelect"),J+1),true);
		}
		DrawText(FString::Printf(TEXT("E %.1fs    R %.1fs"),Skills->CooldownLeft(0),Skills->CooldownLeft(1)),Gold,L+10,278);
		DrawText(ClanUI->Mouse?TEXT("Tab  전투 조작 복귀"):TEXT("Tab  마우스로 선택"),FLinearColor::White,L+10,296);
	}
#endif
	for (int32 I=0; I<2; ++I)
	{
		const auto& Spec = Skills->Spec(I);
		const float Left = Skills->CooldownLeft(I);
		const float Active = Skills->ActiveLeft(I);
		const bool Ready = ClanUI->Active()?ClanUI->Available(I):Skills->CanUse(I);
		const bool Coffee = Spec.Effect==EPlayerSkillEffect::Recovery;
		const bool Sweep=Spec.Effect==EPlayerSkillEffect::Sweep;
		const bool Rage = !Coffee && !Sweep && Active>0;
		const FVector2D C(Canvas->SizeX-158+I*90,Canvas->SizeY-78);
		const FLinearColor Black(.009f,.007f,.012f,.94f), Ivory(.99f,.84f,.64f), Red(.94f,.018f,.035f);
		const FLinearColor Accent = (Coffee || Sweep) ? Ivory : Red;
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
		if (ClanUI->Active())
		{
			Line({-15,16},{16,-15},Icon,3);
			Line({-14,4},{-4,14},Icon,2);
			if (I==0) {Line({3,-15},{16,-15},Icon,2);Line({16,-15},{16,-2},Icon,2);}
			else if (ClanUI->Boss()) {Line({-16,-14},{15,17},Icon,3);Line({-16,-14},{16,-14},Icon,2);}
			else for (int32 J=0;J<22;++J) Line(Ray(J-12)*19,Ray(J-11)*19,Icon,3);
		}
		else if (Sweep)
		{
			for (int32 J=0;J<22;++J)
			{
				auto ArcPoint=[](float N){return FVector2D(-20+N*1.85,-10+18*FMath::Sin(N*PI/26));};
				Line(ArcPoint(J),ArcPoint(J+1),Icon,1+4*FMath::Sin(J*PI/22));
			}
			Line({-13,16},{14,-16},Icon,3);
			Line({-14,4},{-3,14},Icon,2);
		}
		else if (Coffee)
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
		const float Fraction=FMath::Clamp(Left/FMath::Max(.001f,ClanUI->Active()?(I?ClanUI->Kit().RCooldown:ClanUI->Kit().ECooldown):Spec.Cooldown),0.f,1.f);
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
	Nameplates.Reset();
	const auto* Hero=Cast<AlimbusCharacter>(GetOwningPawn());
	const auto* SelectedActor=Hero && Hero->Keywords->Active()?Hero->Keywords->TrainingSelection():nullptr;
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
		const float Extra=FMath::CountBits(uint32(Enemy->Keywords->IconMask))*(EnemyIconSize+EnemyGap);
		auto Box=[&](){return FBox2D(FVector2D(X-64,Y-35),FVector2D(X+64+Extra,Y+26));};
		while (Y>107 && Nameplates.ContainsByPredicate([&](const FBox2D& B){return B.Intersect(Box());})) Y-=63;
		Y=FMath::Max(45.f,Y);
		Nameplates.Add(Box());
		if (SelectedActor==Enemy) DrawText(TEXT("▼"),FLinearColor(1,.68f,.16f),X-6,Y-51);
		const float HP = Enemy->GetHealth();
		const float Max = Enemy->GetMaxHealth();
		const float Width = 116;
		const float L = X-Width*.5f;
		if (HP>0) DrawStatusRow(*Enemy->Keywords,FVector2D(L+Width,Y+3-EnemyIconSize*.5)+EnemyOffset,EnemyIconSize,EnemyGap);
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
			const float Mark = L+Width*State->Ratio(I,Max);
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
		DrawNumbers(State->Numbers,FVector2D(X,Pos.Y),State->TextColor);
	}
}
