@echo off
rem Like PersistentPlayerSquad_test.bat, but together with the 15 other mods in Config_GameMaster-Everon.json.
rem The Anizay config has the same mods plus the Anizay map, which this test on Everon does not need.
rem The mods must have been downloaded by the normal server. Start that server now and then to update them.
rem Only this PC can connect. If the test server is already running, only the game is started.
setlocal
set "SERVER_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger Server"
set "GAME_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger"
for %%I in ("%~dp0.") do set "ADDONS_DIR=%%~fI"
set "MODS_DIR=%SERVER_DIR%\profile\addons"
set "PROFILE_NAME=profile_pps_test_mods"
set "WORLD=worlds/GameMaster/GM_Eden.ent"
set "PORT=2002"

rem By ID, because the mods folder can contain an older Workshop copy of this addon with the same name
set "ADDONS=6C42B7B3D9380B5C"
rem Supply Drop, Bon Action Animations
set "ADDONS=%ADDONS%,6672F404B9D111F6,5C9758250C8C56F1"
rem DarcChopper, DarcCore, DarcMissions, DarcSpawner, DarcSpawner_Animals
set "ADDONS=%ADDONS%,689EDED542F881AF,631EE12D448D7FCC,5ED0FAC84A48D018,631C9C204D8FAF47,6A18782245D36F45"
rem Ambient Civilians, ACE Wirecutters Dev, Keep Abandoned Vehicles, FTA Persistent Ranks
set "ADDONS=%ADDONS%,68D8F6DC0619FF94,6A6B47EE931B1A21,60E2D7E5A20FABEB,68A01393E2138094"
rem zsu-23-4, AI Rearm, Game Master Enhanced, Heli_Support
set "ADDONS=%ADDONS%,62D15D0025AE021B,40B5686CC205703A,5964E0B3BB7410CE,6AAB0DE682B4834E"

if not exist "%SERVER_DIR%\ArmaReforgerServer.exe" echo Server not found: "%SERVER_DIR%"& goto fail
if not exist "%GAME_DIR%\ArmaReforgerSteam.exe" echo Game not found: "%GAME_DIR%"& goto fail
if not exist "%MODS_DIR%" echo Mods not found: "%MODS_DIR%"& goto fail

netstat -an -p UDP | findstr /C:"127.0.0.1:%PORT% " >nul && echo Test server is already running.&& goto client
netstat -an -p UDP | findstr /C:":%PORT% " >nul && echo Port %PORT% is in use. Close the program that uses it.&& goto fail

rem Without Bohemia's backend there are no player IDs, so this test profile stores squads by player name.
set "CONFIG_DIR=%SERVER_DIR%\%PROFILE_NAME%\profile\PersistentPlayerSquad"
if not exist "%CONFIG_DIR%" mkdir "%CONFIG_DIR%"
if not exist "%CONFIG_DIR%\config.json" >"%CONFIG_DIR%\config.json" echo {"config":{"m_bEnabled":true,"m_bPersistIdentity":true,"m_bPersistEquipment":true,"m_bPersistHealth":true,"m_iAutosaveSeconds":60,"m_fSpawnRadius":10.0,"m_bTestUseNameWithoutId":true}}

echo Starting the test server...
start "PPS test server with mods" /D "%SERVER_DIR%" "%SERVER_DIR%\ArmaReforgerServer.exe" -server "%WORLD%" -addonsDir "%ADDONS_DIR%,%MODS_DIR%" -addons %ADDONS% -worldSystemsConfig {8DDC2A311929D52F}Configs/Systems/GameMasterSystems.conf -addr 127.0.0.1:%PORT% -backendLocalStorage -profile ".\%PROFILE_NAME%" -maxFPS 60

echo Waiting for the map to load, this takes about a minute...
set /a TRIES=0
:wait
ping -n 3 127.0.0.1 >nul
netstat -an -p UDP | findstr /C:"127.0.0.1:%PORT% " >nul && goto client
set /a TRIES+=1
if %TRIES% lss 90 goto wait
echo The server did not start within 3 minutes. Check the newest log in "%SERVER_DIR%\%PROFILE_NAME%\logs".
goto fail

:client
echo Starting the game...
start "" /D "%GAME_DIR%" "%GAME_DIR%\ArmaReforgerSteam.exe" -client 127.0.0.1:%PORT% -addonsDir "%ADDONS_DIR%,%MODS_DIR%" -addons %ADDONS%
echo Done. To stop the test server, close its window.
exit /b 0

:fail
pause
exit /b 1
