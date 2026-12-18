#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Vehicle/Collision/GCarImpactSlip.h"
#include "GCarContactSubsystem.generated.h"

class FGCarContactCallback;
class UPrimitiveComponent;

// One car driving into another. speed is how fast the two bodies met along the contact, cm/s.
DECLARE_MULTICAST_DELEGATE_ThreeParams(FGOnCarRammed, UPrimitiveComponent* /*rammer*/, UPrimitiveComponent* /*target*/, float /*speed*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FGOnWallRammed, UPrimitiveComponent* /*rammer*/, float /*speed*/);

// Makes car bodies meet the way cars do in an arcade chase: a hit shoves and turns a car but does not tip it, lift it or bounce it,
// two cars side by side slide along each other, and the player car counts as the heavier of the two.
// The rules are FGCarContactRules; the wd.Car.* console variables change them while the game runs.
UCLASS()
class WHOS_DRIVING_API UGCarContactSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UGCarContactSubsystem* Get(const UObject* worldContext);

	// A car body takes part from RegisterCar until UnregisterCar or until it is destroyed.
	void RegisterCar(UPrimitiveComponent& body, bool bPlayerCar);
	void UnregisterCar(UPrimitiveComponent& body);

	// The direction of the road a car is driving along right now; told every frame by whoever knows the road.
	// It is what tells the car that swerves into another one from the car that holds its line. See GCarContact::GetClosingSpeeds.
	void SetTravelDirection(const UPrimitiveComponent& body, const FVector& direction);

	// Called on the game thread after the physics step in which the ram happened.
	FGOnCarRammed OnCarRammed;
	FGOnWallRammed OnWallRammed;
	// The hardest knock the car has taken from another car or a wall since this was last asked: the change of speed it gave the car, cm/s.
	// 0 when there was none. Whoever drives the car asks every frame and loosens its tyres by it. See FGCarImpactSlip.
	float TakeKnock(const UPrimitiveComponent& body);

	// How a knock loosens the tyres, with the wd.Car.ImpactSlip* console variables applied.
	static FGCarImpactSlipRules GetImpactSlipRules();

	void Deinitialize() override;
	void Tick(float deltaTime) override;
	TStatId GetStatId() const override;

protected:
	bool DoesSupportWorldType(const EWorldType::Type worldType) const override;

private:
	struct FGCarBody
	{
		TWeakObjectPtr<UPrimitiveComponent> body;
		bool bPlayerCar = false;

		// Direction of the road under the car and when it was told; zero when nobody has.
		FVector travel = FVector::ZeroVector;
		double travelTime = 0.0;

		// The hardest knock since TakeKnock, cm/s.
		float knock = 0.0f;
		float impactSpeed = 0.f;
		double nextShakeTime = 0.0;
	};

	// One car driving into another is told once, however many physics steps the hit takes.
	struct FGCarRam
	{
		TWeakObjectPtr<UPrimitiveComponent> rammer;
		TWeakObjectPtr<UPrimitiveComponent> target;
		double time = 0.0;
	};
	struct FGWallRam
	{
		TWeakObjectPtr<UPrimitiveComponent> car;
		double time = 0.0;
	};
	UPrimitiveComponent* FindBody(int32 particleId) const;
	FGCarBody* FindCar(int32 particleId);

	TArray<FGCarBody> bodies;
	TArray<FGCarRam> recentRams;
	TArray<FGWallRam> recentWallRams;

	// Lives on the physics thread; owned by the physics solver of this world.
	FGCarContactCallback* callback = nullptr;
};
