#!/usr/bin/env bash
# package.sh
# Packages the game for Windows (Development, see Config/DefaultGame.ini > ProjectPackagingSettings)
# into Packaged/Windows/. Run Packaged/Windows/Test1.exe (Steam must be running for co-op).
# Editor should be closed. Log: Saved/Logs/Package.log.
#
#   Scripts/package.sh [Development|Shipping]

set -u
CONFIG=${1:-Development}
export MSYS_NO_PATHCONV=1
"P:/Unreal/UE_5.8/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun \
	-project="P:/Claude-Stuff/Test1/Test1.uproject" -platform=Win64 -clientconfig="$CONFIG" \
	-build -cook -stage -pak -iostore -package -archive -archivedirectory="P:/Claude-Stuff/Test1/Packaged" \
	-unattended -utf8output -nop4 > "P:/Claude-Stuff/Test1/Saved/Logs/Package.log" 2>&1
STATUS=$?
grep -h "Error:\|error C\|Warning: .*Couldn't find\|BUILD SUCCESSFUL\|BUILD FAILED\|AutomationTool exiting" "P:/Claude-Stuff/Test1/Saved/Logs/Package.log" | tail -30
exit $STATUS
