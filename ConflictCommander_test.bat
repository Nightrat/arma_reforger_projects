@echo off
rem Starts a local test server with the Conflict PvE - AI Commander addon, then the game, and joins it.
rem Also loads the Veterans addon from this folder and the other mods in Config_GameMaster-Everon.json, without the Darc mods.
rem Those must have been downloaded by the normal server. Start that server now and then to update them.
rem Other players can join with ConflictCommander_join.bat. Everyone is Game Master.
rem They need the password, which is stored in password.txt in the folder of the test server profile.
rem If the test server is already running, only the game is started.
setlocal
set "SERVER_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger Server"
set "GAME_DIR=E:\SteamLibrary\steamapps\common\Arma Reforger"
for %%I in ("%~dp0.") do set "ADDONS_DIR=%%~fI"
set "MODS_DIR=%SERVER_DIR%\profile\addons"
set "PROFILE_NAME=profile_pcc_play"
rem Clients cannot join if the resource ID in braces is missing.
set "WORLD={6E688597F274B0D3}Missions/PCC_Conflict_Arland.conf"
set "PORT=2003"

rem By ID, because the mods folder can contain older Workshop copies of our addons with the same name
rem Conflict PvE - AI Commander, Veterans
set "ADDONS=6E68859730536835,6C42B7B3D9380B5C"
rem Supply Drop, Bon Action Animations
set "ADDONS=%ADDONS%,6672F404B9D111F6,5C9758250C8C56F1"
rem Ambient Civilians, ACE Wirecutters Dev, Keep Abandoned Vehicles, FTA Persistent Ranks
set "ADDONS=%ADDONS%,68D8F6DC0619FF94,6A6B47EE931B1A21,60E2D7E5A20FABEB,68A01393E2138094"
rem zsu-23-4, AI Rearm, Game Master Enhanced, Heli_Support
set "ADDONS=%ADDONS%,62D15D0025AE021B,40B5686CC205703A,5964E0B3BB7410CE,6AAB0DE682B4834E"

if not exist "%SERVER_DIR%\ArmaReforgerServer.exe" echo Server not found: "%SERVER_DIR%"& goto fail
if not exist "%GAME_DIR%\ArmaReforgerSteam.exe" echo Game not found: "%GAME_DIR%"& goto fail
if not exist "%MODS_DIR%" echo Mods not found: "%MODS_DIR%"& goto fail

set "PASSWORD_FILE=%SERVER_DIR%\%PROFILE_NAME%\password.txt"
set "PASSWORD="
if exist "%PASSWORD_FILE%" set /p PASSWORD=<"%PASSWORD_FILE%"
if defined PASSWORD goto password_done
:ask_password
set "PASSWORD="
set /p "PASSWORD=Choose a password for the test server, letters and digits only: "
if not defined PASSWORD goto ask_password
set PASSWORD| findstr /R /C:"^PASSWORD=[A-Za-z0-9][A-Za-z0-9]*$" >nul || goto ask_password
if not exist "%SERVER_DIR%\%PROFILE_NAME%" mkdir "%SERVER_DIR%\%PROFILE_NAME%"
>"%PASSWORD_FILE%" echo(%PASSWORD%
:password_done

netstat -an -p UDP | findstr /C:":%PORT% " >nul && echo Test server is already running.&& goto client

rem Without Bohemia's backend there are no player IDs, so Veterans stores squads by player name here.
set "CONFIG_DIR=%SERVER_DIR%\%PROFILE_NAME%\profile\PersistentPlayerSquad"
if not exist "%CONFIG_DIR%" mkdir "%CONFIG_DIR%"
if not exist "%CONFIG_DIR%\config.json" >"%CONFIG_DIR%\config.json" echo {"config":{"m_bEnabled":true,"m_bPersistIdentity":true,"m_bPersistEquipment":true,"m_bPersistHealth":true,"m_iAutosaveSeconds":60,"m_fSpawnRadius":10.0,"m_bTestUseNameWithoutId":true}}

rem The server saves every 2 minutes while somebody plays. Continuing is the default after 15 seconds.
set "LOAD="
if not exist "%SERVER_DIR%\%PROFILE_NAME%\profile\.save\game\6E688597F274B0D3-*" goto start
choice /C CN /T 15 /D C /M "[C]ontinue the last match or start a [N]ew one"
if not errorlevel 2 set "LOAD=-loadSessionSave"

:start
echo Starting the test server...
start "PCC test server" /D "%SERVER_DIR%" "%SERVER_DIR%\ArmaReforgerServer.exe" -server "%WORLD%" -addonsDir "%ADDONS_DIR%,%MODS_DIR%" -addons %ADDONS% -pccGameMaster -pccPassword %PASSWORD% -pccAutosave 2 %LOAD% -worldSystemsConfig {7C9E720397CC6ACD}Configs/Systems/ConflictSystems.conf -addr 0.0.0.0:%PORT% -backendLocalStorage -profile ".\%PROFILE_NAME%" -maxFPS 60

echo Waiting for the map to load, this takes about a minute...
set /a TRIES=0
:wait
ping -n 3 127.0.0.1 >nul
netstat -an -p UDP | findstr /C:":%PORT% " >nul && goto client
set /a TRIES+=1
if %TRIES% lss 90 goto wait
echo The server did not start within 3 minutes. Check the newest log in "%SERVER_DIR%\%PROFILE_NAME%\logs".
goto fail

:client
echo Starting the game...
start "" /D "%GAME_DIR%" "%GAME_DIR%\ArmaReforgerSteam.exe" -client 127.0.0.1:%PORT% -pccPassword %PASSWORD% -addonsDir "%ADDONS_DIR%,%MODS_DIR%" -addons %ADDONS%
echo.
echo Players in your home network can join with one of these addresses:
for /f "tokens=2 delims=:" %%I in ('ipconfig ^| findstr /C:"IPv4"') do echo   %%I
echo Password: %PASSWORD%
echo Players from outside need your public address, and your router must forward UDP port %PORT% to this PC.
echo.
echo Done. To stop the test server, close its window.
pause
exit /b 0

:fail
pause
exit /b 1
