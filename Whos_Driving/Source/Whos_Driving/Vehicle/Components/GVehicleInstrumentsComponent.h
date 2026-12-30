#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GVehicleInstrumentsComponent.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UGArcadeVehicleComponent;
class UChaosWheeledVehicleMovementComponent;
class UGVehicleAudioComponent;

UCLASS(ClassGroup = (Vehicle))
class WHOS_DRIVING_API UGVehicleInstrumentsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGVehicleInstrumentsComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instruments", meta = (ClampMin = "1"))
	float SpeedScaleKmh = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instruments", meta = (ClampMin = "1"))
	float TachometerScaleRPM = 8000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instruments")
	float ZeroDegrees = -135.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instruments")
	float FullScaleDegrees = 135.0f;

	// Higher response tracks the drivetrain faster. Zero disables smoothing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instruments", meta = (ClampMin = "0"))
	float Response = 14.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Instruments")
	float DisplayKmh = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Instruments")
	float DisplayRPM = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Instruments")
	TSoftObjectPtr<UStaticMesh> NeedleMesh;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SpeedNeedle;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> TachNeedle;

	UPROPERTY(Transient)
	TObjectPtr<UGArcadeVehicleComponent> Arcade;

	UPROPERTY(Transient)
	TObjectPtr<UChaosWheeledVehicleMovementComponent> ChaosMovement;

	UPROPERTY(Transient)
	TObjectPtr<UGVehicleAudioComponent> Audio;

	void SetAngle(UStaticMeshComponent* Needle, float Value, float Maximum) const;
};
