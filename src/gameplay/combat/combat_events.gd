extends RefCounted
## Événements de combat (GDD Combat R11, ADR-0002) : émis par Combat.apply et par les attaquants, une fois par coup.
## Écouteurs prévus : XP, Objets, Feedback, Sons, HUD, Comeback, Boss adaptatifs. Jamais de référence à l'interface ici.

signal attack_started(attacker: Object, combo_step: int)
signal hit_landed(packet: RefCounted, target: Object)
signal damage_taken(packet: RefCounted, target: Object)
signal crit(packet: RefCounted, target: Object)
signal killed(victim: Object, killer: Object)
## `source` : l'auteur du coup qui a interrompu la préparation (jauge d'ultime, GDD Héros F2).
signal interrupted(target: Object, source: Object)
signal projectile_reflected(projectile: Object, by: Object)
## Poste sans autorité (invité en ligne) : coup que son héros PRÉDIT aurait porté, jamais appliqué ici (l'hôte décide).
## Sert à la mesure de latence du PvP (tools/net/mesure_pvp.gd) ; aucun effet de jeu.
signal hit_predicted(packet: RefCounted, target: Object)
