@echo off
rem Joins the "Conflict PvE - AI Commander" test server of a friend.
rem Keep this file together with the folders ConflictCommander and PersistentPlayerSquad from the same friend.
rem Missing Workshop mods are downloaded into the folder "mods" next to this file, if "Arma Reforger Server" is installed.
rem It is free in the Steam library under Tools. To download the mods again, for example after an update, delete that folder.
rem Address and password can also be given as parameters: ConflictCommander_join.bat 192.168.1.10 password
setlocal
set "PORT=2003"
for %%I in ("%~dp0.") do set "HERE=%%~fI"
set "LOGIN_FILE=%HERE%\ConflictCommander_join_last.txt"

if not exist "%HERE%\ConflictCommander\addon.gproj" echo The folder ConflictCommander is missing next to this file.& goto fail
if not exist "%HERE%\PersistentPlayerSquad\addon.gproj" echo The folder PersistentPlayerSquad is missing next to this file.& goto fail

rem Where Steam installed the game and the server
set "GAME_DIR="
set "SERVER_DIR="
set "STEAM_DIR="
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul ^| findstr SteamPath') do set "STEAM_DIR=%%B"
if exist "%STEAM_DIR%\steamapps\libraryfolders.vdf" for /f "usebackq tokens=1,*" %%A in ("%STEAM_DIR%\steamapps\libraryfolders.vdf") do if "%%~A"=="path" if exist "%%~B\steamapps\common\Arma Reforger\ArmaReforgerSteam.exe" set "GAME_DIR=%%~B\steamapps\common\Arma Reforger"
if exist "%STEAM_DIR%\steamapps\libraryfolders.vdf" for /f "usebackq tokens=1,*" %%A in ("%STEAM_DIR%\steamapps\libraryfolders.vdf") do if "%%~A"=="path" if exist "%%~B\steamapps\common\Arma Reforger Server\ArmaReforgerServer.exe" set "SERVER_DIR=%%~B\steamapps\common\Arma Reforger Server"
if exist "%GAME_DIR%\ArmaReforgerSteam.exe" goto game_found
echo Arma Reforger was not found automatically.
set /p "GAME_DIR=Folder that contains ArmaReforgerSteam.exe: "
if not exist "%GAME_DIR%\ArmaReforgerSteam.exe" echo The game is not in that folder.& goto fail
:game_found

rem Mods that this file has downloaded
set "MODS_DIR=%HERE%\mods\addons"
if exist "%HERE%\mods\complete.txt" goto mods_found

rem Where the game keeps Workshop mods. The documents folder can be moved, for example to OneDrive.
set "DOCUMENTS="
for /f "usebackq delims=" %%I in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCUMENTS=%%I"
set "MODS_DIR=%DOCUMENTS%\My Games\ArmaReforger\addons"
call :check_all
if not defined MISSING goto mods_found
echo.
if defined SERVER_DIR goto download
echo This file can download them if you install "Arma Reforger Server" first. It is free in your Steam library under Tools.
echo Or download them in the game: main menu, Workshop, search for the name.
echo Then start this file again.
goto fail

:download
rem The server downloads the mods of its config file. It then closes itself, because the scenario does not exist.
set "MODS_DIR=%HERE%\mods\addons"
echo Downloading all mods of the server, about 550 MB. This takes some minutes, please wait...
if not exist "%HERE%\mods" mkdir "%HERE%\mods"
>"%HERE%\mods\download.json" echo {"bindAddress":"127.0.0.1","bindPort":2034,"publicAddress":"127.0.0.1","publicPort":2034,"game":{"name":"Mod download","scenarioId":"{0000000000000000}Missions/None.conf","maxPlayers":1,"visible":false,"mods":[{"modId":"6672F404B9D111F6"},{"modId":"5C9758250C8C56F1"},{"modId":"68D8F6DC0619FF94"},{"modId":"6A6B47EE931B1A21"},{"modId":"60E2D7E5A20FABEB"},{"modId":"68A01393E2138094"},{"modId":"62D15D0025AE021B"},{"modId":"40B5686CC205703A"},{"modId":"5964E0B3BB7410CE"},{"modId":"6AAB0DE682B4834E"}]}}
start "Downloading mods" /wait /min /D "%SERVER_DIR%" "%SERVER_DIR%\ArmaReforgerServer.exe" -config "%HERE%\mods\download.json" -profile "%HERE%\mods\profile" -addonDownloadDir "%HERE%\mods"
call :check_all
if defined MISSING echo The download did not work. Check your internet connection and start this file again.& goto fail
>"%HERE%\mods\complete.txt" echo All mods were downloaded. Delete the folder "mods" to download them again.
echo All mods are downloaded.
:mods_found

set "ADDRESS=%~1"
set "PASSWORD=%~2"
if defined PASSWORD goto join

set "LAST_ADDRESS="
set "LAST_PASSWORD="
if exist "%LOGIN_FILE%" (set /p LAST_ADDRESS=& set /p LAST_PASSWORD=)<"%LOGIN_FILE%"
if defined LAST_ADDRESS echo Press Enter to use the last address and password again.
if not defined ADDRESS set /p "ADDRESS=Address of the server, ask your friend for it: "
if not defined ADDRESS set "ADDRESS=%LAST_ADDRESS%"
if not defined ADDRESS echo No address given.& goto fail
set /p "PASSWORD=Password: "
if not defined PASSWORD set "PASSWORD=%LAST_PASSWORD%"
if not defined PASSWORD echo No password given.& goto fail
>"%LOGIN_FILE%" (echo(%ADDRESS%& echo(%PASSWORD%)

:join
rem ConflictCommander and Veterans come from the folders next to this file, also if the Workshop version is installed.
echo Joining %ADDRESS%, port %PORT%...
start "" /D "%GAME_DIR%" "%GAME_DIR%\ArmaReforgerSteam.exe" -client %ADDRESS%:%PORT% -pccPassword %PASSWORD% -addonsDir "%HERE%,%MODS_DIR%" -addons 6E68859730536835,6C42B7B3D9380B5C,6672F404B9D111F6,5C9758250C8C56F1,68D8F6DC0619FF94,6A6B47EE931B1A21,60E2D7E5A20FABEB,68A01393E2138094,62D15D0025AE021B,40B5686CC205703A,5964E0B3BB7410CE,6AAB0DE682B4834E
echo If the game stays on the loading screen, check the address and that everyone has the same mod versions.
echo If you are kicked after about 20 seconds, the password is wrong.
timeout /t 10 >nul
exit /b 0

:check_all
set "MISSING="
call :check 6672F404B9D111F6 "EE_Supply Drop"
call :check 5C9758250C8C56F1 "Bon Action Animations"
call :check 68D8F6DC0619FF94 "Ambient Civilians"
call :check 6A6B47EE931B1A21 "ACE Wirecutters Dev"
call :check 65AD7D0D9941A380 "ACE Core Dev"
call :check 60E2D7E5A20FABEB "Keep Abandoned Vehicles"
call :check 68A01393E2138094 "FTA Persistent Ranks"
call :check 62D15D0025AE021B "zsu-23-4"
call :check 5E389BB9F58B79A6 "SpaceCore"
call :check 629B2BA37EFFD577 "WCS_Armaments"
call :check 40B5686CC205703A "AI Rearm"
call :check 5964E0B3BB7410CE "Game Master Enhanced"
call :check 6AAB0DE682B4834E "Heli_Support"
exit /b 0

:check
dir /b /ad "%MODS_DIR%\*_%~1" >nul 2>nul && exit /b 0
if not defined MISSING echo Missing mods:
set "MISSING=1"
echo   %~2 (%~1)
exit /b 0

:fail
echo.
pause
exit /b 1
