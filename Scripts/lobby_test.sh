#!/usr/bin/env bash
# lobby_test.sh
# Headless co-op lobby test (Docs/GDD.md, Multiplayer > Lobby), without Steam (-nosteam: the Null
# online subsystem, LAN search). The host starts in the main menu and hosts (Test1.HostLobby); each
# client searches and joins the first game (Test1.JoinFirstLobby), client 1 picks Mage, everyone
# gets ready, the host starts the match, and every instance logs Test1.NetStatus in the level.
# Editor must be closed.
#
#   Scripts/lobby_test.sh [clients=1] [seconds=90]
#
# Logs: Saved/Logs/LB_Host.log, LB_Client1.log, ... Look for "LobbyStatus", "NetStatus" and crashes.

set -u
CLIENTS=${1:-1}
SECONDS_TO_RUN=${2:-90}
ENGINE="P:/Unreal/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe"
PROJECT="P:/Claude-Stuff/Test1/Test1.uproject"
LOGS="P:/Claude-Stuff/Test1/Saved/Logs"
MENU=/Game/Levels/L_MainMenu
COMMON=(-game -nosteam -RenderOffscreen -ResX=640 -ResY=360 -unattended -nosplash -NoSound "-LogCmds=LogTest1 Verbose, LogOnline Log, LogOnlineSession Log")
REPORT=$((SECONDS_TO_RUN - 5))
START_AT=42   # host presses Start (seconds after the host started; clients join by ~25 s, ready at 34 s)

export MSYS_NO_PATHCONV=1
HOST_EXEC="Test1.Later 2 Test1.HostLobby,Test1.Later 36 Test1.LobbyReady,Test1.Later 40 Test1.LobbyStatus,Test1.Later $START_AT Test1.LobbyStart,Test1.Later $REPORT Test1.NetStatus,Test1.Later $SECONDS_TO_RUN quit"
"$ENGINE" "$PROJECT" "$MENU" "${COMMON[@]}" -abslog="$LOGS/LB_Host.log" "-ExecCmds=$HOST_EXEC" &
sleep 6   # host loads the menu and opens the lobby

for ((i = 1; i <= CLIENTS; i++)); do
	STARTED=$((6 + 2 * (i - 1)))
	SWITCHES=""
	CLASS="Gunner"
	if [ "$i" -eq 1 ]; then SWITCHES="-PlayAsMage"; CLASS="Mage"; fi
	CLIENT_EXEC="Test1.Later 4 Test1.JoinFirstLobby,Test1.Later $((30 - STARTED)) Test1.LobbyClass $CLASS,Test1.Later $((34 - STARTED)) Test1.LobbyReady,Test1.Later $((40 - STARTED)) Test1.LobbyStatus,Test1.Later $((REPORT - STARTED - 2)) Test1.NetStatus,Test1.Later $((SECONDS_TO_RUN - STARTED - 2)) quit"
	# shellcheck disable=SC2086
	"$ENGINE" "$PROJECT" "$MENU" "${COMMON[@]}" $SWITCHES -abslog="$LOGS/LB_Client$i.log" "-ExecCmds=$CLIENT_EXEC" &
	sleep 2
done

wait
grep -h -v "Command Line\|Metadata set" "$LOGS"/LB_*.log | grep "LobbyStatus\|NetStatus\|Session created\|Lobby search\|Joined the session\|joined the lobby\|Lobby: starting\|Fatal error\|Unhandled Exception"
