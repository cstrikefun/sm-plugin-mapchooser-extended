void LoadLowPopulationSettings(KeyValues config, StringMap groupIndexes)
{
	config.Rewind();
	if (!config.JumpToKey("_low_population"))
		return;

	int minPlayers = config.GetNum("mode_vote_min_players");
	if (minPlayers <= 0)
		return;

	char name[PLATFORM_MAX_PATH];
	config.GetString("vote_group", name, sizeof(name));
	TrimString(name);
	StringToLowerCase(name);
	int index;
	if (!groupIndexes.GetValue(name, index))
	{
		LogError("[MCE] Unknown vote_group in _low_population: %s", name);
		return;
	}

	g_LowPopulationVoteGroup = index + 1;
	if (StrEqual(name, "public"))
		g_PublicGroup = index + 1;
	g_ModeVoteMinPlayers = minPlayers;
}

void LoadGroupVoteSettings(KeyValues config)
{
	StringMap ids = new StringMap();
	MultimodVoteGroup group;
	char key[PLATFORM_MAX_PATH];
	for (int i = 0; i < g_VoteGroups.Length; i++)
	{
		g_VoteGroups.GetArray(i, group, sizeof(group));
		group.weight = 1;
		group.guaranteed = false;
		g_VoteGroups.SetArray(i, group, sizeof(group));
		// KeyValues may return section names in the casing first seen by the engine.
		strcopy(key, sizeof(key), group.name);
		StringToLowerCase(key);
		ids.SetValue(key, i);
	}

	LoadLowPopulationSettings(config, ids);
	config.Rewind();
	int guarantees;
	if (config.JumpToKey("_vote_groups") && config.GotoFirstSubKey())
	{
		do
		{
			config.GetSectionName(key, sizeof(key));
			StringToLowerCase(key);
			int id;
			if (!ids.GetValue(key, id))
			{
				LogError("[MCE] Unknown or duplicate group in _vote_groups: %s", key);
				continue;
			}
			ids.Remove(key);
			g_VoteGroups.GetArray(id, group, sizeof(group));

			char value[64];
			config.GetString("weight", value, sizeof(value), "1");
			TrimString(value);
			int weight;
			if (!value[0] || strlen(value) > 4 || StringToIntEx(value, weight) != strlen(value) || weight < 0 || weight > 1000)
				LogError("[MCE] Invalid weight for %s (expected 0..1000); using 1.", group.name);
			else
				group.weight = weight;

			group.guaranteed = config.GetNum("always") == 1;
			if (group.guaranteed)
				guarantees++;
			g_VoteGroups.SetArray(id, group, sizeof(group));
		}
		while (config.GotoNextKey());
	}
	delete ids;
	if (guarantees > g_Cvar_ModeChoices.IntValue)
		LogError("[MCE] %d guaranteed groups exceed mce_mode_choices %d; eligible guarantees take slots in catalog order.", guarantees, g_Cvar_ModeChoices.IntValue);
}

ArrayList SelectModeBallot(ArrayList eligible, int limit)
{
	ArrayList selected = new ArrayList();
	ArrayList candidates = new ArrayList();
	MultimodVoteGroup group;
	for (int i = 0; i < eligible.Length; i++)
	{
		int mode = eligible.Get(i);
		g_VoteGroups.GetArray(mode - 1, group, sizeof(group));
		if (group.guaranteed)
		{
			if (selected.Length < limit)
				selected.Push(mode);
		}
		else if (group.weight > 0)
			candidates.Push(mode);
	}

	while (selected.Length < limit && candidates.Length > limit - selected.Length)
	{
		// Draw by group weight. Remove each winner so it cannot appear twice.
		int winner;
		float total;
		for (int i = 0; i < candidates.Length; i++)
		{
			g_VoteGroups.GetArray(candidates.Get(i) - 1, group, sizeof(group));
			total += float(group.weight);
			if (i == 0 || GetURandomFloat() * total < float(group.weight))
				winner = i;
		}
		selected.Push(candidates.Get(winner));
		candidates.Erase(winner);
	}
	if (candidates.Length <= limit - selected.Length)
	{
		for (int i = 0; i < candidates.Length; i++)
			selected.Push(candidates.Get(i));
	}
	delete candidates;
	selected.Sort(Sort_Ascending, Sort_Integer);
	int first = selected.FindValue(g_PublicGroup);
	if (first > 0)
		selected.SwapAt(0, first);
	return selected;
}
