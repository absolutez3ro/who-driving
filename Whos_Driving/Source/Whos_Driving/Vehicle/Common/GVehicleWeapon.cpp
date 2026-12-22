#include "GVehicleWeapon.h"
#include "G_Robot_Animation.h"
#include "Engine/SkeletalMesh.h"
#include "GVehicleCombatComponent.h"
#include "Whos_DrivingCharacter.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AGVehicleWeapon::AGVehicleWeapon()
{
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	SetReplicateMovement(false);
	firstMagazine = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("First Magazine"));
	worldMagazine = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("World Magazine"));
	firstMagazine->SetupAttachment(GetFirstPersonMesh());
	worldMagazine->SetupAttachment(GetThirdPersonMesh());
	firstMagazine->SetOnlyOwnerSee(true);
	worldMagazine->SetOwnerNoSee(true);
	firstMagazine->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	worldMagazine->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	firstMagazine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	worldMagazine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AGVehicleWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGVehicleWeapon, definition);
	DOREPLIFETIME(AGVehicleWeapon, reserveAmmo);
	DOREPLIFETIME(AGVehicleWeapon, fireMode);
	DOREPLIFETIME(AGVehicleWeapon, bEquipped);
	DOREPLIFETIME(AGVehicleWeapon, bReloading);
	DOREPLIFETIME(AGVehicleWeapon, bEmptyReload);
	DOREPLIFETIME(AGVehicleWeapon, actionStartTime);
	DOREPLIFETIME(AGVehicleWeapon, reloadEndTime);
}

void AGVehicleWeapon::Initialize(UGWeaponDefinition* newDefinition)
{
	if (!HasAuthority() || !newDefinition)
	{
		return;

	}
	definition = newDefinition;
	TObjectPtr<UGGIWhosDriving> gi = GetGameInstance<UGGIWhosDriving>();
	if (gi)
	{
		//if usable is pistol, if not is rifle
		if (definition->bUsableByDriverInCabin)
		{
			magazineSizeLevel = gi->characterUpgradeData.ammoLevelPistol;
			damageLevel = gi->characterUpgradeData.damageLevelPistol;
		}
		else
		{
			magazineSizeLevel = gi->characterUpgradeData.ammoLevelRifle;
			damageLevel = gi->characterUpgradeData.damageLevelRifle;
		}
		magazineSizeLevel = FMath::Max(magazineSizeLevel, definition->magazineSizeLevel);
		damageLevel = FMath::Max(damageLevel, definition->damageLevel);
		int32 actualMagazineSize = definition->baseMagazineSize + definition->magazineSizePerLevel * (magazineSizeLevel - 1);
		int32 actualDamage = definition->baseDamage + definition->damageIncreasePerLevel * (damageLevel - 1);
		MagazineSize = FMath::Max(1, actualMagazineSize);
		damage = FMath::Max(1, actualDamage);
	}
	else
	{
		int32 actualMagazineSize = definition->baseMagazineSize + definition->magazineSizePerLevel * (definition->magazineSizeLevel - 1);
		int32 actualDamage = definition->baseDamage + definition->damageIncreasePerLevel * (definition->damageLevel - 1);
		MagazineSize = FMath::Max(1, actualMagazineSize);
		damage = FMath::Max(1, actualDamage);
		GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, FString::Printf(TEXT("NO GI IN GVEHICLEWEAPON")));
	}
	CurrentBullets = MagazineSize;
	reserveAmmo = FMath::Max(0, definition->InitialReserve);
	fireMode = definition->FireModes.IsEmpty() ? EGWeaponFireMode::Single : definition->FireModes[0];
	ConfigureMeshes();
	ForceNetUpdate();
}

AWhos_DrivingCharacter* AGVehicleWeapon::GetCharacter() const
{
	return Cast<AWhos_DrivingCharacter>(GetOwner());
}

void AGVehicleWeapon::BeginPlay()
{
	Super::BeginPlay();

	ConfigureMeshes();
}

void AGVehicleWeapon::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	GetWorldTimerManager().ClearTimer(reloadTimer);
	Super::EndPlay(endPlayReason);
}

void AGVehicleWeapon::ConfigureMeshes()
{
	if (!definition)
	{
		return;
	}
	GetFirstPersonMesh()->SetSkeletalMeshAsset(definition->Mesh);
	GetThirdPersonMesh()->SetSkeletalMeshAsset(definition->Mesh);
	for (USkeletalMeshComponent* mesh : {GetFirstPersonMesh(), GetThirdPersonMesh()})
	{
		mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	SetMagazineInHand(false, true, true);
	SetMagazineInHand(false, true, false);
	firstMagazine->SetStaticMesh(definition->MagazineMesh);
	worldMagazine->SetStaticMesh(definition->MagazineMesh);
	for (UStaticMeshComponent* mesh : attachmentMeshes)
	{
		if (mesh)
		{
			mesh->DestroyComponent();
		}
	}
	attachmentMeshes.Reset();
	for (const FGWeaponAttachment& attachment : definition->Attachments)
	{
		if (!attachment.Mesh)
		{
			continue;
		}
		for (int32 view = 0; view < 2; ++view)
		{
			UStaticMeshComponent* mesh = NewObject<UStaticMeshComponent>(this);
			mesh->SetStaticMesh(attachment.Mesh);
			mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			mesh->SetOnlyOwnerSee(view == 0);
			mesh->SetOwnerNoSee(view == 1);
			mesh->SetFirstPersonPrimitiveType(view == 0 ? EFirstPersonPrimitiveType::FirstPerson
														: EFirstPersonPrimitiveType::WorldSpaceRepresentation);
			mesh->SetupAttachment(view == 0 ? GetFirstPersonMesh() : GetThirdPersonMesh(), attachment.Socket);
			mesh->SetRelativeTransform(attachment.Offset);
			mesh->RegisterComponent();
			attachmentMeshes.Add(mesh);
		}
	}
	AttachMeshes();
	OnRep_Presentation();
	OnRep_Reload();
}

FName AGVehicleWeapon::GetGripSocket() const
{
	const AWhos_DrivingCharacter* character = GetCharacter();
	const auto* combat = character ? character->GetCombatComponent() : nullptr;
	if (definition->bUsableByDriverInCabin && combat && combat->robotAnimations &&
		combat->GetSeatIndex() == 0 && combat->GetWindowAlpha() < UGRobotAnimationSet::GripChangeAlpha)
	{
		const auto* mesh = character->GetWeaponAttachMesh(false, TEXT("waist_tip"))->GetSkeletalMeshAsset();
		if (mesh && combat->robotAnimations->CanDrive(mesh->GetSkeleton()))
		{
			return TEXT("hand_l");
		}
	}
	return definition->GripSocket;
}

void AGVehicleWeapon::AttachMeshes()
{
	AWhos_DrivingCharacter* character = GetCharacter();
	if (!character || !definition)
	{
		return;
	}
	AttachToActor(character, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	const FName socket = GetGripSocket();
	FTransform offset = definition->GripOffset;
	const auto* clips = character->GetCombatComponent()->robotAnimations.Get();
	auto* body = character->GetWeaponAttachMesh(false, socket);
	if (socket == TEXT("hand_l"))
	{
		offset = clips->driverGrip;
	}
	else if (clips && body != character->GetMesh() && clips->CanDrive(body->GetSkeletalMeshAsset()->GetSkeleton()))
	{
		// The robot's closed hand differs from the M8 donor's wrist and socket.
		const FTransform socketInHand = body->GetSocketTransform(socket, RTS_ParentBoneSpace);
		offset = UGRobotAnimationSet::RightWristInGun().Inverse().GetRelativeTransform(socketInHand);
	}
	for (auto* mesh : {GetFirstPersonMesh(), GetThirdPersonMesh()})
	{
		mesh->AttachToComponent(character->GetWeaponAttachMesh(mesh == GetFirstPersonMesh(), socket),
								FAttachmentTransformRules::SnapToTargetNotIncludingScale, socket);
		mesh->SetRelativeTransform(offset);
	}
}

void AGVehicleWeapon::OnRep_Definition()
{
	ConfigureMeshes();
}

void AGVehicleWeapon::SetEquipped(bool bNewEquipped)
{
	if (!HasAuthority() || bEquipped == bNewEquipped)
	{
		return;
	}
	bEquipped = bNewEquipped;
	if (!bEquipped)
	{
		CancelReload();
	}
	OnRep_Presentation();
	ForceNetUpdate();
}

void AGVehicleWeapon::OnRep_Presentation()
{
	SetActorHiddenInGame(!bEquipped);
	if (bEquipped)
	{
		AttachMeshes();
	}
	NotifyStateChanged();
}

void AGVehicleWeapon::OnRep_CurrentBullets()
{
	NotifyStateChanged();
}

void AGVehicleWeapon::OnRep_ReserveAmmo()
{
	NotifyStateChanged();
}

void AGVehicleWeapon::NotifyStateChanged()
{
	if (AWhos_DrivingCharacter* character = GetCharacter())
	{
		character->GetCombatComponent()->NotifyWeaponStateChanged(this);
	}
}

bool AGVehicleWeapon::ConsumeRound()
{
	if (!HasAuthority() || !bEquipped || bReloading || CurrentBullets <= 0)
	{
		return false;
	}
	--CurrentBullets;
	NotifyStateChanged();
	ForceNetUpdate();
	return true;
}

bool AGVehicleWeapon::CanRefillAmmo() const
{
	return definition && bEquipped &&
		(CurrentBullets < MagazineSize || reserveAmmo < FMath::Max(0, definition->InitialReserve));
}

bool AGVehicleWeapon::RefillAmmo()
{
	if (!HasAuthority() || !CanRefillAmmo())
	{
		return false;
	}
	if (bReloading)
	{
		CancelReload();
	}
	CurrentBullets = MagazineSize;
	reserveAmmo = FMath::Max(0, definition->InitialReserve);
	NotifyStateChanged();
	ForceNetUpdate();
	return true;
}

bool AGVehicleWeapon::BeginReload()
{
	if (!HasAuthority() || !definition || !bEquipped || bReloading || reserveAmmo <= 0 ||
		CurrentBullets >= MagazineSize)
	{
		return false;
	}
	bEmptyReload = CurrentBullets == 0;
	bReloading = true;
	actionStartTime = GetCharacter()->GetCombatComponent()->GetServerTime();
	const float duration = FMath::Max(0.1f, bEmptyReload ? definition->EmptyReloadTime : definition->ReloadTime);
	reloadEndTime = actionStartTime + duration;
	GetWorldTimerManager().SetTimer(reloadTimer, this, &AGVehicleWeapon::FinishReload, duration, false);
	OnRep_Reload();
	ForceNetUpdate();
	return true;
}

void AGVehicleWeapon::FinishReload()
{
	if (!HasAuthority() || !bReloading || !bEquipped)
	{
		return;
	}
	const int32 count = FMath::Min(MagazineSize - CurrentBullets, reserveAmmo);
	CurrentBullets += count;
	reserveAmmo -= count;
	bReloading = false;
	OnRep_Reload();
	NotifyStateChanged();
	ForceNetUpdate();
}

void AGVehicleWeapon::CancelReload()
{
	if (!HasAuthority())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(reloadTimer);
	bReloading = false;
	OnRep_Reload();
	ForceNetUpdate();
}

void AGVehicleWeapon::OnRep_Reload()
{
	if (!definition)
	{
		return;
	}
	UAnimSequence* sequence = bEmptyReload ? definition->WeaponEmptyReload : definition->WeaponReload;
	for (USkeletalMeshComponent* mesh : {GetFirstPersonMesh(), GetThirdPersonMesh()})
	{
		if (bReloading && sequence)
		{
			mesh->PlayAnimation(sequence, false);
			mesh->Stop(); // Tick samples the replicated reload clock, including for late joiners.
		}
		else if (definition->WeaponFire)
		{
			// The M8 reference pose faces backwards. Rest on the last frame of the shot.
			mesh->PlayAnimation(definition->WeaponFire, false);
			mesh->Stop();
			mesh->SetPosition(definition->WeaponFire->GetPlayLength(), false);
		}
	}
	if (bReloading && definition->ReloadSound && GetNetMode() != NM_DedicatedServer &&
		!reloadAudio.IsValid() && GetCharacter())
	{
		const float elapsed = FMath::Max(0.f, GetCharacter()->GetCombatComponent()->GetServerTime() - actionStartTime);
		if (elapsed < definition->ReloadSound->GetDuration())
		{
			reloadAudio = UGameplayStatics::SpawnSoundAttached(definition->ReloadSound, GetRootComponent(),
				NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, elapsed);
		}
	}
	if (!bReloading)
	{
		if (reloadAudio.IsValid())
		{
			reloadAudio->FadeOut(0.04f, 0.f);
			reloadAudio.Reset();
		}
		SetMagazineInHand(false, true, true);
		SetMagazineInHand(false, true, false);
	}
}

bool AGVehicleWeapon::CycleFireMode()
{
	if (!HasAuthority() || !definition || definition->FireModes.Num() < 2 || bReloading)
	{
		return false;
	}
	const int32 index = definition->FireModes.IndexOfByKey(fireMode);
	fireMode = definition->FireModes[(index + 1) % definition->FireModes.Num()];
	ForceNetUpdate();
	return true;
}

void AGVehicleWeapon::PlayEquip()
{
	if (!definition || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (USkeletalMeshComponent* mesh : {GetFirstPersonMesh(), GetThirdPersonMesh()})
	{
		if (definition->WeaponEquip)
		{
			mesh->PlayAnimation(definition->WeaponEquip, false);
		}
	}
	if (definition->EquipSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, definition->EquipSound, GetActorLocation());
	}
}

void AGVehicleWeapon::SetMagazineInHand(bool bInHand, bool bLeftHand, bool bFirstPerson)
{
	if (!definition)
	{
		return;
	}
	// The definition can replicate before the owner resolves. Seating uses only the weapon mesh.
	USkeletalMeshComponent* target = bFirstPerson ? GetFirstPersonMesh() : GetThirdPersonMesh();
	FName socket = definition->MagazineSocket;
	if (bInHand)
	{
		const AWhos_DrivingCharacter* character = GetCharacter();
		if (!character)
		{
			return;
		}
		// The M8 Mag track already extracts and inserts the magazine. Reparenting it
		// to the hidden donor's notify sockets would teleport it on the robot.
		if (character->GetCombatComponent()->robotAnimations &&
			character->GetWeaponAttachMesh(false, TEXT("waist_tip")) != character->GetMesh())
		{
			return;
		}
		socket = bLeftHand ? definition->LeftHandMagazineSocket : definition->RightHandMagazineSocket;
		target = character->GetWeaponAttachMesh(bFirstPerson, socket);
	}
	UStaticMeshComponent* magazine = bFirstPerson ? firstMagazine.Get() : worldMagazine.Get();
	magazine->AttachToComponent(target, FAttachmentTransformRules::SnapToTargetNotIncludingScale, socket);
}

void AGVehicleWeapon::MulticastShot_Implementation(FVector_NetQuantize impact, bool bHit)
{
	if (!definition || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	AWhos_DrivingCharacter* character = GetCharacter();
	if (!character)
	{
		return;
	}
	UGVehicleCombatComponent* combat = character->GetCombatComponent();
	USkeletalMeshComponent* mesh = combat->IsLocallyOwned() ? GetFirstPersonMesh() : GetThirdPersonMesh();
	lastShotTime = combat->GetServerTime();
	combat->RecordCosmeticShot();
	if (definition->WeaponFire)
	{
		GetFirstPersonMesh()->PlayAnimation(definition->WeaponFire, false);
		GetThirdPersonMesh()->PlayAnimation(definition->WeaponFire, false);
	}
	UGameplayStatics::SpawnEmitterAttached(definition->MuzzleEffect, mesh, definition->MuzzleSocket);
	UGameplayStatics::SpawnEmitterAttached(definition->ShellEffect, mesh, definition->ShellSocket);
	UGameplayStatics::PlaySoundAtLocation(this, definition->FireSound, mesh->GetSocketLocation(definition->MuzzleSocket));
	if (bHit && definition->ImpactEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), definition->ImpactEffect, impact);
	}
	if (combat->IsLocallyOwned())
	{
		combat->ApplyShotRecoil(definition->Recoil);
	}
}

void AGVehicleWeapon::Tick(float deltaSeconds)
{
	Super::Tick(deltaSeconds);
	if (bReloading && definition && GetCharacter())
	{
		UAnimSequence* sequence = bEmptyReload ? definition->WeaponEmptyReload : definition->WeaponReload;
		if (sequence)
		{
			const float phase = FMath::Clamp((GetCharacter()->GetCombatComponent()->GetServerTime() - actionStartTime) /
												 FMath::Max(0.1f, reloadEndTime - actionStartTime),
											 0.0f, 1.0f);
			for (USkeletalMeshComponent* mesh : {GetFirstPersonMesh(), GetThirdPersonMesh()})
			{
				if (UAnimSingleNodeInstance* instance = mesh->GetSingleNodeInstance())
				{
					instance->SetPosition(sequence->GetPlayLength() * phase, false);
				}
			}
		}
	}
	// Owner/definition replication can arrive in either order, including during late join.
	if (bEquipped && definition && GetCharacter())
	{
		const FName socket = GetGripSocket();
		if (GetFirstPersonMesh()->GetAttachSocketName() != socket ||
			GetFirstPersonMesh()->GetAttachParent() != GetCharacter()->GetWeaponAttachMesh(true, socket) ||
			GetThirdPersonMesh()->GetAttachParent() != GetCharacter()->GetWeaponAttachMesh(false, socket))
		{
			AttachMeshes();
		}
	}
}
