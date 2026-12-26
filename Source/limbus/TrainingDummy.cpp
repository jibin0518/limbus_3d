#include "TrainingDummy.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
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
	Part(TEXT("Target"), Cylinder.Object, {-25,0,110}, {.38,.38,.065}, FRotator(90,0,0));
	Part(TEXT("Ring"), Cylinder.Object, {-29,0,110}, {.26,.26,.03}, FRotator(90,0,0));
	Part(TEXT("Center"), Cylinder.Object, {-31,0,110}, {.14,.14,.02}, FRotator(90,0,0));
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Health"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0,0,205));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(22);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
	UpdateLabel();
}

void ATrainingDummy::UpdateLabel()
{
	const bool bRecent = SinceHit < 1.f;
	Label->SetTextRenderColor(bRecent ? FColor(255,65,30) : FColor::White);
	FString Text = FString::Printf(TEXT("HP %.0f / 100"), Health);
	if (bRecent) Text += FString::Printf(TEXT("   -%.0f"), LastDamage);
	Label->SetText(FText::FromString(Text));
}

float ATrainingDummy::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Source)
{
	if (Health <= 0 || Damage <= 0) return 0;
	LastDamage = Super::TakeDamage(Damage, Event, InstigatorController, Source);
	Health = FMath::Max(0.f, Health - LastDamage);
	SinceHit = 0;
	UpdateLabel();
	UE_LOG(LogTemp, Verbose, TEXT("Training hit %.0f HP %.0f"), LastDamage, Health);
	return LastDamage;
}

void ATrainingDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		Label->SetWorldRotation((Camera->GetCameraLocation() - Label->GetComponentLocation()).Rotation());
	const float Before = SinceHit;
	SinceHit += DeltaSeconds;
	if (Before < .35f)
		Body->SetRelativeRotation(FRotator(6.f * FMath::Sin(PI * FMath::Min(1.f, SinceHit / .35f)),0,0));
	if (Before < 1.f && SinceHit >= 1.f) UpdateLabel();
	if (Before < 3.f && SinceHit >= 3.f)
	{
		Health = 100.f;
		UpdateLabel();
	}
}
