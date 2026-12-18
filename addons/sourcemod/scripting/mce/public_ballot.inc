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

// Draw without replacement. Each candidate is checked at most once.
void FillPublic(ArrayList output, ArrayList pool, StringMap groups, StringMap families, int slots)
{
	bool restricted = InternalAreRestrictionsActive();
	char map[PLATFORM_MAX_PATH];
	for (int left = pool.Length; left > 0 && slots > 0; left--)
	{
		int i = GetRandomInt(0, left - 1);
		pool.GetString(i, map, sizeof(map));
		if (i != left - 1)
			pool.SwapAt(i, left - 1);
		if (FindRotationMapMode(map) != g_PublicGroup || IsAdminOnlyMap(map))
			continue;
		if ((restricted && !CanMapFillVote(map, groups)) || !AddFamily(families, map))
			continue;
		output.PushString(map);
		CountMapInGroups(map, groups);
		slots--;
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
