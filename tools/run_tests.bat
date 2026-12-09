@echo off
rem Script de test unique de Best Slayer (Windows). Double-clic, ou : tools\run_tests.bat res://tests/unit/perf
rem Suite rapide (environ 2 min) : tools\run_tests.bat --rapide
rem Meme suite que la CI (tools/run_tests.sh), sans ecran. Journal : reports\test-log.txt
cd /d "%~dp0.."
if "%GODOT%"=="" set "GODOT=C:\Program Files\Godot\Godot_v4.7.2-stable_win64_console.exe"
if not exist "%GODOT%" (
  echo Godot introuvable : %GODOT%
  echo Indique le chemin : set GODOT=...\Godot_v4.7.2-stable_win64_console.exe
  pause
  exit /b 2
)
set "TESTS=%*"
if "%TESTS%"=="" set "TESTS=res://tests"
rem Suite rapide pour iterer (res://tests/unit, environ 2 min) : tools\run_tests.bat --rapide
if "%TESTS%"=="--rapide" set "TESTS=res://tests/unit"
set ARGS=
for %%p in (%TESTS%) do call set "ARGS=%%ARGS%% -a %%p"
if not exist reports mkdir reports
echo Tests en cours (environ 15 min pour la suite complete)...
"%GODOT%" --headless --path . -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd %ARGS% -c --ignoreHeadlessMode > reports\test-log.txt 2>&1
set CODE=%ERRORLEVEL%
findstr /C:" FAILED" /C:"SCRIPT ERROR" reports\test-log.txt
findstr /B /C:"Overall Summary" reports\test-log.txt
if %CODE%==0 (echo VERT : tous les tests passent.) else (echo ROUGE : code %CODE%, detail dans reports\test-log.txt)
if "%~1"=="" pause
exit /b %CODE%
