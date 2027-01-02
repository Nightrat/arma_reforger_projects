# Conflict PvE - AI Commander

Arma Reforger addon, prototype. Turns vanilla Conflict into a cooperative scenario for 1-5 players: the Soviets hold the
whole island and are led by an AI commander. Scenario: **Conflict PvE - Arland**.

## Rules

- Players can only join the US side. AI soldiers need a player with them to capture a base, as in vanilla. They win as in normal Conflict, by holding enough control points.
- The Soviets cannot win, and the US headquarters cannot be captured.
- The vanilla patrols of the island are Soviet and are the first garrisons. They do not come back once killed.
- Nothing happens while no player is alive in the game.
- Vanilla Conflict scenarios stay unchanged, also with this addon loaded.

## The commander

Every 30 seconds it decides:

1. **Reinforce**: a base under attack gets a squad, with 3 or more players two. At most one every 3 minutes for each base.
2. **Counterattack**: about every 8 minutes it attacks one lost base with 1-3 squads, depending on the number of players.
   Control points come first, near bases before distant ones.

An attack has failed when all its squads are gone and the base is still lost. The commander then

- avoids that base for a while, longer after each failure. It attacks another lost base first, or none
- comes back with one more squad for each failure, at most 4. It saves manpower until they can go together, but not longer
  than one counterattack interval.

Once the base is Soviet again, its failures are forgotten.

Squads that hold a quiet base with other defenders are used first. New ones cost manpower, one point for each soldier, and
start at the nearest Soviet base that is not under attack and beyond the minimum spawn distance from all players. Manpower
grows by 1 a minute plus 0.6 for each player. It shrinks with every lost base, down to 25% when only the headquarters is left.

The commander only knows what its bases report. It does not know where players are.

Squads far from all players are simulated as a position and a number of soldiers. They move in a straight line and take a
base without a fight, or against the number of its AI defenders. Near players they are real soldiers and capture by the
normal rules, without needing radio coverage.

## Where enemies appear

Soldiers of squads and patrols only appear where all of this is true:

- further from every player than the minimum spawn distance
- closer to a player than the maximum spawn distance
- no player has a line of sight to the place. Cover within 15 m of a player does not count, one step is enough to look
  past it.

If the intended place does not fit, they appear at a suitable one up to 400 m away and walk from there, or wait. They
disappear 200 m beyond the maximum distance, also only out of sight. Fights between AI soldiers far from all players ignore
the maximum.

The view of a Game Master camera is not considered.

## Settings

A Game Master can change them in the scenario properties (the same window as time and weather), under "AI Commander".
Changes apply immediately and are saved to `ConflictCommander/config.json` in the server profile.

| Setting | Default | In config.json |
| --- | --- | --- |
| Minimum spawn distance | 300 m | `m_fSpawnDistanceMin` |
| Maximum spawn distance | 800 m | `m_fSpawnDistanceMax` |
| Counterattack interval | 8 min | `m_fCounterattackMinutes` |
| Reinforcement interval | 3 min | `m_fReinforceMinutes` |
| Manpower per minute | 1 | `m_fManpowerPerMinute` |
| Manpower per minute and player | 0.6 | `m_fManpowerPerMinuteAndPlayer` |
| Manpower without bases | 25% | `m_fManpowerMinPercent`, 100 = lost bases do not matter |
| Manpower reserve | 30 | `m_fManpowerMax` |
| Maximum soldiers | 18 | `m_iSoldiersMax` |
| Maximum soldiers per player | 6 | `m_iSoldiersMaxPerPlayer` |
| Show debug markers | off | `m_bShowDebugMarker`, see below |
| Manpower at the start | 12 | `m_fManpowerStart`, only in the file |

### Debug markers

For testing: shows the AI groups on the map of **all** players, updated every 5 seconds.
Zoom in to see the texts.

- Dot: real soldiers. Circle: simulated, or a patrol that the game has not created yet because no player came near.
- Red: squads of the commander, with number, soldiers and order. Squads close together share a marker.
- Orange: Soviet patrols and base defenders of the normal Conflict. Blue: those of the US. Green: others.
- Red shield or destroy symbol: waypoint of a squad to defend or attack a base, with the squads that are still on their way.

Waypoints of patrols and defenders are not shown.

A `config.json` from an older version gets the new line as soon as any setting is changed in the game. Until then add
`"m_bShowDebugMarker": true` yourself, or use the checkbox.

## Limits

- Infantry only, no vehicles or artillery.
- Only Arland has a scenario file.
- Savegames include the commander: its manpower, squads, timers and failed attacks. In saves from before this was added it
  starts fresh.

## Development

`ConflictCommander_selftest.sh` in the parent folder runs the commander without players on local servers, in Git Bash.
Script parameters for tests: `-pccEnable` turns the addon on without the scenario file, `-pccSelfTest <1-5>` plays one
situation from [PCC_SelfTest.c](Scripts/Game/ConflictCommander/PCC_SelfTest.c).

`ConflictCommander_test.bat` starts a server on UDP port 2003, then the game. It asks for a password once and keeps it in
`password.txt` in the server profile `profile_pcc_play`, delete the file to choose a new one. The addon checks the password
itself (`-pccPassword`): it is sent unencrypted and appears in the logs, so never use an important one. Everyone with the
password is Game Master (`-pccGameMaster`), so only give it to people you trust.

Other players join with `ConflictCommander_join.bat`. They need the same version of the folders `ConflictCommander` and
`PersistentPlayerSquad` next to it. If Workshop mods are missing in their game, the file downloads all of them into a folder
`mods` next to it. That needs the free Steam tool "Arma Reforger Server". Delete `mods` to download newer versions, and start
the normal server on the host from time to time, so that both sides have the same ones. When the mod list changes, change it
in both `.bat` files.

It also loads the Veterans addon from this project folder and 10 other mods of `Config_GameMaster-Everon.json` from the
download folder of the normal server. The Darc mods are left out, they would add enemies the commander does not control.

It saves the match every 2 minutes while somebody plays (`-pccAutosave 2`) and asks at the start whether to continue the
last one (`-loadSessionSave`) or to start a new one. Loading needs `ArmaReforgerServer.exe`, the diagnostic server runs out
of memory.

Keep `resourceDatabase.rdb`. Without it the game ignores the changed Game Master list and the settings are missing. The
Workbench writes it when it opens the addon.
