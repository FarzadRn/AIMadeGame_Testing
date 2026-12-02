#!/usr/bin/env bash
# mp_test.sh
# Headless co-op test (Docs/GDD.md, Multiplayer): starts a listen-server host and N clients on this
# machine without Steam (-nosteam: plain IP), lets them play for a while, logs Test1.NetStatus on
# every instance, then quits them all. Editor must be closed.
#
#   Scripts/mp_test.sh [clients=1] [seconds=40] [map=/Game/Levels/L_Ruins] [host ExecCmds] [client ExecCmds] [client switches]
#
# Example, host shooting and a Mage client casting once it has joined:
#   Scripts/mp_test.sh 1 60 /Game/Levels/L_Ruins "Test1.GiveGuns 1,Test1.AutoAim,Test1.HoldFire" \
#     "Test1.Later 10 Test1.AutoAim,Test1.Later 10 Test1.HoldFire" -PlayAsMage
#
# Logs: Saved/Logs/MP_Host.log, MP_Client1.log, ... Look for "NetStatus" and crashes.

set -u
CLIENTS=${1:-1}
SECONDS_TO_RUN=${2:-40}
MAP=${3:-/Game/Levels/L_Ruins}
HOST_EXTRA=${4:-}
CLIENT_EXTRA=${5:-}
CLIENT_SWITCHES=${6:-}
ENGINE="P:/Unreal/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe"
PROJECT="P:/Claude-Stuff/Test1/Test1.uproject"
LOGS="P:/Claude-Stuff/Test1/Saved/Logs"
COMMON=(-game -nosteam -RenderOffscreen -ResX=640 -ResY=360 -unattended -nosplash -NoSound "-LogCmds=LogTest1 Verbose, LogNet Log")
REPORT=$((SECONDS_TO_RUN - 5))

export MSYS_NO_PATHCONV=1
EXEC="Test1.Later $REPORT Test1.NetStatus,Test1.Later $SECONDS_TO_RUN quit"
[ -n "$HOST_EXTRA" ] && EXEC="$HOST_EXTRA,$EXEC"
"$ENGINE" "$PROJECT" "$MAP?listen" "${COMMON[@]}" -abslog="$LOGS/MP_Host.log" "-ExecCmds=$EXEC" &
sleep 8   # host loads the map and starts listening

for ((i = 1; i <= CLIENTS; i++)); do
	STARTED=$((8 + 2 * (i - 1)))   # seconds after the host; clients report and quit before it does
	CLIENT_EXEC="Test1.Later $((REPORT - STARTED - 2)) Test1.NetStatus,Test1.Later $((SECONDS_TO_RUN - STARTED - 2)) quit"
	[ -n "$CLIENT_EXTRA" ] && CLIENT_EXEC="$CLIENT_EXTRA,$CLIENT_EXEC"
	# shellcheck disable=SC2086  # the switches are meant to split into separate arguments
	"$ENGINE" "$PROJECT" 127.0.0.1 "${COMMON[@]}" $CLIENT_SWITCHES -abslog="$LOGS/MP_Client$i.log" "-ExecCmds=$CLIENT_EXEC" &
	sleep 2
done

wait   # every instance quits itself (Test1.Later ... quit)
grep -h -v "Command Line\|Metadata set" "$LOGS"/MP_*.log | grep "NetStatus\|Player [0-9] (\|Join succeeded\|Welcomed by server\|Fatal error\|Unhandled Exception"
