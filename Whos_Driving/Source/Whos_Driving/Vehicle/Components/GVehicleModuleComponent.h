// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GVehicleModule.h"
#include "GVehicleModuleComponent.generated.h"


UCLASS( ClassGroup=(Vehicle), meta=(BlueprintSpawnableComponent) )
class WHOS_DRIVING_API UGVehicleModuleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vehicle|Modules")
	void DamageModule(const FName& moduleId, const float damage);
	void DamageModuleInPercent(const FName& moduleId, const float damageInPercent);

	UFUNCTION(BlueprintCallable)
	UGVehicleModule* FindModule(FName moduleId) const;
	void RegisterModule(UGVehicleModule* module);
	void ApplyReplicatedModuleState(const FName& moduleId, float maxHp, float currentHp, EGModuleState moduleState, int32 HpIncreasePerLevel, int32 moduleHpLevel);
	void RebuildModuleRegistry(AActor* ownerActor);

	template<typename T>
	TArray<TObjectPtr<T>> GetModulesOfType()
	{
		TArray<TObjectPtr<T>> modulesWithType;
		for (auto& module : modules)
		{
			if (T* moduleWithType = Cast<T>(module))
			{
				modulesWithType.Add(moduleWithType);
			}
		} 
		return modulesWithType;
	}

public:
	const TArray<TObjectPtr<UGVehicleModule>>& GetModules() const;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vehicle|Modules")
	TArray<TObjectPtr<UGVehicleModule>> modules;
};
