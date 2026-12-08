void LoadModeCatalogEntries(KeyValues config, const char[] section, StringMap entries, int typeId)
{
	if (!config.JumpToKey(section))
		return;

	if (config.GotoFirstSubKey(false))
	{
		do
		{
			if (config.GetDataType(NULL_STRING) == KvData_None || config.GetNum(NULL_STRING) != 1)
				continue;

			char key[PLATFORM_MAX_PATH];
			config.GetSectionName(key, sizeof(key));
			if (!key[0])
				continue;

			StringToLowerCase(key);
			if (entries.SetValue(key, typeId, false))
				continue;

			if (StrEqual(section, "maps"))
			{
				LogError("[MCE] Map %s belongs to more than one type; using its first entry.", key);
			}
			else
			{
				int firstTypeId;
				entries.GetValue(key, firstTypeId);
				MultimodMapType firstType, duplicateType;
				g_MapTypes.GetArray(firstTypeId - 1, firstType, sizeof(firstType));
				g_MapTypes.GetArray(typeId - 1, duplicateType, sizeof(duplicateType));
				LogMessage("[MCE] Duplicate map prefix %s in type %s; using the first entry in %s.", key, duplicateType.name, firstType.name);
			}
		}
		while (config.GotoNextKey(false));
		config.GoBack();
	}
	config.GoBack();
}

int FindModeCatalogType(const char[] map, StringMap maps, StringMap prefixes, int fallbackTypeId)
{
	int typeId;
	if (maps.GetValue(map, typeId))
		return typeId;

	if (prefixes.Size)
	{
		char prefix[PLATFORM_MAX_PATH];
		strcopy(prefix, sizeof(prefix), map);
		for (int length = strlen(prefix); length > 0; length--)
		{
			prefix[length] = '\0';
			if (prefixes.GetValue(prefix, typeId))
				return typeId;
		}
	}
	return fallbackTypeId;
}

void LoadMultimodModes()
{
	delete g_MapTypes;
	delete g_VoteGroups;
	delete g_ModeRotation;

	char configuredPath[PLATFORM_MAX_PATH], path[PLATFORM_MAX_PATH];
	g_Cvar_ModeCatalog.GetString(configuredPath, sizeof(configuredPath));
	if (!configuredPath[0])
		return;

	BuildPath(Path_SM, path, sizeof(path), "%s", configuredPath);
	if (!FileExists(path))
	{
		LogError("[MCE] Mode catalog file not found: %s", configuredPath);
		return;
	}

	KeyValues config = new KeyValues("MultimodModes");
	char root[32];
	if (!config.ImportFromFile(path) || !config.GetSectionName(root, sizeof(root)) ||
		strcmp(root, "MultimodModes") != 0 || !config.GotoFirstSubKey())
	{
		LogError("[MCE] Invalid mode catalog: %s", configuredPath);
		delete config;
		return;
	}

	StringMap maps = new StringMap();
	StringMap prefixes = new StringMap();
	StringMap namedGroups = new StringMap();
	g_MapTypes = new ArrayList(sizeof(MultimodMapType));
	g_VoteGroups = new ArrayList(sizeof(MultimodVoteGroup));
	int fallbackTypeId;

	do
	{
		if (!config.GetNum("enabled", 1))
			continue;

		MultimodMapType type;
		config.GetString("name", type.name, sizeof(type.name));
		TrimString(type.name);
		type.minPlayers = config.GetNum("min_players");
		if (type.minPlayers < 0)
			type.minPlayers = 0;

		char groupName[PLATFORM_MAX_PATH];
		config.GetString("vote_group", groupName, sizeof(groupName));
		TrimString(groupName);
		if (strlen(groupName) >= MODE_NAME_LENGTH)
		{
			LogError("[MCE] Map type %s has a vote_group longer than %d bytes.", type.name, MODE_NAME_LENGTH - 1);
			continue;
		}

		if (!type.name[0])
			continue;

		bool fallback = config.GetNum("fallback") == 1;
		if (config.JumpToKey("maps") || config.JumpToKey("prefixes"))
			config.GoBack();
		else if (!fallback)
			continue;

		if (!groupName[0] || !namedGroups.GetValue(groupName, type.voteGroup))
		{
			MultimodVoteGroup group;
			// A group without active maps does not contribute a player minimum.
			group.minPlayers = -1;
			if (groupName[0])
				strcopy(group.name, sizeof(group.name), groupName);
			else
				strcopy(group.name, sizeof(group.name), type.name);
			type.voteGroup = g_VoteGroups.PushArray(group, sizeof(group)) + 1;
			if (groupName[0])
				namedGroups.SetValue(groupName, type.voteGroup);
		}

		int typeId = g_MapTypes.PushArray(type, sizeof(type)) + 1;
		LoadModeCatalogEntries(config, "maps", maps, typeId);
		LoadModeCatalogEntries(config, "prefixes", prefixes, typeId);
		if (fallback)
		{
			if (!fallbackTypeId)
			{
				fallbackTypeId = typeId;
			}
			else
			{
				MultimodMapType firstType;
				g_MapTypes.GetArray(fallbackTypeId - 1, firstType, sizeof(firstType));
				LogMessage("[MCE] Duplicate fallback in type %s; using the first fallback in %s.", type.name, firstType.name);
			}
		}
	}
	while (config.GotoNextKey());
	delete config;
	delete namedGroups;

	g_ModeRotation = new StringMap();
	int unclassified, missing;
	char map[PLATFORM_MAX_PATH], key[PLATFORM_MAX_PATH];
	for (int i = 0; i < g_MapList.Length; i++)
	{
		g_MapList.GetString(i, map, sizeof(map));
		strcopy(key, sizeof(key), map);
		StringToLowerCase(key);
		int typeId = FindModeCatalogType(key, maps, prefixes, fallbackTypeId);
		if (!typeId)
			unclassified++;
		else if (!IsMapValidEx(map))
			missing++;
		else
		{
			g_ModeRotation.SetValue(key, typeId);
			MultimodMapType type;
			g_MapTypes.GetArray(typeId - 1, type, sizeof(type));
			MultimodVoteGroup group;
			g_VoteGroups.GetArray(type.voteGroup - 1, group, sizeof(group));
			if (group.minPlayers < 0 || type.minPlayers < group.minPlayers)
			{
				group.minPlayers = type.minPlayers;
				g_VoteGroups.SetArray(type.voteGroup - 1, group, sizeof(group));
			}
		}
	}
	delete maps;
	delete prefixes;

	if (g_Cvar_ModeVote.BoolValue && (g_ModeRotation.Size || missing))
	{
		if (unclassified)
			LogMessage("[MCE] Maplist entries without a mode: %d.", unclassified);
		if (missing)
			LogMessage("[MCE] Catalog entries in maplist without a playable BSP: %d.", missing);
	}
}

bool ModeVotingEnabled()
{
	return g_Cvar_ModeVote != null && g_Cvar_ModeVote.BoolValue && g_ModeRotation != null && g_ModeRotation.Size > 0;
}

bool GetRotationMapType(const char[] map, MultimodMapType type)
{
	if (g_ModeRotation == null)
		return false;

	char key[PLATFORM_MAX_PATH];
	strcopy(key, sizeof(key), map);
	StringToLowerCase(key);

	int typeId;
	if (!g_ModeRotation.GetValue(key, typeId))
		return false;

	g_MapTypes.GetArray(typeId - 1, type, sizeof(type));
	return true;
}

int FindRotationMapMode(const char[] map)
{
	MultimodMapType type;
	return GetRotationMapType(map, type) ? type.voteGroup : 0;
}

bool MapMeetsVoteGroup(const char[] map, int mode, int players)
{
	MultimodMapType type;
	return GetRotationMapType(map, type) && (mode < 0 || type.voteGroup == mode) && players >= type.minPlayers;
}

int GetModeMinPlayers(int mode)
{
	if (mode <= 0 || g_VoteGroups == null || mode > g_VoteGroups.Length)
		return 0;

	MultimodVoteGroup group;
	g_VoteGroups.GetArray(mode - 1, group, sizeof(group));
	return group.minPlayers >= 0 ? group.minPlayers : 0;
}

void GetModeName(int mode, char[] name, int maxlen)
{
	MultimodVoteGroup group;
	g_VoteGroups.GetArray(mode - 1, group, sizeof(group));
	strcopy(name, maxlen, group.name);
}

int GetMapVoteDetails(const char[] map, char[] typeName, int maxlen)
{
	typeName[0] = '\0';
	MultimodMapType type;
	if (!GetRotationMapType(map, type))
		return -1;

	char groupName[MODE_NAME_LENGTH];
	GetModeName(type.voteGroup, groupName, sizeof(groupName));
	if (strcmp(type.name, groupName) != 0)
		strcopy(typeName, maxlen, type.name);

	return type.minPlayers;
}

StringMap IndexVoteMaps(ArrayList maps)
{
	StringMap result = new StringMap();
	char map[PLATFORM_MAX_PATH];
	for (int i = 0; i < maps.Length; i++)
	{
		maps.GetString(i, map, sizeof(map));
		StringToLowerCase(map);
		result.SetValue(map, 1);
	}
	return result;
}

ArrayList GetEligibleVoteModes()
{
	ArrayList modes = new ArrayList();
	ArrayList maps = BuildVoteMapPool(-1);
	StringMap nominatePool = IndexVoteMaps(maps);

	bool restricted = InternalAreRestrictionsActive();
	StringMap emptyGroups = new StringMap();
	char map[PLATFORM_MAX_PATH];

	for (int i = 0; i < maps.Length; i++)
	{
		maps.GetString(i, map, sizeof(map));
		int mode = FindRotationMapMode(map);
		if (modes.FindValue(mode) == -1 &&
			(!restricted || CanMapFillVote(map, emptyGroups)))
		{
			modes.Push(mode);
		}
	}

	// Restricted maps may enter through an authorized nomination.
	for (int i = 0; i < g_NominateList.Length; i++)
	{
		g_NominateList.GetString(i, map, sizeof(map));
		int mode = FindRotationMapMode(map);
		if (mode <= 0 || modes.FindValue(mode) != -1)
			continue;

		StringToLowerCase(map);
		if (nominatePool.ContainsKey(map))
			modes.Push(mode);
	}

	modes.Sort(Sort_Ascending, Sort_Integer);
	delete emptyGroups;
	delete nominatePool;
	delete maps;
	return modes;
}

void StartModeVote(MapChange when, bool force)
{
	ArrayList modes = GetEligibleVoteModes();
	if (!modes.Length)
	{
		delete modes;
		RefuseMapVote();
		return;
	}

	g_WaitingForVote = false;
	g_PendingRevoteActive = false;
	g_HasVoteStarted = true;
	g_ChangeTime = when;
	g_VoteForced = force;
	g_RunoffCount = 0;

	Menu menu = CreateVoteMenu(Handler_ModeVoteMenu);
	char extendItem[32], key[12], name[MODE_NAME_LENGTH];
	int shuffleStart = ConfigureVoteMenu(menu);
	int shuffleStop;

	if (g_bExtendPositionTop && AddExtendToMenu(menu, when, extendItem, sizeof(extendItem)))
		shuffleStart++;

	for (int i = 0; i < modes.Length; i++)
	{
		int mode = modes.Get(i);
		IntToString(mode, key, sizeof(key));
		GetModeName(mode, name, sizeof(name));
		menu.AddItem(key, name);
	}

	if (!g_bExtendPositionTop && AddExtendToMenu(menu, when, extendItem, sizeof(extendItem)))
		shuffleStop++;

	if (modes.Length == 1 && !extendItem[0])
	{
		QueueModeMapVote(modes.Get(0));
		delete modes;
		delete menu;
		return;
	}
	delete modes;

	menu.SetTitle("Vote Next Mode");
	menu.VoteResultCallback = Handler_ModeVoteFinished;
	g_VoteMenu = menu;
	// SourceMod retains the shared ballot across pages. Reserve a slot for its no-vote button.
	if (menu.ItemCount + (g_bNoVoteOption ? 1 : 0) <= GetMaxPageItems(menu.Style))
		menu.Pagination = MENU_NO_PAGINATION;

	if (g_bShufflePerClient)
		MenuShufflePerClient(menu, shuffleStart, menu.ItemCount - shuffleStop);

	if (!menu.DisplayVoteToAll(g_iVoteDuration))
	{
		delete g_VoteMenu;
		RefuseMapVote();
		return;
	}

	g_ModeStartForwardSent = true;
	NotifyMapVoteStarted();
	CPrintToChatAll("{green}[MCE]{default} %t", "Mode Voting Started");
}

void QueueModeMapVote(int mode)
{
	if (g_ModeAdvanceTimer != null)
		return;

	AnnounceSelectedMode(mode);
	g_PendingVoteMode = mode;
	g_ModeAdvanceTimer = CreateTimer(0.1, Timer_StartModeMapVote, GetGameTime() + FAILURE_TIMER_LENGTH,
		TIMER_FLAG_NO_MAPCHANGE | TIMER_REPEAT);
}

public Action Timer_StartModeMapVote(Handle timer, float deadline)
{
	int mode = g_PendingVoteMode;
	bool blocked = IsVoteInProgress();
	bool canContinue = ModeVotingEnabled() && !g_ChangeMapInProgress &&
		(g_VoteForced || (!g_MapVoteCompleted && (g_ChangeTime != MapChange_MapEnd || g_bEndOfMapVote))) &&
		GetClientCountEx(false) >= GetModeMinPlayers(mode);

	if (canContinue && blocked && GetGameTime() < deadline)
		return Plugin_Continue;

	g_ModeAdvanceTimer = null;
	g_PendingVoteMode = 0;
	if (!canContinue || blocked)
	{
		RefuseMapVote();
		return Plugin_Stop;
	}

	CheckMapRestrictions(true, true);
	StartMapVote(g_ChangeTime, null, g_VoteForced, mode);
	return Plugin_Stop;
}

public void Handler_ModeVoteFinished(Menu menu, int num_votes, int num_clients,
	const int[][] client_info, int num_items, const int[][] item_info)
{
	int winner;
	for (int i = 1; i < num_items && item_info[i][VOTEINFO_ITEM_VOTES] == item_info[0][VOTEINFO_ITEM_VOTES]; i++)
	{
		if (GetRandomInt(0, i) == 0)
			winner = i;
	}

	char item[32];
	GetMapItem(menu, item_info[winner][VOTEINFO_ITEM_INDEX], item, sizeof(item));

	int mode = StringToInt(item);
	if (mode > 0)
		QueueModeMapVote(mode);
	else
	{
		NotifyNominationsRemoved();
		FinishMapVote(item, num_votes, item_info[0][VOTEINFO_ITEM_VOTES]);
	}
}

void AnnounceSelectedMode(int mode)
{
	char name[MODE_NAME_LENGTH];
	GetModeName(mode, name, sizeof(name));
	CPrintToChatAll("{green}[MCE]{default} %t", "Mode Voting Finished", name);
	LogMessage("[MCE] Vote selected mode %s.", name);
}

public int Handler_ModeVoteMenu(Menu menu, MenuAction action, int param1, int param2)
{
	switch (action)
	{
		case MenuAction_Display:
		{
			char title[128];
			FormatEx(title, sizeof(title), "%T", "Vote Next Mode", param1);
			view_as<Panel>(param2).SetTitle(title);
		}

		case MenuAction_DisplayItem:
		{
			char item[32], display[128];
			menu.GetItem(param2, item, sizeof(item), _, _, _, param1);
			if (FormatVoteSpecialItem(item, display, sizeof(display), param1))
				return RedrawMenuItem(display);
		}

		case MenuAction_VoteCancel:
		{
			if (param1 == VoteCancel_NoVotes)
			{
				CPrintToChatAll("{green}[MCE]{default} %t", "MCE No Votes Cast");
				if (g_bNoVoteMode)
				{
					int selected, count;
					char item[32];
					for (int i = 0; i < menu.ItemCount; i++)
					{
						GetMapItem(menu, i, item, sizeof(item));
						int mode = StringToInt(item);
						if (mode > 0 && GetRandomInt(0, count++) == 0)
							selected = mode;
					}
					if (selected > 0)
					{
						QueueModeMapVote(selected);
						return 0;
					}
				}
			}

			ResetUnfinishedVote();
		}

		case MenuAction_End:
		{
			if (g_VoteMenu == menu)
				g_VoteMenu = null;
			delete menu;
		}
	}

	return 0;
}
