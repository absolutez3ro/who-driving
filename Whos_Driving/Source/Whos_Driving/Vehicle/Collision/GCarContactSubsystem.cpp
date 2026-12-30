#include "Vehicle/Collision/GCarContactSubsystem.h"

#include "Chaos/ContactModification.h"
#include "Chaos/ParticleHandle.h"
#include "Chaos/SimCallbackObject.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Vehicle/Collision/GCarContactRules.h"
#include "GVehicleImpactShake.h"
#include "GVehicleSeatingComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogCarContact, Log, All);

namespace
{
	const FGCarContactRules defaultRules{};

	TAutoConsoleVariable<int32> contactDebugVariable(
		TEXT("wd.Car.ContactDebug"), 0,
		TEXT("1: logs every contact between two car bodies that the arcade rules left as the physics found it."));

	TAutoConsoleVariable<int32> contactVariable(
		TEXT("wd.Car.Contact"), 1,
		TEXT("1: apply car contact rules for sliding, bounce and rotation. 0: plain physics."));

	TAutoConsoleVariable<float> frictionVariable(
		TEXT("wd.Car.ContactFriction"), defaultRules.friction,
		TEXT("Friction between two car bodies. Low: cars slide along each other."));

	TAutoConsoleVariable<float> restitutionVariable(
		TEXT("wd.Car.ContactBounce"), defaultRules.restitution,
		TEXT("Bounce between two car bodies, 0..1."));

	TAutoConsoleVariable<float> rollVariable(
		TEXT("wd.Car.ContactRoll"), defaultRules.rollShare,
		TEXT("Share of its tipping leverage a hit between two cars keeps: 0 leaves the cars flat, 1 is plain physics."));

	TAutoConsoleVariable<float> spinVariable(
		TEXT("wd.Car.ContactSpin"), defaultRules.spinShare,
		TEXT("Share of the turning a hit between two cars gives them, 0..1."));

	TAutoConsoleVariable<float> playerSpinVariable(
		TEXT("wd.Car.PlayerContactSpin"), defaultRules.playerSpinShare,
		TEXT("Share of the turning a hit from another car gives the player car, 0..1."));

	TAutoConsoleVariable<float> playerRamWeightVariable(
		TEXT("wd.Car.PlayerRamWeight"), defaultRules.playerRamWeight,
		TEXT("How many times heavier the player car counts when it drives into another car. 1: off."));

	TAutoConsoleVariable<float> playerHoldWeightVariable(
		TEXT("wd.Car.PlayerHoldWeight"), defaultRules.playerHoldWeight,
		TEXT("How many times heavier the player car counts when another car drives into it. 1: off."));

	TAutoConsoleVariable<float> wallFrictionVariable(
		TEXT("wd.Car.WallFriction"), defaultRules.wallFriction,
		TEXT("Friction of a car body against a wall."));

	TAutoConsoleVariable<float> wallRestitutionVariable(
		TEXT("wd.Car.WallBounce"), defaultRules.wallRestitution,
		TEXT("Bounce of a car body off a wall, 0..1."));

	TAutoConsoleVariable<float> impactSlipVariable(
		TEXT("wd.Car.ImpactSlip"), 1.0f,
		TEXT("How much of its sideways grip a knock from a car or a wall takes from a car, relative to the built-in amount. 0: a knock never loosens the tyres."));

	TAutoConsoleVariable<float> impactSlipTimeVariable(
		TEXT("wd.Car.ImpactSlipTime"), 1.0f,
		TEXT("How long the tyres take to hold again after a knock, relative to the built-in time."));

	FGCarContactRules ReadRules()
	{
		FGCarContactRules rules;
		rules.friction = FMath::Max(frictionVariable.GetValueOnGameThread(), 0.0f);
		rules.restitution = FMath::Clamp(restitutionVariable.GetValueOnGameThread(), 0.0f, 1.0f);
		rules.rollShare = FMath::Clamp(rollVariable.GetValueOnGameThread(), 0.0f, 1.0f);
		rules.spinShare = FMath::Clamp(spinVariable.GetValueOnGameThread(), 0.0f, 1.0f);
		rules.playerSpinShare = FMath::Clamp(playerSpinVariable.GetValueOnGameThread(), 0.0f, 1.0f);
		rules.playerRamWeight = playerRamWeightVariable.GetValueOnGameThread();
		rules.playerHoldWeight = playerHoldWeightVariable.GetValueOnGameThread();
		rules.wallFriction = FMath::Max(wallFrictionVariable.GetValueOnGameThread(), 0.0f);
		rules.wallRestitution = FMath::Clamp(wallRestitutionVariable.GetValueOnGameThread(), 0.0f, 1.0f);
		return rules;
	}

	// The number the physics thread knows the body by; INDEX_NONE while the body is not in the physics scene.
	int32 GetParticleId(const UPrimitiveComponent& body)
	{
		const FBodyInstance* instance = body.GetBodyInstance();
		if (!instance || !instance->IsValidBodyInstance())
		{
			return INDEX_NONE;
		}

		const FPhysicsActorHandle handle = instance->GetPhysicsActor();
		return handle ? handle->GetGameThreadAPI().UniqueIdx().Idx : INDEX_NONE;
	}

	// Seconds one car has to stay off another before driving into it again counts as a new ram.
	constexpr double ramRepeatTime = 1.0f;

	// A direction of travel older than this, seconds, is forgotten.
	constexpr double travelKnownTime = 0.5;

	struct FGCarContactCar
	{
		int32 particleId = INDEX_NONE;
		bool bPlayerCar = false;
		FVector travel = FVector::ZeroVector;
	};

	struct FGCarContactInput : public Chaos::FSimCallbackInput
	{
		TArray<FGCarContactCar> cars;
		FGCarContactRules rules;
		bool bEnabled = true;
		bool bDebug = false;

		void Reset()
		{
			cars.Reset();
		}
	};

	struct FGCarContactRam
	{
		int32 rammer = INDEX_NONE;
		int32 target = INDEX_NONE;
		float speed = 0.0f;
	};

	// A knock changes the speed of a car by about this much, cm/s.
	struct FGCarContactKnock
	{
		int32 car = INDEX_NONE;
		float speed = 0.0f;
	};

	struct FGCarContactOutput : public Chaos::FSimCallbackOutput
	{
		TArray<FGCarContactRam> rams;
		TArray<FGCarContactKnock> lateralKnocks;
		TArray<FGCarContactKnock> wallKnocks;
		TArray<FGCarContactKnock> impacts;

		void Reset()
		{
			rams.Reset();
			lateralKnocks.Reset();
			wallKnocks.Reset();
			impacts.Reset();
		}
	};
}

// Runs on the physics thread between finding the contacts of a step and solving them.
// Presimulate is asked for only because the solver hands over the output and clears the input of such callbacks alone.
class FGCarContactCallback
	: public Chaos::TSimCallbackObject<FGCarContactInput, FGCarContactOutput,
		Chaos::ESimCallbackOptions::Presimulate | Chaos::ESimCallbackOptions::ContactModification>
{
public:
	FName GetFNameForStatId() const override
	{
		static const FLazyName statName("FGCarContactCallback");
		return statName;
	}

private:
	void OnPreSimulate_Internal() override
	{
	}

	void OnContactModification_Internal(Chaos::FCollisionContactModifier& modifier) override;

	const FGCarContactCar* FindCar(const Chaos::FGeometryParticleHandle& particle) const;
	void ReportImpact(Chaos::FContactPairModifier& pair, const FGCarContactCar* firstCar, const FGCarContactCar* secondCar);
	void ModifyCarContact(Chaos::FContactPairModifier& pair, const FGCarContactCar& firstCar, const FGCarContactCar& secondCar);
	void ModifyWallContact(Chaos::FContactPairModifier& pair, const FGCarContactCar& car, int32 carIndex);
	void TellLateralKnock(const FGCarContactCar& car, double speed);

	// The last list the game thread sent; it sends one every frame, but a physics step can run without a new one.
	TArray<FGCarContactCar> cars;
	FGCarContactRules rules;
	bool bEnabled = false;
	bool bDebug = false;
};

void FGCarContactCallback::OnContactModification_Internal(Chaos::FCollisionContactModifier& modifier)
{
	if (const FGCarContactInput* input = GetConsumerInput_Internal())
	{
		cars = input->cars;
		rules = input->rules;
		bEnabled = input->bEnabled;
		bDebug = input->bDebug;
	}

	if (cars.IsEmpty())
	{
		return;
	}

	for (Chaos::FContactPairModifier& pair : modifier)
	{
		const Chaos::TVec2<Chaos::FGeometryParticleHandle*> particles = pair.GetParticlePair();
		if (!particles[0] || !particles[1])
		{
			continue;
		}

		const FGCarContactCar* firstCar = FindCar(*particles[0]);
		const FGCarContactCar* secondCar = FindCar(*particles[1]);
		if ((firstCar && firstCar->bPlayerCar) || (secondCar && secondCar->bPlayerCar))
		{
			ReportImpact(pair, firstCar, secondCar);
		}
		if (!bEnabled)
		{
			continue;
		}
		if (firstCar && secondCar)
		{
			ModifyCarContact(pair, *firstCar, *secondCar);
		}
		else if (firstCar || secondCar)
		{
			ModifyWallContact(pair, firstCar ? *firstCar : *secondCar, firstCar ? 0 : 1);
		}
	}
}

const FGCarContactCar* FGCarContactCallback::FindCar(const Chaos::FGeometryParticleHandle& particle) const
{
	const int32 particleId = particle.UniqueIdx().Idx;
	return cars.FindByPredicate([particleId](const FGCarContactCar& car)
	{
		return car.particleId == particleId;
	});
}

void FGCarContactCallback::ReportImpact(Chaos::FContactPairModifier& pair, const FGCarContactCar* firstCar, const FGCarContactCar* secondCar)
{
	if (pair.GetIsProbe() || pair.GetNumContacts() == 0)
	{
		return;
	}
	const int32 index = pair.GetDeepestContactIndex();
	if (index < 0 || pair.IsContactPointDisabled(index))
	{
		return;
	}

	// Ignore the road, including suspension travel on ramps and seams.
	const FVector normal = pair.GetWorldNormal(index);
	if (FMath::Abs(normal.Z) >= rules.wallSteepness)
	{
		return;
	}

	// Chaos normals point from the second body to the first. Static obstacles
	// have no velocity handle. Measure closing speed before the solver responds.
	const auto particles = pair.GetParticlePair();
	const auto velocity = [&particles](int32 i) -> FVector
	{
		const auto* moving = particles[i]->CastToKinematicParticle();
		return moving ? moving->GetV() : FVector::ZeroVector;
	};
	const double speed = FVector::DotProduct(velocity(1) - velocity(0), normal);
	if (speed <= UGVehicleImpactShake::MinImpactSpeed || pair.GetSeparation(index) > speed * GetDeltaTime_Internal())
	{
		return;
	}
	for (const FGCarContactCar* car : {firstCar, secondCar})
	{
		if (car && car->bPlayerCar)
		{
			GetProducerOutputData_Internal().impacts.Add({car->particleId, static_cast<float>(speed)});
		}
	}
}

void FGCarContactCallback::ModifyCarContact(Chaos::FContactPairModifier& pair, const FGCarContactCar& firstCar, const FGCarContactCar& secondCar)
{
	pair.ModifyDynamicFriction(rules.friction);
	pair.ModifyStaticFriction(rules.friction);
	pair.ModifyRestitution(rules.restitution);
	pair.ModifyInvMassScale(1.0, 0);
	pair.ModifyInvMassScale(1.0, 1);
	pair.ModifyInvInertiaScale(1.0, 0);
	pair.ModifyInvInertiaScale(1.0, 1);

	const Chaos::TVec2<Chaos::FGeometryParticleHandle*> particles = pair.GetParticlePair();
	const Chaos::FPBDRigidParticleHandle* first = particles[0]->CastToRigidParticle();
	const Chaos::FPBDRigidParticleHandle* second = particles[1]->CastToRigidParticle();
	if (!first || !second)
	{
		return;
	}

	// A car on its side or roof is tumbling: its contacts stay as the physics found them.
	const FVector firstUp = first->GetQ().GetUpVector();
	const FVector secondUp = second->GetQ().GetUpVector();
	if (firstUp.Z < rules.uprightness || secondUp.Z < rules.uprightness)
	{
		return;
	}

	// Between two upright cars a hit is kept in the plane they drive in and lowered towards their centres of mass:
	// it then shoves and turns the cars, but does not lift one onto the other or roll it over.
	const FVector up = (firstUp + secondUp).GetSafeNormal();
	const FVector firstCenter = first->PCom();
	const FVector secondCenter = second->PCom();
	FVector push = FVector::ZeroVector;
	FVector firstHit = FVector::ZeroVector;
	FVector secondHit = FVector::ZeroVector;
	double gap = UE_BIG_NUMBER;
	int32 planarContacts = 0;
	for (int32 index = 0; index < pair.GetNumContacts(); ++index)
	{
		FVector normal;
		if (!GCarContact::GetPlanarNormal(pair.GetWorldNormal(index), up, rules.maxClimb, normal))
		{
			if (bDebug)
			{
				const FVector found = pair.GetWorldNormal(index);
				UE_LOG(LogCarContact, Log, TEXT("left alone: normal=(%.2f,%.2f,%.2f) heightGap=%.0f depth=%.1f speeds=%.0f/%.0f"),
					found.X, found.Y, found.Z, FVector::DotProduct(firstCenter - secondCenter, up), -pair.GetSeparation(index),
					pair.GetParticleVelocity(0).Size(), pair.GetParticleVelocity(1).Size());
			}

			continue;
		}

		Chaos::FVec3 firstPoint;
		Chaos::FVec3 secondPoint;
		pair.GetWorldContactLocations(index, firstPoint, secondPoint);
		pair.ModifyWorldContactLocations(
			GCarContact::GetLeveredPoint(firstPoint, firstCenter, up, rules.rollShare),
			GCarContact::GetLeveredPoint(secondPoint, secondCenter, up, rules.rollShare), index);
		pair.ModifyWorldNormal(normal, index);

		push += normal;
		firstHit += firstPoint;
		secondHit += secondPoint;
		gap = FMath::Min(gap, static_cast<double>(pair.GetSeparation(index)));
		++planarContacts;
	}

	if (planarContacts == 0 || !push.Normalize())
	{
		return;
	}

	// How fast each body moves into the other where they meet. The contact normal points from the second car to the first.
	firstHit /= planarContacts;
	secondHit /= planarContacts;
	const FVector firstVelocity = pair.GetParticleVelocity(0) + FVector::CrossProduct(pair.GetParticleAngularVelocity(0), firstHit - firstCenter);
	const FVector secondVelocity = pair.GetParticleVelocity(1) + FVector::CrossProduct(pair.GetParticleAngularVelocity(1), secondHit - secondCenter);
	FVector travel = firstCar.travel + secondCar.travel;
	travel -= up * FVector::DotProduct(travel, up);
	travel.Normalize();

	float firstClosing = 0.0f;
	float secondClosing = 0.0f;
	GCarContact::GetClosingSpeeds(firstVelocity, secondVelocity, push, travel, firstClosing, secondClosing);

	// The default multipliers preserve each car's actual mass.
	float firstScale = 1.0f;
	float secondScale = 1.0f;
	if (firstCar.bPlayerCar != secondCar.bPlayerCar)
	{
		const float playerWeight = firstCar.bPlayerCar
			? GCarContact::GetPlayerWeight(firstClosing, secondClosing, rules)
			: GCarContact::GetPlayerWeight(secondClosing, firstClosing, rules);
		(firstCar.bPlayerCar ? firstScale : secondScale) = 1.0f / playerWeight;
	}

	pair.ModifyInvMassScale(firstScale, 0);
	pair.ModifyInvMassScale(secondScale, 1);
	pair.ModifyInvInertiaScale(firstScale * (firstCar.bPlayerCar ? rules.playerSpinShare : rules.spinShare), 0);
	pair.ModifyInvInertiaScale(secondScale * (secondCar.bPlayerCar ? rules.playerSpinShare : rules.spinShare), 1);

	// Contacts are found a little before the bodies touch; a hit is told in the step in which they do.
	const double meetingSpeed = firstClosing + secondClosing;
	const bool bTouching = gap <= meetingSpeed * GetDeltaTime_Internal();
	if (!bTouching)
	{
		return;
	}

	// A straight shunt changes speed without breaking lateral grip. A T-bone can
	// push the target sideways while the striking car stays aligned with its tyres.
	const double firstLightness = first->InvM() * firstScale;
	const double secondLightness = second->InvM() * secondScale;
	if (meetingSpeed > 0.0 && firstLightness + secondLightness > 0.0)
	{
		const double impulse = meetingSpeed * (1.0 + rules.restitution) / (firstLightness + secondLightness);
		TellLateralKnock(firstCar, impulse * firstLightness * FMath::Abs(push.Dot(first->GetQ().GetRightVector())));
		TellLateralKnock(secondCar, impulse * secondLightness * FMath::Abs(push.Dot(second->GetQ().GetRightVector())));
	}

	const int32 rammer = GCarContact::GetRammer(firstClosing, secondClosing, rules);
	if (rammer != 0)
	{
		FGCarContactRam& ram = GetProducerOutputData_Internal().rams.AddDefaulted_GetRef();
		ram.rammer = (rammer > 0 ? firstCar : secondCar).particleId;
		ram.target = (rammer > 0 ? secondCar : firstCar).particleId;
		ram.speed = firstClosing + secondClosing;
	}
}

void FGCarContactCallback::TellLateralKnock(const FGCarContactCar& car, double speed)
{
	if (speed > 0.0)
	{
		FGCarContactKnock& knock = GetProducerOutputData_Internal().lateralKnocks.AddDefaulted_GetRef();
		knock.car = car.particleId;
		knock.speed = static_cast<float>(speed);
	}
}

void FGCarContactCallback::ModifyWallContact(Chaos::FContactPairModifier& pair, const FGCarContactCar& car, int32 carIndex)
{
	// Loose things on the road are knocked about as they are.
	const Chaos::EObjectStateType wallState = pair.GetParticlePair()[1 - carIndex]->ObjectState();
	if (wallState == Chaos::EObjectStateType::Dynamic || wallState == Chaos::EObjectStateType::Sleeping || pair.GetNumContacts() == 0)
	{
		return;
	}

	// The road under a car that lies on it keeps its grip; a wall lets the car slide along instead of catching it.
	const int32 deepest = pair.GetDeepestContactIndex();
	if (deepest < 0 || FMath::Abs(pair.GetWorldNormal(deepest).Z) >= rules.wallSteepness)
	{
		return;
	}

	pair.ModifyDynamicFriction(FMath::Min<Chaos::FReal>(pair.GetDynamicFriction(), rules.wallFriction));
	pair.ModifyStaticFriction(FMath::Min<Chaos::FReal>(pair.GetStaticFriction(), rules.wallFriction));
	pair.ModifyRestitution(FMath::Min<Chaos::FReal>(pair.GetRestitution(), rules.wallRestitution));

	// The wall does not give: the car loses all the speed it drives into it with. The normal points from the second body to the first.
	const double towardsWall = FVector::DotProduct(pair.GetParticleVelocity(carIndex), pair.GetWorldNormal(deepest)) * (carIndex == 0 ? -1.0 : 1.0);
	if (towardsWall > 0.0 && pair.GetSeparation(deepest) <= towardsWall * GetDeltaTime_Internal())
	{
		GetProducerOutputData_Internal().wallKnocks.Add({car.particleId, static_cast<float>(towardsWall)});
	}
}

UGCarContactSubsystem* UGCarContactSubsystem::Get(const UObject* worldContext)
{
	const UWorld* world = worldContext ? worldContext->GetWorld() : nullptr;
	return world ? world->GetSubsystem<UGCarContactSubsystem>() : nullptr;
}

bool UGCarContactSubsystem::DoesSupportWorldType(const EWorldType::Type worldType) const
{
	return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

void UGCarContactSubsystem::RegisterCar(UPrimitiveComponent& body, bool bPlayerCar)
{
	UnregisterCar(body);
	FGCarBody& car = bodies.AddDefaulted_GetRef();
	car.body = &body;
	car.bPlayerCar = bPlayerCar;
}

void UGCarContactSubsystem::UnregisterCar(UPrimitiveComponent& body)
{
	bodies.RemoveAllSwap([&body](const FGCarBody& car)
	{
		return car.body == &body;
	});
}

void UGCarContactSubsystem::SetTravelDirection(const UPrimitiveComponent& body, const FVector& direction)
{
	FGCarBody* car = bodies.FindByPredicate([&body](const FGCarBody& known)
	{
		return known.body == &body;
	});
	if (car)
	{
		car->travel = direction.GetSafeNormal();
		car->travelTime = GetWorld()->GetTimeSeconds();
	}
}

void UGCarContactSubsystem::ApplyPendingImpactSlip(const UPrimitiveComponent& body, FGCarImpactSlip& slip)
{
	FGCarBody* car = bodies.FindByPredicate([&body](const FGCarBody& known)
	{
		return known.body == &body;
	});

	if (!car || (car->lateralKnock <= 0.f && car->wallKnock <= 0.f))
	{
		return;
	}
	const float loss = FMath::Max(impactSlipVariable.GetValueOnGameThread(), 0.0f);
	const float time = FMath::Max(impactSlipTimeVariable.GetValueOnGameThread(), 0.0f);
	auto apply = [&slip, loss, time](float& speed, FGCarImpactSlipRules rules)
	{
		rules.minimumLoss = FMath::Min(rules.minimumLoss * loss, 1.0f);
		rules.maximumLoss = FMath::Min(rules.maximumLoss * loss, 1.0f);
		rules.minimumTime *= time;
		rules.maximumTime *= time;
		slip.Hit(speed, rules);
		speed = 0.f;
	};

	// Two moving cars give way together. Keep enough grip to steer through the hit.
	FGCarImpactSlipRules side;
	side.minimumLoss = 0.08f;
	side.maximumLoss = 0.35f;
	side.minimumTime = 0.12f;
	side.maximumTime = 0.4f;
	apply(car->lateralKnock, side);
	apply(car->wallKnock, FGCarImpactSlipRules{});
}

UGCarContactSubsystem::FGCarBody* UGCarContactSubsystem::FindCar(int32 particleId)
{
	return bodies.FindByPredicate([particleId](const FGCarBody& car)
	{
		const UPrimitiveComponent* body = car.body.Get();
		return body && GetParticleId(*body) == particleId;
	});
}

UPrimitiveComponent* UGCarContactSubsystem::FindBody(int32 particleId) const
{
	// A car can be destroyed by whoever was just told about a ram.
	for (const FGCarBody& car : bodies)
	{
		UPrimitiveComponent* body = car.body.Get();
		if (body && GetParticleId(*body) == particleId)
		{
			return body;
		}
	}

	return nullptr;
}

void UGCarContactSubsystem::Deinitialize()
{
	if (callback)
	{
		const UWorld* world = GetWorld();
		if (FPhysScene* scene = world ? world->GetPhysicsScene() : nullptr)
		{
			scene->GetSolver()->UnregisterAndFreeSimCallbackObject_External(callback);
		}

		callback = nullptr;
	}

	Super::Deinitialize();
}

TStatId UGCarContactSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGCarContactSubsystem, STATGROUP_Tickables);
}

void UGCarContactSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

	bodies.RemoveAllSwap([](const FGCarBody& car)
	{
		return !car.body.IsValid();
	});

	if (!callback)
	{
		FPhysScene* scene = bodies.IsEmpty() ? nullptr : GetWorld()->GetPhysicsScene();
		if (!scene)
		{
			return;
		}

		callback = scene->GetSolver()->CreateAndRegisterSimCallbackObject_External<FGCarContactCallback>();
	}

	// Rams of the physics steps that have run since the last tick. A hit takes several steps; it is told once.
	const double now = GetWorld()->GetTimeSeconds();
	recentRams.RemoveAllSwap([now](const FGCarRam& ram)
	{
		return now - ram.time > ramRepeatTime || !ram.rammer.IsValid() || !ram.target.IsValid();
	});
	recentWallRams.RemoveAllSwap([now](const FGWallRam& ram)
		{
			return now - ram.time > ramRepeatTime || !ram.car.IsValid();
		});

	while (Chaos::TSimCallbackOutputHandle<FGCarContactOutput> output = callback->PopOutputData_External())
	{
		for (const FGCarContactKnock& report : output->impacts)
		{
			if (FGCarBody* car = FindCar(report.car))
			{
				car->impactSpeed = FMath::Max(car->impactSpeed, report.speed);
			}
		}
		for (const FGCarContactKnock& report : output->lateralKnocks)
		{
			if (FGCarBody* car = FindCar(report.car))
			{
				car->lateralKnock = FMath::Max(car->lateralKnock, report.speed);
			}
		}
		for (const FGCarContactKnock& report : output->wallKnocks)
		{
			FGCarBody* body = FindCar(report.car);
			if (!body)
			{
				continue;
			}
			body->wallKnock = FMath::Max(body->wallKnock, report.speed);
			if (!body->bPlayerCar)
			{
				continue;
			}
			UPrimitiveComponent* car = body->body.Get();
			FGWallRam* known = recentWallRams.FindByPredicate([car](const FGWallRam& ram)
				{
					return ram.car == car;
				});
			if (known)
			{
				known->time = now;
				continue;
			}
			FGWallRam& ram = recentWallRams.AddDefaulted_GetRef();
			ram.car = car;
			ram.time = now;
			OnWallRammed.Broadcast(car, report.speed);
		}

		for (const FGCarContactRam& report : output->rams)
		{
			UPrimitiveComponent* rammer = FindBody(report.rammer);
			UPrimitiveComponent* target = FindBody(report.target);
			if (!rammer || !target)
			{
				continue;
			}

			FGCarRam* known = recentRams.FindByPredicate([rammer, target](const FGCarRam& ram)
			{
				return ram.rammer == rammer && ram.target == target;
			});
			if (known)
			{
				known->time = now;
				continue;
			}

			FGCarRam& ram = recentRams.AddDefaulted_GetRef();
			ram.rammer = rammer;
			ram.target = target;
			ram.time = now;
			UE_LOG(LogCarContact, Log, TEXT("ram: %s drove into %s at %.0f cm/s"),*GetNameSafe(rammer->GetOwner()), *GetNameSafe(target->GetOwner()), report.speed);
			OnCarRammed.Broadcast(rammer, target, report.speed);
		}
	}

	FGCarContactInput* input = callback->GetProducerInputData_External();
	input->bEnabled = contactVariable.GetValueOnGameThread() != 0;
	input->bDebug = contactDebugVariable.GetValueOnGameThread() != 0;
	input->rules = ReadRules();
	input->cars.Reset();
	for (FGCarBody& car : bodies)
	{
		const UPrimitiveComponent* body = car.body.Get();
		AActor* owner = body ? body->GetOwner() : nullptr;
		if (car.impactSpeed > 0.f && now >= car.nextShakeTime && owner && owner->HasAuthority())
		{
			if (auto* seats = owner->FindComponentByClass<UGVehicleSeatingComponent>())
			{
				seats->ShakeOccupants(UGVehicleImpactShake::ImpactScale(car.impactSpeed));
				car.nextShakeTime = now + 0.18;
			}
		}
		car.impactSpeed = 0.f;
		const int32 particleId = body ? GetParticleId(*body) : INDEX_NONE;
		if (particleId != INDEX_NONE)
		{
			FGCarContactCar& contactCar = input->cars.AddDefaulted_GetRef();
			contactCar.particleId = particleId;
			contactCar.bPlayerCar = car.bPlayerCar;
			contactCar.travel = now - car.travelTime <= travelKnownTime ? car.travel : FVector::ZeroVector;
		}
	}
}
