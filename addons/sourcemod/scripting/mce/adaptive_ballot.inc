StringMap g_NominationOrder;
int g_NextNominationOrder;

// Maps marked in the initial nomination ballot remain marked in its runoff.
StringMap g_AdaptiveVoteNominations;

enum struct RankedNomination
{
	char map[PLATFORM_MAX_PATH];
	bool admin;
	int votes;
	int order;
}

bool NominatedFirstEnabled()
{
	return g_Cvar_NominatedFirst.BoolValue && g_Cvar_NominationSlots.IntValue > 0;
}

public int CompareRankedNominations(int first, int second, Handle array, Handle unused)
{
	RankedNomination a, b;
	view_as<ArrayList>(array).GetArray(first, a, sizeof(a));
	view_as<ArrayList>(array).GetArray(second, b, sizeof(b));
	if (a.admin != b.admin)
		return a.admin ? -1 : 1;
	if (a.votes != b.votes)
		return b.votes - a.votes;
	return a.order - b.order;
}

ArrayList BuildNominatedMapBallot(int lowPopulationGroup = 0)
{
	if (!lowPopulationGroup && !g_NominateList.Length)
		return null;

	ArrayList pool = BuildVoteMapPool(-1);
	ArrayList ranked = new ArrayList(sizeof(RankedNomination));
	ArrayList nominatedModes = new ArrayList();
	char key[PLATFORM_MAX_PATH];

	for (int i = 0; i < pool.Length; i++)
	{
		RankedNomination entry;
		pool.GetString(i, entry.map, sizeof(entry.map));
		strcopy(key, sizeof(key), entry.map);
		StringToLowerCase(key);
		if (!g_NominationOrder.GetValue(key, entry.order))
			continue;

		entry.admin = FindNomination(entry.map, 0) >= 0;
		entry.votes = g_bNominationVotes ? GetNominationVotes(entry.map) - (entry.admin ? 1 : 0) : 0;
		ranked.PushArray(entry, sizeof(entry));

		int mode = FindRotationMapMode(entry.map);
		if (nominatedModes.FindValue(mode) == -1)
			nominatedModes.Push(mode);

		// A nomination outside the cut should not return as a random alternative.
		pool.Erase(i--);
	}

	if (!lowPopulationGroup && !ranked.Length)
	{
		delete nominatedModes;
		delete ranked;
		delete pool;
		return null;
	}

	ranked.SortCustom(CompareRankedNominations);
	ArrayList ballot = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	ArrayList chosenModes = new ArrayList();
	StringMap groups = new StringMap();
	g_AdaptiveVoteNominations = new StringMap();
	StringMap families = new StringMap();
	int slots = g_Cvar_NominationSlots.IntValue;
	int alternatives = lowPopulationGroup ? -1 : g_Cvar_AlternativeMaps.IntValue;
	int ballotSize = g_Cvar_NominationBallotSize.IntValue;
	if (alternatives < 0 && slots > ballotSize)
		slots = ballotSize;
	for (int i = 0; i < ranked.Length && ballot.Length < slots; i++)
	{
		RankedNomination entry;
		ranked.GetArray(i, entry, sizeof(entry));
		if (g_PublicGroup && !AddFamily(families, entry.map))
			continue;
		ballot.PushString(entry.map);
		g_AdaptiveVoteNominations.SetValue(entry.map, 1);
		chosenModes.Push(FindRotationMapMode(entry.map));
		CountMapInGroups(entry.map, groups);
	}

	if (alternatives < 0)
		alternatives = ballotSize - ballot.Length;
	if (g_PublicGroup)
		FillPublic(ballot, pool, groups, families, ballotSize - ballot.Length);
	else if (alternatives > 0)
		AddRandomAlternatives(ballot, pool, nominatedModes, chosenModes, groups, alternatives, lowPopulationGroup);
	delete families;
	delete groups;
	delete chosenModes;
	delete nominatedModes;
	delete ranked;
	delete pool;
	if (!ballot.Length)
	{
		delete g_AdaptiveVoteNominations;
		delete ballot;
	}
	return ballot;
}

void AddRandomAlternatives(ArrayList ballot, ArrayList pool, ArrayList nominatedModes, ArrayList chosenModes,
	StringMap groups, int slots, int lowPopulationGroup)
{
	ArrayList alternativeModes = new ArrayList();
	bool scoped = !lowPopulationGroup && g_Cvar_AlternativeScope.IntValue == 1;
	bool restricted = InternalAreRestrictionsActive();
	char map[PLATFORM_MAX_PATH];
	for (int slot = 0; slot < slots; slot++)
	{
		int best = -1, bestScore = -1, ties;
		for (int i = 0; i < pool.Length; i++)
		{
			pool.GetString(i, map, sizeof(map));
			int mode = FindRotationMapMode(map);
			if (lowPopulationGroup && mode != lowPopulationGroup)
				continue;
			if (scoped && nominatedModes.FindValue(mode) == -1)
				continue;
			if (restricted && !CanMapFillVote(map, groups))
				continue;

			// Prefer a new mode, then a mode that has not supplied another alternative.
			int score = alternativeModes.FindValue(mode) != -1 ? 0 : (chosenModes.FindValue(mode) != -1 ? 1 : 2);
			if (score < bestScore)
				continue;
			if (score > bestScore)
			{
				bestScore = score;
				ties = 0;
			}
			if (GetRandomInt(0, ties++) == 0)
				best = i;
		}

		if (best == -1)
			break;

		pool.GetString(best, map, sizeof(map));
		ballot.PushString(map);
		pool.Erase(best);
		alternativeModes.Push(FindRotationMapMode(map));
		CountMapInGroups(map, groups);
	}
	delete alternativeModes;
}

ArrayList KeepAdaptiveRunoffOrder(Menu menu, ArrayList shortlist)
{
	if (g_AdaptiveVoteNominations == null)
		return shortlist;

	ArrayList ordered = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	char item[PLATFORM_MAX_PATH];
	for (int i = 0; i < menu.ItemCount; i++)
	{
		GetMapItem(menu, i, item, sizeof(item));
		if (shortlist.FindString(item) != -1)
			ordered.PushString(item);
	}
	delete shortlist;
	return ordered;
}
