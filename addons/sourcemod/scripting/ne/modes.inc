int g_NominationMenuMode[MAXPLAYERS + 1];

enum struct NominationModeRow
{
	int mode;
	int minimum;
	int maps;
	char representative[PLATFORM_MAX_PATH];
}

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

int NominationMapMinimum(const char[] map, int mode, char[] typeName, int length)
{
	if (GetFeatureStatus(FeatureType_Native, "MCE_GetMapVoteDetails") == FeatureStatus_Available)
		return MCE_GetMapVoteDetails(map, typeName, length);

	typeName[0] = '\0';
	return MCE_GetModeMinPlayers(mode);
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

	char typeName[96];
	int minimum = NominationMapMinimum(map, mode, typeName, sizeof(typeName));
	int players = NominationHumanCount();
	if (players < minimum)
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Mode Needs Players", typeName[0] ? typeName : name, players, minimum);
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

// Browser-only IDs sort before the positive vote-group IDs. Never pass them to MCE.
int NominationBrowserRow(int group, char[] name, int length, const char[] typeName)
{
	if (StrEqual(name, "Public", false))
		return -3;
	if (StrEqual(typeName, "Aim", false) || StrEqual(typeName, "AWP", false))
	{
		strcopy(name, length, typeName);
		return StrEqual(typeName, "Aim", false) ? -2 : -1;
	}
	return group;
}

void DisplayNominationModes(int client)
{
	Menu menu = new Menu(Handler_NominationModes);
	menu.SetTitle("%T", "Nomination Mode Menu", client);

	ArrayList rows = new ArrayList(sizeof(NominationModeRow));
	char map[PLATFORM_MAX_PATH], name[96], typeName[96], label[160];
	int players = NominationHumanCount();
	for (int i = 0; i < g_MapList.Length; i++)
	{
		g_MapList.GetString(i, map, sizeof(map));
		if (IsAdminOnlyMap(map))
			continue;
		int mode = MCE_GetMapMode(map, name, sizeof(name));
		if (!mode)
			continue;
		int minimum = NominationMapMinimum(map, mode, typeName, sizeof(typeName));
		mode = NominationBrowserRow(mode, name, sizeof(name), typeName);
		int index = rows.FindValue(mode);
		NominationModeRow row;
		if (index == -1)
		{
			row.mode = mode;
			row.minimum = minimum;
			strcopy(row.representative, sizeof(row.representative), map);
			index = rows.PushArray(row);
		}
		else
		{
			rows.GetArray(index, row);
			if (minimum < row.minimum)
			{
				row.minimum = minimum;
				strcopy(row.representative, sizeof(row.representative), map);
			}
		}
		if (players >= minimum)
			row.maps++;
		rows.SetArray(index, row);
	}

	rows.Sort(Sort_Ascending, Sort_Integer);
	for (int i = 0; i < rows.Length; i++)
	{
		NominationModeRow row;
		rows.GetArray(i, row);
		int group = MCE_GetMapMode(row.representative, name, sizeof(name));
		NominationMapMinimum(row.representative, group, typeName, sizeof(typeName));
		NominationBrowserRow(group, name, sizeof(name), typeName);
		if (!row.maps)
			FormatEx(label, sizeof(label), "%T", "Mode Needs Players", client, name, players, row.minimum);
		else
			FormatEx(label, sizeof(label), "%T", "Mode Map Count", client, name, row.maps);
		menu.AddItem(row.representative, label, row.maps ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
	}
	delete rows;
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
		{
			char typeName[96];
			int group = MCE_GetMapMode(map, name, sizeof(name));
			NominationMapMinimum(map, group, typeName, sizeof(typeName));
			AttemptNominate(client, "", NominationBrowserRow(group, name, sizeof(name), typeName));
		}
	}
	return 0;
}
