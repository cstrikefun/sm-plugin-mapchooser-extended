void LoadMultimodModes()
{
	delete g_MapModes;
	delete g_MultimodModes;
	delete g_ModeRotation;

	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), MODE_VOTE_CONFIG);
	if (!FileExists(path))
		return;

	KeyValues config = new KeyValues("MultimodModes");
	char root[32];
	if (!config.ImportFromFile(path) || !config.GetSectionName(root, sizeof(root)) ||
		strcmp(root, "MultimodModes") != 0 || !config.GotoFirstSubKey())
	{
		LogError("[MCE] Invalid mode catalog: %s", MODE_VOTE_CONFIG);
		delete config;
		return;
	}

	g_MapModes = new StringMap();
	g_MultimodModes = new ArrayList(sizeof(MultimodMode));

	do
	{
		MultimodMode mode;
		config.GetString("name", mode.name, sizeof(mode.name));
		TrimString(mode.name);
		mode.minPlayers = config.GetNum("min_players");
		if (mode.minPlayers < 0)
			mode.minPlayers = 0;
		if (!mode.name[0] || !config.JumpToKey("maps"))
			continue;

		int modeId = g_MultimodModes.PushArray(mode, sizeof(mode)) + 1;
		if (config.GotoFirstSubKey(false))
		{
			do
			{
				char map[PLATFORM_MAX_PATH];
				config.GetSectionName(map, sizeof(map));
				if (config.GetDataType(NULL_STRING) == KvData_None || config.GetNum(NULL_STRING) != 1)
					continue;

				StringToLowerCase(map);
				if (!g_MapModes.SetValue(map, modeId, false))
					LogError("[MCE] Map %s belongs to more than one mode; using its first entry.", map);
			}
			while (config.GotoNextKey(false));
			config.GoBack();
		}
		config.GoBack();
	}
	while (config.GotoNextKey());
	delete config;

	g_ModeRotation = new StringMap();
	int unclassified, missing;
	char map[PLATFORM_MAX_PATH];
	for (int i = 0; i < g_MapList.Length; i++)
	{
		g_MapList.GetString(i, map, sizeof(map));
		int mode = FindCatalogMapMode(map);
		if (mode <= 0)
			unclassified++;
		else if (!IsMapValidEx(map))
			missing++;
		else
		{
			StringToLowerCase(map);
			g_ModeRotation.SetValue(map, mode);
		}
	}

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

int FindCatalogMapMode(const char[] map)
{
	return FindMapInModeIndex(g_MapModes, map);
}

int FindMapInModeIndex(StringMap index, const char[] map)
{
	char key[PLATFORM_MAX_PATH];
	strcopy(key, sizeof(key), map);
	StringToLowerCase(key);

	int mode;
	index.GetValue(key, mode);
	return mode;
}

int GetModeMinPlayers(int mode)
{
	MultimodMode info;
	if (mode <= 0 || g_MultimodModes == null || mode > g_MultimodModes.Length)
		return 0;

	g_MultimodModes.GetArray(mode - 1, info, sizeof(info));
	return info.minPlayers;
}

void GetModeName(int mode, char[] name, int maxlen)
{
	MultimodMode info;
	g_MultimodModes.GetArray(mode - 1, info, sizeof(info));
	strcopy(name, maxlen, info.name);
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

	int players = GetClientCountEx(false);
	bool restricted = InternalAreRestrictionsActive();
	StringMap emptyGroups = new StringMap();
	char map[PLATFORM_MAX_PATH];

	for (int i = 0; i < maps.Length; i++)
	{
		maps.GetString(i, map, sizeof(map));
		int mode = FindCatalogMapMode(map);
		if (modes.FindValue(mode) == -1 && players >= GetModeMinPlayers(mode) &&
			(!restricted || CanMapFillVote(map, emptyGroups)))
		{
			modes.Push(mode);
		}
	}

	// Restricted maps may enter through an authorized nomination.
	for (int i = 0; i < g_NominateList.Length; i++)
	{
		g_NominateList.GetString(i, map, sizeof(map));
		int mode = FindCatalogMapMode(map);
		if (mode <= 0 || players < GetModeMinPlayers(mode) || modes.FindValue(mode) != -1)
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
