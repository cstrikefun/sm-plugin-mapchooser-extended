// MultiMod opts into Public defaults with _low_population.vote_group = Public.
int g_PublicGroup;

void MapFamily(const char[] map, char[] key, int length)
{
	strcopy(key, length, map);
	StringToLowerCase(key);
	// Only strip seasonal suffixes, never e.g. fy_snow_bysavi.
	static const char seasons[][] = { "_winter", "_xmas", "_snow", "_christmas", "_newyear" };
	for (int i = 0; i < sizeof(seasons); i++)
	{
		int pos = StrContains(key, seasons[i]);
		if (pos > 0 && (StrContains(key, "_") < pos || StrContains(key, "$") == 0))
			key[pos] = '\0';
	}
	if (StrEqual(key, "de_winter_aztec"))
		strcopy(key, length, "de_aztec");
}

bool AddFamily(StringMap families, const char[] map)
{
	char key[PLATFORM_MAX_PATH];
	MapFamily(map, key, sizeof(key));
	return families.SetValue(key, 1, false);
}

// Pick the leading four by frequency, then sample the rest without replacement.
// Keep map/group restrictions and the caller's nomination order intact.
void FillPublic(ArrayList output, ArrayList pool, StringMap groups, StringMap families, int slots)
{
	bool restricted = InternalAreRestrictionsActive();
	char map[PLATFORM_MAX_PATH], key[PLATFORM_MAX_PATH];
	for (int i = pool.Length - 1; i >= 0; i--)
	{
		pool.GetString(i, map, sizeof(map));
		if (FindRotationMapMode(map) != g_PublicGroup || IsAdminOnlyMap(map))
			pool.Erase(i);
	}
	for (int slot = 0; slot < slots; slot++)
	{
		int best = -1, score = -1, ties;
		for (int i = 0; i < pool.Length; i++)
		{
			pool.GetString(i, map, sizeof(map));
			MapFamily(map, key, sizeof(key));
			if (families.ContainsKey(key) || (restricted && !CanMapFillVote(map, groups)))
				continue;
			int count = slot < 4 ? MapPopularity(map) : 0;
			if (count < score)
				continue;
			if (count > score)
			{
				score = count;
				ties = 0;
			}
			if (GetRandomInt(0, ties++) == 0)
				best = i;
		}
		if (best < 0)
			break;
		pool.GetString(best, map, sizeof(map));
		output.PushString(map);
		AddFamily(families, map);
		CountMapInGroups(map, groups);
		pool.Erase(best);
	}
}

bool PickPublicDefault(char[] map, int length)
{
	if (!g_PublicGroup)
		return false;
	ArrayList pool = BuildVoteMapPool(g_PublicGroup);
	ArrayList result = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	StringMap groups = new StringMap();
	StringMap families = new StringMap();
	FillPublic(result, pool, groups, families, 1);
	bool found = result.Length > 0;
	if (found)
		result.GetString(0, map, length);
	delete pool;
	delete result;
	delete groups;
	delete families;
	return found;
}
