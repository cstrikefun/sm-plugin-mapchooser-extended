#define POPULARITY_WINDOW (30 * 24 * 60 * 60)
#define POPULARITY_MIN_SECONDS 300
// At most 8640 sessions of at least five minutes can end in a 30-day window.
#define POPULARITY_MAX_SESSIONS 10000
#define POPULARITY_LINE_SIZE (PLATFORM_MAX_PATH + 16)

enum struct PopularitySession
{
	int ended;
	char map[PLATFORM_MAX_PATH];
}

ArrayList g_PopularitySessions;
StringMap g_PopularityCounts;
int g_PopularityOldestEnd;
bool g_PopularityLoaded;
bool g_PopularityRecorded;

void PopularityKey(const char[] map, char[] key, int size)
{
	strcopy(key, size, map);
	for (int i = 0; key[i]; i++)
		key[i] = CharToLower(key[i]);
}

bool ParsePopularitySession(char[] line, PopularitySession session)
{
	TrimString(line);
	int i;
	int ended;
	while (IsCharNumeric(line[i]))
	{
		int digit = line[i++] - '0';
		if (ended > (2147483647 - digit) / 10)
			return false;
		ended = ended * 10 + digit;
	}
	if (ended <= 0 || !IsCharSpace(line[i]))
		return false;

	while (IsCharSpace(line[i]))
		i++;
	int length = strlen(line[i]);
	if (!length || length >= sizeof(session.map))
		return false;
	for (int j = i; line[j]; j++)
	{
		if (IsCharSpace(line[j]))
			return false;
	}

	session.ended = ended;
	PopularityKey(line[i], session.map, sizeof(session.map));
	return true;
}

bool ReadPopularity(int now)
{
	char path[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "data/mce_popularity.txt");
	if (!FileExists(path))
	{
		BuildPath(Path_SM, path, sizeof(path), "data/mce_popularity.txt.bak");
		if (!FileExists(path))
			return true;
	}

	int size = FileSize(path);
	if (size < 0 || size > POPULARITY_MAX_SESSIONS * POPULARITY_LINE_SIZE)
		return false;

	File history = OpenFile(path, "r");
	if (history == null)
		return false;

	char line[POPULARITY_LINE_SIZE];
	PopularitySession session;
	bool overflow;
	bool skipLine;
	while (history.ReadLine(line, sizeof(line)))
	{
		int length = strlen(line);
		bool partial = length == sizeof(line) - 1 && line[length - 1] != '\n';
		if (!skipLine && !partial && ParsePopularitySession(line, session) &&
			session.ended > now - POPULARITY_WINDOW && session.ended <= now)
		{
			if (g_PopularitySessions.Length == POPULARITY_MAX_SESSIONS)
			{
				overflow = true;
				break;
			}
			g_PopularitySessions.PushArray(session, sizeof(session));
		}
		skipLine = partial;
	}
	bool success = !overflow && history.EndOfFile();
	delete history;
	return success;
}

void RefreshPopularity(int now)
{
	g_PopularityCounts.Clear();
	g_PopularityOldestEnd = 0;
	PopularitySession session;
	for (int i = g_PopularitySessions.Length - 1; i >= 0; i--)
	{
		g_PopularitySessions.GetArray(i, session, sizeof(session));
		if (session.ended <= now - POPULARITY_WINDOW)
		{
			g_PopularitySessions.Erase(i);
			continue;
		}

		int count = 0;
		g_PopularityCounts.GetValue(session.map, count);
		g_PopularityCounts.SetValue(session.map, count + 1);
		if (!g_PopularityOldestEnd || session.ended < g_PopularityOldestEnd)
			g_PopularityOldestEnd = session.ended;
	}
}

void LoadPopularity()
{
	g_PopularityRecorded = false;
	if (g_PopularitySessions == null)
	{
		g_PopularitySessions = new ArrayList(sizeof(PopularitySession));
		g_PopularityCounts = new StringMap();
	}

	int now = GetTime();
	if (!g_PopularityLoaded)
	{
		g_PopularityLoaded = ReadPopularity(now);
		if (!g_PopularityLoaded)
		{
			g_PopularitySessions.Clear();
			LogError("[MCE] Could not read data/mce_popularity.txt within history limits.");
		}
	}
	RefreshPopularity(now);
}

bool ReplacePopularityFile(const char[] path, const char[] temporary, const char[] backup)
{
	if (RenameFile(path, temporary))
		return true;

	// On filesystems that cannot rename over a destination, keep a recoverable copy.
	if (!FileExists(path) || (FileExists(backup) && !DeleteFile(backup)) || !RenameFile(backup, path))
		return false;
	if (RenameFile(path, temporary))
		return true;

	RenameFile(path, backup);
	return false;
}

bool SavePopularity()
{
	char path[PLATFORM_MAX_PATH], temporary[PLATFORM_MAX_PATH], backup[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, path, sizeof(path), "data/mce_popularity.txt");
	BuildPath(Path_SM, temporary, sizeof(temporary), "data/mce_popularity.txt.tmp");
	BuildPath(Path_SM, backup, sizeof(backup), "data/mce_popularity.txt.bak");
	File history = OpenFile(temporary, "w");
	if (history == null)
		return false;

	bool written = true;
	PopularitySession session;
	for (int i = 0; i < g_PopularitySessions.Length && written; i++)
	{
		g_PopularitySessions.GetArray(i, session, sizeof(session));
		written = history.WriteLine("%d %s", session.ended, session.map);
	}
	written = written && history.Flush();
	delete history;

	if (!written || !ReplacePopularityFile(path, temporary, backup))
	{
		DeleteFile(temporary);
		return false;
	}
	return true;
}

void RecordPopularity()
{
	// The engine's map clock survives plugin reloads and round restarts.
	if (!g_PopularityLoaded || g_PopularityRecorded || GetGameTime() < float(POPULARITY_MIN_SECONDS))
		return;

	int now = GetTime();
	RefreshPopularity(now);
	if (g_PopularitySessions.Length >= POPULARITY_MAX_SESSIONS)
	{
		LogError("[MCE] Could not add a map to data/mce_popularity.txt: history is full.");
		return;
	}

	char map[PLATFORM_MAX_PATH];
	PopularitySession session;
	if (!GetCurrentMap(map, sizeof(map)))
		return;
	PopularityKey(map, session.map, sizeof(session.map));
	session.ended = now;
	g_PopularityRecorded = true;
	g_PopularitySessions.PushArray(session, sizeof(session));
	RefreshPopularity(now);
	if (!SavePopularity())
		LogError("[MCE] Could not save data/mce_popularity.txt.");
}

int MapPopularity(const char[] map)
{
	if (g_PopularityCounts == null || !g_PopularityLoaded)
		return 0;

	int now = GetTime();
	if (g_PopularityOldestEnd && g_PopularityOldestEnd <= now - POPULARITY_WINDOW)
		RefreshPopularity(now);

	char key[PLATFORM_MAX_PATH];
	PopularityKey(map, key, sizeof(key));
	int count = 0;
	g_PopularityCounts.GetValue(key, count);
	return count;
}
