#include "AI/Chase/GChasePack.h"

namespace
{
	// Seconds without a report after which a car is no longer part of the pack.
	constexpr double memberTimeout = 0.5;

	// Two cars in a column swap rows only once one is clearly ahead of the other.
	constexpr float rankMargin = 200.0f;

	// The last car of a column moves to the other one when that is shorter by this many cars.
	constexpr int32 laneImbalance = 2;

	// A car that has just come back from a turn waits this long before the next one, seconds.
	constexpr double turnRest = 2.0;

	// The front car of a column gets its turn once it is within this many rows of its place.
	constexpr float turnReadyRows = 2.0f;

	// A car on its turn that has fallen this far behind the player car gives the turn up.
	constexpr float turnGiveUpDistance = 2500.0f;

	// A pack car ahead matters when it is this close along the road and this close across it.
	constexpr float followLookAhead = 2200.0f;
	constexpr float followLaneWidth = 285.0f;

	// Gap, centre to centre, kept to the car ahead, and how hard the speed limit reacts to a gap that differs from it.
	// Shorter than a row of the pack, so cars holding their places do not brake for each other.
	constexpr float followGap = 600.0f;
	constexpr float followGain = 1.5f;

	// A car this much slower than the chase is driven around rather than followed, once this car closes on it
	// at passClosingSpeed or more and would reach it within passTime seconds. Parked cars and wrecks are seen from
	// further away: they do not move over, and a row of them takes a while to get around.
	constexpr float passSlowerBy = 700.0f;
	constexpr float passClosingSpeed = 400.0f;
	constexpr float passTime = 1.6f;
	constexpr float obstacleTime = 3.0f;

	// A free stretch of road has to be this wide to be worth steering for. Being off the wanted place costs this share
	// of what being off the car's own place does, when choosing between two stretches.
	constexpr float passMinimumRoom = 20.0f;
	constexpr float passWantedWeight = 0.01f;

	// A car aims this much wider around something than it has to: it does not stop moving sideways at once.
	constexpr float passAimSpare = 70.0f;

	// Room left around a pack car when deciding whether it is in the way.
	constexpr float memberLengthMargin = 150.0f;
	constexpr float memberWidthMargin = 100.0f;
	constexpr float blockMargin = 50.0f;
}

bool FGChasePack::HoldsRow(const FGChasePackMember& member)
{
	const bool bOnItsSide = member.bHoldsAhead ? member.lead > 0.0f : member.lead < 0.0f;
	return member.flankSide == 0.0f && !member.bBlocks && !member.bFallingBack && !member.bObstacle && bOnItsSide;
}

const FGChasePack::FGChasePackMember* FGChasePack::Find(uint32 car) const
{
	return members.FindByPredicate([car](const FGChasePackMember& member) { return member.car == car; });
}

int32 FGChasePack::CountLane(const FGChasePackMember& self, int32 lane) const
{
	int32 count = 0;
	for (const FGChasePackMember& other : members)
	{
		count += other.car != self.car && HoldsRow(other) && other.lane == lane && other.bHoldsAhead == self.bHoldsAhead ? 1 : 0;
	}

	return count;
}

int32 FGChasePack::PickLane(const FGChasePackMember& self) const
{
	// The column on the side the car is on, or the other one when that has fewer cars.
	const int32 own = self.across >= 0.0f ? 1 : -1;
	return CountLane(self, -own) < CountLane(self, own) ? -own : own;
}

int32 FGChasePack::RankInLane(const FGChasePackMember& self) const
{
	int32 rank = 0;
	for (const FGChasePackMember& other : members)
	{
		if (other.car == self.car || !HoldsRow(other) || other.lane != self.lane || other.bHoldsAhead != self.bHoldsAhead)
		{
			continue;
		}

		// Positive when the other car is closer to the player car than this one.
		const float gap = self.bHoldsAhead ? self.lead - other.lead : other.lead - self.lead;
		const bool bWasCloser = other.row < self.row || (other.row == self.row && other.car < self.car);
		if (gap > rankMargin || (gap >= -rankMargin && bWasCloser))
		{
			++rank;
		}
	}

	return rank;
}

void FGChasePack::UpdateTurns(double time, int32 maxFlankers, int32 maxBlockers, const FGChaseProfile& profile)
{
	int32 flankers = 0;
	int32 blockers = 0;
	bool bRightTaken = false;
	bool bLeftTaken = false;

	for (FGChasePackMember& member : members)
	{
		// A turn ends when its car starts for the back, crashes or loses touch with the player car.
		if (member.flankSide != 0.0f && (member.bFallingBack || member.bObstacle || member.lead < -turnGiveUpDistance))
		{
			member.flankSide = 0.0f;
			member.restStartTime = time;
		}

		if (member.flankSide != 0.0f)
		{
			++flankers;
			bRightTaken |= member.flankSide > 0.0f;
			bLeftTaken |= member.flankSide < 0.0f;
		}

		// A turn ahead of the player car ends the same way, or when the car gets clean away from the player car.
		const bool bLostTouch = member.lead < -turnGiveUpDistance || member.lead > profile.EngageRangeAhead;
		if (member.bBlocks && (member.bFallingBack || member.bObstacle || bLostTouch))
		{
			member.bBlocks = false;
			member.restStartTime = time;
		}

		blockers += member.bBlocks ? 1 : 0;
	}

	// The place ahead of the player car goes to a car that is ahead of it already, the nearest one first;
	// failing that, to a car that has been beside it for long enough. That car gives its side up.
	if (blockers < maxBlockers)
	{
		FGChasePackMember* next = nullptr;
		for (FGChasePackMember& member : members)
		{
			const bool bFree = !member.bObstacle && !member.bFallingBack && !member.bAttacking && !member.bBlocks
				&& member.bTakesTurns && !member.bHoldsAhead && time - member.restStartTime >= turnRest;
			const bool bAhead = member.flankSide == 0.0f && member.lead > profile.ContactLength && member.lead < profile.EngageRangeAhead;
			const bool bBeside = member.flankSide != 0.0f && member.bWantsBlock;
			if (!bFree || (!bAhead && !bBeside))
			{
				continue;
			}

			const bool bNextIsAhead = next && next->flankSide == 0.0f;
			if (!next || (bAhead && (!bNextIsAhead || member.lead < next->lead)))
			{
				next = &member;
			}
		}

		if (next)
		{
			if (next->flankSide != 0.0f)
			{
				--flankers;
				(next->flankSide > 0.0f ? bRightTaken : bLeftTaken) = false;
			}

			next->bBlocks = true;
			next->blockStartTime = time;
			next->flankSide = 0.0f;
		}
	}

	// A free side goes to the front car of the column behind it, once that car is in its place and rested.
	const float sides[2] = { nextTurnSide, -nextTurnSide };
	for (const float side : sides)
	{
		if (flankers >= maxFlankers || (side > 0.0f ? bRightTaken : bLeftTaken))
		{
			continue;
		}

		const int32 lane = side > 0.0f ? 1 : -1;
		for (FGChasePackMember& member : members)
		{
			const bool bReady = HoldsRow(member) && member.bTakesTurns && !member.bHoldsAhead && !member.bAttacking
				&& member.lane == lane && member.row == 0
				&& member.lead > profile.HoldLead - profile.RowSpacing * turnReadyRows
				&& time - member.restStartTime >= turnRest;
			if (bReady)
			{
				member.flankSide = side;
				nextTurnSide = -side;
				++flankers;
				break;
			}
		}
	}
}

FGChasePackSlot FGChasePack::Report(uint32 car, const FGChasePackReport& report, const FGChaseProfile& profile, double time, int32 maxAttackers, int32 maxFlankers,
	int32 maxBlockers)
{
	members.RemoveAllSwap([time](const FGChasePackMember& member) { return time - member.lastReportTime > memberTimeout; });

	int32 selfIndex = members.IndexOfByPredicate([car](const FGChasePackMember& member) { return member.car == car; });
	const bool bWasChasing = selfIndex != INDEX_NONE && !members[selfIndex].bObstacle;
	if (selfIndex == INDEX_NONE)
	{
		selfIndex = members.AddDefaulted();
		members[selfIndex].car = car;
	}

	// A parked car that wakes up joins the chase like a new one.
	const bool bJoins = !bWasChasing && !report.bObstacle;

	{
		FGChasePackMember& self = members[selfIndex];
		const bool bStartsBack = report.bFallingBack && !self.bFallingBack;

		self.lead = report.lead;
		self.across = report.across;
		self.speed = report.speed;
		self.width = report.width > 0.0f ? report.width : profile.ContactWidth;
		self.bAttacking = report.bAttacking;
		self.bFallingBack = report.bFallingBack;
		self.bObstacle = report.bObstacle;
		self.bTakesTurns = report.bTakesTurns;
		self.bWantsBlock = report.bWantsBlock;
		self.lastReportTime = time;
		self.bHoldsAhead = profile.HoldLead > 0.0f;

		if (self.bFallingBack)
		{
			// The rest before the next turn counts from the moment the car is back in a column.
			self.restStartTime = time;
		}

		if (bJoins)
		{
			self.lane = PickLane(self);
		}
		else if (bStartsBack)
		{
			// Down its own side: the other column is across the player car. The columns even out at their tails.
			self.lane = self.across >= 0.0f ? 1 : -1;
		}
		else if (HoldsRow(self) && !self.bAttacking)
		{
			// The last car of a long column moves over to a clearly shorter one.
			const int32 othersInLane = CountLane(self, self.lane);
			const int32 othersThere = CountLane(self, -self.lane);
			if (RankInLane(self) >= othersInLane && othersInLane + 1 - othersThere >= laneImbalance)
			{
				self.lane = -self.lane;
			}
		}

		// A row follows from the order the cars of a column are really in, so no car has to pass another to reach its place.
		// A car on its turn left from the front; any other car that is not in a column is headed for its back.
		// The cars ahead of the player car queue there in the order they came.
		if (HoldsRow(self))
		{
			self.row = RankInLane(self);
		}
		else if (self.bBlocks)
		{
			self.row = 0;
			for (const FGChasePackMember& other : members)
			{
				self.row += other.car != self.car && other.bBlocks && other.blockStartTime < self.blockStartTime ? 1 : 0;
			}
		}
		else
		{
			self.row = self.flankSide != 0.0f ? 0 : CountLane(self, self.lane);
		}
	}

	UpdateTurns(time, maxFlankers, maxBlockers, profile);

	const FGChasePackMember& self = members[selfIndex];
	const bool bInColumn = HoldsRow(self);

	FGChasePackSlot slot;
	slot.lane = self.lane;
	slot.row = self.row;
	slot.flankSide = self.flankSide;
	slot.bBlocks = self.bBlocks;

	const float carLength = profile.ContactLength;
	const float blockWidth = profile.ContactWidth + blockMargin;
	int32 attackers = 0;

	for (const FGChasePackMember& other : members)
	{
		if (other.car == car)
		{
			continue;
		}

		attackers += other.bAttacking ? 1 : 0;
		slot.bReliefWaiting |= HoldsRow(other) && other.bTakesTurns && !other.bHoldsAhead;

		// From behind: a car in the player car's own lane, between this car and the player car, or a car that is going for
		// a hit from behind already. The gap between the columns takes one car at a time.
		const bool bInGap = FMath::Abs(other.across) < blockWidth && other.lead < 0.0f && other.lead > self.lead - carLength * 0.5f;
		const bool bHitsFromBehind = other.bAttacking && other.flankSide == 0.0f && !other.bBlocks;
		slot.bRearBlocked |= bInGap || bHitsFromBehind;

		// From a side: a car in the strip next to the player car that this car would drive up or drop down.
		const bool bAlongStrip = other.lead > FMath::Min(self.lead, 0.0f) - carLength && other.lead < FMath::Max(self.lead, 0.0f) + carLength;
		if (bAlongStrip)
		{
			slot.bRightBlocked |= FMath::Abs(other.across - profile.SideClearance) < blockWidth;
			slot.bLeftBlocked |= FMath::Abs(other.across + profile.SideClearance) < blockWidth;
		}
	}

	// Rams are for the cars beside the player car, the car right in front of it and the front car of each column, a few at a time.
	const bool bInPlaceToRam = self.flankSide != 0.0f || (self.bBlocks && self.row == 0) || (bInColumn && self.row == 0);
	slot.bHasAttackSlot = self.bAttacking || (bInPlaceToRam && attackers < FMath::Max(0, maxAttackers));
	return slot;
}

bool FGChasePack::HasRoom(uint32 car, int32 maxChasers, double time) const
{
	if (maxChasers <= 0)
	{
		return true;
	}

	int32 chasers = 0;
	for (const FGChasePackMember& member : members)
	{
		// Parked cars and wrecks are known to the pack without being in the chase.
		if (member.bObstacle)
		{
			continue;
		}

		if (member.car == car)
		{
			return true;
		}

		chasers += time - member.lastReportTime <= memberTimeout ? 1 : 0;
	}

	return chasers < maxChasers;
}

float FGChasePack::LimitSideways(uint32 car, float wantedAcross, const FGChaseProfile& profile) const
{
	const FGChasePackMember* self = Find(car);
	if (!self)
	{
		return wantedAcross;
	}

	const float besideLength = profile.ContactLength + memberLengthMargin;
	const float sideGap = profile.ContactWidth + memberWidthMargin;
	float limited = wantedAcross;

	for (const FGChasePackMember& other : members)
	{
		// A car in line with this one is the following limit's business, not a car beside it.
		const float toOther = other.across - self->across;
		if (other.car == car || FMath::Abs(other.lead - self->lead) >= besideLength || FMath::Abs(toOther) < profile.ContactWidth * 0.5f)
		{
			continue;
		}

		// Only a car on the side this one is moving to can be in the way.
		if (toOther * (limited - self->across) <= 0.0f)
		{
			continue;
		}

		// Stop short of it, but never back away from it: a car that slides into this one is a crash, not a reason to leave the road.
		limited = toOther > 0.0f
			? FMath::Max(FMath::Min(limited, other.across - sideGap), FMath::Min(self->across, wantedAcross))
			: FMath::Min(FMath::Max(limited, other.across + sideGap), FMath::Max(self->across, wantedAcross));
	}

	return limited;
}

FGChaseDodge FGChasePack::SteerAround(uint32 car, float wantedAcross, float playerSpeed, float leftEdge, float rightEdge,
	const FGChaseProfile& profile, bool bObstaclesOnly) const
{
	FGChaseDodge dodge;
	dodge.across = wantedAcross;

	const FGChasePackMember* self = Find(car);
	if (!self)
	{
		return dodge;
	}

	// Stretches across the road the middle of this car has to keep out of: one around everything it is about to run into.
	TArray<FFloatInterval, TInlineAllocator<8>> blocked;
	bool bInTheWay = false;
	for (const FGChasePackMember& other : members)
	{
		const float ahead = other.lead - self->lead;
		const float closing = self->speed - other.speed;
		const bool bSlow = other.bObstacle || (!bObstaclesOnly && playerSpeed - other.speed > passSlowerBy);
		if (other.car == car || !bSlow || closing < passClosingSpeed)
		{
			continue;
		}

		if (ahead < profile.ContactLength * 0.5f || ahead > profile.ContactLength + closing * (other.bObstacle ? obstacleTime : passTime))
		{
			continue;
		}

		const float reach = (profile.ContactWidth + other.width) * 0.5f + memberWidthMargin;
		blocked.Emplace(other.across - reach - passAimSpare, other.across + reach + passAimSpare);

		// The nearest one this car is heading into as it drives now.
		if (FMath::Abs(self->across - other.across) < reach && (!bInTheWay || ahead < dodge.ahead))
		{
			bInTheWay = true;
			dodge.ahead = ahead;
			dodge.speed = other.speed;
		}
	}

	if (blocked.IsEmpty())
	{
		return dodge;
	}

	blocked.Sort([](const FFloatInterval& first, const FFloatInterval& second) { return first.Min < second.Min; });

	// The car stays in the free stretch it is in: crossing behind an obstacle to a better one takes longer than reaching it does.
	// From right behind an obstacle it goes for the nearest free stretch, and of two equally near for the one closer to the wanted place.
	// With no free stretch at all it has the whole road to cross, which stops it.
	// The road is at least as wide as where the car itself drives.
	leftEdge = FMath::Min(leftEdge, self->across);
	rightEdge = FMath::Max(rightEdge, self->across);
	float sideways = rightEdge - leftEdge;
	float bestCost = MAX_flt;
	const auto consider = [&](float low, float high)
	{
		if (high - low < passMinimumRoom)
		{
			return;
		}

		const float nearest = FMath::Clamp(self->across, low, high);
		const float target = FMath::Clamp(wantedAcross, low, high);
		const float cost = FMath::Abs(nearest - self->across) + FMath::Abs(target - wantedAcross) * passWantedWeight;
		if (cost < bestCost)
		{
			bestCost = cost;
			sideways = FMath::Abs(nearest - self->across);
			dodge.across = target;
		}
	};

	float freeFrom = leftEdge;
	for (const FFloatInterval& stretch : blocked)
	{
		consider(freeFrom, FMath::Min(stretch.Min, rightEdge));
		freeFrom = FMath::Max(freeFrom, stretch.Max);
	}

	consider(freeFrom, rightEdge);
	dodge.sideways = bInTheWay ? sideways : 0.0f;
	return dodge;
}

float FGChasePack::GetFollowingSpeedLimit(uint32 car) const
{
	const FGChasePackMember* self = Find(car);
	float limit = MAX_flt;
	if (!self)
	{
		return limit;
	}

	for (const FGChasePackMember& other : members)
	{
		// A wreck is driven around, not queued behind.
		const float ahead = other.lead - self->lead;
		if (other.car == car || other.bObstacle || ahead <= 0.0f || ahead >= followLookAhead || FMath::Abs(other.across - self->across) >= followLaneWidth)
		{
			continue;
		}

		limit = FMath::Min(limit, FMath::Max(0.0f, other.speed + (ahead - followGap) * followGain));
	}

	return limit;
}

bool FGChasePack::IsSpotFree(uint32 car, float lead, float across, float clearance) const
{
	for (const FGChasePackMember& other : members)
	{
		if (other.car != car && FMath::Square(other.lead - lead) + FMath::Square(other.across - across) < FMath::Square(clearance))
		{
			return false;
		}
	}

	return true;
}
