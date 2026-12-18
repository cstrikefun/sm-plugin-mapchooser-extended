/**
 * vim: set ts=4 :
 * =============================================================================
 * Nominations Extended
 * Optional personal restrictions for Nominations Extended
 *
 * Nominations Extended (C)2012-2013 Powerlord (Ross Bemrose)
 * SourceMod (C)2004-2007 AlliedModders LLC.  All rights reserved.
 * =============================================================================
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License, version 3.0, as published by the
 * Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * As a special exception, AlliedModders LLC gives you permission to link the
 * code of this program (as well as its derivative works) to "Half-Life 2," the
 * "Source Engine," the "SourcePawn JIT," and any Game MODs that run on software
 * by the Valve Corporation.  You must obey the GNU General Public License in
 * all respects for all other code used.  Additionally, AlliedModders LLC grants
 * this exception to all derivative works.  AlliedModders LLC defines further
 * exceptions, found in LICENSE.txt (as of this writing, version JULY-31-2007),
 * or <http://www.sourcemod.net/license.php>.
 *
 * Version: $Id$
 */


#include <sourcemod>
#include <mapchooser>
#include <nominations_extended>
#include <clientprefs>
#include <multicolors>

#pragma semicolon 1
#pragma newdecls required

// This entry point alone opts into the internal restriction provider.
#define RESTRICT_INTERNAL
#include "ne/restrict_internal.inc"

public Plugin myinfo =
{
	name = "Nominations Extended - Personal Restrictions",
	author = "SRCDSLab Team, cstrikefun",
	description = "Optional per-player nomination bans",
	version = NE_VERSION
};

public void OnPluginStart()
{
	LoadTranslations("mapchooser_extended.phrases");
	LoadTranslations("common.phrases");
	InitInternalRestrictions();
}

public void OnClientConnected(int client)
{
	ResetClientNombanState(client);
}

public void OnClientCookiesCached(int client)
{
	ReadClientNombanCookies(client);
}

public void OnClientDisconnect(int client)
{
	ResetClientNombanState(client);
}

public Action OnClientNominate(int client, const char[] map)
{
	if (!IsClientNomBanned(client))
		return Plugin_Continue;
	CPrintToChat(client, "{green}[NE]{default} %t", "Cannot nominate - Nombanned");
	return Plugin_Handled;
}
