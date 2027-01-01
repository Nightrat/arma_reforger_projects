@echo off
rem Starts a local test server with the Veterans - Persistent AI Squad addon, then the game, and joins it.
rem Only this PC can connect. If the test server is already running, only the game is started.
setlocal
set "SERVER_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger Server"
set "GAME_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger"
for %%I in ("%~dp0.") do set "ADDONS_DIR=%%~fI"
set "PROFILE_NAME=profile_pps_test"
set "WORLD=worlds/GameMaster/GM_Eden.ent"
set "PORT=2001"

if not exist "%SERVER_DIR%\ArmaReforgerServer.exe" echo Server not found: "%SERVER_DIR%"& goto fail
if not exist "%GAME_DIR%\ArmaReforgerSteam.exe" echo Game not found: "%GAME_DIR%"& goto fail

netstat -an -p UDP | findstr /C:"127.0.0.1:%PORT% " >nul && echo Test server is already running.&& goto client
netstat -an -p UDP | findstr /C:":%PORT% " >nul && echo Port %PORT% is in use. Stop your normal server first.&& goto fail

rem Without Bohemia's backend there are no player IDs, so this test profile stores squads by player name.
set "CONFIG_DIR=%SERVER_DIR%\%PROFILE_NAME%\profile\PersistentPlayerSquad"
if not exist "%CONFIG_DIR%" mkdir "%CONFIG_DIR%"
if not exist "%CONFIG_DIR%\config.json" >"%CONFIG_DIR%\config.json" echo {"config":{"m_bEnabled":true,"m_bPersistIdentity":true,"m_bPersistEquipment":true,"m_bPersistHealth":true,"m_iAutosaveSeconds":60,"m_fSpawnRadius":10.0,"m_bTestUseNameWithoutId":true}}

echo Starting the test server...
start "PPS test server" /D "%SERVER_DIR%" "%SERVER_DIR%\ArmaReforgerServer.exe" -server "%WORLD%" -addonsDir "%ADDONS_DIR%" -addons PersistentPlayerSquad -worldSystemsConfig {8DDC2A311929D52F}Configs/Systems/GameMasterSystems.conf -addr 127.0.0.1:%PORT% -backendLocalStorage -profile ".\%PROFILE_NAME%" -maxFPS 60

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
start "" /D "%GAME_DIR%" "%GAME_DIR%\ArmaReforgerSteam.exe" -client 127.0.0.1:%PORT% -addonsDir "%ADDONS_DIR%" -addons PersistentPlayerSquad
echo Done. To stop the test server, close its window.
exit /b 0

:fail
pause
exit /b 1
