@echo off
rem Mesure de performance de Best Slayer (feuille de route M0) : 60 ennemis, Cour des Astres puis Radome 12.
rem Double-clic : le jeu se lance, joue seul environ 2 minutes, puis se ferme. Ne touche pas au clavier pendant la mesure.
rem Rapport : production\qa\perf\ (le plus recent).
cd /d "%~dp0..\.."
set GODOT=C:\Program Files\Godot\Godot_v4.7.2-stable_win64.exe
if not exist "%GODOT%" (
  echo Godot introuvable : %GODOT%
  echo Modifie la ligne "set GODOT=" de ce fichier.
  pause
  exit /b 1
)
"%GODOT%" --path . res://tests/perf/arena_60_enemies.tscn -- fantassin 60 6 --quit
for /f "delims=" %%f in ('dir /b /o-d production\qa\perf\*.md') do (
  start "" "production\qa\perf\%%f"
  goto :fin
)
:fin
