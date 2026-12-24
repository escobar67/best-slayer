# Coop en ligne Unreal, PR 520 (fdb9202b) : règles, solidité, sécurité

**Verdict : fusion conseillée.** Aucun P0 ni P1 trouvé. Un P2 probable (réception UDP sous Windows) est à corriger avant d'ouvrir le jeu à des inconnus ; il ne bloque pas une partie entre amis. Rien n'a été vu dans le moteur : aucune note ne dépasse 7/10.

| Écart | Statut | Preuve |
|---|---|---|
| U42, retour protégé | **Tenu dans le code**, à voir en jeu | Absent : sans contrôleur ni collision ; au retour, abri de 2 s, à chaud comme à froid (`BSNetHostWorld.cpp:1480-1515`, `BSNetHeroDriver.cpp:340`, `arena_waves.json:142`). Aucun test automatique de cet abri. |
| E42, pause et fin en ligne | **Tenu dans le code**, à voir en jeu | Le menu ne fige plus une partie en ligne (`BSMenuSubsystem.cpp:848-854`) ; « Rejouer ensemble » ramène au salon et une relance en pleine partie est ignorée (`BSNetPlay.cpp`, `OnRestart`, testé par `BSNetPlayTest.cpp:91`). |
| E48, forge en coop | **Tenu dans le code**, à voir en jeu | Attente de celui qui forge ou choisit, 45 s au plus (`BSNetHostWorld.cpp:1067`, `BSWaveFlow.cpp:197`, testé par `BSWaveFlowTest.cpp:365`) ; achat jugé et payé par l'hôte (`BSNetHostWorld.cpp:1301-1313`). |

## Règles et autorité : 7/10 (lu dans le code)
L'hôte décide de tout : prix, bourse, portée du marchand, cartes (propriétaire et identité vérifiés), forge, position.
Cadence essayée avec un invité hostile : 20 000 trames jouées pour 20 003 ticks de l'hôte, donc pas d'accélération possible.

- [P3][certain] **E67** Se couper exprès protège du danger — un invité au jeu modifié peut couper sa liaison juste avant un gros coup : son héros devient intouchable, puis gagne 2 s d'abri à chaque retour, sans limite de nombre. Preuve : `BSNetHostWorld.cpp:1499-1514` ; `BSNetSlots.cpp:173` ne vérifie que le délai de grâce et le secret. Godot : l'absent est aussi hors d'atteinte. Correction attendue : pas de nouvel abri si le précédent date de moins de 15 s environ. Critère de réussite : trois coupures en 10 s ne donnent qu'un seul abri.

## Solidité et sécurité : 7/10 (lu dans le code, sessions essayées hors moteur)
Essais avec détecteurs d'erreurs mémoire : 60 000 messages hostiles d'un invité accepté, puis 120 000 datagrammes altérés, rejoués ou inventés, dont la moitié avec l'adresse d'un vrai joueur. Aucun plantage, aucune erreur mémoire, personne d'éjecté.
Prises muettes (24 depuis une même adresse) : un joueur coupé revient quand même en 2,1 s.

- [P2][probable] **E66** De gros datagrammes peuvent affamer l'hôte sous Windows — les joueurs voient l'hôte se figer, puis sont coupés. Preuve : `BSNetSocket.cpp:300-307` arrête la lecture de l'image à toute erreur autre que « connexion réinitialisée » ou « port injoignable ». Windows rend une erreur pour un datagramme plus grand que le tampon (2 048 o, `BSNetSocket.h:35`). Un par image suffit donc à arrêter la lecture, depuis n'importe quelle adresse et sans être accepté. Non démontré : il faut Windows et le moteur. Godot : non comparable (ENet). Correction attendue : ne sortir que sur « rien à lire » (`SE_EWOULDBLOCK`), sinon `continue`, toujours borné par `MaxPerPoll`. Critère de réussite : 500 datagrammes de 4 000 o par seconde vers l'hôte Windows, ping des invités inchangé.

Débit mesuré hors moteur, 60 ennemis et 4 joueurs : 72 Ko/s montants chez l'hôte (0,59 Mbit/s), 300 datagrammes/s, 1 023 o au plus, **hors événements de combat**. Un instantané porte jusqu'à 92 entités à 4 joueurs : les 60 ennemis tiennent. Sessions et liaisons des 4 postes ensemble : 0,5 ms par image, compilation lente comprise.
UPnP et fils : lus en entier, pas de défaut trouvé. État partagé sous verrou, attentes bornées, redirection à durée finie quand la box l'accepte, réponse acceptée seulement de la box qui parle.

## Reconnexion : 7/10 (lu dans le code, sessions testées hors moteur)
Secret de 128 bits, place gardée 60 s. Au retour : objets complets, puis offres encore ouvertes, puis étal ; les réponses perdues ne doublent rien.
Coupures lues pour chaque phase. Hôte parti : l'invité garde ses gains. Tous partis au chargement : l'hôte revient au salon.

- [P3][certain] **E68** L'abri du retour n'a pas de test — une régression de U42 passerait inaperçue. Preuve : aucune mention de `Shelter` dans `Private/Net/Tests`. Correction attendue : un test moteur coupure puis retour. Critère de réussite : un coup reçu 1 s après le retour n'enlève aucun PV, un coup à 3 s en enlève.

## Non-régression solo : 7/10 (lu dans le code)
Différences hors `Net/` relues : aucun changement de règle trouvé en solo ni en Débordement local (équipe de 1, PV ×1, graine et textes identiques, menus rendus au solo hors session).
Tests hors moteur verts : net 51/51, match 35/35, hub_forge 19/19, boss 15/15.

## Ce qui est déjà bon
- Entrée protégée : défi avant toute mémoire allouée, jeton de 64 bits lié à l'adresse, tailles et listes toutes bornées.
- Perte d'équipe identique à Godot : un absent ne compte pas comme vivant (`match_server.gd:690`).
- Une seule offre ou un seul achat en attente à la fois : pas de double achat.

## Non vérifié
- Compilation MSVC et UE 5.9, vraie box, vrai Internet, image et son.
- Débit pendant un gros combat (événements et coups en plus) et coût réel des acteurs chez l'hôte et l'invité.
- Côté joueur (HUD de l'invité, bilan, superposition) : laissé à l'autre relecteur, non lu. Débordement en ligne : non audité à fond.
- Soupçons écartés après vérification : billet de retour perdu au chargement, dernier lot de fin jeté, réserve de connexions saturée.

Programmes d'essai : `/tmp/claude-0/-home-user/8e471a66-70ed-5ae9-861c-e468a3defbc5/scratchpad/q/t14/regles/` (`fuzz.cpp`, `squat.cpp`, `build.sh`).
