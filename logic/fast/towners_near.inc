/* How far somebody is talked to from: the hero walks up to them. A cow isn't worth the walk. */
constexpr int TalkReach = 5;
constexpr int TalkReachCow = 2;

void CheckTownersNearby()
{
	const TargetAim aim = TargetAimGet();
	int best = 0;

	for (size_t i = 0; i < GetNumTowners(); i++) {
		const Towner &towner = Towners[i];
		const bool cow = towner._ttype == TOWN_COW;
		const int distance = GetDistance(towner.position, cow ? TalkReachCow : TalkReach);
		if (distance == 0)
			continue;
		if (!IsTownerPresent(towner._ttype))
			continue;
		/* Who is pointed at, then the nearest, and a cow after anybody. */
		const int rank = distance + (AimHas(aim, towner.position) ? 0 : TalkReach) + (cow ? 2 * TalkReach : 0);
		if (best != 0 && best <= rank)
			continue;
		best = rank;
		pcursmonst = static_cast<int>(i);
	}
}
