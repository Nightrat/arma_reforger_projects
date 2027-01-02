#!/bin/sh
# Checks the AI commander without players, in Git Bash: five local servers at the same time, one for each situation
# in PCC_SelfTest.c, plus one that only checks that the scenario file turns the addon on. Needs about 8 GB of free memory.
# Stops its own servers as soon as they are done. Only this PC can connect to them.
SERVER_DIR="${SERVER_DIR:-E:/SteamLibrary/steamapps/common/Arma Reforger Server}"
ADDONS_DIR="$(cd "$(dirname "$0")" && pwd -W)"
MAX_SECONDS=420
cd "$SERVER_DIR" || exit 1

run() # name, port, pattern that ends the run, world or scenario, more parameters
{
	NAME=$1; PORT=$2; UNTIL=$3; WORLD=$4; shift 4
	PROFILE="profile_pcc_test/$NAME"
	mkdir -p "$PROFILE"
	./ArmaReforgerServerDiag.exe -server "$WORLD" -addonsDir "$ADDONS_DIR" -addons ConflictCommander \
		-worldSystemsConfig "{7C9E720397CC6ACD}Configs/Systems/ConflictSystems.conf" -addr "127.0.0.1:$PORT" \
		-backendLocalStorage -profile "./$PROFILE" -maxFPS 60 "$@" >/dev/null 2>&1 &
	SERVER=$!
	trap 'kill $SERVER 2>/dev/null' EXIT INT TERM
	sleep 5
	LOG="$PROFILE/$(ls -t "$PROFILE/logs" 2>/dev/null | grep -v '^\.' | sed -n 1p)"
	LOG="$PROFILE/logs/$(basename "$LOG")/console.log"
	END=$(($(date +%s) + MAX_SECONDS))
	while [ "$(date +%s)" -lt $END ] && kill -0 $SERVER 2>/dev/null; do
		grep -qE "$UNTIL|Can't compile" "$LOG" 2>/dev/null && break
		sleep 1
	done
	kill $SERVER 2>/dev/null
	wait $SERVER 2>/dev/null
	grep -E "\[PCC\]|SCRIPT +\(E\)|Can't compile|Virtual Machine Exception|PCC_.*\.c" "$LOG" | cut -c1-300 | sed "s/^/$NAME: /" | head -60 >"$PROFILE/result.txt"
}

WORLD="worlds/MP/CTI_Campaign_Arland.ent"
(run virtual 2011 "TEST finished" "$WORLD" -pccEnable -pccSelfTest 1) &
(run real 2012 "TEST finished" "$WORLD" -pccEnable -pccSelfTest 2) &
(run reinforce 2013 "TEST finished" "$WORLD" -pccEnable -pccSelfTest 3) &
(run sight 2015 "TEST finished" "$WORLD" -pccEnable -pccSelfTest 4) &
(run strategy 2016 "TEST finished" "$WORLD" -pccEnable -pccSelfTest 5) &
(run scenario 2014 "Base MilitarySouth" "{6E688597F274B0D3}Missions/PCC_Conflict_Arland.conf") &
wait
cat profile_pcc_test/virtual/result.txt profile_pcc_test/real/result.txt profile_pcc_test/reinforce/result.txt profile_pcc_test/sight/result.txt profile_pcc_test/strategy/result.txt profile_pcc_test/scenario/result.txt
