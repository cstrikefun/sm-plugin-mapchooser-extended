enum ModeSource
{
	ModeSource_Unknown,
	ModeSource_Exact,
	ModeSource_Marker,
	ModeSource_Profile,
	ModeSource_Prefix,
	ModeSource_Fallback
}

enum ModeCfgIssue
{
	ModeCfgIssue_None,
	ModeCfgIssue_InvalidMarker,
	ModeCfgIssue_UnknownMarker,
	ModeCfgIssue_ConflictingMarkers,
	ModeCfgIssue_ConflictingProfiles
}

enum struct ModeClassification
{
	ModeSource source;
	ModeCfgIssue issue;
	char match[PLATFORM_MAX_PATH];
}

StringMap g_ModeClassifications;
ArrayList g_ModeReviewMaps;

bool IsModeIdentifier(const char[] name)
{
	for (int i = 0; name[i]; i++)
	{
		if (!IsCharAlpha(name[i]) && !IsCharNumeric(name[i]) && name[i] != '_' && name[i] != '-')
			return false;
	}
	return name[0] != '\0';
}

bool IsModeMapCfgDirectory(const char[] path)
{
	if (StrContains(path, "cfg/", false) != 0)
		return false;

	char part[PLATFORM_MAX_PATH];
	int length;
	for (int i = 4; ; i++)
	{
		if (path[i] == '/' || path[i] == '\0')
		{
			part[length] = '\0';
			if (!IsModeIdentifier(part) || StrEqual(part, "secret", false))
				return false;
			if (!path[i])
				return true;
			length = 0;
		}
		else
		{
			part[length++] = path[i];
		}
	}
}

bool IsModeMapCfgBasename(const char[] map)
{
	for (int i = 0; map[i]; i++)
	{
		if (!IsCharAlpha(map[i]) && !IsCharNumeric(map[i]) && map[i] != '_' && map[i] != '-' &&
			map[i] != '$' && map[i] != '.')
			return false;
	}
	return map[0] != '\0';
}

// Reads one literal argument. Other commands, nested execs and substitutions are ignored.
bool ReadModeCfgArgument(const char[] line, int start, char[] argument, int size, bool allowQuoted)
{
	while (IsCharSpace(line[start]))
		start++;

	bool quoted = allowQuoted && line[start] == '"';
	if (quoted)
		start++;

	int length;
	while (line[start] && (quoted ? line[start] != '"' : !IsCharSpace(line[start])))
	{
		if (length >= size - 1)
			return false;
		argument[length++] = line[start++];
	}
	argument[length] = '\0';
	if (!length || (quoted && line[start++] != '"'))
		return false;

	while (IsCharSpace(line[start]))
		start++;
	return !line[start] || (line[start] == '/' && line[start + 1] == '/');
}

int ReadMapCfgMode(const char[] map, const char[] directory, StringMap typeIds, StringMap profiles,
	ModeClassification result)
{
	if (!directory[0] || !IsModeMapCfgBasename(map))
		return 0;

	char path[PLATFORM_MAX_PATH];
	if (strlen(directory) + strlen(map) + 5 >= sizeof(path))
		return 0;
	FormatEx(path, sizeof(path), "%s/%s.cfg", directory, map);
	File file = OpenFile(path, "r");
	if (file == null)
		return 0;

	char line[512], argument[PLATFORM_MAX_PATH], marker[PLATFORM_MAX_PATH], profile[PLATFORM_MAX_PATH];
	bool firstLine = true, skipLine, invalidMarker, conflictingMarkers, conflictingProfiles;
	int profileType;
	while (file.ReadLine(line, sizeof(line)))
	{
		int length = strlen(line);
		bool complete = length < sizeof(line) - 1 || line[length - 1] == '\n';
		if (!complete || skipLine)
		{
			skipLine = !complete;
			firstLine = false;
			continue;
		}

		int start;
		if (firstLine && length >= 3 && line[0] == 0xEF && line[1] == 0xBB && line[2] == 0xBF)
			start = 3;
		firstLine = false;
		while (IsCharSpace(line[start]))
			start++;
		if (line[start] == '/' && line[start + 1] == '/')
		{
			start += 2;
			while (IsCharSpace(line[start]))
				start++;
			if (strncmp(line[start], "mce_type", 8, false) != 0 ||
				(line[start + 8] && !IsCharSpace(line[start + 8])))
				continue;

			if (!ReadModeCfgArgument(line, start + 8, argument, sizeof(argument), false) ||
				!IsModeIdentifier(argument))
			{
				invalidMarker = true;
				continue;
			}
			StringToLowerCase(argument);
			if (!marker[0])
				strcopy(marker, sizeof(marker), argument);
			else if (!StrEqual(marker, argument))
				conflictingMarkers = true;
		}
		else if (strncmp(line[start], "exec", 4, false) == 0 && IsCharSpace(line[start + 4]) &&
			ReadModeCfgArgument(line, start + 4, argument, sizeof(argument), true))
		{
			StringToLowerCase(argument);
			int matchedType;
			if (!profiles.GetValue(argument, matchedType))
				continue;
			if (matchedType < 0 || (profileType && profileType != matchedType))
				conflictingProfiles = true;
			else if (!profileType)
			{
				profileType = matchedType;
				strcopy(profile, sizeof(profile), argument);
			}
		}
	}
	delete file;

	if (invalidMarker || conflictingMarkers)
		result.issue = invalidMarker ? ModeCfgIssue_InvalidMarker : ModeCfgIssue_ConflictingMarkers;
	else if (marker[0])
	{
		strcopy(result.match, sizeof(result.match), marker);
		int markerType;
		if (typeIds.GetValue(marker, markerType))
		{
			result.source = ModeSource_Marker;
			return markerType;
		}
		result.issue = ModeCfgIssue_UnknownMarker;
	}
	else if (conflictingProfiles)
		result.issue = ModeCfgIssue_ConflictingProfiles;
	else if (profileType)
	{
		strcopy(result.match, sizeof(result.match), profile);
		result.source = ModeSource_Profile;
		return profileType;
	}
	return 0;
}

int ClassifyModeMap(const char[] map, const char[] key, const char[] directory, StringMap maps,
	StringMap typeIds, StringMap profiles, StringMap prefixes, int fallbackTypeId, ModeClassification result)
{
	int typeId;
	if (maps.GetValue(key, typeId))
	{
		result.source = ModeSource_Exact;
		strcopy(result.match, sizeof(result.match), key);
		return typeId;
	}

	typeId = ReadMapCfgMode(map, directory, typeIds, profiles, result);
	if (typeId || (result.issue != ModeCfgIssue_None && result.issue != ModeCfgIssue_ConflictingProfiles))
		return typeId;

	if (prefixes.Size)
	{
		char prefix[PLATFORM_MAX_PATH];
		strcopy(prefix, sizeof(prefix), key);
		for (int length = strlen(prefix); length > 0; length--)
		{
			prefix[length] = '\0';
			if (prefixes.GetValue(prefix, typeId))
			{
				result.source = ModeSource_Prefix;
				strcopy(result.match, sizeof(result.match), prefix);
				return typeId;
			}
		}
	}

	if (fallbackTypeId)
		result.source = ModeSource_Fallback;
	return fallbackTypeId;
}

bool GetModeClassification(const char[] map, ModeClassification result)
{
	if (g_ModeClassifications == null)
		return false;

	char key[PLATFORM_MAX_PATH];
	strcopy(key, sizeof(key), map);
	StringToLowerCase(key);
	return g_ModeClassifications.GetArray(key, result, sizeof(result));
}

void FormatModeClassification(const char[] map, char[] source, int size)
{
	ModeClassification result;
	if (!GetModeClassification(map, result))
	{
		strcopy(source, size, g_ModeClassifications == null ? "unknown (catalog unavailable)" : "unknown (outside maplist)");
		return;
	}

	switch (result.source)
	{
		case ModeSource_Exact: FormatEx(source, size, "exact (%s)", result.match);
		case ModeSource_Marker: FormatEx(source, size, "map cfg mce_type (%s)", result.match);
		case ModeSource_Profile: FormatEx(source, size, "map cfg profile (%s)", result.match);
		case ModeSource_Prefix: FormatEx(source, size, "prefix (%s)", result.match);
		case ModeSource_Fallback: strcopy(source, size, "fallback");
		default: strcopy(source, size, "unknown");
	}

	switch (result.issue)
	{
		case ModeCfgIssue_InvalidMarker: StrCat(source, size, " (invalid mce_type)");
		case ModeCfgIssue_UnknownMarker: Format(source, size, "%s (unknown mce_type %s)", source, result.match);
		case ModeCfgIssue_ConflictingMarkers: StrCat(source, size, " (conflicting mce_type markers)");
		case ModeCfgIssue_ConflictingProfiles: StrCat(source, size, " (conflicting map cfg profiles)");
		case ModeCfgIssue_None:
		{
			if (result.source == ModeSource_Unknown)
				StrCat(source, size, " (no matching rule)");
		}
	}
}

void PrintModeReviewMaps(int client)
{
	if (g_ModeReviewMaps == null)
	{
		PrintToConsole(client, "[MCE] Mode catalog unavailable.");
		return;
	}

	PrintToConsole(client, "[MCE] Playable maps to review (unknown, fallback or cfg conflict): %d", g_ModeReviewMaps.Length);
	char map[PLATFORM_MAX_PATH], source[PLATFORM_MAX_PATH + 64];
	for (int i = 0; i < g_ModeReviewMaps.Length; i++)
	{
		g_ModeReviewMaps.GetString(i, map, sizeof(map));
		FormatModeClassification(map, source, sizeof(source));
		PrintToConsole(client, "%s: %s", map, source);
	}
}
