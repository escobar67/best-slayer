@echo off
rem Mesure reseau du PvP Debordement sous Windows (lot 10 du plan PvP). Outil : tools\net\mesure_pvp.gd.
rem Un PC heberge, les autres rejoignent ; chaque poste lance CE fichier depuis le dossier du projet.
rem
rem   Hote    : tools\net\mesure_pvp.bat host --clients=3 --seconds=120
rem   Invites : tools\net\mesure_pvp.bat join --ip=ADRESSE_DE_L_HOTE --seconds=120
rem
rem Options (les memes sur tous les postes) : --port=N  --lag=MS  --loss=P  --rewind-max=MS  --interp=MS  --hero=ID  --no-fallback
rem   --lag=MS : ce poste retarde de MS/2 ce qu'il recoit (a donner a tous pour ajouter MS d'aller-retour).
rem Rapports : reports\mesure-pvp\mesure-<role>.json et .txt (le rapport complet est celui de l'hote).
rem Godot : variable GODOT, sinon C:\Program Files\Godot\Godot_v4.7.2-stable_win64_console.exe
setlocal
if "%GODOT%"=="" set "GODOT=C:\Program Files\Godot\Godot_v4.7.2-stable_win64_console.exe"
if not exist "%GODOT%" set "GODOT=C:\Program Files\Godot\Godot_v4.7.2-stable_win64.exe"
if not exist "%GODOT%" (
	echo Godot 4.7.2 introuvable : definir la variable GODOT avec le chemin de l'executable.
	exit /b 2
)
set "ROLE=%1"
if not "%ROLE%"=="host" if not "%ROLE%"=="join" (
	echo Usage : tools\net\mesure_pvp.bat host^|join [options]
	exit /b 2
)
set "ROOT=%~dp0..\.."
if not exist "%ROOT%\reports\mesure-pvp" mkdir "%ROOT%\reports\mesure-pvp"
rem %* garde les « = » des options (cmd les couperait une a une) ; le role en tete est relu par l'outil.
"%GODOT%" --headless --path "%ROOT%" -s res://tools/net/mesure_pvp.gd -- "--out=%ROOT%\reports\mesure-pvp\mesure-%ROLE%" %*
exit /b %ERRORLEVEL%
