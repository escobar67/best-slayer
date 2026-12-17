extends SceneTree
## Mesure réseau du PvP Débordement 2v2 en ligne (lot 10 du plan PvP ; protocole du juge du 2026-12-16 :
## /audits/pvp-final-2026-12-16/juge-gameplay-reseau.md « Protocole de mesure »). Sans écran, sans capture.
## Un poste hôte et 1 à 3 postes invités du VRAI jeu jouent une partie de Débordement avec des bots ; l'outil relève :
##   - aller-retour (RTT) mesuré par l'application, latence simulée comprise : médiane, p95, p99, gigue ;
##   - délai « coup porté chez l'attaquant → appliqué chez la victime » (invité → héros du poste hôte), heure de
##     l'invité ramenée à l'horloge de l'hôte (`net_clock.gd` + RTT/2) : médiane, p95, p99 ;
##   - délai « coup porté par un héros du poste hôte → vu par l'invité touché », et aller-retour complet « coup porté →
##     confirmation revenue chez l'attaquant » (deux heures de l'invité) ;
##   - coups appariés par IDENTIFIANT (trame d'entrée de l'invité), sans fenêtre de temps : coups refusés par l'hôte,
##     délais négatifs comptés à part ;
##   - justesse du rembobinage : écart (cm) entre la position où l'invité VOYAIT la victime et celle que l'hôte a
##     jugée, le même écart sans rembobinage, et le chemin fait par la victime entre les deux ;
##   - débits montant / descendant par client (ko/s), taille moyenne des paquets, taille des instantanés, secondes au
##     débit de repli, perte vue par ENet ;
##   - corrections de prédiction, arrêts d'interpolation des répliques, pertes, rembobinages faits par l'hôte.
## Contrôle : --lag=100 des DEUX côtés doit donner ≈ +100 ms de RTT mesuré.
##
## Usage (un poste par commande ; lanceurs : tools/net/mesure_pvp.sh, tools\net\mesure_pvp.bat) :
##   godot --headless --path . -s res://tools/net/mesure_pvp.gd -- --role=host --clients=1 --seconds=60 --out=<fichier>
##   godot --headless --path . -s res://tools/net/mesure_pvp.gd -- --role=join --ip=127.0.0.1 --seconds=60 --out=<fichier>
## Options : --port=N (net.json sinon) ; --lag=MS (ce poste retarde de MS/2 ce qu'il reçoit) ; --loss=P (0 à 0,5) ;
##   --hero=<id> ; --rewind-max=MS et --interp=MS (remplacent net.json > pvp_rewind_max_ms / pvp_interp_delay_ms pour
##   CE passage, à donner à tous les postes) ; --free-breach (hôte : Brèches à leur rythme normal ; par défaut l'outil
##   les rouvre dès qu'elles ferment, pour que les héros se battent pendant toute la mesure) ; --no-fallback (le repli
##   à 15 instantanés/s ne se déclenche pas : mesure à débit constant, à donner à l'hôte).
## Seuls les coups DIRECTS sont rembobinés : mettre un héros de mêlée (fantassin, demain_9) chez l'invité mesuré.
## Sortie : <fichier>.json (tout) et <fichier>.txt (résumé) ; code 0 si la mesure est allée au bout.
## Le pilote des invités (`DuelDriver`, bâti sur `pvp_bot_brain.gd`) est réservé à cet outil.
## Ce fichier ne fait que démarrer : le corps est dans `mesure_pvp_probe.gd`, chargé après les autoloads du jeu.


const PROBE := "res://tools/net/mesure_pvp_probe.gd"


func _initialize() -> void:
	_start.call_deferred()


func _start() -> void:
	var probe: Node = (load(PROBE) as GDScript).new()
	probe.name = "MesurePvp"
	root.add_child(probe)
