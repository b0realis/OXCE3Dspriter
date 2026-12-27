@echo off
setlocal
cd /d "%~dp0"
if /I "%~1"=="-version" goto version
if not defined SPRITER_USER set "SPRITER_USER=%CD%\user"
if not defined SPRITER_CFG set "SPRITER_CFG=%SPRITER_USER%"
if exist "%SPRITER_USER%\UFO\" goto start
if exist "%SPRITER_USER%\TFTD\" goto start
echo Put your original UFO or TFTD folder inside "%SPRITER_USER%".
echo See the guide for help with another game profile.
pause
exit /b 1
:start
start "" /wait "bin\OXCE3Dspriter.exe" -data "%CD%\data/" -user "%SPRITER_USER%/" -cfg "%SPRITER_CFG%/" %*
exit /b %errorlevel%
:version
start "" /wait "bin\OXCE3Dspriter.exe" -version
exit /b %errorlevel%
