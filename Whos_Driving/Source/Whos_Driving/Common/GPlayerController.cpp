#include "GPlayerController.h"
#include "GInteractionFeedback.h"
#include "GPlayerCar.h"
#include "GVehicleSeatComponent.h"
#include "GVehicleWeapon.h"
#include "GVehicleSeatingComponent.h"
#include "GVehicleCombatComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Whos_DrivingCharacter.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GBoxComponent.h"
#include "GGameState.h"
#include "DrawDebugHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Vehicle/Components/GVehicleModuleComponent.h"
#include "GSkillCheckDataAsset.h"
#include "Whos_DrivingGameMode.h"
#include "UObject/ConstructorHelpers.h"
#include "GAudioManagerSubsystem.h"

AGPlayerController::AGPlayerController()
{
	bAutoManageActiveCameraTarget = false;
	static ConstructorHelpers::FObjectFinder<UInputAction> windowToggle(
		TEXT("/Game/Input/Gameplay/IA_WindowToggle"));
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> seatedCombat(
		TEXT("/Game/Input/Gameplay/IMC_SeatedCombat"));
	windowToggleAction = windowToggle.Object;
	seatedCombatMappingContext = seatedCombat.Object;
}

void AGPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGPlayerController, driverCharacter);
	DOREPLIFETIME(AGPlayerController, seatedVehicle);
}

void AGPlayerController::BeginPlay()
{
	Super::BeginPlay();
	TObjectPtr<UGGIWhosDriving> GI = GetWorld()->GetGameInstance<UGGIWhosDriving>();
	skillCheckData = skillCheckDataCoop;
	if (GI)
	{
		if (GI->singlePlayer)
		{
			skillCheckData = skillCheckDataSingle;
			UE_LOG(LogTemp, Error, TEXT("SWITCHING TO SINGLEPLAYER DA in player controller"));
		}
	}
	pauseToggled = false;
	bShowMouseCursor = false;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	if (ULocalPlayer* localPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (vehicleMappingContext)
			{
				subsystem->AddMappingContext(vehicleMappingContext, 0);
			}
			if (mouseLookMappingContext)
			{
				subsystem->AddMappingContext(mouseLookMappingContext, 1);
			}
			if (PauseMappingContext) {
				subsystem->AddMappingContext(PauseMappingContext, 3);
			}
		}
	}
	RefreshVehicleView();
}

void AGPlayerController::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	if (interactionFeedback)
	{
		interactionFeedback->RemovePrompt();
	}
	if (HasAuthority() && IsValid(seatedVehicle))
	{
		seatedVehicle->GetSeatingComponent()->RemovePlayer(this, true);
	}
	GetWorld()->GetTimerManager().ClearTimer(reviveTimer);
	reviveTarget.Reset();
	Super::EndPlay(endPlayReason);
}

void AGPlayerController::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	if (!IsLocalController())
	{
		return;
	}

	FName moduleId = NAME_None;
	float currentHpInPercentage = 0.0f;
	EGModuleState moduleState = EGModuleState::Full;
	int32 actualRepairCost = 0;
	lookedAtModule = !bSkillCheckActive && !bKnockedOut ? FindLookedAtModule() : nullptr;
	const bool bFoundModule = GetModuleInfo(lookedAtModule.Get(), moduleId, currentHpInPercentage, moduleState, actualRepairCost);
	currentModule = moduleId;
	if (bFoundModule)
	{
		OnModuleInfoUpdated.Broadcast(moduleId, currentHpInPercentage, moduleState, actualRepairCost);
	}
	bIsLookingOnModule = bFoundModule;
	UpdateInteractionFeedback();
	// WBP_ModuleStatus and the interaction prompt share the same space under the reticle.
	const bool showStatus = bFoundModule && !(interactionFeedback && interactionFeedback->HasVisiblePrompt());
	if (bModuleStatusVisible != showStatus)
	{
		bModuleStatusVisible = showStatus;
		OnLookingModuleChanged(showStatus);
	}
}

void AGPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* enhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (enhancedInput)
	{
		enhancedInput->BindAction(lookAction.Get(), ETriggerEvent::Triggered, this, &AGPlayerController::LookInput);
	}
	if (!enhancedInput)
	{
		return;
	}
	if (repairAction)
	{
		enhancedInput->BindAction(repairAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::TryToCallSkillcheck);
	}
	if (triggerPauseAction)
	{
		enhancedInput->BindAction(triggerPauseAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::ShowPauseMenu);
	}
	if (interactAction)
	{
		enhancedInput->BindAction(interactAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestLookedAtSeat);
	}
	if (exitVehicleAction)
	{
		enhancedInput->BindAction(exitVehicleAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestVehicleExit);
	}
	for (int32 weaponIndex = 0; weaponIndex < weaponSelectActions.Num(); ++weaponIndex)
	{
		if (weaponSelectActions[weaponIndex])
		{
			enhancedInput->BindAction(weaponSelectActions[weaponIndex].Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestWeapon, weaponIndex);
		}
	}
	if (windowToggleAction)
	{
		enhancedInput->BindAction(windowToggleAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestWindowToggle);
	}
	if (fireAction)
	{
		enhancedInput->BindAction(fireAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestFireStart);
	}
	if (aimAction)
	{
		enhancedInput->BindAction(aimAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestAimStart);
	}
	if (reloadAction)
	{
		enhancedInput->BindAction(reloadAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestReload);
	}
	if (fireModeAction)
	{
		enhancedInput->BindAction(fireModeAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestFireMode);
	}
	if (previousTrackAction)
	{
		enhancedInput->BindAction(previousTrackAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestPreviousTrack);
	}
	if (nextTrackAction)
	{
		enhancedInput->BindAction(nextTrackAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestNextTrack);
	}
	if (fireAction)
	{
		enhancedInput->BindAction(fireAction.Get(), ETriggerEvent::Completed, this, &AGPlayerController::RequestFireStop);
		enhancedInput->BindAction(fireAction.Get(), ETriggerEvent::Canceled, this, &AGPlayerController::RequestFireStop);
	}
	if (aimAction)
	{
		enhancedInput->BindAction(aimAction.Get(), ETriggerEvent::Completed, this, &AGPlayerController::RequestAimStop);
		enhancedInput->BindAction(aimAction.Get(), ETriggerEvent::Canceled, this, &AGPlayerController::RequestAimStop);
	}
	if (reviveAction)
	{
		enhancedInput->BindAction(reviveAction.Get(), ETriggerEvent::Started, this, &AGPlayerController::RequestRevive);
		enhancedInput->BindAction(reviveAction.Get(), ETriggerEvent::Completed, this, &AGPlayerController::RequestReviveStop);
		enhancedInput->BindAction(reviveAction.Get(), ETriggerEvent::Canceled, this, &AGPlayerController::RequestReviveStop);
	}
}

void AGPlayerController::TryToCallSkillcheck()
{
	if (!bRepairPromptVisible || !CanRepairCurrentModule() || FindLookedAtModule() != lookedAtModule.Get())
	{
		return;
	}

	AGPlayerCar* car = GetSeatedVehicle();
	UGVehicleModuleComponent* moduleComp = car->GetModuleComponent();
	UGVehicleModule* module = moduleComp->FindModule(currentModule);
	if (!module)
	{
		return;
	}

	int32 cycleCount = (module->IsDestroyed()) ? skillCheckData->TotalCyclesForDestroyedState : skillCheckData->TotalCyclesForModuleInRepairState;
	float healthPercent = module->GetHealthAsPercentage();
	float healthAlpha = FMath::Clamp(healthPercent / 100.0f, 0.0f, 1.0f);
	float goodZoneWidth = skillCheckData->BaseGoodZoneWidth + (skillCheckData->MaxHealthBonusWidth * healthAlpha);
	CallSkillcheck(cycleCount, goodZoneWidth);
}
   
void AGPlayerController::LookInput(const FInputActionValue& value)
{
	AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	if (character)
	{
		const FVector2D lookAxis = value.Get<FVector2D>();
		character->UpdateVehicleLook(IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt), 0.0f);
		character->DoAim(lookAxis.X, lookAxis.Y);
	}
}
bool AGPlayerController::CanRepairCurrentModule() const
{
	const UGBoxComponent* hitBox = lookedAtModule.Get();
	if (bSkillCheckActive || bKnockedOut || !skillCheckData || !hitBox
		|| hitBox->GetOwner() != seatedVehicle || currentModule.IsNone())
	{
		return false;
	}

	if (!CanRepairModuleFromCurrentSeat(currentModule))
	{
		return false;
	}
	if (!GetWorld()->GetGameState<AGGameState>())
	{
		return false;
	}

	if (AGPlayerCar* car = GetSeatedVehicle())
	{
		if (UGVehicleModuleComponent* moduleComp = car->GetModuleComponent())
		{
			if (UGVehicleModule* module = moduleComp->FindModule(currentModule))
			{
				return module->CanRepair();
			}
		}
	}
	return false;
}

void AGPlayerController::StartSkillCheck()
{
	ULocalPlayer* localPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!subsystem || bSkillCheckActive || !CanRepairCurrentModule())
	{
		return;
	}
	bSkillCheckActive = true;
	skillCheckVehicle = seatedVehicle;
	skillCheckModule = currentModule;
	if (interactionFeedback)
	{
		interactionFeedback->Clear();
	}
	subsystem->AddMappingContext(skillcheckMappingContext, 10);
	subsystem->RemoveMappingContext(vehicleMappingContext);
	subsystem->RemoveMappingContext(mouseLookMappingContext);
	subsystem->RemoveMappingContext(gameplayMappingContext);
	RefreshSeatedCombatInput(*subsystem);
}

void AGPlayerController::EndSkillCheck(bool bSuccess)
{
	if (!bSkillCheckActive)
	{
		return;
	}
	bSkillCheckActive = false;
	ULocalPlayer* localPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!subsystem)
	{
		return;
	}
	subsystem->RemoveMappingContext(skillcheckMappingContext);
	if (!bKnockedOut)
	{
		subsystem->AddMappingContext(mouseLookMappingContext, 1);
		RefreshVehicleView();
	}
	const FName repairModule = skillCheckModule;
	skillCheckModule = NAME_None;
	const bool bCanFinish = !bKnockedOut && skillCheckVehicle.IsValid() && skillCheckVehicle.Get() == seatedVehicle;
	skillCheckVehicle.Reset();
	if (bCanFinish && bSuccess)
	{
		ServerRequestRepair(repairModule);
		OnSkillCheckSuccess.Broadcast();
	}
	else if (bCanFinish)
	{
		FailSkillCheck(repairModule);
	}
}
 
void AGPlayerController::ServerRequestRepair_Implementation(const FName& moduleId)
{
	if (!CanRepairModuleFromCurrentSeat(moduleId))
	{
		return;
	}
	AGPlayerCar* car = GetSeatedVehicle();
	UGVehicleModuleComponent* moduleComp = car->GetModuleComponent();
	if (UGVehicleModule* module = moduleComp->FindModule(moduleId))
	{
		if (module->CanRepair())
		{
			const UGVehicleSeatingComponent* seating = seatedVehicle->GetSeatingComponent();
			bool bSuccessRepair = car->RepairModuleFromSeat(seating->GetCharacterSeat(driverCharacter), moduleId);
			if (!bSuccessRepair)
			{
				GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Red, TEXT("FAIL REPAIR AFTER SKILLCHECK"));
			}
		}
	}
}

void AGPlayerController::FailSkillCheck(const FName& moduleId)
{
	AGPlayerCar* car = GetSeatedVehicle();
	UGVehicleModuleComponent* moduleComponent = car->GetModuleComponent();
	if (UGVehicleModule* module = moduleComponent->FindModule(moduleId))
	{
		if (!module->IsDestroyed())
		{
			car->FailureSkillCheck(moduleId);
		}
	}
}

bool AGPlayerController::CanRepairModuleFromCurrentSeat(FName moduleId) const
{
	if (!IsVehicleOccupant())
	{
		return false;
	}
	const UGVehicleSeatingComponent* seating = seatedVehicle->GetSeatingComponent();
	return seating->CanRepairModuleFromSeat(seating->GetCharacterSeat(driverCharacter), moduleId);
}

void AGPlayerController::ServerRequestModuleRepair_Implementation(FName moduleId)
{
	const float now = GetWorld()->GetTimeSeconds();
	if (now - lastRepairRequestTime < 0.15f || !IsVehicleOccupant())
	{
		return;
	}
	lastRepairRequestTime = now;
	const int32 seatIndex = seatedVehicle->GetSeatingComponent()->GetCharacterSeat(driverCharacter);
	const bool bRepaired = seatedVehicle->RepairModuleFromSeat(seatIndex, moduleId);
	UE_LOG(LogTemp, Display, TEXT("Repair request: controller=%s seat=%d module=%s repaired=%d"),
		*GetName(), seatIndex, *moduleId.ToString(), bRepaired);
}

void AGPlayerController::SetDriverCharacter(AWhos_DrivingCharacter* newDriver)
{
	if (HasAuthority())
	{
		driverCharacter = newDriver;
		ForceNetUpdate();
	}

	RefreshVehicleView();
}

void AGPlayerController::SetVehicleContext(AGPlayerCar* vehicle, AWhos_DrivingCharacter* character)
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("don't have authority to AGPlayerController::SetVehicleContext"));
		return;
	}
	seatedVehicle = vehicle;
	driverCharacter = character;
	if (IsValid(character))
	{
		character->SetOwner(this);
		if (IsValid(character->GetCombatComponent()))
		{
			character->GetCombatComponent()->BindKnockoutDelegate(this);
			character->GetCombatComponent()->BindReviveDelegate(this);
		}
		character->ForceNetUpdate();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("character invalid in AGPlayerController::SetVehicleContext"));
	}

	ForceNetUpdate();
	RefreshVehicleView();
}

AWhos_DrivingCharacter* AGPlayerController::GetDriverCharacter() const
{
	return driverCharacter;
}

AGPlayerCar* AGPlayerController::GetSeatedVehicle() const
{
	return seatedVehicle;
}

void AGPlayerController::OnRep_VehicleContext()
{
	RefreshVehicleView();
}

void AGPlayerController::OnRep_Pawn()
{
	Super::OnRep_Pawn();
	RefreshVehicleView();
}

void AGPlayerController::RefreshVehicleView()
{
	if (IsLocalController())
	{
		if (ULocalPlayer* localPlayer = GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* input = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				RefreshSeatedCombatInput(*input);
				if (!bSkillCheckActive && !bKnockedOut)
				{
					if (gameplayMappingContext && !input->HasMappingContext(gameplayMappingContext))
					{
						input->AddMappingContext(gameplayMappingContext, 2);
					}
					if (!bForceVehicleInputDisable)
					{
						UInputMappingContext* activeContext = seatedVehicle ? vehicleMappingContext.Get() : walkingMappingContext.Get();
						UInputMappingContext* inactiveContext = seatedVehicle ? walkingMappingContext.Get() : vehicleMappingContext.Get();
						if (inactiveContext)
						{
							input->RemoveMappingContext(inactiveContext);
						}
						if (activeContext)
						{
							input->AddMappingContext(activeContext, 0);
						}
					}
				}
			}
		}
		AActor* target = seatedVehicle && driverCharacter ? static_cast<AActor*>(driverCharacter) : GetPawn();
		if (IsValid(target))
		{
			SetViewTarget(target);
		}
	}
	// Tracked on every controller, so the HUD getters also answer on the server.
	RefreshCombatSource();
}

void AGPlayerController::RefreshSeatedCombatInput(UEnhancedInputLocalPlayerSubsystem& input)
{
	if (!seatedCombatMappingContext)
	{
		return;
	}
	const bool bShouldMap = IsValid(seatedVehicle) && !bSkillCheckActive && !bKnockedOut;
	const bool bIsMapped = input.HasMappingContext(seatedCombatMappingContext);
	if (bShouldMap && !bIsMapped)
	{
		input.AddMappingContext(seatedCombatMappingContext, 3);
	}
	else if (!bShouldMap && bIsMapped)
	{
		input.RemoveMappingContext(seatedCombatMappingContext);
	}
}

void AGPlayerController::RefreshCombatSource()
{
	// On a client the character reference replicates after BeginPlay, so the HUD binds to this controller
	// and the controller follows the character through OnRep_VehicleContext and OnRep_Pawn.
	AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	UGVehicleCombatComponent* combat = IsValid(character) ? character->GetCombatComponent() : nullptr;
	if (combatSource.Get() == combat)
	{
		return;
	}
	if (combatSource.IsValid())
	{
		combatSource->OnWeaponAmmoChanged.RemoveDynamic(this, &AGPlayerController::HandleWeaponAmmoChanged);
		combatSource->OnHealthUpdate.RemoveDynamic(this, &AGPlayerController::HandleHealthChanged);
	}
	combatSource = combat;
	if (combat)
	{
		combat->OnWeaponAmmoChanged.AddDynamic(this, &AGPlayerController::HandleWeaponAmmoChanged);
		combat->OnHealthUpdate.AddDynamic(this, &AGPlayerController::HandleHealthChanged);
	}
	OnWeaponAmmoChanged.Broadcast();
	float health = 0.0f;
	float maxHealth = 0.0f;
	if (GetCurrentHealth(health, maxHealth))
	{
		OnHealthChanged.Broadcast(health, maxHealth);
	}
}

void AGPlayerController::HandleWeaponAmmoChanged()
{
	OnWeaponAmmoChanged.Broadcast();
}

void AGPlayerController::HandleHealthChanged(float health, float maxHealth)
{
	OnHealthChanged.Broadcast(health, maxHealth);
}

bool AGPlayerController::GetCurrentWeaponAmmo(int32& outMagazineAmmo, int32& outReserveAmmo) const
{
	outMagazineAmmo = 0;
	outReserveAmmo = 0;
	return combatSource.IsValid() && combatSource->GetCurrentWeaponAmmo(outMagazineAmmo, outReserveAmmo);
}

bool AGPlayerController::GetCurrentHealth(float& outHealth, float& outMaxHealth) const
{
	outHealth = 0.0f;
	outMaxHealth = 0.0f;
	if (!combatSource.IsValid())
	{
		return false;
	}
	outHealth = combatSource->GetHealth();
	outMaxHealth = combatSource->maxHealth;
	return true;
}

void AGPlayerController::RequestLookedAtSeat()
{
	if (!IsLocalController() || bSkillCheckActive || bKnockedOut || bRepairPromptVisible || FindReviveTarget())
	{
		return;
	}
	FVector origin;
	FRotator rotation;
	GetPlayerViewPoint(origin, rotation);
	if (const AGVehicleWeapon* weapon = FindWeaponForAmmoRefill(origin, rotation.Vector()))
	{
		if (weapon->CanRefillAmmo())
		{
			const FTransform& vehicleTransform = seatedVehicle->GetActorTransform();
			ServerRequestAmmoRefill(seatedVehicle, vehicleTransform.InverseTransformPosition(origin),
				vehicleTransform.InverseTransformVectorNoScale(rotation.Vector()));
		}
		return;
	}
	FHitResult hit;
	if (TraceSeatOrRadio(hit, origin, rotation.Vector()))
	{
		UGVehicleSeatComponent* seat = Cast<UGVehicleSeatComponent>(hit.GetComponent());
		AGPlayerCar* vehicle = Cast<AGPlayerCar>(hit.GetActor());
		const FTransform& vehicleTransform = vehicle->GetActorTransform();
		FVector locOrigin= vehicleTransform.InverseTransformPosition(origin);
		FVector locaRotation = vehicleTransform.InverseTransformVectorNoScale(rotation.Vector());
		if (hit.GetComponent() == vehicle->GetRadioComponent())
		{
			ServerRadioCommand(vehicle, EGVehicleRadioCommand::Toggle, locOrigin, locaRotation);
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("Seat selection hit: actor=%s component=%s"), *GetNameSafe(hit.GetActor()), *GetNameSafe(hit.GetComponent()));
		if (seat)
		{
			ServerRequestVehicleSeat(vehicle, static_cast<int32>(seat->seatId), locOrigin, locaRotation);
		}
	}
}

void AGPlayerController::ServerRequestAmmoRefill_Implementation(AGPlayerCar* vehicle,
	FVector_NetQuantize localViewOrigin, FVector_NetQuantizeNormal localViewDirection)
{
	const float now = GetWorld()->GetTimeSeconds();
	if (!IsValid(vehicle) || vehicle != seatedVehicle || !IsVehicleOccupant() ||
		now - lastAmmoRefillRequestTime < 0.15f)
	{
		return;
	}
	lastAmmoRefillRequestTime = now;
	// Trace in the server's current car transform even if the car moved while the request was in flight.
	const FTransform& vehicleTransform = vehicle->GetActorTransform();
	if (AGVehicleWeapon* weapon = FindWeaponForAmmoRefill(vehicleTransform.TransformPosition(localViewOrigin),
		vehicleTransform.TransformVectorNoScale(localViewDirection)))
	{
		weapon->RefillAmmo();
		OnAmmoResupplied.Broadcast();
	}
}

void AGPlayerController::ServerRequestVehicleSeat_Implementation(AGPlayerCar* vehicle, int32 seatIndex,
	FVector_NetQuantize viewOrigin, FVector_NetQuantizeNormal viewDirection)
{

	const float now = GetWorld()->GetTimeSeconds();
	if (now - lastSeatRequestTime < 0.15f || !IsValid(vehicle))
	{
		return;
	}
	const FTransform& vehicleTransform = vehicle->GetActorTransform();
	const FVector origin = vehicleTransform.TransformPosition(viewOrigin);
	const FVector direction = vehicleTransform.TransformVectorNoScale(viewDirection).GetSafeNormal();
	lastSeatRequestTime = now;
	const bool bAccepted = vehicle->GetSeatingComponent()->RequestSeat(this, seatIndex, origin, direction);
	UE_LOG(LogTemp, Display, TEXT("Seat request: authority=%d controller=%s seat=%d accepted=%d origin=%s"),
		HasAuthority(), *GetName(), seatIndex, bAccepted, *origin.ToString());
}

void AGPlayerController::RequestVehicleExit()
{
	if (IsLocalController())
	{
		ServerRequestVehicleExit();
	}
}

void AGPlayerController::RequestPreviousTrack()
{
	if (IsLocalController() && seatedVehicle)
	{
		ServerRadioCommand(seatedVehicle, EGVehicleRadioCommand::Previous, FVector::ZeroVector, FVector::ForwardVector);
	}
}

void AGPlayerController::RequestNextTrack()
{
	if (IsLocalController() && seatedVehicle)
	{
		ServerRadioCommand(seatedVehicle, EGVehicleRadioCommand::Next, FVector::ZeroVector, FVector::ForwardVector);
	}
}

void AGPlayerController::HandleKnockout()
{
	if (!HasAuthority())
	{
		return;
	}
	ClientHandleKnockout();
	AWhos_DrivingGameMode* gameMode = GetWorld()->GetAuthGameMode<AWhos_DrivingGameMode>();
	gameMode->CheckAllPlayersKnockedOut();
}

void AGPlayerController::HandleRevive()
{
	if (!HasAuthority())
	{
		return;
	}
	ClientHandleRevive();
}

void AGPlayerController::ClientHandleKnockout_Implementation()
{
	if (!IsLocalController())
	{
		return;
	}
	bKnockedOut = true;
	if (interactionFeedback)
	{
		interactionFeedback->Clear();
	}
	ULocalPlayer* localPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	subsystem->RemoveMappingContext(gameplayMappingContext);
	subsystem->RemoveMappingContext(vehicleMappingContext);
	subsystem->RemoveMappingContext(skillcheckMappingContext);
	RefreshSeatedCombatInput(*subsystem);
}

void AGPlayerController::ClientHandleRevive_Implementation()
{
	if (!IsLocalController())
	{
		return;
	}
	bKnockedOut = false;
	ULocalPlayer* localPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (bSkillCheckActive)
	{
		subsystem->AddMappingContext(skillcheckMappingContext, 10);
	}
	else
	{
		subsystem->AddMappingContext(mouseLookMappingContext, 1);
	}
	RefreshVehicleView();
}

void AGPlayerController::ExecDamageSelf(float amount)
{
	if (HasAuthority())
	{
		ServerExecDamageSelf_Implementation(amount);
	}
	else
	{
		ServerExecDamageSelf(amount);
	}
}

void AGPlayerController::ServerExecDamageSelf_Implementation(float amount)
{
	if (!FMath::IsFinite(amount) || amount <= 0.0f)
	{
		return;
	}

	AWhos_DrivingCharacter* targetActor = GetDriverCharacter();

	if (!IsValid(targetActor))
	{
		return;
	}

	UGVehicleCombatComponent* combat = targetActor->GetCombatComponent();

	if (!IsValid(combat))
	{
		return;
	}

	combat->ApplyDamage(amount, this);
}

bool AGPlayerController::IsVehicleOccupant() const
{
	if (!IsValid(seatedVehicle) || !IsValid(driverCharacter) || driverCharacter->GetOwner() != this)
	{
		return false;
	}
	const int32 seatIndex = seatedVehicle->GetSeatingComponent()->GetCharacterSeat(driverCharacter);
	return seatIndex != INDEX_NONE && GetPawn() == (seatIndex == 0 ? static_cast<APawn*>(seatedVehicle) : driverCharacter.Get())
		&& seatedVehicle->GetSeatingComponent()->GetSeatState(seatIndex).playerState == PlayerState;
}

bool AGPlayerController::IsRadioTargetValid(AGPlayerCar* vehicle, const FVector& origin, const FVector& direction) const
{
	const AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	if (!IsValid(vehicle) || !IsValid(character) || (seatedVehicle && (seatedVehicle != vehicle || !IsVehicleOccupant()))
		|| origin.ContainsNaN() || direction.ContainsNaN() || !direction.IsNormalized()
		|| FVector::DistSquared(origin, character->GetActorLocation()) > FMath::Square(150.0f))
	{
		return false;
	}
	FCollisionQueryParams query(SCENE_QUERY_STAT(VehicleRadioSelection), false, character);
	if (seatedVehicle)
	{
		UGVehicleSeatingComponent* seating = vehicle->GetSeatingComponent();
		query.AddIgnoredComponent(seating->GetSeatComponent(seating->GetCharacterSeat(driverCharacter)));
	}
	FHitResult hit;
	if (!GetWorld()->LineTraceSingleByChannel(hit, origin, origin + direction * 500.0f, ECC_GameTraceChannel1, query)
		|| hit.GetComponent() != vehicle->GetRadioComponent())
	{
		return false;
	}
	FCollisionQueryParams visibility(SCENE_QUERY_STAT(VehicleRadioVisibility), false, character);
	if (seatedVehicle == vehicle)
	{
		visibility.AddIgnoredActor(vehicle);
	}
	FHitResult obstruction;
	return !GetWorld()->LineTraceSingleByChannel(obstruction, origin, hit.ImpactPoint, ECC_Visibility, visibility);
}

void AGPlayerController::ServerRadioCommand_Implementation(AGPlayerCar* vehicle, EGVehicleRadioCommand command,
	FVector_NetQuantize viewOrigin, FVector_NetQuantizeNormal viewDirection)
{

	const float now = GetWorld()->GetTimeSeconds();
	if (!IsValid(vehicle) || now - lastRadioRequestTime < 0.2f)
	{
		return;
	}
	const FTransform& vehicleTransform = vehicle->GetActorTransform();
	const FVector origin = vehicleTransform.TransformPosition(viewOrigin);
	const FVector direction = vehicleTransform.TransformVectorNoScale(viewDirection).GetSafeNormal();
	lastRadioRequestTime = now;
	const bool bAllowed = command == EGVehicleRadioCommand::Toggle
		? IsRadioTargetValid(vehicle, origin, direction)
		: (command == EGVehicleRadioCommand::Previous || command == EGVehicleRadioCommand::Next)
			&& vehicle == seatedVehicle && IsVehicleOccupant();
	if (bAllowed)
	{
		vehicle->GetRadioComponent()->ExecuteCommand(command);
	}
}

void AGPlayerController::ServerRequestVehicleExit_Implementation()
{
	for (TActorIterator<AGPlayerCar> iterator(GetWorld()); iterator; ++iterator)
	{
		if (iterator->GetSeatingComponent()->CancelTransition(this))
		{
			return;
		}
	}
	if (IsValid(seatedVehicle))
	{
		seatedVehicle->GetSeatingComponent()->RequestExit(this);
	}
}

UGVehicleCombatComponent* AGPlayerController::GetOwnedCombat() const
{
	AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	if (!IsValid(character) || character->GetOwner() != this)
	{
		return nullptr;
	}
	if (seatedVehicle && GetPawn() != seatedVehicle && GetPawn() != character)
	{
		return nullptr;
	}
	return character->GetCombatComponent();
}

void AGPlayerController::RequestWeapon(int32 weaponIndex)
{
	if (IsLocalController())
	{
		ServerSelectWeapon(weaponIndex);
	}
}
void AGPlayerController::RequestWindowLeft()
{
	if (IsLocalController())
	{
		if (UGVehicleCombatComponent* combat = GetOwnedCombat())
		{
			ServerCombatAction(EGCombatAction::WindowLeft, combat->GetAimDirection());
		}
	}
}
void AGPlayerController::RequestWindowRight()
{
	if (IsLocalController())
	{
		if (UGVehicleCombatComponent* combat = GetOwnedCombat())
		{
			ServerCombatAction(EGCombatAction::WindowRight, combat->GetAimDirection());
		}
	}
}

void AGPlayerController::RequestWindowToggle()
{
	if (IsLocalController() && IsValid(seatedVehicle) && !bSkillCheckActive && !bKnockedOut)
	{
		ServerCombatAction(EGCombatAction::WindowToggle, FVector::ForwardVector);
	}
}

void AGPlayerController::RequestFireStart()
{
	if (IsLocalController() && !bForceFireInputDisable)
	{
		if (UGVehicleCombatComponent* combat = GetOwnedCombat())
		{
			// Use the same current camera direction as continuous aim updates.
			// PlayerCameraManager can still contain the preceding frame during input.
			ServerCombatAction(EGCombatAction::FireStart, combat->GetAimDirection());
		}
	}
}
void AGPlayerController::RequestFireStop()
{
	if (IsLocalController())
	{
		ServerCombatAction(EGCombatAction::FireStop, FVector::ForwardVector);
	}
}
void AGPlayerController::RequestAimStart()
{
	if (IsLocalController())
	{
		ServerCombatAction(EGCombatAction::AimStart, FVector::ForwardVector);
	}
}
void AGPlayerController::RequestAimStop()
{
	if (IsLocalController())
	{
		ServerCombatAction(EGCombatAction::AimStop, FVector::ForwardVector);
	}
}
void AGPlayerController::RequestReload()
{
	if (IsLocalController())
	{
		ServerCombatAction(EGCombatAction::Reload, FVector::ForwardVector);
	}
}
void AGPlayerController::RequestFireMode()
{
	if (IsLocalController())
	{
		ServerCombatAction(EGCombatAction::ChangeFireMode, FVector::ForwardVector);
	}
}

void AGPlayerController::RequestRevive()
{
	if (AWhos_DrivingCharacter* targetPlayer = FindReviveTarget())
	{
		ServerRequestRevive(targetPlayer);
	}
}

void AGPlayerController::RequestReviveStop()
{
	if (IsLocalController())
	{
		ServerCancelRevive();
	}
}

void AGPlayerController::ServerCancelRevive_Implementation()
{
	GetWorld()->GetTimerManager().ClearTimer(reviveTimer);
	reviveTarget.Reset();
}

void AGPlayerController::ServerRequestRevive_Implementation(AWhos_DrivingCharacter* targetPlayer)
{
	if (GetWorld()->GetTimerManager().IsTimerActive(reviveTimer))
	{
		return;
	}
	AWhos_DrivingCharacter* reviverCharacter = driverCharacter;
	if (!IsValid(reviverCharacter) || reviverCharacter == targetPlayer)
	{
		return;
	}
	UGVehicleCombatComponent* targetCombat = targetPlayer->GetCombatComponent();
	reviveTarget = targetPlayer;
	const float reviveDuration = targetCombat->GetReviveTimeSeconds();
	GetWorld()->GetTimerManager().SetTimer(reviveTimer, this, &AGPlayerController::CompleteRevive, reviveDuration, false);
}

void AGPlayerController::CompleteRevive()
{
	AWhos_DrivingCharacter* targetPlayer = reviveTarget.Get();
	reviveTarget.Reset();
	UGVehicleCombatComponent* combat = targetPlayer->GetCombatComponent();
	combat->Revive();
}


void AGPlayerController::ServerSelectWeapon_Implementation(int32 weaponIndex)
{
	if (UGVehicleCombatComponent* combat = GetOwnedCombat())
	{
		combat->SelectWeapon(weaponIndex);
	}
}

void AGPlayerController::ServerCombatAction_Implementation(EGCombatAction action, FVector_NetQuantizeNormal direction)
{
	UGVehicleCombatComponent* combat = GetOwnedCombat();
	if (!combat)
	{
		return;
	}
	switch (action)
	{
	case EGCombatAction::WindowLeft:
		combat->RequestWindowSide(true, direction);
		break;
	case EGCombatAction::WindowRight:
		combat->RequestWindowSide(false, direction);
		break;
	case EGCombatAction::WindowToggle:
		combat->RequestWindow(!combat->IsOutside());
		break;
	case EGCombatAction::FireStart:
		combat->SetTrigger(true, direction);
		break;
	case EGCombatAction::FireStop:
		combat->SetTrigger(false, direction);
		break;
	case EGCombatAction::AimStart:
		combat->SetAiming(true);
		break;
	case EGCombatAction::AimStop:
		combat->SetAiming(false);
		break;
	case EGCombatAction::Reload:
		combat->RequestReload();
		break;
	case EGCombatAction::ChangeFireMode:
		combat->ChangeFireMode();
		break;
	case EGCombatAction::Revive:
		break;
	default:
		break;
	}
}

void AGPlayerController::SendCombatView(const FVector& direction)
{
	if (IsLocalController() && GetWorld() && GetWorld()->GetTimeSeconds() - lastCombatViewTime >= 0.05f)
	{
		lastCombatViewTime = GetWorld()->GetTimeSeconds();
		ServerCombatView(direction);
	}
}

void AGPlayerController::ServerCombatView_Implementation(FVector_NetQuantizeNormal direction)
{
	if (UGVehicleCombatComponent* combat = GetOwnedCombat())
	{
		combat->UpdateView(direction);
	}
}


void AGPlayerController::ClientSetupLobbyInput_Implementation()
{
	//FInputModeGameAndUI inputMode;
	FInputModeGameOnly inputMode;
	this->bShowMouseCursor = false;
	this->SetInputMode(inputMode);
}

void AGPlayerController::RequestLevelEnd_Implementation()
{
	if (AWhos_DrivingGameMode* gm = GetWorld()->GetAuthGameMode<AWhos_DrivingGameMode>())
	{
		gm->OnLevelEnd();
	}
}

void AGPlayerController::RequestLevelReset_Implementation()
{
	if (AWhos_DrivingGameMode* gm = GetWorld()->GetAuthGameMode<AWhos_DrivingGameMode>())
	{
		gm->RestartCurrentLevel();
	}
}


void AGPlayerController::ShowPauseMenu()
{
	ULocalPlayer* localPlayer = GetLocalPlayer();
	if (pauseToggled)
	{
		FInputModeGameOnly InputMode;
		bShowMouseCursor = false;
		if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (mouseLookMappingContext)
			{
				subsystem->AddMappingContext(mouseLookMappingContext, 1);
			}
		}
		/*
		if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (vehicleMappingContext)
			{
				subsystem->AddMappingContext(vehicleMappingContext, 0);
			}
			
			if (gameplayMappingContext) {
				subsystem->AddMappingContext(gameplayMappingContext, 2);
			}
			if (skillcheckMappingContext) {
				subsystem->AddMappingContext(skillcheckMappingContext, 10);
			}
		}*/
		RefreshVehicleView();
		SetInputMode(InputMode);
	}
	else
	{
		FInputModeGameAndUI InputMode;
		bShowMouseCursor = true;
		if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (vehicleMappingContext)
			{
				subsystem->RemoveMappingContext(vehicleMappingContext);
			}
			if (mouseLookMappingContext)
			{
				subsystem->RemoveMappingContext(mouseLookMappingContext);
			}
			if (gameplayMappingContext) {
				subsystem->RemoveMappingContext(gameplayMappingContext);
			}
			if (skillcheckMappingContext) {
				subsystem->RemoveMappingContext(skillcheckMappingContext);
			}
		}
		SetInputMode(InputMode);
	}
	pauseToggled = !(pauseToggled);
	OnPauseCalled.Broadcast();
}

void AGPlayerController::LeaveRace_Implementation()
{
	if (UGGIWhosDriving* GI = GetGameInstance<UGGIWhosDriving>())
	{
		GI->LeaveSession();
	}
}


void AGPlayerController::DisableCarInput(UEnhancedInputLocalPlayerSubsystem* subsystem)
{
	if (vehicleMappingContext)
	{
		subsystem->RemoveMappingContext(vehicleMappingContext);
	}
}

void AGPlayerController::EnableCarInput(UEnhancedInputLocalPlayerSubsystem* subsystem)
{
	if (vehicleMappingContext)
	{
		subsystem->AddMappingContext(vehicleMappingContext, 0);
	}
}

void AGPlayerController::DisableGameplayInput(UEnhancedInputLocalPlayerSubsystem* subsystem)
{
	if (gameplayMappingContext)
	{
		subsystem->RemoveMappingContext(gameplayMappingContext);
	}
}

void AGPlayerController::EnableGameplayInput(UEnhancedInputLocalPlayerSubsystem* subsystem)
{
	if (gameplayMappingContext)
	{
		subsystem->AddMappingContext(gameplayMappingContext, 2);
	}
}

void AGPlayerController::HandleTutorialStarted()
{
	ULocalPlayer* localPlayer = GetLocalPlayer();
	if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		DisableGameplayInput(subsystem);
	}
	bForceFireInputDisable = true;
}

void AGPlayerController::HandleTutorialSeatStep()
{
	ULocalPlayer* localPlayer = GetLocalPlayer();
	if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		DisableCarInput(subsystem);
		EnableGameplayInput(subsystem);
	}
	bForceVehicleInputDisable = true;
}

void AGPlayerController::HandleTutorialKillStep()
{
	bForceFireInputDisable = false;
}

void AGPlayerController::HandleFinishTutorialStep()
{
	bForceVehicleInputDisable = false;
	ULocalPlayer* localPlayer = GetLocalPlayer();
	if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		EnableCarInput(subsystem);
	}
}

void AGPlayerController::HandleTutorialRepairTextStep()
{
	ULocalPlayer* localPlayer = GetLocalPlayer();
	if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		DisableGameplayInput(subsystem);
	}
}

void AGPlayerController::HandleTutorialRepairStep()
{
	ULocalPlayer* localPlayer = GetLocalPlayer();
	if (UEnhancedInputLocalPlayerSubsystem* subsystem = localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		EnableGameplayInput(subsystem);
	}
}

AWhos_DrivingCharacter* AGPlayerController::GetChar()
{
	AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	if (character)
	{
		return character;
	}
	return nullptr;
}
