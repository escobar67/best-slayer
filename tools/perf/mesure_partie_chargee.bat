@echo off
rem Mesure des images/s en PARTIE CHARGEE (vagues 14 a 20, deux boss dont le boss final) - mission "Mesurer les FPS en partie chargee".
rem Double-clic. 1) Preparation sans fenetre (2 a 4 min) : le bot joue jusqu'a la vague 14 et suspend la partie.
rem 2) Mesure avec la fenetre du jeu (15 min) : la partie reprend, le bot joue, chaque image est mesuree.
rem Ne touche ni au clavier ni a la souris pendant la mesure. Ton profil et ta partie suspendue ne sont pas touches.
rem Rapport : production\qa\perf\partie_chargee_*.md (il s'ouvre a la fin).
rem Options : mesure_partie_chargee.bat severe   (heros : fantassin, severe, breche, demain_9 ; carte=radome possible)
cd /d "%~dp0..\.."
if "%GODOT%"=="" set "GODOT=C:\Program Files\Godot\Godot_v4.7.2-stable_win64_console.exe"
if not exist "%GODOT%" set "GODOT=C:\Program Files\Godot\Godot_v4.7.2-stable_win64.exe"
if not exist "%GODOT%" (
  echo Godot introuvable : %GODOT%
  echo Indique le chemin : set GODOT=...\Godot_v4.7.2-stable_win64_console.exe
  pause
  exit /b 1
)
set "HERO=%~1"
if "%HERO%"=="" set "HERO=fantassin"
echo [1/2] Preparation : %HERO% joue jusqu'a la vague 14, sans fenetre...
"%GODOT%" --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tests/perf/partie_chargee.gd -- preparer heros=%HERO% graine=1 depuis=14 %2 %3
if errorlevel 1 (
  echo La preparation a echoue : copie les lignes ci-dessus a Claude.
  pause
  exit /b 1
)
echo [2/2] Mesure en partie chargee : ne touche a rien pendant 15 minutes...
"%GODOT%" --path . -s res://tests/perf/partie_chargee.gd -- mesurer minutes=15
if errorlevel 1 (
  echo La mesure a echoue : copie les lignes ci-dessus a Claude.
  pause
  exit /b 1
)
for /f "delims=" %%f in ('dir /b /o-d production\qa\perf\partie_chargee_*.md') do (
  start "" "production\qa\perf\%%f"
  goto :fin
)
:fin
