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
| Manpower at the start | 12 | `m_fManpowerStart`, only in the file |

## Limits

- Infantry only, no vehicles or artillery.
- Only Arland has a scenario file.
- The commander's squads, manpower and memory of failed attacks are not in the savegame. After loading it starts fresh.

## Development

`ConflictCommander_selftest.sh` in the parent folder runs the commander without players on local servers, in Git Bash.
Script parameters for tests: `-pccEnable` turns the addon on without the scenario file, `-pccSelfTest <1-5>` plays one
situation from [PCC_SelfTest.c](Scripts/Game/ConflictCommander/PCC_SelfTest.c).

`ConflictCommander_test.bat` starts a server that only this PC can reach, then the game. Its server parameter
`-pccGameMaster` gives everyone who joins Game Master rights. Never use it on a public server.

Keep `resourceDatabase.rdb`. Without it the game ignores the changed Game Master list and the settings are missing. The
Workbench writes it when it opens the addon.
