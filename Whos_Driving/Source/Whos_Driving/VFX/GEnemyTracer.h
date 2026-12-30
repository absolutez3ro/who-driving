#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GEnemyTracer.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

// A local hitscan flash: soft camera-facing light streaks, never solid geometry.
// The replicated enemy car supplies only the shot endpoint; damage stays authoritative.
UCLASS()
class WHOS_DRIVING_API AGEnemyTracer : public AActor
{
	GENERATED_BODY()

public:
	AGEnemyTracer();

	void InitializeShot(const FVector& from, const FVector& to);
	void Tick(float deltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "100", Units = "cm/s"))
	float Speed = 28000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "1", Units = "cm"))
	float TrailLength = 3200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "1", Units = "cm"))
	float CoreLength = 2400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "0.1", Units = "cm"))
	float CoreRadius = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "0.1", Units = "cm"))
	float GlowRadius = 15.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "0.1", Units = "cm"))
	float FlashRadius = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Tracer", meta = (ClampMin = "0.01", Units = "s"))
	float FadeOutTime = 0.095f;

private:
	void UpdateVisuals();

	static void SetSegment(UStaticMeshComponent* mesh, const FVector& from, const FVector& to,
		float radius, const FVector& cameraLocation);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> tracerRoot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> glow;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> core;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> flash;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> glowMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> coreMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> flashMaterial;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> flashLight;

	FVector start = FVector::ZeroVector;
	FVector direction = FVector::ForwardVector;
	float distance = 0.0f;
	float age = 0.0f;
};
