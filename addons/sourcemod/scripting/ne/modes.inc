int g_NominationMenuMode[MAXPLAYERS + 1];

enum NominationCategory
{
	NominationCategory_None,
	NominationCategory_Public,
	NominationCategory_Aim,
	NominationCategory_AWP,
	NominationCategory_MiniGames,
	NominationCategory_Other,
	NominationCategory_Count
};

NominationCategory g_NominationMenuCategory[MAXPLAYERS + 1];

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

bool UseNominationCategories()
{
	return UseNominationModes() &&
		GetFeatureStatus(FeatureType_Native, "MCE_IsPublicMap") == FeatureStatus_Available &&
		GetFeatureStatus(FeatureType_Native, "MCE_GetMapVoteDetails") == FeatureStatus_Available;
}

NominationCategory GetNominationCategory(const char[] map, const char[] modeName, const char[] typeName)
{
	if (MCE_IsPublicMap(map))
		return NominationCategory_Public;
	if (StrEqual(typeName[0] ? typeName : modeName, "Aim", false))
		return NominationCategory_Aim;
	if (StrEqual(typeName[0] ? typeName : modeName, "AWP", false))
		return NominationCategory_AWP;
	if (StrEqual(modeName, "MiniGames", false))
		return NominationCategory_MiniGames;
	return NominationCategory_Other;
}

void DisplayNominationCategories(int client)
{
	Menu menu = new Menu(Handler_NominationCategories);
	menu.SetTitle("%T", "Nomination Mode Menu", client);

	int available[NominationCategory_Count], totals[NominationCategory_Count];
	int minimums[NominationCategory_Count];
	int players = NominationHumanCount();
	char map[PLATFORM_MAX_PATH], modeName[96], typeName[96];
	for (int i = 0; i < g_MapList.Length; i++)
	{
		g_MapList.GetString(i, map, sizeof(map));
		if (IsAdminOnlyMap(map))
			continue;
		int mode = MCE_GetMapMode(map, modeName, sizeof(modeName));
		if (!mode)
			continue;
		int minimum = NominationMapMinimum(map, mode, typeName, sizeof(typeName));
		NominationCategory category = GetNominationCategory(map, modeName, typeName);
		if (!totals[category] || minimum < minimums[category])
			minimums[category] = minimum;
		totals[category]++;
		if (players >= minimum)
			available[category]++;
	}

	char names[][] = {"", "Public", "Aim", "AWP", "MiniGames"};
	char info[12], name[96], label[160];
	for (int category = 1; category < view_as<int>(NominationCategory_Count); category++)
	{
		if (category == view_as<int>(NominationCategory_Other))
			FormatEx(name, sizeof(name), "%T", "NE Other Modes", client);
		else
			strcopy(name, sizeof(name), names[category]);

		if (totals[category] && !available[category])
			FormatEx(label, sizeof(label), "%T", "Mode Needs Players", client, name, players, minimums[category]);
		else
			FormatEx(label, sizeof(label), "%T", "Mode Map Count", client, name, available[category]);
		IntToString(category, info, sizeof(info));
		menu.AddItem(info, label, available[category] ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
	}

	menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_NominationCategories(Menu menu, MenuAction action, int client, int item)
{
	if (action == MenuAction_End)
		delete menu;
	else if (action == MenuAction_Select && UseNominationCategories() && IsNominateAllowed(client))
	{
		char info[12];
		menu.GetItem(item, info, sizeof(info));
		AttemptNominate(client, "", 0, view_as<NominationCategory>(StringToInt(info)));
	}
	return 0;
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
		MCE_GetMapMode(row.representative, name, sizeof(name));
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
			AttemptNominate(client, "", MCE_GetMapMode(map, name, sizeof(name)));
	}
	return 0;
}
