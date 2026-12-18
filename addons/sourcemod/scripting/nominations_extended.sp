/**
 * vim: set ts=4 :
 * =============================================================================
 * Nominations Extended
 * Allows players to nominate maps for Mapchooser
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
#include <mapchooser_extended>
#include <nominations_extended>
#include <multicolors>
#include <clientprefs>

#pragma semicolon 1
#pragma newdecls required

#undef REQUIRE_PLUGIN
#tryinclude <zleader>
#define REQUIRE_PLUGIN

// Uncomment to let NE manage personal nomination bans instead of an external plugin.
// #define RESTRICT_INTERNAL

#include "admin_only_maps.inc"
#include "ne/cvars.inc"
#include "ne/forwards.inc"
#include "ne/functions.inc"
#include "ne/cookies.inc"
#if defined RESTRICT_INTERNAL
#include "ne/bans.inc"
#endif
#include "ne/commands.inc"
#include "ne/natives.inc"
#include "ne/modes.inc"
#include "ne/menus.inc"

public Plugin myinfo =
{
	name = "Map Nominations Extended",
	author = "SRCDSLab Team, tilgep & koen (Based on Powerlord, AlliedModders LLC, MCU)",
	description = "Provides Map Nominations",
	version = NE_VERSION,
	url = "https://forums.alliedmods.net/showthread.php?t=156974"
};

public void OnPluginStart()
{
	LoadTranslations("mapchooser_extended.phrases");
	LoadTranslations("mapchooser_mode_vote.phrases");
	LoadTranslations("common.phrases");

	InitializeMapLists();
	CvarsInit();
	CommandsInit();
	CookiesInit();

#if defined RESTRICT_INTERNAL
	// Timer Checker
	CreateTimer(60.0, Timer_NomBansChecker, _, TIMER_REPEAT);
#endif
}

public APLRes AskPluginLoad2(Handle hThis, bool bLate, char[] err, int iErrLen)
{
	g_bLate = bLate;
	MarkNativeAsOptional("MCE_ModeVoteActive");
	MarkNativeAsOptional("MCE_GetMapMode");
	MarkNativeAsOptional("MCE_GetModeMinPlayers");
	MarkNativeAsOptional("MCE_GetMapVoteDetails");
	RegPluginLibrary("nominations");

	// Initializes all main natives and forwards.
	API_NativesInit();
	API_ForwardsInit();
	return APLRes_Success;
}

public void OnAllPluginsLoaded()
{
	FindMCECvars();
}

public void OnLibraryAdded(const char[] name)
{
	// mapchooser_extended (re)loaded its config, display names may have changed
	if (strcmp(name, "mapchooser") == 0)
		g_bSortedMapListDirty = true;
}

public void OnMapEnd()
{
	MapEndCleanUp();
}

public void OnClientConnected(int client)
{
	ResetClientCookies(client);
	g_Player_NominationDelay[client] = 0;
}

public void OnClientDisconnect(int client)
{
	SetClientCookies(client);
}

public void OnConfigsExecuted()
{
	VerifyMapLists();
	g_bNEAllowed = false;
	InitTimerDelayNominate();
	UpdateMapTrie();
}
