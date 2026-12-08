int g_NominationMenuMode[MAXPLAYERS + 1];

bool UseNominationModes()
{
	return GetFeatureStatus(FeatureType_Native, "MCE_ModeVoteActive") == FeatureStatus_Available && MCE_ModeVoteActive();
}

int NominationHumanCount()
{
	int count;
	for (int client = 1; client <= MaxClients; client++)
	{
		if (IsClientConnected(client) && !IsFakeClient(client))
			count++;
	}
	return count;
}

bool CheckNominationMode(int client, const char[] map)
{
	if (!UseNominationModes())
		return true;

	char name[96];
	int mode = MCE_GetMapMode(map, name, sizeof(name));
	if (!mode || !IsMapValid(map))
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "NE Map Not In Pool", map);
		return false;
	}

	int minimum = MCE_GetModeMinPlayers(mode);
	int players = NominationHumanCount();
	if (players < minimum)
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Mode Needs Players", name, players, minimum);
		return false;
	}
	return true;
}

public Action Command_Modes(int client, int args)
{
	if (!client || !UseNominationModes())
		ReplyToCommand(client, "[NE] %t", "Mode Browser Unavailable");
	else
		DisplayNominationModes(client);
	return Plugin_Handled;
}

void DisplayNominationModes(int client)
{
	Menu menu = new Menu(Handler_NominationModes);
	menu.SetTitle("%T", "Nomination Mode Menu", client);

	ArrayList modes = new ArrayList();
	ArrayList representatives = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
	ArrayList counts = new ArrayList();
	char map[PLATFORM_MAX_PATH], name[96], label[160];
	for (int i = 0; i < g_MapList.Length; i++)
	{
		g_MapList.GetString(i, map, sizeof(map));
		int mode = MCE_GetMapMode(map, name, sizeof(name));
		if (!mode)
			continue;
		int row = modes.FindValue(mode);
		if (row == -1)
		{
			modes.Push(mode);
			representatives.PushString(map);
			counts.Push(1);
		}
		else
			counts.Set(row, counts.Get(row) + 1);
	}

	int players = NominationHumanCount();
	for (int i = 0; i < modes.Length; i++)
	{
		representatives.GetString(i, map, sizeof(map));
		int minimum = MCE_GetModeMinPlayers(MCE_GetMapMode(map, name, sizeof(name)));
		if (minimum > players)
			FormatEx(label, sizeof(label), "%T", "Mode Needs Players", client, name, players, minimum);
		else
			FormatEx(label, sizeof(label), "%T", "Mode Map Count", client, name, counts.Get(i));
		menu.AddItem(map, label, minimum > players ? ITEMDRAW_DISABLED : ITEMDRAW_DEFAULT);
	}
	delete modes;
	delete representatives;
	delete counts;
	if (!menu.ItemCount)
	{
		delete menu;
		CPrintToChat(client, "{green}[NE]{default} %t", "Mode Browser Unavailable");
		return;
	}
	menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_NominationModes(Menu menu, MenuAction action, int client, int item)
{
	if (action == MenuAction_End)
		delete menu;
	else if (action == MenuAction_Select && UseNominationModes() && IsNominateAllowed(client))
	{
		char map[PLATFORM_MAX_PATH], name[96];
		menu.GetItem(item, map, sizeof(map));
		if (CheckNominationMode(client, map))
			AttemptNominate(client, "", MCE_GetMapMode(map, name, sizeof(name)));
	}
	return 0;
}
