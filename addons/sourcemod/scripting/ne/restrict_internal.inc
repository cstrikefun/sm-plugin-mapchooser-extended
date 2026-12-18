#if !defined RESTRICT_INTERNAL
 #endinput
#endif

#include "bans.inc"

ConVar g_Cvar_MaxBanTime;

void InitInternalRestrictions()
{
	InitNomBanCookies();
	g_Cvar_MaxBanTime = CreateConVar("sm_nominate_max_ban_time", "10080", "Maximum time a client can be nombanned in minutes (for non rcon+)", 0, true);
	RegConsoleCmd("sm_nomstatus", Command_NomStatus, "Shows your current nomban status.");
	RegAdminCmd("sm_nomban", Command_Nomban, ADMFLAG_BAN, "Ban a client from nominating.");
	RegAdminCmd("sm_nombanlist", Command_NombanList, ADMFLAG_BAN, "View a list of nombanned clients.");
	RegAdminCmd("sm_unnomban", Command_UnNomban, ADMFLAG_BAN, "Unban a client from nominating.");
	RegAdminCmd("sm_nomunban", Command_UnNomban, ADMFLAG_BAN, "Unban a client from nominating.");
	RegAdminCmd("sm_unomban", Command_UnNomban, ADMFLAG_BAN, "Unban a client from nominating.");
	for (int client = 1; client <= MaxClients; client++)
	{
		ResetClientNombanState(client);
		if (IsClientInGame(client) && !IsFakeClient(client) && AreClientCookiesCached(client))
			ReadClientNombanCookies(client);
	}
	CreateTimer(60.0, Timer_NomBansChecker, _, TIMER_REPEAT);
}

public Action Command_Nomban(int client, int args)
{
	if (GetCmdArgs() != 2)
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Nomban usage");
		return Plugin_Handled;
	}

	char target_argument[64];
	GetCmdArg(1, target_argument, sizeof(target_argument));

	int target = -1;
	if ((target = FindTarget(client, target_argument, true, false)) == -1)
	{
		return Plugin_Handled;
	}

	if (!AreClientCookiesCached(target))
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Cookies are not cached");
		return Plugin_Handled;
	}

	if (IsClientNomBanned(target))
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Already nombanned", target);
		return Plugin_Handled;
	}

	char sLen[64];
	GetCmdArg(2, sLen, sizeof(sLen));
	int length;
	if (!sLen[0] || StringToIntEx(sLen, length) != strlen(sLen) || length < 0 || length > (2147483647 - GetTime()) / 60)
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Nomban usage");
		return Plugin_Handled;
	}
	int maxtime = g_Cvar_MaxBanTime.IntValue;
	if (maxtime < 0)
		maxtime = 10080;

	bool bPerm = CheckCommandAccess(client, "sm_nomban_perm", ADMFLAG_RCON);

	if ((length == NOMBAN_PERMANENT || length > maxtime) && bPerm || length > NOMBAN_PERMANENT && length <= maxtime)
	{
		NomBanClient(target, length*60, client);
	}
	else
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Nomban usage");
	}

	return Plugin_Handled;
}

public Action Command_UnNomban(int client, int args)
{
	if (GetCmdArgs() < 1)
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "UnNomban usage");
		return Plugin_Handled;
	}

	char target_argument[64];
	GetCmdArg(1, target_argument, sizeof(target_argument));

	int target = -1;
	if ((target = FindTarget(client, target_argument, true, false)) == -1)
		return Plugin_Handled;

	if (!IsClientNomBanned(target))
	{
		CReplyToCommand(client, "{green}[NE]{default} %t", "Already not nombanned", target);
		return Plugin_Handled;
	}

	UnNomBanClient(target, client);

	return Plugin_Handled;
}

public Action Command_NombanList(int client, int args)
{
	if (client == 0)
	{
		PrintToServer("--------------------");
		PrintToServer("Nomban List");
		PrintToServer("--------------------");

		for (int i = 1; i <= MaxClients; i++)
		{
			if (!IsClientNomBanned(i))
				continue;

			int uid = GetClientUserId(i);

			PrintToServer("[#%d] %N", uid, i);
		}
		PrintToServer("--------------------");
	}
	else
	{
		PrepareNombanListMenu(client);
	}

	return Plugin_Handled;
}

public Action Command_NomStatus(int client, int args)
{
	if (client == 0)
	{
		ReplyToCommand(client, "[NE] %t", "Can only use command in game");
		return Plugin_Handled;
	}

	int target = client;

	if (args > 0)
	{
		char targ[64];
		GetCmdArg(1, targ, sizeof(targ));
		target = FindTarget(client, targ, true, false);
		if (target == -1)
			return Plugin_Handled;
	}

	if (!AreClientCookiesCached(target))
	{
		CPrintToChat(client, "{green}[NE]{default} %t", "Cookies are not cached");
		return Plugin_Handled;
	}

	PrepareNomStatusMenu(client, target);

	return Plugin_Handled;
}
