#include "CombatKeywords.h"
#include "TrainingDummy.h"
#include "BatEnforcer.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void UCombatKeywords::PauseTrainingClock(bool Pause,double Delay)
{
	if (Pause) GetWorld()->GetTimerManager().ClearTimer(Clock);
	else
	{
		States[0].Next+=Delay;
		States[0].End+=Delay;
		States[4].End+=Delay;
		Schedule();
	}
}

void UCombatKeywords::TrainingMode(bool Enter)
{
#if (UE_BUILD_DEVELOPMENT || WITH_EDITOR) && !UE_BUILD_SHIPPING
	if (Enter)
	{
		for (TActorIterator<ABatEnforcer> It(GetWorld());It;++It)
		{
			Parked.Add(*It);
			It->ParkTraining(true);
		}
	}
	else
	{
		RemoveTraining(nullptr);
		for (auto Ptr:Parked) if (Ptr.IsValid()) Ptr->ParkTraining(false);
		Parked.Reset();
	}
#endif
}

AActor* UCombatKeywords::TrainingSelection() const
{
	if (!bTesting) return nullptr;
	if (LastTarget.IsValid() && Spawned.Contains(LastTarget->GetOwner()) && !LastTarget->GetOwner()->IsHidden()) return LastTarget->GetOwner();
	auto* PC=Cast<APlayerController>(CastChecked<APawn>(GetOwner())->GetController());
	if (!PC) return nullptr;
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye,View);
	double Best=DBL_MAX;
	AActor* Pick=nullptr;
	for (auto Ptr:Spawned) if (AActor* A=Ptr.Get(); A && !A->IsHidden())
	{
		const FVector Offset=A->GetActorLocation()+(A->IsA<ATrainingDummy>()?FVector(0,0,90):FVector::ZeroVector)-Eye;
		const double Dot=Offset.GetSafeNormal()|View.Vector();
		const double Score=Offset.Size()*(1+20*(1-Dot));
		if (Dot>.65 && Score<Best) { Best=Score; Pick=A; }
	}
	return Pick;
}

void UCombatKeywords::RemoveTraining(AActor* Only)
{
	for (int32 I=Spawned.Num()-1;I>=0;--I)
	{
		AActor* A=Spawned[I].Get();
		if (A && Only && A!=Only) continue;
		Spawned.RemoveAtSwap(I);
		if (!A) continue;
		auto* K=A->FindComponentByClass<UCombatKeywords>();
		Targets.Remove(K);
		if (LastTarget.Get()==K) LastTarget.Reset();
		A->Destroy();
	}
}

void UCombatKeywords::TrainingKey(FKey Key)
{
	if (!bTesting) return;
	if (Key==EKeys::U) SpawnTraining(ATrainingDummy::StaticClass());
	if (Key==EKeys::I) SpawnTraining(ABatEnforcer::StaticClass());
	if (Key==EKeys::O) SpawnTraining(AIronEnforcer::StaticClass());
	if (Key==EKeys::J) { if (auto* Pick=TrainingSelection()) RemoveTraining(Pick); }
	if (Key==EKeys::F6) RemoveTraining(nullptr);
	if (Key==EKeys::P)
	{
		bTrainingAI=!bTrainingAI;
		for (auto Ptr:Spawned) if (auto* E=Cast<ABatEnforcer>(Ptr.Get())) E->SetTrainingAI(bTrainingAI);
	}
	if (Key==EKeys::H)
		if (auto* D=Cast<ATrainingDummy>(TrainingSelection())) D->Keywords->BeginStrike();
	if (Key!=EKeys::N && Key!=EKeys::F7) return;
	if (Key==EKeys::N) bDummyBreak=!bDummyBreak;
	for (auto Ptr:Spawned) if (auto* D=Cast<ATrainingDummy>(Ptr.Get()))
	{
		D->Stagger->bEnabled=bDummyBreak;
		if (Key==EKeys::N) D->ResetThreshold();
		else D->ResetTraining();
	}
}

void UCombatKeywords::SpawnTraining(UClass* Kind)
{
	const auto* Pawn=CastChecked<APawn>(GetOwner());
	const FVector Origin=Pawn->GetActorLocation();
	const FVector Forward=FRotator(0,Pawn->GetControlRotation().Yaw,0).Vector();
	auto* W=GetWorld();
	FCollisionQueryParams Path(SCENE_QUERY_STAT(TrainingPath),false,Pawn);
	for (auto Ptr:Spawned) if (Ptr.IsValid()) Path.AddIgnoredActor(Ptr.Get());
	const bool Dummy=Kind==ATrainingDummy::StaticClass();
	const auto Shape=FCollisionShape::MakeCapsule(Dummy?65:45,92);
	for (int32 I=0;I<35;++I)
	{
		const int32 Col=I%7;
		const FVector Aim=Origin+Forward*(SpawnDistance+SpawnSpacing*(I/7))+
			(FVector::UpVector^Forward)*SpawnSpacing*((Col+1)/2)*(Col%2?1:-1);
		FHitResult Floor;
		if (!W->LineTraceSingleByChannel(Floor,Aim+FVector(0,0,150),Aim-FVector(0,0,400),ECC_Visibility,Path)
			|| !GetDefault<ABatEnforcer>()->GetCharacterMovement()->IsWalkable(Floor)) continue;
		const FVector SpawnFloor=Floor.ImpactPoint;
		const FVector Center=SpawnFloor+FVector(0,0,94);
		if (Spawned.ContainsByPredicate([&](auto P){return P.IsValid() && FVector::Dist2D(P->GetActorLocation(),SpawnFloor)<SpawnSpacing-.1;})) continue;
		if (W->OverlapBlockingTestByChannel(Center,FQuat::Identity,ECC_Pawn,Shape) ||
			W->SweepTestByChannel(Origin,Center,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(34),Path)) continue;
		const FRotator Facing(0,(Origin-Center).Rotation().Yaw,0);
		if (auto* A=W->SpawnActor<AActor>(Kind,Dummy?SpawnFloor+FVector(0,0,1):Center,Facing))
		{
			Spawned.Add(A);
			if (auto* E=Cast<ABatEnforcer>(A)) E->SetTrainingAI(bTrainingAI);
			if (auto* D=Cast<ATrainingDummy>(A)) D->Stagger->bEnabled=bDummyBreak;
			return;
		}
	}
	UE_LOG(LogTemp,Warning,TEXT("No clear training position for %s"),*Kind->GetName());
}
