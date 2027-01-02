@echo off
rem Starts a local test server with the Conflict PvE - AI Commander addon, then the game, and joins it.
rem Only this PC can connect. If the test server is already running, only the game is started.
setlocal
set "SERVER_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger Server"
set "GAME_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger"
for %%I in ("%~dp0.") do set "ADDONS_DIR=%%~fI"
set "PROFILE_NAME=profile_pcc_play"
rem Clients cannot join if the resource ID in braces is missing.
set "WORLD={6E688597F274B0D3}Missions/PCC_Conflict_Arland.conf"
set "PORT=2003"

if not exist "%SERVER_DIR%\ArmaReforgerServer.exe" echo Server not found: "%SERVER_DIR%"& goto fail
if not exist "%GAME_DIR%\ArmaReforgerSteam.exe" echo Game not found: "%GAME_DIR%"& goto fail

netstat -an -p UDP | findstr /C:"127.0.0.1:%PORT% " >nul && echo Test server is already running.&& goto client
netstat -an -p UDP | findstr /C:":%PORT% " >nul && echo Port %PORT% is in use. Stop your normal server first.&& goto fail

echo Starting the test server...
start "PCC test server" /D "%SERVER_DIR%" "%SERVER_DIR%\ArmaReforgerServer.exe" -server "%WORLD%" -addonsDir "%ADDONS_DIR%" -addons ConflictCommander -pccGameMaster -worldSystemsConfig {7C9E720397CC6ACD}Configs/Systems/ConflictSystems.conf -addr 127.0.0.1:%PORT% -backendLocalStorage -profile ".\%PROFILE_NAME%" -maxFPS 60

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
start "" /D "%GAME_DIR%" "%GAME_DIR%\ArmaReforgerSteam.exe" -client 127.0.0.1:%PORT% -addonsDir "%ADDONS_DIR%" -addons ConflictCommander
echo Done. To stop the test server, close its window.
exit /b 0

:fail
pause
exit /b 1
