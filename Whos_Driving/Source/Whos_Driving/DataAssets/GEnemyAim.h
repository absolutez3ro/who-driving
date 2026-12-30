#pragma once

#include "CoreMinimal.h"
#include "GEnemyAim.generated.h"

// The category supplies a default weight. A new box only needs a registered module ID.
UENUM(BlueprintType)
enum class EGEnemyShotTarget : uint8
{
	Wheels,
	Doors,
	Steering,
	Engine,
	Electronics,
	BaseHealth UMETA(Hidden),
	Other
};

USTRUCT(BlueprintType)
struct FGEnemyAimRule
{
	GENERATED_BODY()

	// Higher tiers are tried first. Invisible targets never prevent a fallback.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim")
	int32 Priority = 0;

	// Relative chance within the same tier. Zero disables deliberate aim, not collateral hits.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim", meta = (ClampMin = "0"))
	float Weight = 1.0f;
};
