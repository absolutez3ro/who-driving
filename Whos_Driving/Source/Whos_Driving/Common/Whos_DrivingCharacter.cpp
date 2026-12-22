// Copyright Epic Games, Inc. All Rights Reserved.

#include "Whos_DrivingCharacter.h"
#include "GPlayerCar.h"
#include "G_Robot_Animation.h"
#include "GVehicleCombatComponent.h"
#include "Components/BoxComponent.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GGIWhosDriving.h"
#include "enhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Whos_Driving.h"

AWhos_DrivingCharacter::AWhos_DrivingCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	// Create the first person mesh that will be viewed only by this character's owner
	firstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	firstPersonMesh->SetupAttachment(GetMesh());
	firstPersonMesh->SetOnlyOwnerSee(true);
	firstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	firstPersonMesh->SetCollisionProfileName(FName(TEXT("NoCollision")));

	// Create the Camera Component	

	cameraRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Camera Root"));
	cameraRoot->SetupAttachment(GetRootComponent());
	firstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	firstPersonCameraComponent->SetupAttachment(cameraRoot);
	firstPersonCameraComponent->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	firstPersonCameraComponent->bUsePawnControlRotation = false;
	firstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	firstPersonCameraComponent->bEnableFirstPersonScale = true;
	firstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	firstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
	combatComponent = CreateDefaultSubobject<UGVehicleCombatComponent>(TEXT("Vehicle Combat"));
	combatBody = CreateDefaultSubobject<UBoxComponent>(TEXT("Combat Body"));
	combatHead = CreateDefaultSubobject<UBoxComponent>(TEXT("Combat Head"));
	combatBody->SetupAttachment(GetMesh(), TEXT("spine_03"));
	combatHead->SetupAttachment(GetMesh(), TEXT("head"));
	combatBody->InitBoxExtent(FVector(20.0f, 27.0f, 28.0f));
	combatHead->InitBoxExtent(FVector(13.0f));
	for (UBoxComponent* hitBox : { combatBody.Get(), combatHead.Get() })
	{
		hitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		hitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		hitBox->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Block);
		hitBox->SetGenerateOverlapEvents(false);
	}
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	UGGIWhosDriving* GI = GetGameInstance<UGGIWhosDriving>();
	if (GI)
	{
		cameraSensitivity =GI->GetSaveManager()->gameSettings->sensetivity;
	}
}

void AWhos_DrivingCharacter::PreInitializeComponents()
{
	Super::PreInitializeComponents();

	// Hit detection must follow the visible chest and head when the waist extends.
	if (combatComponent->robotAnimations)
	{
		USkeletalMeshComponent* body = GetWeaponAttachMesh(false, TEXT("waist_tip"));
		if (body != GetMesh())
		{
			combatBody->AttachToComponent(body, FAttachmentTransformRules::KeepRelativeTransform, TEXT("spine_03"));
			combatHead->AttachToComponent(body, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
		}
	}

	// Fold any Blueprint camera offset into the pivot so pitch and yaw cannot move the eye.
	const FVector cameraOffset = firstPersonCameraComponent->GetRelativeLocation();
	cameraRoot->SetRelativeLocation(cameraRoot->GetRelativeTransform().TransformPosition(cameraOffset));
	firstPersonCameraComponent->SetRelativeLocation(FVector::ZeroVector);
}

float AWhos_DrivingCharacter::TakeDamage(float damageAmount, const FDamageEvent& damageEvent,
	AController* eventInstigator, AActor* damageCauser)
{
	return combatComponent->ApplyDamage(damageAmount, eventInstigator);
}

USkeletalMeshComponent* AWhos_DrivingCharacter::GetWeaponAttachMesh(bool bFirstPerson, FName socket) const
{
	USkeletalMeshComponent* animatedMesh = bFirstPerson ? firstPersonMesh : GetMesh();
	TArray<USceneComponent*> children;
	animatedMesh->GetChildrenComponents(false, children);
	for (USceneComponent* child : children)
	{
		USkeletalMeshComponent* visibleMesh = Cast<USkeletalMeshComponent>(child);
		if (visibleMesh && visibleMesh != firstPersonMesh && visibleMesh->DoesSocketExist(socket))
		{
			return visibleMesh;
		}
	}
	return animatedMesh;
}

void AWhos_DrivingCharacter::SetupPlayerInputComponent(UInputComponent* playerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* enhancedInputComponent = Cast<UEnhancedInputComponent>(playerInputComponent))
	{
		// Jumping
		enhancedInputComponent->BindAction(jumpAction, ETriggerEvent::Started, this, &AWhos_DrivingCharacter::DoJumpStart);
		enhancedInputComponent->BindAction(jumpAction, ETriggerEvent::Completed, this, &AWhos_DrivingCharacter::DoJumpEnd);

		// Moving
		enhancedInputComponent->BindAction(moveAction, ETriggerEvent::Triggered, this, &AWhos_DrivingCharacter::MoveInput);

		// Looking/Aiming
		enhancedInputComponent->BindAction(lookAction, ETriggerEvent::Triggered, this, &AWhos_DrivingCharacter::LookInput);
		enhancedInputComponent->BindAction(mouseLookAction, ETriggerEvent::Triggered, this, &AWhos_DrivingCharacter::LookInput);
	}
	else
	{
		UE_LOG(LogWhos_Driving, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AWhos_DrivingCharacter::MoveInput(const FInputActionValue& value)
{
	// get the Vector2D move axis
	FVector2D movementVector = value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(movementVector.X, movementVector.Y);

}

void AWhos_DrivingCharacter::LookInput(const FInputActionValue& value)
{
	// get the Vector2D look axis
	FVector2D lookAxisVector = value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(lookAxisVector.X, lookAxisVector.Y);

}

void AWhos_DrivingCharacter::DoAim(float yaw, float pitch)
{
	if (Cast<AGPlayerCar>(GetAttachParentActor()))
	{
		if (bLookingAround)
		{
			freeLookOffset.Yaw = FRotator::NormalizeAxis(freeLookOffset.Yaw + yaw * cameraSensitivity);
			freeLookOffset.Pitch += pitch * cameraSensitivity;
		}
		else
		{
			vehicleCameraYaw = FRotator::NormalizeAxis(vehicleCameraYaw + yaw * cameraSensitivity);
			cameraPitch += pitch * cameraSensitivity;
		}
		ApplyVehicleLook();
		return;
	}
	const FRotator actorRotation = GetActorRotation();
	const FRotator viewRotation(0.0f, actorRotation.Yaw + yaw * cameraSensitivity, 0.0f);
	if (Controller)
	{
		Controller->SetControlRotation(viewRotation);
	}
	SetActorRotation(viewRotation);
	cameraPitch = FMath::Clamp(cameraPitch + pitch * cameraSensitivity, -maxPitch, maxPitch);
	cameraRoot->SetRelativeRotation(FRotator(cameraPitch, 0.0f, 0.0f));
}

void AWhos_DrivingCharacter::ApplyVehicleLook()
{
	using Limits = UGRobotAnimationSet;
	if (combatComponent->robotAnimations && combatComponent->GetSeatIndex() == 0 &&
		combatComponent->GetWindowAlpha() < Limits::GripChangeAlpha)
	{
		const float maxViewYaw = combatComponent->IsAiming() ? Limits::MaxYaw
			: FMath::Clamp(driverLookRight, Limits::MaxYaw, 170.f);
		vehicleCameraYaw = FMath::Clamp(vehicleCameraYaw, Limits::MinYaw, maxViewYaw);
		vehicleAimYaw = FMath::Min(vehicleCameraYaw, Limits::MaxYaw);
		// Look down at the damage display without pushing the gun beyond its animation.
		const float minView = combatComponent->IsAiming() ? Limits::MinPitch
			: FMath::Min(Limits::MinPitch, -FMath::Min(driverLookDown, maxPitch));
		cameraPitch = FMath::Clamp(cameraPitch, minView, Limits::MaxPitch);
		vehicleAimPitch = FMath::Max(cameraPitch, Limits::MinPitch);
	}
	else
	{
		cameraPitch = FMath::Clamp(cameraPitch, -maxPitch, maxPitch);
		vehicleAimPitch = cameraPitch;
		vehicleAimYaw = vehicleCameraYaw;
	}
	freeLookOffset.Pitch = FMath::Clamp(freeLookOffset.Pitch, double(-maxPitch - cameraPitch), double(maxPitch - cameraPitch));
	cameraRoot->SetRelativeRotation(FRotator(cameraPitch, vehicleCameraYaw, 0.0) + freeLookOffset);
}

void AWhos_DrivingCharacter::UpdateVehicleLook(bool bFreeLook, float deltaSeconds)
{
	if (!Cast<AGPlayerCar>(GetAttachParentActor()))
	{
		return;
	}
	bLookingAround = bFreeLook;
	if (!bLookingAround && !freeLookOffset.IsZero())
	{
		const double decay = FMath::Exp(-18.0 * deltaSeconds);
		freeLookOffset *= decay;
		if (freeLookOffset.IsNearlyZero(0.05))
		{
			freeLookOffset = FRotator::ZeroRotator;
		}
	}
	// Reapply limits on returning from the window even without mouse motion.
	ApplyVehicleLook();
}

void AWhos_DrivingCharacter::ResetVehicleLook()
{
	bLookingAround = false;
	freeLookOffset = FRotator::ZeroRotator;
	vehicleCameraYaw = 0.0f;
	vehicleAimYaw = 0.f;
	vehicleAimPitch = 0.0f;
	cameraPitch = 0.0f;
	cameraRoot->SetRelativeRotation(FRotator::ZeroRotator);
}

void AWhos_DrivingCharacter::DoMove(float right, float forward)
{
	if (Cast<AGPlayerCar>(GetAttachParentActor()))
	{
		return;
	}
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), right);
		AddMovementInput(GetActorForwardVector(), forward);
	}
}

void AWhos_DrivingCharacter::DoJumpStart()
{
	if (!Cast<AGPlayerCar>(GetAttachParentActor()))
	{
		Jump();
	}
}

void AWhos_DrivingCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AWhos_DrivingCharacter::SetSensetivity(float newSesetivity)
{
	cameraSensitivity = newSesetivity;
}
