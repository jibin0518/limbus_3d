#include "CombatVitalsHUD.h"
#include "TrainingDummy.h"
#include "BatEnforcer.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void ACombatVitalsHUD::DrawTraining(const UCombatKeywords& K)
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	const FLinearColor Ink(.008f,.011f,.018f,.90f),Gold(1,.68f,.16f),White=FLinearColor::White;
	const auto* Pick=K.TrainingSelection();
	int32 Counts[3]={};
	const TCHAR* Names[]={TEXT("훈련용 허수아비"),TEXT("각 잡힌 카지노 경호원"),TEXT("카지노 경호원 대장")};
	const TCHAR* Selected=TEXT("없음");
	for (auto Ptr:K.Spawned)
	{
		auto* A=Ptr.Get();
		if (!A) continue;
		auto* D=Cast<ATrainingDummy>(A);
		const int32 Index=D?0:A->IsA<AIronEnforcer>()?2:1;
		++Counts[Index];
		if (A==Pick) Selected=Names[Index];
		FVector2D Pos;
		if (A->IsHidden() || !PlayerOwner->ProjectWorldLocationToScreen(A->GetActorLocation()+FVector(0,0,D?205:119),Pos,true)) continue;
		if (!D) continue;
		const float X=Pos.X-96;
		float Y=FMath::Max(4.,Pos.Y-98);
		const float Width=197+FMath::CountBits(uint32(D->Keywords->IconMask))*(EnemyIconSize+EnemyGap);
		auto Box=[&](){return FBox2D(FVector2D(X-3,Y-3),FVector2D(X+Width,Y+87));};
		for (int32 I=0; I<Nameplates.Num(); ++I)
		{
			auto* B=Nameplates.FindByPredicate([&](const FBox2D& Other){return Other.Intersect(Box());});
			if (!B) break;
			Y=FMath::Max(4.,B->Min.Y-89);
		}
		Nameplates.Add(Box());
		if (A==Pick) DrawRect(Gold,X-2,Y-2,196,86);
		DrawRect(Ink,X,Y,192,82);
		DrawText(TEXT("훈련용 허수아비    HP ∞"),Gold,X+6,Y+3);
		DrawStatusRow(*D->Keywords,FVector2D(X+197,Y),EnemyIconSize,EnemyGap);
		DrawText(FString::Printf(TEXT("누적 %.1f    최근 %.1f"),D->Total,D->LastDamage),White,X+6,Y+22);
		DrawText(FString::Printf(TEXT("최대 %.1f    DPS %.1f"),D->Peak,D->DPS()),White,X+6,Y+39);
		DrawText(FString::Printf(TEXT("직접 %d   상태 %d   치명 %d"),D->DirectHits,D->StatusHits,D->Criticals),White,X+6,Y+56);
		const auto* S=D->Stagger.Get();
		if (S->bEnabled)
		{
			DrawRect(Gold,X,Y+77,192*(S->Active()?S->RemainingFraction():D->VirtualHP/D->VirtualMax),4);
			if (S->Active()) DrawText(TEXT("흐트러짐"),Gold,X+64,Y-20);
			else if (S->NextLine()!=INDEX_NONE) DrawRect(White,X+192*S->Ratio(S->NextLine(),D->VirtualMax),Y+74,2,9);
		}
		DrawNumbers(S->Numbers,FVector2D(Pos.X,Y-18),S->TextColor);
	}
	const float L=Canvas->SizeX-252;
	DrawRect(Ink,L,12,240,177);
	DrawText(TEXT("테스트 대상 관리     F8 종료"),Gold,L+10,20);
	for (int32 I=0;I<3;++I)
		DrawText(FString::Printf(TEXT("[%c] %s   %d"),TEXT("UIO")[I],Names[I],Counts[I]),White,L+10,40+I*18);
	DrawText(FString::Printf(TEXT("[P] 적 AI %s   [N] 흐트러짐 %s"),K.bTrainingAI?TEXT("ON"):TEXT("OFF"),K.bDummyBreak?TEXT("ON"):TEXT("OFF")),White,L+10,96);
	DrawText(TEXT("[J] 선택 제거    [F6] 전체 제거"),White,L+10,115);
	DrawText(TEXT("[F7] 허수아비 초기화  [H] 모의 공격"),White,L+10,134);
	DrawText(FString::Printf(TEXT("선택   %s"),Selected),Gold,L+10,158);
#endif
}
