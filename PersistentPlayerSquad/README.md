# Veterans - Persistent AI Squad

Arma Reforger addon. The AI soldiers in a player's squad are saved and come back when the player returns,
also after a server restart or in another scenario on the same server. The player's own face and loadout are saved too.

Saved for each squad member:

- **Identity**: name, face, body and voice
- **Equipment**: clothing, gear, weapons, attachments, magazines with ammo count, contents of all containers
- **Health**: every wounded hit zone, blood, bleeding, unconsciousness, applied tourniquets and saline bags
- **Skill**: AI skill level and how fast the soldier spots targets, including changes made by a Game Master
- **Experience**: experience points and number of kills

## Behaviour

- Works in scenarios that have the vanilla AI commanding (Game Master, Conflict, Plain). No scenario edits needed.
- An AI belongs to the player who leads the group when it is recruited.
- When the player disconnects, the squad is saved and removed from the world.
- The squad returns next to the player once they have spawned on foot and lead a group.
- Dead and dismissed members are removed from the save.
- Each player has a separate squad per faction.
- Squad members are left out of the vanilla savegame, so they are not duplicated. Loading an older savegame
  does not roll the squad back.

Not saved: position, orders, the chambered round, rank and biography.

## Compatibility

**Do not combine this addon with [Enhanced AI Squad Commands](https://reforger.armaplatform.com/workshop/6A64D360613AD99A).**
That mod removes soldiers from the main squad when it puts them into a fireteam. This addon treats them as dismissed and
deletes them from the save, so they do not come back.

## Experience

- A soldier gains 10 XP for each enemy soldier killed and 2 XP for each minute in combat. Killing friendlies or
  civilians gives nothing, and neither does standing around safely.
- At 100 XP and again at 300 XP the soldier moves up one skill level, up to Expert. Levels are Noob, Rookie, Regular,
  Veteran, Expert and Cylon; most soldiers start as Regular.
- Every 10 XP adds 1% perception, up to +30%.
- Experience is lost when the soldier dies.
- Game Master changes are kept, level-ups start from the current skill.

## Squad window

Press **F11** to show or hide your own AI squad: name, skill, perception, experience, kills, wounds, blood, weapons, clothing and carried
items. Perception is how fast the soldier spots targets, 100% is normal. The title is
the name of your squad. The window updates every 2 seconds and shows the live state, not the last save.

Press **F2** while the window is open to rename the squad and its soldiers in the same window. "Save names" (X) applies
the names, "Cancel" (Esc) discards them. X and Esc work once you have left the input field.

- Put a nickname in quotes: `John "Ghost" Smith`.
- Names have up to 32 characters. An empty squad name brings back the callsign.
- The names are saved with the squad and visible to all players. Each faction's squad has its own name.
- The squad name is the one from the game's group menu, changing it there is saved too.
- You can only rename your own squad. Names go through the game's profanity filter, and accounts that are not allowed to
  share their own content cannot rename.

Change the keys in the game settings under Controls, "Squad status window" and "Rename squad and soldiers in the squad
window".

## More orders

The game's command menu has four additional entries for the leader of the squad:

| Entry | Effect |
| --- | --- |
| Fall back to me | The soldiers break off the fight and run to you without shooting. Once all of them are within 20 m, or after 30 seconds, they follow you as usual and shoot again as ordered before. |
| Find cover | Every soldier runs to the nearest cover within 30 m that protects from the nearest known enemy, also out of a fight. If the squad knows of no enemy, the direction you look in counts and the search goes up to 50 m. Soldiers without cover nearby lie down. They shoot again once they are there and stay until you give another order such as "Follow". |
| Formation | Wedge, line, column or staggered column, for following and for move orders |
| Stance | "Stay low": crouched or prone. "Stay prone": always prone, also while moving, so they are slow. "Any stance": the soldiers decide, as in the unmodded game. |

- Formation and stance apply until you give another one, also to soldiers who join later. They are not saved.
- The normal "Follow" order does not get soldiers out of a fight, they finish it first.
- Soldiers ignore the stance while they run from a grenade or a vehicle, or right after being hit.
- "Find cover" only knows the covers the game has on its maps. Soldiers do not shoot on the way, get up in cover to shoot, and change to another cover if the enemy comes around theirs.

## Your own soldier

Press **Shift+F11** to see your own soldier and loadout and to choose your look and voice:

| Choice | Keys | Options |
| --- | --- | --- |
| Face | Q, E | The faces of all factions, those of your own faction first (10 in the unmodded game) |
| Face paint | A, D | None or one of two patterns |
| Voice | W, S | The voices of your faction (2 in the unmodded game), each normal, higher and lower |

A voice sample plays when you change the voice or press R. Only you see and hear what you try. "Save choice" (X) saves it
and applies it for everyone, closing the window without saving undoes it.

- You keep face, paint and voice whenever you spawn, also after dying. Without a choice you keep the first random face and
  voice. Your name stays your player name.
- Until you choose a face paint, the game decides: it paints special forces players.
- Your loadout is saved while you live. If you leave alive, you get it back when you spawn after returning, instead of
  the one chosen in the spawn menu. This costs no supplies.
- When you die, the saved loadout is lost and you spawn with the normal equipment. This also applies if your body is
  killed after you lost the connection.
- Each faction has its own face, paint, voice and loadout. Wounds and position of players are not saved.
- If SH-IdentityEditor is loaded, it manages faces and voices and this addon only saves the loadout.
- The window does not open over another menu, for example the Game Master interface. Change the key under Controls,
  "My face, voice and loadout window".

## Changing settings in the game

A Game Master can change the settings in the scenario properties (the same window as time and weather), under
"Veterans". Changes apply immediately, are written to `config.json` and logged with the player's name.
`m_bEnabled` and `m_bTestUseNameWithoutId` can only be changed in the file. Every Game Master has access, also one
who was voted in by the players.

## Files

Everything is in the server profile under `PersistentPlayerSquad/`:

- `config.json`: settings, created on first start
- `squads/<player id>_<faction>.json`: one squad, with the previous version next to it as `.bak.json`
- `players/<player id>_<faction>.json`: face, paint, voice and loadout of one player, also with a `.bak.json`

Delete a player's files while they are offline to reset the squad or the player.

| Setting | Default | Meaning |
| --- | --- | --- |
| `m_iVersion` | 3 | Version of the file, do not change |
| `m_bEnabled` | true | Turns the addon on or off |
| `m_bPersistIdentity` | true | Restore identity |
| `m_bPersistEquipment` | true | Restore equipment |
| `m_bPersistHealth` | true | Restore wounds; if off, members return healthy |
| `m_bPersistSkill` | true | Restore skill, perception and experience; if off, members return with the defaults and 0 XP |
| `m_bPersistPlayerIdentity` | true | Players can choose face, paint and voice and keep them; if off, they are random |
| `m_bPersistPlayerEquipment` | true | Players who leave alive return with their loadout |
| `m_iAutosaveSeconds` | 60 | Save interval, at least 5 |
| `m_fSpawnRadius` | 10 | Maximum spawn distance from the player in metres |
| `m_bExperience` | true | Members gain experience |
| `m_fExperiencePerKill` | 10 | XP for each enemy soldier killed |
| `m_fExperiencePerCombatMinute` | 2 | XP for each minute in combat |
| `m_fExperienceFirstLevel` | 100 | XP for the first level-up |
| `m_fExperienceSecondLevel` | 300 | XP for the second level-up |
| `m_iExperienceMaxSkill` | 80 | Highest skill reachable with XP: 50 Regular, 70 Veteran, 80 Expert, 100 Cylon |
| `m_fExperiencePerPerceptionPercent` | 10 | XP for 1% more perception, 0 = no perception gain |
| `m_iExperienceMaxPerceptionBonus` | 30 | Highest perception gain in percent |
| `m_bTestUseNameWithoutId` | false | Local testing only: store squads by player name if there is no player ID after 30 seconds. Unsafe on public servers, names can be copied |

After an addon update, `config.json` is updated at the next server start: new settings are added with their defaults and
your values are kept. The previous file stays next to it as `config.json.bak.json`. A file with a typo or from a newer
addon version is never overwritten. Edit the file only while the server is stopped, a change in the game overwrites it.

A squad is also saved about 5 seconds after a member joins, leaves or dies.

## Credits

The additional orders were inspired by [Enhanced AI Squad Commands](https://reforger.armaplatform.com/workshop/6A64D360613AD99A)
by BZTE.
