// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GVehicleMovementComponent.h"
#include "GPlayerCar.h"
#include "GGIWhosDriving.h"
#include "GShopDataAsset.h"
#include "GameFramework/GameStateBase.h"
#include "GGSShop.generated.h"

/**
 * 
 */

UENUM(BlueprintType)
enum class EGModuleType : uint8
{
	Wheel,
	Door,
	SteeringWheel,
	Engine,
	Electrician
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCarSpawned);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnShopPurchase);


UCLASS()
class WHOS_DRIVING_API AGGSShop : public AGameStateBase
{
	GENERATED_BODY()

private:
	const TMap<FName, FText> ModuleNames =
	{
		{ TEXT("Wheel_0"), NSLOCTEXT("CarModules", "Wheel_0", "Front left wheel") },
		{ TEXT("Wheel_1"), NSLOCTEXT("CarModules", "Wheel_1", "Front right wheel") },
		{ TEXT("Wheel_2"), NSLOCTEXT("CarModules", "Wheel_2", "Rear right wheel") },
		{ TEXT("Wheel_3"), NSLOCTEXT("CarModules", "Wheel_3", "Rear left wheel") },
		{ TEXT("partDoor0"), NSLOCTEXT("CarModules", "partDoor0", "Left door") },
		{ TEXT("partDoor1"), NSLOCTEXT("CarModules", "partDoor1", "Right door") },
		{ TEXT("Steering_Wheel"), NSLOCTEXT("CarModules", "Steering_Wheel", "Steering wheel") },
		{ TEXT("Engine"), NSLOCTEXT("CarModules", "Engine", "Engine") },
		{ TEXT("Electrician"), NSLOCTEXT("CarModules", "Electrician", "Electrician") }
	};
	const TMap<FName, EGModuleType> moduleTypes =
	{
		{ TEXT("Wheel_0"), EGModuleType::Wheel },
		{ TEXT("Wheel_1"), EGModuleType::Wheel },
		{ TEXT("Wheel_2"), EGModuleType::Wheel },
		{ TEXT("Wheel_3"), EGModuleType::Wheel },
		{ TEXT("partDoor0"), EGModuleType::Door },
		{ TEXT("partDoor1"), EGModuleType::Door },
		{ TEXT("Steering_Wheel"), EGModuleType::SteeringWheel },
		{ TEXT("Engine"), EGModuleType::Engine },
		{ TEXT("Electrician"), EGModuleType::Electrician }
	};
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const;
	int32 GetRepairCostFromDataAsset(FName moduleName);
	int32 GetUpgradeCostFromDataAsset(EGModuleType type);
public:

	UPROPERTY(EditDefaultsOnly, Category = "Progress")
	TSoftObjectPtr<UWorld> nextLevel;
	UPROPERTY(BlueprintAssignable)
	FOnCarSpawned OnCarSpawned;
	UPROPERTY(BlueprintAssignable)
	FOnShopPurchase OnShopPurchase;
	UPROPERTY(ReplicatedUsing = OnRep_Car, BlueprintReadOnly, Category = "Reference")
	TObjectPtr<AGPlayerCar> car;
	UFUNCTION()
	void OnRep_Car();
	UPROPERTY(Replicated)
	TArray<FName> brokenModules;
	// char data
	UPROPERTY(Replicated)
	int32 magazineLevelPistol;
	UPROPERTY(Replicated)
	int32 magazineLevelRifle;
	UPROPERTY(Replicated)
	int32 damageLevelPistol;
	UPROPERTY(Replicated)
	int32 damageLevelRifle;
	TObjectPtr<UGGIWhosDriving> gi;
	UPROPERTY(ReplicatedUsing = OnRep_Money, BlueprintReadOnly, Category = "economy")
	int32 money;
	UFUNCTION()
	void OnRep_Money();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGShopDataAsset> dataAssetCoop;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	TObjectPtr<UGShopDataAsset> dataAssetSingle;
	TObjectPtr<UGShopDataAsset> dataAsset;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Car")
	TSubclassOf<AGPlayerCar> carClass;

	// data getters for ui
	UFUNCTION(BlueprintCallable)
	void GetRepairData(TArray<FName>& Names, TArray<FString>& OutDisplayNames, TArray<float>& OutCurrentHp, TArray<float>& OutMaxHp, TArray<int32>& OutPrices, int32& playerMoney);
	UFUNCTION(BlueprintCallable)
	void GetUpgradeHpData(TMap<EGModuleType, int32>& OutPrices, int32& playerMoney);
	UFUNCTION(BlueprintCallable)
	void GetCharUpgradeData(TArray<int32>& OutPrices, int32& playerMoney);
	UFUNCTION(BlueprintCallable)
	void GetMaxSpeedUpgradePrice(int32& OutPrice, int32& playerMoney);
	UFUNCTION(BlueprintCallable)
	void GetAccelerationUpgradePrice(int32& OutPrice, int32& playerMoney);
	void SpawnCar();
	void BeginPlay() override;
	void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void RepairModule(const FName& ModuleName);

	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradeMaxSpeed();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradeAcceleration();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void RepairAll();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradeModuleHp(const EGModuleType& type);
	
	//char upgrades
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradePistolDamage();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradePistolMagazineCapacity();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradeRifleDamage();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void UpgradeRifleMagazineCapacity();
	UFUNCTION(BlueprintAuthorityOnly, BlueprintCallable)
	void OnLevelEnd();

private:
	bool bIsTutorial = false;
	void CheckIsItTutorial();
	void TryToTutorialDamage();
};
