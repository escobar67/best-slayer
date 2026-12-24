#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

/** Équipe du Débordement : « rouge » à x < 0, « bleu » à x > 0 (repère de Godot). */
enum class EBSPvpTeam : uint8
{
	Rouge,
	Bleu,
};

/** Zone d'un point de l'arène : une moitié, ou la fosse du boss commun au centre. */
enum class EBSPvpZone : uint8
{
	Rouge,
	Bleu,
	Centre,
};

/** Issue au chronomètre final (D2 R6). */
enum class EBSPvpWinner : uint8
{
	Nul,
	Rouge,
	Bleu,
};

/** État du calendrier des Brèches à une horloge donnée (debordement_rules.gd > breach_state). */
struct BESTSLAYER_API FBSBreachState
{
	bool bOpen = false;
	/** Numéro de la Brèche en cours ou passée (0 = première) ; −1 avant la première. */
	int32 Index = -1;
	float OpensAt = 0.f;
	float ClosesAt = 0.f;
	/** Prochaine ouverture (s). */
	float NextOpen = 0.f;
	/** Vrai dans les `warn_s` qui précèdent la prochaine ouverture (Brèche fermée). */
	bool bWarn = false;
};

/** Verdict quand des Fanaux tombent (fall_verdict). */
struct BESTSLAYER_API FBSFallVerdict
{
	bool bDecided = false;
	EBSPvpWinner Winner = EBSPvpWinner::Nul;
};

/** Résultat de la partie pour une équipe. */
enum class EBSPvpResult : uint8
{
	Won,
	Lost,
	Draw,
};

/** Crans de pression d'une moitié pour l'interface (pressure_notches). */
struct BESTSLAYER_API FBSPressureNotches
{
	/** Crans dessinés (seuil de base). */
	int32 Total = 1;
	/** Seuil en vigueur (baisse en mort subite : les crans au-delà sont condamnés). */
	int32 Limit = 0;
	int32 Filled = 0;
	int32 Over = 0;
	bool bOverflowing = false;
	int32 Count = 0;
};

/** Récompense d'équipe du boss commun (centre_boss_reward). */
struct BESTSLAYER_API FBSCentreBossReward
{
	float Rancune = 0.f;
	float Repair = 0.f;
};

/**
 * Règles du mode Débordement en fonctions pures (portage de `src/gameplay/pvp/debordement_rules.gd`, GDD
 * multijoueur-pvp.md D2, formules F-P9 et F-P10). Repère de Godot : sol = (x, z) en mètres, mur central sur x = 0,
 * fosse du boss commun dans le cercle de rayon PitRadius autour de l'origine.
 * Exemples (données du jeu) : ZoneOf((−5, 12)) = Rouge ; BreachState(155).bOpen = vrai (première Brèche, 2:30 à 3:15) ;
 * OverflowLossPerS(24, faux) = 0,8 PV/s (seuil 22, 2 ennemis de trop × 0,4).
 */
namespace BSDebordementRules
{
	BESTSLAYER_API EBSPvpTeam Other(EBSPvpTeam Team);
	/** Signe de la moitié sur l'axe x : −1 pour Rouge, +1 pour Bleu. */
	BESTSLAYER_API float Side(EBSPvpTeam Team);
	/** Zone d'un point au sol (x, z). */
	BESTSLAYER_API EBSPvpZone ZoneOf(const FVector2D& Ground, const FBSDebordementConfig& Cfg);
	/** Un monstre de la moitié Half voit-il un héros à ce point ? La fosse n'est à personne (enemy_base.gd > _in_my_zone). */
	BESTSLAYER_API bool Sees(EBSPvpTeam Half, const FVector2D& Ground, const FBSDebordementConfig& Cfg);
	/** L'explosion d'un monstre envoyé par Sender épargne-t-elle un héros de l'équipe Hero ? (enemy_base.gd > blast) */
	BESTSLAYER_API bool SparedByBlast(bool bSent, EBSPvpTeam Sender, EBSPvpTeam Hero);
	/** Symétrique par rapport au mur (x → −x). */
	BESTSLAYER_API FVector2D Mirror(const FVector2D& Ground);
	/**
	 * Ramène un point quelconque dans la moitié de Team : |x| entre le mur (+ SpawnWallClear) et le muret (− SpawnEdge),
	 * z borné de même, puis poussé hors de la fosse (+ SpawnPitClear) le long de z. Half = demi-côté jouable de la cour.
	 */
	BESTSLAYER_API FVector2D Fold(const FVector2D& Ground, EBSPvpTeam Team, const FBSDebordementConfig& Cfg, float Half);
	/** Pied du Fanal de Team (au fond de sa moitié, sur z = 0). */
	BESTSLAYER_API FVector2D FanalPos(EBSPvpTeam Team, const FBSDebordementConfig& Cfg);
	/** Portée au sol de la collision du Fanal : le plus grand du cylindre et des étriers (centre + moitié de l'épaisseur). */
	BESTSLAYER_API float FanalReach(const FBSDebordementConfig& Cfg);
	/** Lacet de départ (rad, sens de Godot) d'un héros de Team : face au mur central. */
	BESTSLAYER_API float FacingWallYaw(EBSPvpTeam Team);
	/** Points de départ et de réapparition de Count héros (en ligne sur z devant le Fanal ; hauteur Godot 0,1 m). */
	BESTSLAYER_API TArray<FVector2D> SpawnPoints(EBSPvpTeam Team, int32 Count, const FBSDebordementConfig& Cfg);
	/** Calendrier des Brèches à l'horloge T (s) ; à partir de la mort subite, une Brèche tous les BreachSuddenEveryS. */
	BESTSLAYER_API FBSBreachState BreachState(float T, const FBSDebordementConfig& Cfg);
	/** F-P9 — seuil de débordement, abaissé en mort subite selon SuddenElapsedS, jamais sous le plancher. */
	BESTSLAYER_API float OverflowThreshold(float SuddenElapsedS, const FBSDebordementConfig& Cfg);
	/** Plafond de perte du Fanal par seconde (normal ou mort subite) ; bHasCap à faux et très grand si non réglé. */
	BESTSLAYER_API float OverflowCapPerS(bool bSudden, const FBSDebordementConfig& Cfg, bool* bHasCap = nullptr);
	/** F-P9 — usure de mort subite (PV/s), 0 hors mort subite. */
	BESTSLAYER_API float SuddenDrainPerS(bool bSudden, const FBSDebordementConfig& Cfg);
	/** Pression d'une moitié : vivants pondérés / seuil (présentation seulement). */
	BESTSLAYER_API float Pressure(float WeightedAlive, float Threshold);
	/** F-P9 — perte de PV par seconde d'un Fanal dont la moitié compte WeightedAlive ennemis pondérés. */
	BESTSLAYER_API float OverflowLossPerS(float WeightedAlive, bool bSudden, const FBSDebordementConfig& Cfg, float SuddenElapsedS = 0.f);
	/** Poids d'un ennemi dans le débordement (1, Élite, mini-boss). */
	BESTSLAYER_API float OverflowWeight(bool bElite, bool bMiniboss, const FBSDebordementConfig& Cfg);
	/** F-P10 — PV retirés au Fanal par un coup de héros adverse (réduits si un défenseur est proche). */
	BESTSLAYER_API float HeroHitLoss(bool bDefended, const FBSDebordementConfig& Cfg);
	/** Coque d'ouverture : PV après une perte Loss à l'horloge T (pas sous OpeningFanalFloor × PV max avant la fin). */
	BESTSLAYER_API float ApplyLoss(float Hp, float Loss, float MaxHp, float T, const FBSDebordementConfig& Cfg);
	/** Vainqueur au chronomètre : la part de PV du Fanal la plus haute ; égalité (à 1e-5 près, comme Godot) = Nul. */
	BESTSLAYER_API EBSPvpWinner WinnerOnTimeout(float RatioRouge, float RatioBleu);
	/** Vainqueur quand des Fanaux tombent au même tick : un seul tombé → l'autre gagne ; deux ou aucun → Nul. */
	BESTSLAYER_API EBSPvpWinner WinnerOnFall(bool bRougeFell, bool bBleuFell);
	/**
	 * Verdict avec fenêtre de nul `end.draw_window_s` : la partie se décide DrawWindowS après la première chute ; si
	 * l'autre Fanal tombe dans la fenêtre, nul. Un temps de chute négatif = Fanal encore debout.
	 */
	BESTSLAYER_API FBSFallVerdict FallVerdict(float RougeFellAt, float BleuFellAt, float Now, const FBSDebordementConfig& Cfg);
	/** F-P13 — multiplicateur du délai de réapparition (mort subite, Brèche ouverte ; cumulés). */
	BESTSLAYER_API float RespawnMult(bool bSudden, bool bBreachOpen, const FBSDebordementConfig& Cfg);
	/** Résultat pour Team connaissant le vainqueur. */
	BESTSLAYER_API EBSPvpResult ResultFor(EBSPvpWinner Winner, EBSPvpTeam Team);
	/** Crans de pression : seuil de base dessiné, seuil en vigueur, monstres sous et au-delà du seuil. */
	BESTSLAYER_API FBSPressureNotches PressureNotches(float WeightedAlive, float ThresholdNow, const FBSDebordementConfig& Cfg);
	/** Index de la Brèche (ouverte à OpensAt) qui fait apparaître le boss commun, à 1 s près ; −1 sinon. */
	BESTSLAYER_API int32 CentreBossSlot(float OpensAt, const FBSDebordementConfig& Cfg);
	/** PV du boss commun : boss_hp_per_h × H(w), H borné à 1. */
	BESTSLAYER_API float CentreBossHp(float HOfW, const FBSDebordementConfig& Cfg);
	/** Équipe qui remporte le boss commun : plus de dégâts ; à tie_ratio près, celle du dernier coup ; Nul si intouché. */
	BESTSLAYER_API EBSPvpWinner CentreBossWinner(float DamageRouge, float DamageBleu, EBSPvpWinner LastTeam, const FBSDebordementConfig& Cfg);
	/** Récompense d'équipe du boss commun, avec le rattrapage (palier 2 : moins de Rancune, pas de réparation). */
	BESTSLAYER_API FBSCentreBossReward CentreBossReward(float SOfW, int32 WinnerTier, float LeadIndex, const FBSDebordementConfig& Cfg);
	/** Récompense partielle d'une équipe quand le boss repart sans mourir, au prorata de ses dégâts. */
	BESTSLAYER_API float CentreBossPartial(float TeamDamage, float BossMaxHp, float SOfW, const FBSDebordementConfig& Cfg);
}
