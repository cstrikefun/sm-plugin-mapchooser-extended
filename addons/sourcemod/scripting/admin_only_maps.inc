ArrayList g_AdminOnlyMaps;

void LoadAdminOnlyMaps()
{
	delete g_AdminOnlyMaps;
	g_AdminOnlyMaps = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));

	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "configs/mapchooser_extended/admin_only_maps.txt");
	File file = OpenFile(path, "r");
	if (!file)
		return;

	char map[PLATFORM_MAX_PATH];
	while (file.ReadLine(map, sizeof(map)))
	{
		int comment = StrContains(map, "//");
		if (comment != -1)
			map[comment] = '\0';
		TrimString(map);
		if (!map[0])
			continue;

		for (int i = 0; map[i]; i++)
			map[i] = CharToLower(map[i]);
		if (g_AdminOnlyMaps.FindString(map) == -1)
			g_AdminOnlyMaps.PushString(map);
	}
	delete file;
}

bool IsAdminOnlyMap(const char[] map)
{
	if (!g_AdminOnlyMaps || !g_AdminOnlyMaps.Length)
		return false;

	char key[PLATFORM_MAX_PATH];
	strcopy(key, sizeof(key), map);
	for (int i = 0; key[i]; i++)
		key[i] = CharToLower(key[i]);
	return g_AdminOnlyMaps.FindString(key) != -1;
}
