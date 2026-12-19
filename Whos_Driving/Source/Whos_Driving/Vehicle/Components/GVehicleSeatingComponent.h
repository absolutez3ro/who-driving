#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GVehicleSeatingComponent.generated.h"

class AGPlayerCar;
class AGPlayerController;
class APlayerState;
class AWhos_DrivingCharacter;
class UGVehicleSeatComponent;
class UGVehicleDoorModule;

USTRUCT(BlueprintType)
struct FGVehicleSeatState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Seats")
	TObjectPtr<AWhos_DrivingCharacter> occupant;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Seats")
	TObjectPtr<APlayerState> playerState;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Seats")
	TObjectPtr<APlayerState> reservedBy;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Seats")
	float transitionStartTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Seats")
	float transitionEndTime = 0.0f;
};

struct FGVehicleCharacterRestore
{
	bool bUseControllerRotationYaw = true;
	bool bUseControllerRotationPitch = false;
	bool bUseControllerRotationRoll = false;
	uint8 movementMode = 0;
	uint8 customMovementMode = 0;
	float gravityScale = 1.0f;
	ECollisionEnabled::Type capsuleCollision = ECollisionEnabled::QueryAndPhysics;
	ECollisionEnabled::Type meshCollision = ECollisionEnabled::QueryOnly;
};

UCLASS(ClassGroup = (Vehicle), meta = (BlueprintSpawnableComponent))
class WHOS_DRIVING_API UGVehicleSeatingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGVehicleSeatingComponent();
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;
	void TickComponent(float deltaSeconds, ELevelTick tickType, FActorComponentTickFunction* tickFunction) override;

	UFUNCTION(BlueprintPure, Category = "Vehicle|Seats")
	FGVehicleSeatState GetSeatState(int32 seatIndex) const;

	UFUNCTION(BlueprintPure, Category = "Vehicle|Seats")
	UGVehicleSeatComponent* GetSeatComponent(int32 seatIndex) const;

	UFUNCTION(BlueprintPure, Category = "Vehicle|Seats")
	int32 GetCharacterSeat(AWhos_DrivingCharacter* character) const;

	// Read the same replicated reservation on the server, the owner and remote clients.
	int32 GetTransferTarget(int32 sourceSeat, float serverTime, float& progress) const;

	// The seat-to-module mapping is data: UGVehicleSeatComponent::repairableModuleIds.
	UFUNCTION(BlueprintPure, Category = "Vehicle|Repair")
	bool CanRepairModuleFromSeat(int32 seatIndex, FName moduleId) const;

	// Warns about seat data that names missing modules and about modules no seat can repair.
	// Call after the vehicle has rebuilt its module registry.
	void LogRepairAccessProblems() const;

	
	void ShakeOccupants(float scale);
	void ShakeOnModuleLost();

	bool RequestSeat(AGPlayerController* controller, int32 seatIndex, const FVector& viewOrigin, const FVector& viewDirection);
	bool RequestExit(AGPlayerController* controller);
	bool CancelTransition(AGPlayerController* controller);
	bool InitializeDriver(AGPlayerController* controller, AWhos_DrivingCharacter* character, int32 seatIndex);
	bool InitializeOccupant(AGPlayerController* controller, AWhos_DrivingCharacter* character, int32 seatIndex);
	void RemovePlayer(AGPlayerController* controller, bool bDestroyCharacter);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vehicle|Seats", meta = (ClampMin = "0.1"))
	float transitionDuration = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vehicle|Seats", meta = (ClampMin = "50.0"))
	float interactionDistance = 500.0f;

protected:
	void BeginPlay() override;
	void EndPlay(const EEndPlayReason::Type endPlayReason) override;

	UFUNCTION()
	void OnRep_SeatStates();

	UPROPERTY(ReplicatedUsing = OnRep_SeatStates, BlueprintReadOnly, Category = "Vehicle|Seats")
	TArray<FGVehicleSeatState> seatStates;

private:
	AGPlayerCar* GetVehicle() const;
	bool IsAuthority() const;
	bool IsPlayerValid(AGPlayerController* controller) const;
	bool IsSeatTargetValid(AGPlayerController* controller, int32 seatIndex, const FVector& origin, const FVector& direction) const;
	void CompleteTransition(int32 seatIndex);
	void ClearReservation(int32 seatIndex);
	void PublishSeatStates();
	void ApplySeatStates();
	void RestoreCharacter(AWhos_DrivingCharacter* character);
	void StopVehicleControls();

	TArray<TWeakObjectPtr<AGPlayerController>> occupantControllers;
	TArray<TWeakObjectPtr<AGPlayerController>> reservationControllers;
	TMap<TWeakObjectPtr<AWhos_DrivingCharacter>, FGVehicleCharacterRestore> characterRestoreStates;
};
