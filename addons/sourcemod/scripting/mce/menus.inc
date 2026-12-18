/*
* ============================================================================
*
*  MapChooser Extended
*
*  File:          mce/menus.inc
*  Description:   Base menu functions for the plugin
*
* ============================================================================
*/

/**
 * Starts a new map vote
 *
 * @param when			When the resulting map change should occur.
 * @param inputlist		Optional list of maps to use for the vote, otherwise an internal list of nominations + random maps will be used.
 * @param force			Vote forced by sm_mapvote, ignores mce_endvote and a completed vote.
 */
void InitiateVote(MapChange when, ArrayList inputlist=null, bool force=false)
{
	g_WaitingForVote = true;
	g_WarningInProgress = false;
	// Check if a vote is in progress first
	if (IsVoteInProgress())
	{
		// Can't start a vote, try again in 5 seconds.
		CPrintToChatAll("{green}[MCE]{default} %t", "Cannot Start Vote", FAILURE_TIMER_LENGTH);

		g_WarningTimePassed = 0;

		DataPack data;
		g_RetryTimer = CreateDataTimer(1.0, Timer_StartMapVote, data, TIMER_FLAG_NO_MAPCHANGE | TIMER_REPEAT);

		/* Mapchooser Extended */
		data.WriteCell(FAILURE_TIMER_LENGTH);

		if (g_bRunOff && g_RunoffCount > 0)
			data.WriteString("Revote Warning");
		else
			data.WriteString("Vote Warning");
		/* End Mapchooser Extended */

		data.WriteCell(view_as<int>(when));
		data.WriteCell(view_as<int>(force));
		data.Reset();

		// Kept for the retry, Timer_StartMapVote() hands it back to us
		g_WarningMapList = inputlist;
		return;
	}

	/* If the main map vote has completed (and chosen result) and its currently changing (not a delayed change) we block further attempts */
	if (g_MapVoteCompleted && g_ChangeMapInProgress)
	{
		g_WaitingForVote = false;
		delete g_AdaptiveVoteNominations;
		delete inputlist;
		return;
	}

	CheckMapRestrictions(true, true);

	if (!g_PendingRevoteActive)
	{
		g_ModeStartForwardSent = false;
		delete g_AdaptiveVoteNominations;
	}

	if (inputlist != null || !ModeVotingEnabled())
	{
		StartMapVote(when, inputlist, force);
		return;
	}

	int lowPopulationGroup;
	if (g_LowPopulationVoteGroup && GetClientCountEx(false) < g_ModeVoteMinPlayers)
		lowPopulationGroup = g_LowPopulationVoteGroup;

	if (lowPopulationGroup || NominatedFirstEnabled())
	{
		ArrayList ballot = BuildNominatedMapBallot(lowPopulationGroup);
		if (ballot != null)
		{
			g_RunoffCount = 0;
			StartMapVote(when, ballot, force, 0, true);
			return;
		}
	}

	StartModeVote(when, force);
}

Menu CreateVoteMenu(MenuHandler handler)
{
	MenuAction actions = MenuAction_End | MenuAction_Display | MenuAction_DisplayItem | MenuAction_VoteCancel;
	Handle style = GetMenuStyleHandle(view_as<MenuStyle>(g_iMenuStyle));
	return style != null ? CreateMenuEx(style, handler, actions) : new Menu(handler, actions);
}

int ConfigureVoteMenu(Menu menu)
{
	if (g_bNoVoteOption)
		menu.OptionFlags = MENUFLAG_BUTTON_NOVOTE;

	if (g_bBlockSlots && menu.Style == GetMenuStyleHandle(MenuStyle_Radio))
	{
		menu.AddItem(LINE_ONE, "Choose something...", ITEMDRAW_DISABLED);
		menu.AddItem(LINE_TWO, "...will ya?", ITEMDRAW_DISABLED);

		if (!g_bNoVoteOption)
			menu.AddItem(LINE_SPACER, "", ITEMDRAW_SPACER);
	}

	return menu.ItemCount;
}

void RefuseMapVote()
{
	LogMessage("[MCE] No choices available or unable to display the vote.");
	CPrintToChatAll("{green}[MCE]{default} %t", "Vote No Maps Available");
	g_WaitingForVote = false;
	ResetUnfinishedVote(false);
}

void ResetUnfinishedVote(bool delayUnlock = true)
{
	g_HasVoteStarted = false;
	g_PendingRevoteActive = false;
	g_RunoffCount = 0;
	delete g_AdaptiveVoteNominations;
	if ((!g_MapVoteCompleted || !delayUnlock) && g_bLockNominationsAtWarning)
	{
		if (delayUnlock)
			CreateTimer(g_fTimerUnlockNoms, UnlockNominations, _, TIMER_FLAG_NO_MAPCHANGE);
		else
			UnlockNominations(null);
	}
}

void NotifyNominationsRemoved()
{
	char map[PLATFORM_MAX_PATH];
	for (int i = 0; i < g_NominateList.Length; i++)
	{
		g_NominateList.GetString(i, map, sizeof(map));
		Forward_OnNominationRemoved(map, g_NominateOwners.Get(i));
	}
}

// Log long, paginated ballots in bounded chunks.
void AppendVoteLogItem(char[] buffer, int capacity, const char[] label)
{
	if (strlen(buffer) + strlen(label) + 3 >= capacity && buffer[0])
	{
		LogAction(-1, -1, "[MCE] Maps List: %s", buffer);
		buffer[0] = '\0';
	}
	StrCat(buffer, capacity, "\n- ");
	StrCat(buffer, capacity, label);
}

void StartMapVote(MapChange when, ArrayList inputlist, bool force, int mode = 0, bool nominatedFirst = false)
{
	bool internalVote = inputlist == null;
	bool adaptive = g_AdaptiveVoteNominations != null;
	if (!internalVote && g_PendingRevoteActive)
		mode = g_MapBallotMode;
	g_MapBallotMode = mode;
	ArrayList voteNominations;
	if (internalVote)
	{
		ArrayList pool = BuildVoteMapPool(mode);
		StringMap nominatePool;
		if (mode > 0)
			nominatePool = IndexVoteMaps(pool);

		// Filter before assigning nomination slots, including forced nominations.
		voteNominations = GetVoteNominations(nominatePool, mode);
		StringMap votedNominations;
		if (mode > 0)
			votedNominations = IndexVoteMaps(voteNominations);

		CreateNextVote(voteNominations, pool, votedNominations, mode);
		delete votedNominations;
		delete nominatePool;
		delete pool;

		int maps = voteNominations.Length + g_NextMapList.Length;
		if (!maps)
		{
			delete voteNominations;
			RefuseMapVote();
			return;
		}

		if (mode > 0 && maps == 1)
		{
			char winner[PLATFORM_MAX_PATH];
			ArrayList onlyMap = voteNominations.Length ? voteNominations : g_NextMapList;
			onlyMap.GetString(0, winner, sizeof(winner));
			delete voteNominations;

			NotifyNominationsRemoved();
			if (!g_ModeStartForwardSent)
				NotifyMapVoteStarted();
			FinishMapVote(winner, 0, 0, true);
			return;
		}
	}

	g_ChangeTime = when;
	g_VoteForced = force;
	g_WaitingForVote = false;
	g_HasVoteStarted = true;
	g_VoteMenu = CreateVoteMenu(Handler_MapVoteMenu);

	int MenuRandomShuffleStart = ConfigureVoteMenu(g_VoteMenu);
	int MenuRandomShuffleStop = 0;
	int firstChoice = g_VoteMenu.ItemCount;

	g_VoteMenu.SetTitle("Vote Nextmap");
	g_VoteMenu.VoteResultCallback = Handler_MapVoteFinished;

	static char map[PLATFORM_MAX_PATH];

	/* No input given - Use our internal nominations and maplist */
	if (internalVote)
	{
		g_PendingRevoteActive = false;
		char allMapsBuffer[PLATFORM_MAX_PATH * 3];

		ArrayList randomizeList = null;
		if (g_bRandomizeNominations)
			randomizeList = voteNominations.Clone();

		int voteSize = GetVoteSize(2, mode);

		/* GetVoteNominations() keeps at most voteSize maps */
		int nominationsToAdd = voteNominations.Length;

		char extendItem[32];
		if (mode == 0 && g_bExtendPositionTop && AddExtendToMenu(g_VoteMenu, when, extendItem, sizeof(extendItem)))
		{
			AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), extendItem);
			MenuRandomShuffleStart++;
		}

		for (int i = 0; i < nominationsToAdd; i++)
		{
			voteNominations.GetString(i, map, PLATFORM_MAX_PATH);

			if (randomizeList == null)
			{
				AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), map);
				AddMapItem(map);
			}

			RemoveStringFromArray(g_NextMapList, map);
		}

		/* There should currently be 'nominationsToAdd' unique maps in the vote */

		int i = nominationsToAdd;
		int count = 0;
		int availableMaps = g_NextMapList.Length;

		// i > 0 here: a vote without nominations nor random maps is refused before the menu is created
		if (i < voteSize && availableMaps == 0)
		{
			LogMessage("Not enough maps to fill map list, reducing map count. Adjust mce_include and mce_exclude to avoid this warning.");
			voteSize = i;
		}

		while(i < voteSize)
		{
			g_NextMapList.GetString(count, map, PLATFORM_MAX_PATH);
			count++;

			if (randomizeList == null)
			{
				/* Insert the map and increment our count */
				AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), map);
				AddMapItem(map);
			}
			else
				randomizeList.PushString(map);
			i++;

			//Run out of maps, this will have to do.
			if (count >= availableMaps)
				break;
		}

		if (randomizeList != null)
		{
			// Fisher-Yates Shuffle
			for (int j = randomizeList.Length - 1; j >= 1; j--)
			{
				int k = GetRandomInt(0, j);
				randomizeList.SwapAt(j, k);
			}

			for (int j = 0; j < randomizeList.Length; j++)
			{
				randomizeList.GetString(j, map, PLATFORM_MAX_PATH);
				AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), map);
				AddMapItem(map);
			}

			delete randomizeList;
		}

		if (mode == 0 && !g_bExtendPositionTop && AddExtendToMenu(g_VoteMenu, when, extendItem, sizeof(extendItem)))
		{
			AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), extendItem);
			MenuRandomShuffleStop++;
		}

		if (allMapsBuffer[0])
			LogAction(-1, -1, "[MCE] Maps List: %s", allMapsBuffer);
	}
	else // Nominations-first ballot, external list or runoff shortlist
	{
		int size = inputlist.Length;
		int players = mode > 0 ? GetClientCountEx(false) : 0;
		char allMapsBuffer[PLATFORM_MAX_PATH * 3];

		char extendItem[32];
		if (nominatedFirst && g_bExtendPositionTop && AddExtendToMenu(g_VoteMenu, when, extendItem, sizeof(extendItem)))
		{
			AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), extendItem);
			MenuRandomShuffleStart++;
		}

		for (int i = 0; i < size; i++)
		{
			inputlist.GetString(i, map, PLATFORM_MAX_PATH);

			if (IsMapValidEx(map))
			{
				if (mode > 0 && !MapMeetsVoteGroup(map, mode, players))
					continue;

				AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), map);
				AddMapItem(map);
				if (adaptive && g_AdaptiveVoteNominations.ContainsKey(map))
					MenuRandomShuffleStart = g_VoteMenu.ItemCount;
			}
			else if (StrEqual(map, VOTE_DONTCHANGE) || StrEqual(map, VOTE_EXTEND))
			{
				bool extend = StrEqual(map, VOTE_EXTEND);
				AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), extend ? "Extend" : "Don't Change");
				if (adaptive)
				{
					if (g_VoteMenu.ItemCount == firstChoice)
						MenuRandomShuffleStart++;
					else
						MenuRandomShuffleStop++;
				}
				g_VoteMenu.AddItem(map, extend ? "Extend Map" : "Don't Change");
			}
		}
		delete inputlist;

		if (nominatedFirst && !g_bExtendPositionTop && AddExtendToMenu(g_VoteMenu, when, extendItem, sizeof(extendItem)))
		{
			AppendVoteLogItem(allMapsBuffer, sizeof(allMapsBuffer), extendItem);
			MenuRandomShuffleStop++;
		}

		if (allMapsBuffer[0])
			LogAction(-1, -1, "[MCE] Maps List: %s", allMapsBuffer);
	}

	delete voteNominations;

	if (g_VoteMenu.ItemCount == firstChoice)
	{
		delete g_VoteMenu;
		RefuseMapVote();
		return;
	}

	if (nominatedFirst && g_VoteMenu.ItemCount == firstChoice + 1)
	{
		GetMapItem(g_VoteMenu, firstChoice, map, sizeof(map));
		if (IsMapValidEx(map))
		{
			delete g_VoteMenu;
			NotifyNominationsRemoved();
			NotifyMapVoteStarted();
			FinishMapVote(map, 0, 0, true);
			return;
		}
	}

	int maxPageItems = GetMaxPageItems(g_VoteMenu.Style);
	int pageItems = mode > 0 || adaptive ? g_VoteMenu.ItemCount + (g_bNoVoteOption ? 1 : 0) : GetVoteSize(2);
	if (pageItems <= maxPageItems)
	{
		//This is necessary to get items 9 and 0 as usable voting items
		g_VoteMenu.Pagination = MENU_NO_PAGINATION;
	}

	int shuffleEnd = g_VoteMenu.ItemCount - MenuRandomShuffleStop;
	if (g_bShufflePerClient && MenuRandomShuffleStart + 1 < shuffleEnd)
		MenuShufflePerClient(g_VoteMenu, MenuRandomShuffleStart, shuffleEnd);

	if (!g_VoteMenu.DisplayVoteToAll(g_iVoteDuration))
	{
		delete g_VoteMenu;
		RefuseMapVote();
		return;
	}

	if (internalVote || nominatedFirst)
		NotifyNominationsRemoved();

	// The mode menu has already announced the start of this vote to listeners.
	if ((mode == 0 && !adaptive) || !g_ModeStartForwardSent)
	{
		g_ModeStartForwardSent = true;
		NotifyMapVoteStarted();
	}

	CPrintToChatAll("{green}[MCE]{default} %t", "Nextmap Voting Started");
}

void NotifyMapVoteStarted()
{
	/* Call OnMapVoteStarted() Forward */
	Call_StartForward(g_MapVoteStartForward); // Deprecated
	Call_Finish();

	Call_StartForward(g_MapVoteStartedForward);
	Call_Finish();
}

// Sets the map picked by the vote as next map, or changes to it, following the change time of the vote
void ApplyVoteChangeTime(char[] map)
{
	if (g_ChangeTime == MapChange_MapEnd)
	{
		SetNextMap(map);
		Forward_OnSetNextMap(map);
	}
	else if (g_ChangeTime == MapChange_Instant)
	{
		// Blocks new votes until Timer_ChangeMap() runs, a map change before that kills the timer
		DataPack data;
		g_ChangeMapTimer = CreateDataTimer(4.0, Timer_ChangeMap, data, TIMER_FLAG_NO_MAPCHANGE);
		data.WriteString(map);
		g_ChangeMapInProgress = true;
	}
	else // MapChange_RoundEnd
	{
		SetNextMap(map);
		Forward_OnSetNextMap(map);
		g_ChangeMapAtRoundEnd = true;
	}
}

void FinishMapVote(char[] map, int num_votes, int winning_votes, bool onlyMap = false)
{
	delete g_AdaptiveVoteNominations;
	int percent = num_votes > 0 ? RoundToFloor(float(winning_votes) / float(num_votes) * 100.0) : 0;

	Call_StartForward(g_MapVoteEndForward);
	Call_PushString(map);
	Call_Finish();

	if (strcmp(map, VOTE_EXTEND, false) == 0)
	{
		g_Extends++;

		// `map` is VOTE_EXTEND here, the per-map extend settings belong to the current map
		char sCurrentMap[PLATFORM_MAX_PATH];
		GetCurrentMap(sCurrentMap, sizeof(sCurrentMap));

		int time;
		if (GetMapTimeLimit(time))
		{
			if (time > 0)
				ExtendMapTimeLimit(InternalGetMapExtendTime(sCurrentMap)*60);
		}

		if (g_Cvar_Winlimit != null)
		{
			int winlimit = g_Cvar_Winlimit.IntValue;
			if (winlimit)
				g_Cvar_Winlimit.SetInt(winlimit + InternalGetMapExtendRound(sCurrentMap));
		}

		if (g_Cvar_Maxrounds != null)
		{
			int maxrounds = g_Cvar_Maxrounds.IntValue;
			if (maxrounds)
				g_Cvar_Maxrounds.SetInt(maxrounds + InternalGetMapExtendRound(sCurrentMap));
		}

		if (g_Cvar_Fraglimit != null)
		{
			int fraglimit = g_Cvar_Fraglimit.IntValue;
			if (fraglimit)
				g_Cvar_Fraglimit.SetInt(fraglimit + InternalGetMapExtendFrag(sCurrentMap));
		}

		int iExentedLeft = InternalGetMapMaxExtends(sCurrentMap) - g_Extends;

		CPrintToChatAll("{green}[MCE]{default} %t", "Current Map Extended", percent, num_votes);
		CPrintToChatAll("{green}[MCE]{default} %t", "Available Extends", iExentedLeft);

		LogAction(-1, -1, "[MCE] Voting for next map has finished. \nThe current map has been extended. (Received \"%d\"\%% of %d votes) \nAvailable Extends: %d", percent, num_votes, iExentedLeft);

		if (g_bLockNominationsAtWarning)
		{
			CreateTimer(g_fTimerUnlockNoms, UnlockNominations, _, TIMER_FLAG_NO_MAPCHANGE);
		}

		// We extended, so we'll have to vote again.
		g_RunoffCount = 0;
		g_HasVoteStarted = false;
		g_PendingRevoteActive = false;
		SetupTimeleftTimer();
		ClearNominationsLists();

	}
	else if (strcmp(map, VOTE_DONTCHANGE, false) == 0)
	{
		CPrintToChatAll("{green}[MCE]{default} %t", "Current Map Stays", percent, num_votes);
		LogAction(-1, -1, "[MCE] Current map continues! The Vote has spoken! (Received \"%d\"\%% of %d votes)", percent, num_votes);

		if (g_bLockNominationsAtWarning)
		{
			CreateTimer(g_fTimerUnlockNoms, UnlockNominations, _, TIMER_FLAG_NO_MAPCHANGE);
		}

		g_RunoffCount = 0;
		g_HasVoteStarted = false;
		g_PendingRevoteActive = false;
		SetupTimeleftTimer();
		ClearNominationsLists();
	}
	else
	{
		ApplyVoteChangeTime(map);

		g_HasVoteStarted = false;
		g_MapVoteCompleted = true;
		g_PendingRevoteActive = false;

		int owner = -1;
		bool foundNomination = false;

		if (g_bShowNominator)
		{
			static char nominatedMap[PLATFORM_MAX_PATH];
			int nominateCount = g_NominateList.Length;
			for (int i = 0; i < nominateCount; i++)
			{
				g_NominateList.GetString(i, nominatedMap, sizeof(nominatedMap));
				if (strcmp(nominatedMap, map, false) == 0)
				{
					owner = g_NominateOwners.Get(i);
					foundNomination = true;
					break;
				}
			}
		}

		// Cache Nominator Name
		char ownerName[MAX_NAME_LENGTH];
		bool isOwnerConnected = (g_bShowNominator && foundNomination && owner > 0 && IsClientInGame(owner));
		if (isOwnerConnected)
			GetClientName(owner, ownerName, sizeof(ownerName));

		// Cache Map Display Name with Tier (Static)
		char mapInChat[128];
		int mapTier = InternalGetMapTier(map);
		if (InternalShowMapTierInChat() && mapTier > 0)
		{
			char tierName[32];
			InternalGetTierNameFromInt(mapTier, tierName, sizeof(tierName));
			FormatEx(mapInChat, sizeof(mapInChat), "%s (%s)", map, tierName);
		}
		else
		{
			strcopy(mapInChat, sizeof(mapInChat), map);
		}

		// Per-client chat loop
		for (int i = 1; i <= MaxClients; i++)
		{
			if (!IsClientInGame(i) || (IsFakeClient(i) && !IsClientSourceTV(i)))
				continue;

			if (num_votes > 0)
				CPrintToChat(i, "{green}[MCE]{default} %t", "Nextmap Voting Finished", mapInChat, percent, num_votes);
			else if (onlyMap)
				CPrintToChat(i, "{green}[MCE]{default} %t", "Mode Single Map Selected", mapInChat);
			else
				CPrintToChat(i, "{green}[MCE]{default} %t", "Changed Next Map", mapInChat);

			if (g_bShowNominator && foundNomination && owner > 0)
			{
				if (isOwnerConnected)
					CPrintToChat(i, "{green}[MCE]{default} %t %s", "Nominated by", ownerName);
				else
					CPrintToChat(i, "{green}[MCE]{default} %t %t", "Nominated by", "Disconnected Player");
			}

			ClearStoredNomination(i);
		}

		// Build Log String (Server Language)
		char sPlayerLog[128];
		if (g_bShowNominator && foundNomination && owner > 0)
		{
			SetGlobalTransTarget(LANG_SERVER);
			if (isOwnerConnected)
				FormatEx(sPlayerLog, sizeof(sPlayerLog), " \n%t %s", "Nominated by", ownerName);
			else
				FormatEx(sPlayerLog, sizeof(sPlayerLog), " \n%t %t", "Nominated by", "Disconnected Player");
		}

		LogAction(-1, -1, "[MCE] Voting for next map has finished. \nNextmap: %s. (Received \"%d\"%% of %d votes)%s", 
			map, percent, num_votes, sPlayerLog);

		ClearNominationsLists();
	}
}

public void Handler_MapVoteFinished(Menu menu,
									int num_votes,
									int num_clients,
									const int[][] client_info,
									int num_items,
									const int[][] item_info)
{
	// Implement revote logic - Only run this block if revotes are enabled and this isn't the last revote
	if (g_bRunOff && num_items > 1 && g_RunoffCount < g_iMaxRunOffs)
	{
		g_RunoffCount++;
		int highest_votes = item_info[0][VOTEINFO_ITEM_VOTES];
		int required_percent = g_iPercentRunOff;
		int required_votes = RoundToCeil(float(num_votes) * float(g_iPercentRunOff) / 100.0);

		if (highest_votes == item_info[1][VOTEINFO_ITEM_VOTES])
		{
			g_HasVoteStarted = false;

			//Revote is needed
			ArrayList mapList = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH + 1));

			for (int i = 0; i < num_items; i++)
			{
				if (item_info[i][VOTEINFO_ITEM_VOTES] == highest_votes)
				{
					static char map[PLATFORM_MAX_PATH];

					GetMapItem(menu, item_info[i][VOTEINFO_ITEM_INDEX], map, PLATFORM_MAX_PATH);
					mapList.PushString(map);
				}
				else
					break;
			}

			mapList = KeepAdaptiveRunoffOrder(menu, mapList);
			g_PendingRevoteActive = true;
			LogAction(-1, -1, "[MCE] The top maps had the same number of votes. A revote is needed!");
			CPrintToChatAll("{green}[MCE]{default} %t", "Tie Vote", mapList.Length);

			if (!SetupWarningTimer(WarningType_Revote, g_ChangeTime, mapList, g_VoteForced))
				ResetUnfinishedVote();
			return;
		}
		else if (highest_votes < required_votes)
		{
			g_HasVoteStarted = false;

			//Revote is needed
			ArrayList mapList = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH + 1));

			static char map1[PLATFORM_MAX_PATH];
			GetMapItem(menu, item_info[0][VOTEINFO_ITEM_INDEX], map1, PLATFORM_MAX_PATH);

			mapList.PushString(map1);

			// We allow more than two maps for a revote if they are tied
			for (int i = 1; i < num_items; i++)
			{
				if (mapList.Length < 2 || item_info[i][VOTEINFO_ITEM_VOTES] == item_info[i - 1][VOTEINFO_ITEM_VOTES])
				{
					static char map[PLATFORM_MAX_PATH];
					GetMapItem(menu, item_info[i][VOTEINFO_ITEM_INDEX], map, PLATFORM_MAX_PATH);
					mapList.PushString(map);
				}
				else
					break;
			}

			mapList = KeepAdaptiveRunoffOrder(menu, mapList);
			g_PendingRevoteActive = true;
			LogAction(-1, -1, "[MCE] No map has received more than \"%d\"\%% of the vote.\nA revote is needed!", required_percent);

			CPrintToChatAll("{green}[MCE]{default} %t", "Revote Is Needed", required_percent);
			CPrintToChatAll("{green}[MCE]{default} %t", "Revote Is Needed New Vote");

			if (!SetupWarningTimer(WarningType_Revote, g_ChangeTime, mapList, g_VoteForced))
				ResetUnfinishedVote();
			return;
		}
	}

	char map[PLATFORM_MAX_PATH];
	GetMapItem(menu, item_info[0][VOTEINFO_ITEM_INDEX], map, sizeof(map));
	FinishMapVote(map, num_votes, item_info[0][VOTEINFO_ITEM_VOTES]);
}

bool FormatVoteSpecialItem(const char[] item, char[] display, int maxlen, int client)
{
	if (strcmp(item, VOTE_EXTEND, false) == 0)
		FormatEx(display, maxlen, "%T", "Extend Map", client);
	else if (strcmp(item, VOTE_DONTCHANGE, false) == 0)
		FormatEx(display, maxlen, "%T", "Dont Change", client);
	else if (strcmp(item, LINE_ONE, false) == 0)
		FormatEx(display, maxlen, "%T", "Line One", client);
	else if (strcmp(item, LINE_TWO, false) == 0)
		FormatEx(display, maxlen, "%T", "Line Two", client);
	else
		return false;

	return true;
}

public int Handler_MapVoteMenu(Menu menu, MenuAction action, int param1, int param2)
{
	switch (action)
	{
		case MenuAction_End:
		{
			if (g_VoteMenu == menu)
				g_VoteMenu = null;
			delete menu;
		}

		case MenuAction_Display:
		{
			static char buffer[255];
			Format(buffer, sizeof(buffer), "%T", "Vote Nextmap", param1);
			if (g_MapBallotMode > 0)
			{
				char name[MODE_NAME_LENGTH];
				GetModeName(g_MapBallotMode, name, sizeof(name));
				Format(buffer, sizeof(buffer), "%s\n%s", name, buffer);
			}
			Panel panel = view_as<Panel>(param2);
			panel.SetTitle(buffer);
			//DrawPanelText(panel, "Warning: The Position of the Maps are different for each Player.");
		}

		case MenuAction_DisplayItem:
		{
			char map[PLATFORM_MAX_PATH];
			char buffer[PLATFORM_MAX_PATH + MODE_NAME_LENGTH];

			menu.GetItem(param2, map, PLATFORM_MAX_PATH, _, _, _, param1);

			if (FormatVoteSpecialItem(map, buffer, sizeof(buffer), param1))
				return RedrawMenuItem(buffer);
			if (strcmp(map, LINE_SPACER, false) != 0)
			{
				char formattedDisplay[PLATFORM_MAX_PATH];
				InternalFormatMapDisplay(map, formattedDisplay, sizeof(formattedDisplay), param1, false);

				// Handle custom map markings
				if (g_iMarkCustomMaps == 1 && !InternalIsMapOfficial(map))
				{
					Format(buffer, sizeof(buffer), "%T", "Custom Marked", param1, formattedDisplay);
				}
				else if (g_iMarkCustomMaps == 2 && !InternalIsMapOfficial(map))
				{
					Format(buffer, sizeof(buffer), "%T", "Custom", param1, formattedDisplay);
				}
				else
				{
					// Use the formatted display as-is
					strcopy(buffer, sizeof(buffer), formattedDisplay);
				}
			}

			if (g_AdaptiveVoteNominations != null && buffer[0])
			{
				int mode = FindRotationMapMode(map);
				if (mode > 0)
				{
					char name[MODE_NAME_LENGTH];
					GetModeName(mode, name, sizeof(name));
					Format(buffer, sizeof(buffer), "%s[%s] %s",
						g_AdaptiveVoteNominations.ContainsKey(map) ? "★ " : "", name, buffer);
				}
			}
			else if (g_MapBallotMode > 0 && buffer[0])
			{
				char typeName[MODE_NAME_LENGTH];
				GetMapVoteDetails(map, typeName, sizeof(typeName));
				if (typeName[0])
					Format(buffer, sizeof(buffer), "[%s] %s", typeName, buffer);
			}

			char mapDisplay[32];
			if (InternalGetMapTierName(map, mapDisplay, sizeof(mapDisplay)))
				Format(buffer, sizeof(buffer), "%s [%s]", buffer, mapDisplay);

			if (g_MapBallotMode > 0 && buffer[0])
			{
				if (strcmp(map, g_FeaturedModeMap, false) == 0)
					Format(buffer, sizeof(buffer), "%s · %T", buffer, "Mode History Pick", param1);
				else
				{
					int nominations = GetNominationVotes(map);
					if (nominations)
						Format(buffer, sizeof(buffer), "%s · %T", buffer, "Mode Nominations Count", param1, nominations);
				}
			}

			if (buffer[0] != '\0')
			{
				return RedrawMenuItem(buffer);
			}
			// End Mapchooser Extended
		}

		case MenuAction_VoteCancel:
		{
			// A pending automatic vote must not replace an admin's sm_setnextmap.
			if (g_MapVoteCompleted && !g_VoteForced)
			{
				ResetUnfinishedVote();
				return 0;
			}
			if (param1 == VoteCancel_NoVotes)
			{
				CPrintToChatAll("{green}[MCE]{default} %t", "MCE No Votes Cast");
			}

			// If we receive 0 votes, pick at random.
			if (param1 == VoteCancel_NoVotes && g_bNoVoteMode)
			{
				static char map[PLATFORM_MAX_PATH];

				if ((g_MapBallotMode > 0 || g_AdaptiveVoteNominations != null) && PickPublicDefault(map, sizeof(map)))
				{
					FinishMapVote(map, 0, 0);
					return 0;
				}

				// Only real maps: skip the blocked slots lines, "Extend" and "Don't Change"
				ArrayList maps = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
				for (int item = 0; item < menu.ItemCount; item++)
				{
					GetMapItem(menu, item, map, PLATFORM_MAX_PATH);
					if (IsMapValidEx(map))
						maps.PushString(map);
				}

				if (maps.Length)
				{
					maps.GetString(GetRandomInt(0, maps.Length - 1), map, PLATFORM_MAX_PATH);
					if (g_MapBallotMode > 0 || g_AdaptiveVoteNominations != null)
					{
						delete maps;
						FinishMapVote(map, 0, 0);
						return 0;
					}

					// Same as a won vote: an RTV changes the map, a round end vote at the end of the round
					ApplyVoteChangeTime(map);
					CPrintToChatAll("{green}[MCE]{default} %t", "Changed Next Map", map);
					LogAction(-1, -1, "[MCE] No votes has been receive. Pickup a random map. Nextmap is : %s", map);
					g_MapVoteCompleted = true;
				}
				else
					LogAction(-1, -1, "[MCE] No votes has been receive. No map to pick from the vote.");

				delete maps;
			}
			else
				LogAction(-1, -1, "[MCE] No votes has been receive.");

			ResetUnfinishedVote();
		}
	}

	return 0;
}
