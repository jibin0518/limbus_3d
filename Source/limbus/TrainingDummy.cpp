#include "TrainingDummy.h"
#include "Components/StaticMeshComponent.h"
#include "CombatAudio.h"
#include "CombatKeywords.h"
#include "EnemyStagger.h"
#include "WeaponEffectsComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ATrainingDummy::ATrainingDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere"));
	auto Part = [this](const TCHAR* Name, UStaticMesh* Mesh, FVector Offset, FVector Scale, FRotator Rotation = FRotator::ZeroRotator)
	{
		auto* Shape = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Shape->SetupAttachment(Body);
		Shape->SetStaticMesh(Mesh);
		Shape->SetRelativeLocationAndRotation(Offset, Rotation);
		Shape->SetRelativeScale3D(Scale);
		Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Shape->SetCollisionObjectType(ECC_Pawn);
		Shape->SetCollisionResponseToAllChannels(ECR_Block);
		Shape->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Shape->SetGenerateOverlapEvents(false);
	};
	Part(TEXT("Stand"), Cylinder.Object, {0,0,5}, {.64,.64,.1});
	Part(TEXT("Post"), Cylinder.Object, {0,0,42}, {.15,.15,.8});
	Part(TEXT("Torso"), Cylinder.Object, {0,0,105}, {.52,.52,.86});
	Part(TEXT("Arms"), Cylinder.Object, {0,0,130}, {.16,.16,1.24}, FRotator(0,0,90));
	Part(TEXT("Head"), Ball.Object, {0,0,166}, {.38,.38,.42});
	Part(TEXT("Target"), Cylinder.Object, {25,0,110}, {.38,.38,.065}, FRotator(90,0,0));
	Part(TEXT("Ring"), Cylinder.Object, {29,0,110}, {.26,.26,.03}, FRotator(90,0,0));
	Part(TEXT("Center"), Cylinder.Object, {31,0,110}, {.14,.14,.02}, FRotator(90,0,0));
	Keywords=CreateDefaultSubobject<UCombatKeywords>(TEXT("Keywords"));
	Stagger=CreateDefaultSubobject<UEnemyStagger>(TEXT("Stagger"));
	Audio=CreateDefaultSubobject<UCombatAudio>(TEXT("CombatAudio"));
	FX=CreateDefaultSubobject<UWeaponEffectsComponent>(TEXT("WeaponEffects"));
}

void ATrainingDummy::BeginPlay()
{
	Super::BeginPlay();
	TInlineComponentArray<UStaticMeshComponent*> Parts(this);
	for (auto* Part : Parts)
	{
		const FName Name = Part->GetFName();
		FLinearColor Color(.46f,.24f,.09f);
		if (Name == "Stand" || Name == "Post") Color = FLinearColor(.11f,.055f,.025f);
		if (Name == "Target" || Name == "Center") Color = FLinearColor(.85f,.035f,.012f);
		if (Name == "Ring" || Name == "Head") Color = FLinearColor(.95f,.72f,.4f);
		Part->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R,Color.G,Color.B));
	}
#if UE_BUILD_SHIPPING
	Destroy();
#else
	Keywords->BindVitals([this]{return FMath::Max(.001f,VirtualHP);},[this]{return VirtualMax;},[this]{bBroken=true;});
	Keywords->SetWeapon(Body,FVector(0,-60,130),FVector(0,60,130));
	ResetTraining();
#endif
}

void ATrainingDummy::ResetThreshold()
{
	Stagger->ResetLife(nullptr);
	VirtualHP=VirtualMax;
	bBroken=false;
	SinceHit=5;
	Body->SetRelativeRotation(FRotator::ZeroRotator);
}

void ATrainingDummy::ResetTraining()
{
	ResetThreshold();
	Keywords->ResetAll();
	Audio->EndBurn(true);
	FX->ClearKeywordEffects();
	First=Last=-1;
	Elapsed=Total=Peak=LastDamage=0;
	DirectHits=StatusHits=Criticals=0;
}

float ATrainingDummy::DPS() const
{
	if (First<0) return 0;
	const double Seconds=Elapsed+FMath::Min(GetWorld()->GetTimeSeconds(),Last+IdleSeconds)-First;
	return Seconds>0 ? Total/Seconds : 0;
}

float ATrainingDummy::TakeDamage(float Damage,const FDamageEvent& Event,AController* Controller,AActor* Source)
{
	if (Damage<=0 || !bInfiniteHealth) return 0;
	if (bBroken && !Stagger->Active()) ResetThreshold();
	const bool Broken=Stagger->Active();
	const float Accepted=Super::TakeDamage(Damage,Event,Controller,Source);
	const float Taken=CombatDamage::Resolve(Event,Accepted,Defense,Broken?Stagger->DamageMultiplier:1.f,
		Source,this,Keywords->Incoming*(1+Keywords->Vulnerability()));
	if (Taken<=0 || !FMath::IsFinite(Taken)) return 0;
	const double Now=GetWorld()->GetTimeSeconds();
	if (First<0 || Now-Last>IdleSeconds)
	{
		if (First>=0) Elapsed+=Last+IdleSeconds-First;
		First=Now;
	}
	Last=Now;
	LastDamage=Taken;
	Total+=Taken;
	Peak=FMath::Max(Peak,Taken);
	if (CombatDamage::IsStatus(Event)) ++StatusHits;
	else
	{
		++DirectHits;
		if (const auto* K=Source ? Source->FindComponentByClass<UCombatKeywords>() : nullptr; K && K->WasCritical()) ++Criticals;
	}
	Stagger->RecordDamage(Taken,Broken,CombatDamage::Contact(Event));
	if (Stagger->bEnabled)
	{
		const float Before=VirtualHP;
		VirtualHP=FMath::Max(0.f,Before-Taken);
		// The dummy is alive even when a single hit empties its virtual bar.
		if (Stagger->Crossed(Before,FMath::Max(.001f,VirtualHP),VirtualMax,Source)) bBroken=true;
	}
	SinceHit=0;
	return Taken;
}

void ATrainingDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bBroken && !Stagger->Active()) ResetThreshold();
	if (Stagger->Active()) Body->SetRelativeRotation(FRotator(13,0,0));
	else if (SinceHit<.35f)
	{
		SinceHit+=DeltaSeconds;
		Body->SetRelativeRotation(FRotator(6.f*FMath::Sin(PI*FMath::Min(1.f,SinceHit/.35f)),0,0));
	}
}
