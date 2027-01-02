# Veterans - Persistent AI Squad

![Veterans - Persistent AI Squad](PersistentPlayerSquad_preview.jpg)

An Arma Reforger addon that saves the AI soldiers in your squad. They come back when you return, also after a server
restart or in another scenario on the same server.

- **Persistent squad**: names, faces, voices, equipment, wounds, skill and experience are saved for each soldier
- **Experience**: soldiers improve through kills and time in combat, and lose everything when they die
- **Squad window** (F11): live state of your squad, with renaming of the squad and its soldiers (F2)
- **More orders**: fall back to me, find cover, formation and stance in the game's command menu
- **Your own soldier** (Shift+F11): choose face, face paint and voice, and keep your loadout when you rejoin or respawn
- **Settings in the game**: Game Masters can change most settings without a server restart

It works in scenarios with the vanilla AI commanding (Game Master, Conflict, Plain), without scenario edits.

The [addon documentation](PersistentPlayerSquad/README.md) describes the behaviour, all settings and the saved files.

## Installation

The addon is on the Arma Reforger Workshop as "Veterans - Persistent AI Squad", ID `6C42B7B3D9380B5C`. The Workshop
version can be older than the code in this repository.

For a dedicated server, add it to `game.mods` in the server config:

```json
{
  "modId": "6C42B7B3D9380B5C",
  "name": "Veterans - Persistent AI Squad"
}
```

The settings are in `PersistentPlayerSquad/config.json` in the server profile, created on the first start.

## Compatibility

**Do not combine this addon with [Enhanced AI Squad Commands](https://reforger.armaplatform.com/workshop/6A64D360613AD99A).**
That mod removes soldiers from the main squad when it puts them into a fireteam. This addon treats them as dismissed and
deletes them from the save, so they do not come back.

## Repository

| Path | Content |
| --- | --- |
| [PersistentPlayerSquad/](PersistentPlayerSquad/) | The addon: scripts, configs and UI layouts |
| [PersistentPlayerSquad_test.bat](PersistentPlayerSquad_test.bat) | Local test with only this addon |
| [PersistentPlayerSquad_test_mods.bat](PersistentPlayerSquad_test_mods.bat) | Local test together with 15 other mods |

## Development

Open `PersistentPlayerSquad/addon.gproj` in the Arma Reforger Tools (Workbench).

The test scripts start a local server with the Game Master scenario on Everon, then the game, and join the server. They
need Windows, the game and the Arma Reforger Server from Steam.

1. Set `SERVER_DIR` and `GAME_DIR` at the top of the script to your own Steam folders.
2. Run the script. Loading the map takes about a minute.
3. To stop the test server, close its window.

- Only your own PC can connect to the test server.
- The test servers have their own profiles, `profile_pps_test` and `profile_pps_test_mods` in the server folder.
- The test with mods expects the other mods in `profile\addons` in the server folder, downloaded by a normal server
  start. Their IDs are listed in the script.

## Credits

The additional orders were inspired by [Enhanced AI Squad Commands](https://reforger.armaplatform.com/workshop/6A64D360613AD99A)
by BZTE.
