#include "GPlayerController.h"

#include "GBoxComponent.h"
#include "GInteractionFeedback.h"
#include "GGameState.h"
#include "GVehicleModuleComponent.h"
#include "GPlayerCar.h"
#include "GVehicleCombatComponent.h"
#include "GVehicleSeatComponent.h"
#include "GVehicleSeatingComponent.h"
#include "GVehicleWeapon.h"
#include "Whos_DrivingCharacter.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"

#define LOCTEXT_NAMESPACE "VehicleInteractions"

namespace
{
	UMeshComponent* FindInteractionMesh(const AActor& actor, const FName name)
	{
		TInlineComponentArray<UMeshComponent*> meshes(&actor);
		for (UMeshComponent* mesh : meshes)
		{
			if (mesh->GetFName() == name && mesh->IsVisible() && !mesh->bHiddenInGame && mesh->GetNumMaterials() > 0)
			{
				return mesh;
			}
		}
		return nullptr;
	}

	FName GetRepairMeshName(FName moduleId)
	{
		static const TMap<FName, FName> meshNames = {
			{ TEXT("Wheel_0"), TEXT("partFrontLeftWheel") },
			{ TEXT("Wheel_1"), TEXT("partFrontRightWheel") },
			{ TEXT("Wheel_2"), TEXT("partRearLeftWheel") },
			{ TEXT("Wheel_3"), TEXT("partRearRightWheel") },
			{ TEXT("Steering_Wheel"), TEXT("partSteeringWheel") },
			{ TEXT("Engine"), TEXT("partEngine") },
			{ TEXT("Electrician"), TEXT("partElectrician") }
		};
		if (const FName* meshName = meshNames.Find(moduleId))
		{
			return *meshName;
		}
		return moduleId;
	}

	FName GetSeatMeshName(EGVehicleSeat seatId)
	{
		switch (seatId)
		{
		case EGVehicleSeat::Driver: return TEXT("partLeftSeat");
		case EGVehicleSeat::FrontPassenger: return TEXT("partRightSeat");
		case EGVehicleSeat::RearLeft: return TEXT("partRearLeftSeat");
		case EGVehicleSeat::RearRight: return TEXT("partRearRightSeat");
		default: return NAME_None;
		}
	}
}

bool AGPlayerController::TraceVehicleModule(FName& outModuleId, float& outCurrentHPInPercentage, EGModuleState& outModuleState, int32& outRepairCost)
{
	return GetModuleInfo(FindLookedAtModule(), outModuleId, outCurrentHPInPercentage, outModuleState, outRepairCost);
}

UGBoxComponent* AGPlayerController::FindLookedAtModule() const
{
	const AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	if (!GetWorld() || !IsValid(character))
	{
		return nullptr;
	}
	FVector origin;
	FRotator rotation;
	GetPlayerViewPoint(origin, rotation);
	const FVector end = origin + rotation.Vector() * 3000.0f;
	if (!IsValid(seatedVehicle))
	{
		FCollisionQueryParams query(SCENE_QUERY_STAT(VehicleModuleLook), false, character);
		FHitResult hit;
		GetWorld()->LineTraceSingleByChannel(hit, origin, end, ECC_GameTraceChannel5, query);
		return Cast<UGBoxComponent>(hit.GetComponent());
	}

	// InteractionTrace also blocks on cabin geometry. In a seat, test only our own module
	// volumes, in their local space. A healthy steering wheel must not mask a broken engine.
	const auto* seating = seatedVehicle->GetSeatingComponent();
	const int32 seat = seating->GetCharacterSeat(driverCharacter);
	UGBoxComponent* best = nullptr;
	float bestTime = 1.f;
	int32 bestPriority = -1;
	double bestAlignment = -1.0;
	for (UGBoxComponent* box : seatedVehicle->GetModuleHitBoxes())
	{
		if (!IsValid(box) || box->moduleId.IsNone() || box->GetOwner() != seatedVehicle)
		{
			continue;
		}
		FTransform transform = box->GetComponentTransform();
		FBox bounds = FBox::BuildAABB(FVector::ZeroVector, box->GetUnscaledBoxExtent());
		const bool isEngine = box->moduleId == TEXT("Engine");
		if (isEngine || box->moduleId == TEXT("Steering_Wheel"))
		{
			// Aim at the visible part, including the open centre of the steering wheel.
			const auto* part = isEngine ? seatedVehicle->GetRepairEngineMesh() : seatedVehicle->GetRepairSteeringMesh();
			if (IsValid(part) && part->GetSkeletalMeshAsset())
			{
				transform = part->GetComponentTransform();
				bounds = part->GetSkeletalMeshAsset()->GetImportedBounds().GetBox();
			}
			if (isEngine)
			{
				bounds = bounds.ExpandBy(engineRepairMargin);
			}
		}
		FVector point, normal;
		float time;
		if (!FMath::LineExtentBoxIntersection(bounds, transform.InverseTransformPosition(origin),
			transform.InverseTransformPosition(end), FVector::ZeroVector, point, normal, time))
		{
			continue;
		}
		const auto* module = seatedVehicle->GetModuleComponent()->FindModule(box->moduleId);
		if (!module) continue;
		// Prefer an available repair, then an affordable-in-future target, then inspection.
		// Aim at the centre to choose between overlapping repair targets (wheel and engine).
		int32 priority = 0;
		if (!module->IsFull() && seating->CanRepairModuleFromSeat(seat, box->moduleId))
		{
			priority = GetWorld()->GetGameState<AGGameState>() && module->CanRepair() ? 2 : 1;
		}
		const double alignment = priority ? rotation.Vector().Dot(
			(transform.TransformPosition(bounds.GetCenter()) - origin).GetSafeNormal()) : 0.0;
		if (priority > bestPriority || (priority == bestPriority &&
			(alignment > bestAlignment || (alignment == bestAlignment && time < bestTime))))
		{
			best = box;
			bestTime = time;
			bestPriority = priority;
			bestAlignment = alignment;
		}
	}
	return best;
}

bool AGPlayerController::GetModuleInfo(const UGBoxComponent* hitBox, FName& outModuleId,
	float& outCurrentHPInPercentage, EGModuleState& outModuleState, int32& outRepairCost) const
{
	outModuleId = NAME_None;
	outCurrentHPInPercentage = 0.0f;
	if (!IsValid(hitBox) || hitBox->moduleId.IsNone())
	{
		return false;
	}
	const AGPlayerCar* vehicle = Cast<AGPlayerCar>(hitBox->GetOwner());
	if (!IsValid(vehicle))
	{
		return false;
	}
	const FGVehicleModuleState state = vehicle->GetModuleDamageState(hitBox->moduleId);
	if (state.moduleId.IsNone())
	{
		return false;
	}
	outModuleId = state.moduleId;
	outCurrentHPInPercentage = state.maxHP > 0.0f ? state.currentHP / state.maxHP * 100.0f : 0.0f;
	outModuleState = state.moduleState;
	outRepairCost = state.actualRepairCost;
	return true;
}

bool AGPlayerController::TraceSeatOrRadio(FHitResult& hit, const FVector& origin, const FVector& direction) const
{
	AWhos_DrivingCharacter* character = seatedVehicle ? driverCharacter.Get() : Cast<AWhos_DrivingCharacter>(GetPawn());
	if (!IsValid(character) || !GetWorld())
	{
		return false;
	}
	FCollisionQueryParams query(SCENE_QUERY_STAT(VehicleSeatLook), false, character);
	if (seatedVehicle)
	{
		const UGVehicleSeatingComponent* seating = seatedVehicle->GetSeatingComponent();
		query.AddIgnoredComponent(seating->GetSeatComponent(seating->GetCharacterSeat(character)));
	}
	if (!GetWorld()->LineTraceSingleByChannel(hit, origin, origin + direction * 500.0f, ECC_GameTraceChannel1, query))
	{
		return false;
	}
	AGPlayerCar* vehicle = Cast<AGPlayerCar>(hit.GetActor());
	if (!vehicle || (seatedVehicle && seatedVehicle != vehicle))
	{
		return false;
	}
	if (const UGVehicleSeatComponent* seat = Cast<UGVehicleSeatComponent>(hit.GetComponent()))
	{
		const FGVehicleSeatState state = vehicle->GetSeatingComponent()->GetSeatState(static_cast<int32>(seat->seatId));
		if (state.occupant || state.reservedBy)
		{
			return false;
		}
	}
	else if (hit.GetComponent() != vehicle->GetRadioComponent())
	{
		return false;
	}
	FCollisionQueryParams visibility(SCENE_QUERY_STAT(VehicleInteractionVisibility), false, character);
	if (seatedVehicle)
	{
		visibility.AddIgnoredActor(seatedVehicle);
	}
	return !GetWorld()->LineTraceTestByChannel(origin, hit.ImpactPoint, ECC_Visibility, visibility);
}

AGVehicleWeapon* AGPlayerController::FindWeaponForAmmoRefill(const FVector& origin, const FVector& direction) const
{
	if (bSkillCheckActive || bKnockedOut || !IsValid(seatedVehicle) || !IsValid(driverCharacter) ||
		origin.ContainsNaN() || direction.ContainsNaN() || !direction.IsNormalized() ||
		FVector::DistSquared(origin, driverCharacter->GetActorLocation()) > FMath::Square(150.0f))
	{
		return nullptr;
	}
	const UGVehicleCombatComponent* combat = GetOwnedCombat();
	AGVehicleWeapon* weapon = combat ? combat->GetAmmoResupplyWeapon() : nullptr;
	const UMeshComponent* mesh = seatedVehicle->GetAmmoResupplyMesh();
	if (!weapon || !IsValid(mesh) || !mesh->IsVisible() || mesh->bHiddenInGame)
	{
		return nullptr;
	}
	const FBox bounds = seatedVehicle->GetAmmoResupplyBounds();
	// Keep the resupply target off the vehicle's other trace channels.
	const FTransform& transform = mesh->GetComponentTransform();
	FVector localHit, hitNormal;
	float hitTime;
	if (!bounds.IsValid || !FMath::LineExtentBoxIntersection(bounds, transform.InverseTransformPosition(origin),
		transform.InverseTransformPosition(origin + direction * 160.0f), FVector::ZeroVector, localHit, hitNormal, hitTime))
	{
		return nullptr;
	}
	FCollisionQueryParams visibility(SCENE_QUERY_STAT(AmmoBoxVisibility), false, driverCharacter);
	visibility.AddIgnoredActor(seatedVehicle);
	return GetWorld()->LineTraceTestByChannel(origin, transform.TransformPosition(localHit),
		ECC_Visibility, visibility) ? nullptr : weapon;
}

AWhos_DrivingCharacter* AGPlayerController::FindReviveTarget() const
{
	if (!IsLocalController() || bSkillCheckActive || bKnockedOut || !IsValid(driverCharacter) || !IsValid(seatedVehicle))
	{
		return nullptr;
	}
	FVector origin;
	FRotator rotation;
	GetPlayerViewPoint(origin, rotation);
	FCollisionQueryParams query(SCENE_QUERY_STAT(PlayerLook), false, driverCharacter);
	query.AddIgnoredActor(seatedVehicle);
	FHitResult hit;
	GetWorld()->LineTraceSingleByChannel(hit, origin, origin + rotation.Vector() * 3000.0f, ECC_GameTraceChannel4, query);
	AWhos_DrivingCharacter* target = Cast<AWhos_DrivingCharacter>(hit.GetActor());
	if (!IsValid(target))
	{
		return nullptr;
	}
	const UGVehicleCombatComponent* targetCombat = target->GetCombatComponent();
	const int32 targetSeat = targetCombat->GetSeatIndex();
	const int32 ownSeat = driverCharacter->GetCombatComponent()->GetSeatIndex();
	const bool bCanRevive = targetCombat->GetHealth() <= 0.0f && ownSeat != INDEX_NONE && targetSeat != INDEX_NONE
		&& (ownSeat < 2) == (targetSeat < 2);
	return bCanRevive ? target : nullptr;
}

FText AGPlayerController::GetInteractionKey(const UInputAction* action) const
{
	const ULocalPlayer* player = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* input = player ? player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!input || !action)
	{
		return FText::GetEmpty();
	}
	const TArray<FKey> keys = input->QueryKeysMappedToAction(action);
	for (const FKey& key : keys)
	{
		if (!key.IsGamepadKey())
		{
			return key.GetDisplayName();
		}
	}
	return keys.IsEmpty() ? FText::GetEmpty() : keys[0].GetDisplayName();
}

void AGPlayerController::UpdateInteractionFeedback()
{
	// Interact, revive and repair share F. Only the displayed action can start a repair.
	bRepairPromptVisible = false;
	if (!interactionFeedback && PlayerCameraManager)
	{
		interactionFeedback = Cast<UGInteractionFeedback>(PlayerCameraManager->AddNewCameraModifier(UGInteractionFeedback::StaticClass()));
	}
	if (!interactionFeedback)
	{
		return;
	}
	if (bSkillCheckActive || bKnockedOut || !GetPawn())
	{
		interactionFeedback->Clear();
		return;
	}

	const auto showPrompt = [this](UPrimitiveComponent* mesh, UBoxComponent* box, const UInputAction* action, const FText& label)
	{
		const FText key = GetInteractionKey(action);
		if (key.IsEmpty())
		{
			return false;
		}
		interactionFeedback->Show(mesh, box, key, label);
		return true;
	};

	if (AWhos_DrivingCharacter* target = FindReviveTarget())
	{
		if (showPrompt(target->GetMesh(), nullptr, reviveAction, LOCTEXT("Revive", "Поднять")))
		{
			return;
		}
	}

	FVector origin;
	FRotator rotation;
	GetPlayerViewPoint(origin, rotation);
	if (const AGVehicleWeapon* weapon = FindWeaponForAmmoRefill(origin, rotation.Vector()))
	{
		UMeshComponent* mesh = seatedVehicle->GetAmmoResupplyMesh();
		if (!weapon->CanRefillAmmo())
		{
			interactionFeedback->Show(mesh, nullptr, FText::GetEmpty(), LOCTEXT("AmmoFull", "Боезапас полон"));
			return;
		}
		if (showPrompt(mesh, nullptr, interactAction, LOCTEXT("RefillAmmo", "Пополнить патроны")))
		{
			return;
		}
	}
	FHitResult hit;
	if (TraceSeatOrRadio(hit, origin, rotation.Vector()))
	{
		AGPlayerCar* vehicle = CastChecked<AGPlayerCar>(hit.GetActor());
		if (UGVehicleSeatComponent* seat = Cast<UGVehicleSeatComponent>(hit.GetComponent()))
		{
			UMeshComponent* mesh = FindInteractionMesh(*vehicle, GetSeatMeshName(seat->seatId));
			const bool bFrontSeat = seat->seatId == EGVehicleSeat::Driver || seat->seatId == EGVehicleSeat::FrontPassenger;
			if (showPrompt(mesh, bFrontSeat ? seat : nullptr, interactAction, LOCTEXT("Sit", "Сесть")))
			{
				return;
			}
		}
		else
		{
			UGVehicleRadioComponent* radio = vehicle->GetRadioComponent();
			const FText label = radio->GetRadioState().bEnabled
				? LOCTEXT("TurnRadioOff", "Выключить радио") : LOCTEXT("TurnRadioOn", "Включить радио");
			if (showPrompt(nullptr, radio, interactAction, label))
			{
				return;
			}
		}
	}

	if (CanRepairCurrentModule())
	{
		UMeshComponent* mesh = FindInteractionMesh(*seatedVehicle, GetRepairMeshName(currentModule));
		const int32 cost = seatedVehicle->GetModuleComponent()->FindModule(currentModule)->actualRepairCost;
		bRepairPromptVisible = showPrompt(mesh, lookedAtModule.Get(), repairAction,
			FText::Format(LOCTEXT("RepairWithCost", "Починить за {0} металла"), cost));
		if (bRepairPromptVisible)
		{
			return;
		}
	}
	else if (lookedAtModule.IsValid() && lookedAtModule->GetOwner() == seatedVehicle &&
		CanRepairModuleFromCurrentSeat(currentModule))
	{
		const auto* module = seatedVehicle->GetModuleComponent()->FindModule(currentModule);
		const auto* state = GetWorld()->GetGameState<AGGameState>();
		if (module && !module->IsFull() && state && state->GetRepairParts() < module->actualRepairCost)
		{
			interactionFeedback->Show(FindInteractionMesh(*seatedVehicle, GetRepairMeshName(currentModule)),
				lookedAtModule.Get(), FText::GetEmpty(), FText::Format(
					LOCTEXT("NeedParts", "Недостаточно запчастей ({0}/{1})"), state->GetRepairParts(), module->actualRepairCost));
			return;
		}
	}
	interactionFeedback->Clear();
}

#undef LOCTEXT_NAMESPACE
