#!/bin/bash
# Lance l'exe WINDOWS exporté sous Wine, sur une machine Linux sans Windows (contrôle de l'alpha, 2026-11-22 ;
# procédure : design/multijoueur/deploiement.md § « Contrôler l'exe Windows sous Wine »). S'utilise comme un binaire :
#   tools/release/wine_run.sh --headless --version
#   python3 tools/release/smoke_net_release.py tools/release/wine_run.sh 40
#   python3 tools/release/smoke_net_release.py build/BestSlayer.x86_64 40 --guest=tools/release/wine_run.sh
# Variables : WINE_EXE (exe à lancer, build/BestSlayer.exe par défaut), WINE_TEMPLATE (préfixe Wine déjà initialisé à
#   recopier, $HOME/.cache/bs-wine-template sinon : créé au premier appel, ~700 Mo, une minute).
# Trois réglages, chacun pour une raison constatée :
# - environnement vidé (env -i) : avec l'environnement complet de la session, Wine 9.0 s'arrête au démarrage
#   (« free(): invalid pointer » dans ntdll.so, avant toute ligne du jeu) ; vidé, il démarre ;
# - dinput8 désactivé (WINEDLLOVERRIDES) : le moteur officiel 4.7.2 modifie la table d'imports de dinput8.dll au
#   démarrage et Wine 9.0 lève une violation d'accès sur le second VirtualProtect (ancien droit NULL) ; Windows
#   renvoie une erreur à la place. Sans dinput8, pas de manette DirectInput sous Wine, rien d'autre ;
# - un préfixe Wine PAR PROFIL ($HOME/wine, copie en liens durs du modèle) : user:// est dans le préfixe
#   (AppData/Roaming), deux postes séparés ont ainsi deux profils, comme sous Linux avec HOME / XDG.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
EXE="${WINE_EXE:-$ROOT/build/BestSlayer.exe}"
[ -f "$EXE" ] || { echo "Exe Windows introuvable : $EXE (tools/release/build_alpha.sh le produit)"; exit 2; }
command -v wine > /dev/null || { echo "Wine absent : apt-get install -y wine64"; exit 2; }
TEMPLATE="${WINE_TEMPLATE:-$HOME/.cache/bs-wine-template}"
CLEAN_ENV=(env -i "HOME=$HOME" "PATH=/usr/bin:/bin" "LANG=C.UTF-8" "WINEDEBUG=-all" "WINEDLLOVERRIDES=dinput8=d")
# Avec un écran (Xvfb pour une capture) : seuls l'affichage et son autorisation passent.
[ -n "${DISPLAY:-}" ] && CLEAN_ENV+=("DISPLAY=$DISPLAY")
[ -n "${XAUTHORITY:-}" ] && CLEAN_ENV+=("XAUTHORITY=$XAUTHORITY")
if [ ! -f "$TEMPLATE/system.reg" ]; then
	mkdir -p "$TEMPLATE"
	"${CLEAN_ENV[@]}" "WINEPREFIX=$TEMPLATE" wineboot -i > /dev/null 2>&1
	"${CLEAN_ENV[@]}" "WINEPREFIX=$TEMPLATE" wineserver -w
fi
PREFIX="$HOME/wine"
if [ ! -f "$PREFIX/system.reg" ]; then
	mkdir -p "$PREFIX"
	cp -al "$TEMPLATE/." "$PREFIX/"
	# Les fichiers que Wine réécrit sur place ne doivent pas rester liés au modèle.
	for f in system.reg user.reg userdef.reg; do
		[ -f "$PREFIX/$f" ] && cp --remove-destination "$TEMPLATE/$f" "$PREFIX/$f"
	done
fi
exec "${CLEAN_ENV[@]}" "WINEPREFIX=$PREFIX" wine "$EXE" "$@"
