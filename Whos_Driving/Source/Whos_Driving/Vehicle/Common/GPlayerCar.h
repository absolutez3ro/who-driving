// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "GVehicleWheelModule.h"
#include "GVehicleModule.h"
#include "GPlayerCar.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
class AWhos_DrivingCharacter;
class UMeshComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UGVehicleSeatComponent;
class UGVehicleSeatingComponent;
class UBoxComponent;
class UGVehicleModuleComponent;
class UGBoxComponent;
class UGCarDataAsset;
class UGVehicleRadioComponent;
class UChildActorComponent;
class UGArcadeVehicleComponent;
class UGVehicleAudioComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCollarActivate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCollarDisable);

USTRUCT(BlueprintType)
struct FGVehicleModuleState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName moduleId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Damage")
	float maxHP = 50.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Damage")
	float baseMaxHP = 50.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Damage")
	float HpIncreasePerLevel = 10.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Damage")
	float currentHP = 50.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|Damage")
	EGModuleState moduleState = EGModuleState::Full;

	UPROPERTY(BlueprintReadOnly, Category = "VehicleDamage")
	int32 actualRepairCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "VehicleUpgrade")
	int32 moduleHpLevel = 1;
};

USTRUCT(BlueprintType)
struct FGVehicleWheelVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Damage", meta = (ClampMin = "0", ClampMax = "3"))
	int32 wheelIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Damage")
	FName componentName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Damage")
	TObjectPtr<UStaticMesh> intactMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Damage")
	TObjectPtr<UStaticMesh> destroyedMesh;
};

/**
 * 
 */
UCLASS()
class WHOS_DRIVING_API AGPlayerCar : public AWheeledVehiclePawn
{
	GENERATED_BODY()
	
public:
	UFUNCTION(Server, Reliable)
	void OnCarRammed(UPrimitiveComponent* rammer, UPrimitiveComponent* target, float speed);

	UFUNCTION(Server, Reliable)
	void OnWallRammed(UPrimitiveComponent* car, float speed);
	UFUNCTION(BlueprintPure)
	float GetCarSpeed() const;
	AGPlayerCar(const FObjectInitializer& objectInitializer);
	void SubscribeOnDelegates();
	float TakeDamage(float damageAmount, const FDamageEvent& damageEvent, AController* eventInstigator, AActor* damageCauser) override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vehicle|Damage")
	void DamageModule(const FName& moduleId, float damage);
	void DamageModuleInPercent(const FName& moduleId, float damageInPercent);
	void FailureSkillCheck(const FName& moduleId);

	// Server only. Repairs the module if the occupant of seatIndex may reach it (UGVehicleSeatComponent::repairableModuleIds).
	bool RepairModuleFromSeat(int32 seatIndex, FName moduleId);

	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;
	void OnWheelDestroyed(int32 wheelIndex);

	void PublishModuleStates();
	bool TryApplyFlipInput(float steering);
	static constexpr float MaxWheelTravel = 61.0f;
	float GetSteeringWheelAngle() const { return visualWheelAngle; }
	float GetAcceleratorTravel() const { return visualThrottle; }
	float GetBrakeTravel() const { return visualBrake; }
	float GetSpeed();

	UFUNCTION(BlueprintPure, Category = "Vehicle|Radio")
	UGVehicleRadioComponent* GetRadioComponent() const
	{
		return radioComponent;
	}

	UStaticMeshComponent* GetAmmoBox() const
	{
		return ammoBox;
	}

	USkeletalMeshComponent* GetRepairEngineMesh() const { return repairEngineMesh.Get(); }
	USkeletalMeshComponent* GetRepairSteeringMesh() const { return repairSteeringMesh.Get(); }
	UMeshComponent* GetAmmoResupplyMesh() const;
	FBox GetAmmoResupplyBounds() const;

	void OnConstruction(const FTransform& transform) override;
	void Tick(float deltaSeconds) override;
	TSubclassOf<AWhos_DrivingCharacter> GetSeatCharacterClass() const;
	UFUNCTION(Server, Reliable)
	void SpawnDriver(APlayerController* playerController);

	UFUNCTION(BlueprintPure, Category = "Vehicle|Damage")
	
	FGVehicleModuleState GetModuleDamageState(const FName& moduleId) const;

	UFUNCTION(BlueprintPure, Category = "Vehicle|Seats")
	UGVehicleSeatingComponent* GetSeatingComponent() const;
	
	UGVehicleModuleComponent* GetModuleComponent() const;
	const TArray<TObjectPtr<UGBoxComponent>>& GetModuleHitBoxes() const { return moduleHitBoxes; }
	void ApplyModuleStates();

	UFUNCTION(Exec)
	void ExecDamageModule(const FName& moduleId, float damage);

	UPROPERTY(BlueprintAssignable)
	FOnCollarActivate OnCollarActivate;
	UPROPERTY(BlueprintAssignable)
	FOnCollarDisable OnCollarDisable;

	UFUNCTION()
	void HandleTutorialSeatStep();
public:
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Vehicle|Damage")
	float currentCarHealth = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vehicle|Damage")
	float baseCarHealth;

	int32 baseRepairCostShop = 0;
	UPROPERTY(ReplicatedUsing = OnRep_ModuleStates, BlueprintReadOnly, Category = "Vehicle|Damage")
	TArray<FGVehicleModuleState> moduleStates;

	TObjectPtr<UGCarDataAsset> carDataCoop;
	TObjectPtr<UGCarDataAsset> carDataSingle;
	TObjectPtr<UGCarDataAsset> carData;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle|Radio")
	TObjectPtr<UGVehicleRadioComponent> radioComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle|Ammo")
	TObjectPtr<UStaticMeshComponent> ammoBox;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> ammoTray;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> repairEngineMesh;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> repairSteeringMesh;

	// Spawns the dashboard damage hologram (AGVehicleHologram). Class and placement are set in the Blueprint.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle|Hologram")
	TObjectPtr<UChildActorComponent> hologramComponent;

	void SetupPlayerInputComponent(UInputComponent* playerInputComponent) override;
	void PostInitializeComponents() override;
	void BeginPlay() override;
	void UnPossessed() override;

	void ApplyWheelVisual(int32 wheelIndex, bool bDestroyed);
	void UpdateHologram(AActor* childActor);
	void UpdateCabinControls();

	UPROPERTY(Transient)
	TObjectPtr<UGArcadeVehicleComponent> arcadeSteeringSource;

	UPROPERTY(Replicated)
	int16 steeringWheelAngle = 0;

	UPROPERTY(Replicated)
	uint8 acceleratorTravel = 0;

	UPROPERTY(Replicated)
	uint8 brakeTravel = 0;

	float visualWheelAngle = 0.0f;
	float visualThrottle = 0.0f;
	float visualBrake = 0.0f;

	UFUNCTION()
	void OnRep_ModuleStates();

	void InputThrottle(const FInputActionValue& value);
	void InputThrottleReleased(const FInputActionValue& value);
	void InputSteering(const FInputActionValue& value);
	void InputSteeringReleased(const FInputActionValue& value);
	void InputBrake(const FInputActionValue& value);
	void InputBrakeReleased(const FInputActionValue& value);
	void InputHandbrakePressed();
	void InputHandbrakeReleased();
	void InputRepair(const FInputActionValue& value);

	void PossessedBy(AController* newController) override;

	void InitSeats();
	void InitWheels(const FObjectInitializer& objectInitializer);
	void InitDoors(const FObjectInitializer& objectInitializer);
	void InitSteeringWheel(const FObjectInitializer& objectInitializer);
	void InitEngine(const FObjectInitializer& objectInitializer);
	void InitElectrician(const FObjectInitializer& objectInitializer);
	void RecalculateCarHealth();

	void LoadCarData();

	void BreakDoor(FName moduleId);
	void RepairDoor(FName moduleId);
	UFUNCTION()
	void HandleDoorState(FName moduleId, EGModuleState newState);

	void ApplyFlipInput(float inputValue);
	void StartAutoBreaking();
protected:

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> throttleAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> steeringAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> brakeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> handbrakeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Driver")
	TSubclassOf<AWhos_DrivingCharacter> driverCharacterClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Driver")
	TObjectPtr<USceneComponent> driverSeat;

	UPROPERTY()
	TObjectPtr<AWhos_DrivingCharacter> driverCharacter;

	UPROPERTY()
	TArray<TObjectPtr<UGVehicleWheelModule>> wheelModules;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle")
	TObjectPtr<UGVehicleModuleComponent> moduleComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle|Audio", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGVehicleAudioComponent> vehicleAudio;

	// Derived from the live car. A serialized Blueprint array can omit newer native components.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UGBoxComponent>> moduleHitBoxes;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vehicle|Damage")
	TArray<FGVehicleWheelVisual> wheelVisuals;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle|Damage")
	float failureDamagePercent = 10.0f;

	TArray<bool> appliedDestroyedWheels;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle|Seats")
	TObjectPtr<UGVehicleSeatingComponent> seatingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vehicle|Seats")
	TArray<TObjectPtr<UGVehicleSeatComponent>> seatComponents;

	UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Flip")
	float flipTimeSeconds = 2.0f;
	float flipTimer = 0.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Flip")
	float flipTorqueStrength = 500.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Flip")
	float flipRecoveryTime = 1.0f;
	bool bIsFlipped = false;
	bool bIsRecoveringFromFlip = false;
	FTimerHandle flipRecoveryTimer;

	bool bIsAutoBreaking = false;
private:
	float GetAmmoTrayExtension() const;
	FVector ammoTrayClosedLocation = FVector::ZeroVector;
	float ammoTrayProgress = 0.0f;
	FDelegateHandle ramHandle;
	FDelegateHandle wallRamHandle;
	float playerRamModifier = 0.5f;
	float ramBaseDamageDoor = 5.0f;
	float ramMinSpeed = 500.0f;
	// damage ramming car
	float ramBaseDamageEngine = 5.0f;
	float ramBaseDamageElectrician = 5.0f;
	float speedDamageMultiplyerMaximum = 2.0f;
	//damage ramming wall
	float wallRamBaseDamageDoor = 5.0f;
	float wallRamBaseDamageEngine = 5.0f;
	float wallRamBaseDamageElectrician = 5.0f;
	float wallRamBaseDamageSteering = 5.0f;
};