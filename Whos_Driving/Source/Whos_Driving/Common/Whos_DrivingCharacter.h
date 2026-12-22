// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Whos_DrivingCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UGVehicleCombatComponent;
class UBoxComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AWhos_DrivingCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AWhos_DrivingCharacter();
	float TakeDamage(float damageAmount, const FDamageEvent& damageEvent, AController* eventInstigator, AActor* damageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Combat")
	UGVehicleCombatComponent* GetCombatComponent() const
	{
		return combatComponent;
	}

	USceneComponent* GetCameraRoot() const
	{
		return cameraRoot;
	}

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoAim(float yaw, float pitch);

	void ResetVehicleLook();

	// Free look changes only the local view. The weapon keeps its seat-relative aim.
	UFUNCTION(BlueprintCallable, Category = "Input")
	void UpdateVehicleLook(bool bFreeLook, float deltaSeconds);

	FRotator GetVehicleAim() const { return FRotator(vehicleAimPitch, vehicleAimYaw, 0.0); }

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const
	{
		return firstPersonMesh;
	}

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const
	{
		return firstPersonCameraComponent;
	}

	/** Returns the mesh a weapon should hang on: a visible mesh retargeted from the animated one if it has the socket */
	USkeletalMeshComponent* GetWeaponAttachMesh(bool bFirstPerson, FName socket) const;
	void SetSensetivity(float newSesetivity);
protected:
	void PreInitializeComponents() override;

	/** Set up input action bindings */
	void SetupPlayerInputComponent(UInputComponent* playerInputComponent) override;

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& value);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoMove(float right, float forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpEnd();

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* jumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* moveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* lookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* mouseLookAction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USceneComponent> cameraRoot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float cameraSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float maxPitch = 80.0f;

	/** Maximum downward view in the driving pose, in degrees. The gun keeps its authored limit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "11", ClampMax = "80", Units = "deg"))
	float driverLookDown = 55.f;

	float cameraPitch = 0.0f;
	float vehicleAimPitch = 0.0f;
	/** Driver view only. ADS and weapon animation retain their original yaw range. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "92", ClampMax = "170", Units = "deg"))
	float driverLookRight = 145.f;

	float vehicleAimYaw = 0.f;
	float vehicleCameraYaw = 0.0f;
	bool bLookingAround = false;
	FRotator freeLookOffset = FRotator::ZeroRotator;
	void ApplyVehicleLook();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UGVehicleCombatComponent> combatComponent;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UBoxComponent> combatBody;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UBoxComponent> combatHead;

private:
	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* firstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* firstPersonCameraComponent;
};
