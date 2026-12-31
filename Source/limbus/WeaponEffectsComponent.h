#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatDamage.h"
#include "WeaponEffectsComponent.generated.h"

class UProceduralMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct FStrikeStyle : public FCombatAttack
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category="Strike")
	EWeaponContact ImpactVisualOverride = EWeaponContact::None;
	UPROPERTY(EditAnywhere, Category="Strike", meta=(ClampMin="0", Units="cm"))
	float PushCm = 7.f;
	UPROPERTY(EditAnywhere, Category="Strike")
	bool bTrail = true;
	UPROPERTY(EditAnywhere, Category="Strike", meta=(ClampMin="0", Units="s"))
	float Lead = .21f;
	UPROPERTY(EditAnywhere, Category="Strike", meta=(ClampMin="0", Units="s"))
	float Follow = .18f;
	UPROPERTY(EditAnywhere, Category="Strike", meta=(ClampMin="0"))
	float Scale = 1.f;

	FStrikeStyle() = default;
	FStrikeStyle(float Damage, EWeaponContact Type, float Distance, bool Trail = true,
		EWeaponContact Visual = EWeaponContact::None)
		: FCombatAttack(Damage, Type), ImpactVisualOverride(Visual), PushCm(Distance), bTrail(Trail) {}
};

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class UWeaponEffectsComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	void SetSkillVisuals(bool Drink, bool Heal, bool Rage);
	UWeaponEffectsComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float Delta, ELevelTick Type, FActorComponentTickFunction* Function) override;
	void EndSwing();
	void ClearBladeTrail(){ EndSwing(); History.Reset(); }
	void ClearKeywordEffects();
	void SampleSwing(const FStrikeStyle& Style, int32 Index, float Previous, float Position, float Center,
		const FTransform& OldPose, const FTransform& Pose, FVector Base, FVector Tip, bool bHeavy);
	void Impact(const FStrikeStyle& Style, FVector Point, FVector Direction, bool bHeavy);
	UPROPERTY(EditAnywhere, Category="Trail")
	bool bEnableTrail = true;
	UPROPERTY(EditAnywhere, Category="Trail")
	bool bEnableNiagaraEdge = true;
	UPROPERTY(EditAnywhere, Category="Trail")
	TObjectPtr<UNiagaraSystem> EdgeSystem;
	UPROPERTY(EditAnywhere, Category="Trail", meta=(ClampMin="0.01", Units="s"))
	float TrailLife = .15f;
	UPROPERTY(EditAnywhere, Category="Trail", meta=(ClampMin="0",ClampMax="1"))
	float Width = .66f;
	UPROPERTY(EditAnywhere, Category="Trail", meta=(ClampMin="0",ClampMax="1"))
	float HeavyWidth = .83f;
	UPROPERTY(EditAnywhere, Category="Trail")
	FLinearColor TrailColor = FLinearColor(.77f,.83f,.89f,.67f);
	UPROPERTY(EditAnywhere, Category="Trail")
	FLinearColor EdgeColor = FLinearColor(1.f,1.f,1.f,.94f);
	UPROPERTY(EditAnywhere, Category="Trail",meta=(ClampMin="0"))
	float HeavyBrightness = 1.45f;
	UPROPERTY(EditAnywhere, Category="Impact")
	bool bEnableImpact = true;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0.01",Units="s"))
	float ImpactLife = .23f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0.01",Units="s"))
	float FlashLife = .11f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0"))
	float ImpactScale = 1.f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0"))
	float HeavyScale = 1.28f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0",ClampMax="0.45"))
	float CameraBias = .33f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0",Units="cm"))
	float FragmentReach = 82.f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0",Units="cm"))
	float WaveRadius = 44.f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0",Units="cm"))
	float SlashLength = 118.f;
	UPROPERTY(EditAnywhere, Category="Impact",meta=(ClampMin="0",ClampMax="32"))
	int32 FragmentCount = 15;
	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor Flash = FLinearColor(1.5f,1.45f,1.4f,1.f);
	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor Blood = FLinearColor(.7f,.006f,.015f,1.f);
	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor Dark = FLinearColor(.095f,.002f,.005f,1.f);
	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor Spark = FLinearColor(1.7f,.41f,.052f,1.f);
	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor Dust = FLinearColor(.36f,.29f,.23f,.28f);
	UPROPERTY(EditAnywhere, Category="Rendering")
	TObjectPtr<UMaterialInterface> Ink;

	void WeaponAura(int32 Id,UNiagaraSystem* System,FLinearColor Color,float Strength,USceneComponent* Weapon,FVector Base,FVector Tip,FName Socket);
	void KeywordBurst(int32 Id,UNiagaraSystem* System,FLinearColor Color,float Size);
private:
	struct FKeywordEffect
	{
		int32 Id=0,Seed=0;
		double Start=0;
		float Size=1;
		FLinearColor Color;
		FVector Base,Tip,Center;
		FName Socket;
		TWeakObjectPtr<USceneComponent> Anchor;
		TWeakObjectPtr<UNiagaraComponent> Trail;
	};
	TArray<FKeywordEffect> Effects;
	void BeginKeyword(int32 Id,UNiagaraSystem* System,FLinearColor Color,float Size);
	void DrawKeywords(double Now,FVector Eye);
	bool bDrinking=false, bHealing=false, bRage=false;
	double RageStart=0;
	void DrawSkills(double Now, FVector Eye);
	struct FSlice { FVector Root, Tip; double Stamp; int32 Strip; bool Heavy; };
	struct FBurst { FVector Point, Direction; double Stamp; EWeaponContact Type; float Scale; int32 Seed; };
	TArray<FSlice> History;
	TArray<FBurst> Bursts;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Canvas;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Edge;
	int32 ActiveSwing = INDEX_NONE;
	int32 StripId = 0;
	int32 Seed = 0;
	double LastSample = -1;
	void DrawTrail(double Now);
	void DrawBurst(const FBurst& Burst, double Now, FVector Eye);
	void Triangle(FVector A, FVector B, FVector C, FLinearColor CA, FLinearColor CB, FLinearColor CC);
	void Diamond(FVector Center, FVector Axis, FVector Across, FLinearColor Color, float Bias = 0.f);
	FVector Origin;
	TArray<FVector> Vertices;
	TArray<FLinearColor> Colors;
	TArray<int32> Indices;
};
