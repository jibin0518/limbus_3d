#pragma once

#include "CoreMinimal.h"
#include "PrideSlash.generated.h"

class UNiagaraSystem;
class UStaticMesh;

// The reach and lifetime are derived from the same three values as the rim sweeps.
// Defaults: 580 cm maximum radius, 480 cm travel, 0.4 s lifetime.
USTRUCT(BlueprintType)
struct FPrideSlashSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="5",ClampMax="90",Units="deg"))
	float ArcDegrees=90;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="1",Units="cm"))
	float StartRadius=100;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="1",Units="cm"))
	float Travel=480;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="1",Units="cm/s"))
	float Speed=1200;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(ClampMin="0",Units="cm"))
	float PivotForward=86;
	UPROPERTY(EditAnywhere, Category="Shape", meta=(Units="cm"))
	float PivotHeight=105;
	UPROPERTY(EditAnywhere, Category="Collision", meta=(ClampMin="2",Units="cm"))
	float RimThickness=12;
	UPROPERTY(EditAnywhere, Category="Collision", meta=(ClampMin="5",Units="cm"))
	float StepLimit=20;
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0.001",Units="s"))
	float RevealSeconds=.072f;
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0",Units="cm"))
	float EchoOffset1=80;
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0",Units="cm"))
	float EchoOffset2=183;
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0"))
	float Brightness=1;
	// Extrude the existing mesh profile for edge-on views. Does not change X/Y reach.
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0.1",ClampMax="20"))
	float ProfileScale=9;
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0"))
	float EchoBrightness1=.12f;
	UPROPERTY(EditAnywhere, Category="FX", meta=(ClampMin="0"))
	float EchoBrightness2=.06f;
	UPROPERTY(EditAnywhere, Category="FX") TObjectPtr<UStaticMesh> Arc;
	UPROPERTY(EditAnywhere, Category="FX") TObjectPtr<UNiagaraSystem> Flash;
	UPROPERTY(EditAnywhere, Category="FX") TObjectPtr<UNiagaraSystem> Motes;
	UPROPERTY(EditAnywhere, Category="FX") TObjectPtr<UNiagaraSystem> Sparks;
};
