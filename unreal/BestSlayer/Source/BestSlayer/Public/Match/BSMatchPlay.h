#pragma once

#include "Combat/BSCombatConfig.h"
#include "Combat/BSFantassinKit.h"
#include "Combat/BSHeroCombat.h"
#include "CoreMinimal.h"
#include "Hero/Common/BSHeroStats.h"
#include "Match/BSMatchEvents.h"
#include "Match/BSMatchState.h"

/**
 * Petites règles de la partie jouable, sans moteur (testées dans le cloud) : noms acceptés en ligne de commande, report
 * des stats de Progression vers le kit du héros, valeur d'XP d'un ennemi, textes de temps.
 */

/** Un modificateur de stat, avec sa source (« item:… », « level », « mutator:… »). */
struct BESTSLAYER_API FBSMatchStatMod
{
	FString Stat;
	EBSStatLayer Layer = EBSStatLayer::Add;
	float Value = 0.f;
	FString Source;

	bool operator==(const FBSMatchStatMod& O) const { return Stat == O.Stat && Layer == O.Layer && Value == O.Value && Source == O.Source; }
};

/** Ce qu'il faut faire au kit pour passer d'une liste à l'autre : retirer des sources, puis ajouter. */
struct BESTSLAYER_API FBSMatchStatPlan
{
	TArray<FString> Remove;
	TArray<FBSMatchStatMod> Add;
	bool IsEmpty() const { return Remove.Num() == 0 && Add.Num() == 0; }
};

/** Choix d'une partie, portés par l'adresse de la carte d'une relance à l'autre. */
struct BESTSLAYER_API FBSMatchLaunch
{
	FString Hero;
	/** Vide : boss du mode. */
	FString Boss;
	FString Mode;
	FString Map;
	FString Difficulty;
	/** 0 : au hasard. */
	int32 Seed = 0;
	/** Ouvre le menu de départ au lieu de lancer la partie. */
	bool bMenu = false;
};

/** Récompense retenue le temps de voir tomber un boss : chacune garde son joueur. */
struct BESTSLAYER_API FBSMatchHeldOffer
{
	int32 Slot = 0;
	FString MinRarity;
};

/** Danger hors de l'image : boss, ennemi qui prépare son coup, tir qui arrive, ennemi proche. */
struct BESTSLAYER_API FBSMatchThreat
{
	enum class EKind : uint8 { Boss, Windup, Shot, Foe };
	EKind Kind = EKind::Foe;
	/** Direction au bord de l'image (EdgeWay) et distance au héros (m). */
	FVector2D Way = FVector2D(0.0, 0.0);
	float DistM = 0.f;
};

/** Secondes restantes d'une recharge dont le kit ne donne que la part (1 = vient de partir, 0 = prête). */
struct BESTSLAYER_API FBSMatchCooldown
{
	void Update(float Ratio, float Dt);
	/** 0 tant que la vitesse de recharge n'est pas connue, et une fois prête. */
	float Left() const { return LeftS; }

private:
	float Last = 0.f;
	float From = 0.f;
	float Elapsed = 0.f;
	float LeftS = 0.f;
};

namespace BSMatchPlay
{
	/**
	 * Joueur crédité d'un coup de grâce. AllySlot : emplacement reconnu par le jeu en équipe ; 0 (solo, source inconnue ou
	 * disparue) : le joueur de ce poste.
	 */
	inline int32 CreditSlot(int32 AllySlot, int32 LocalSlot) { return AllySlot > 0 ? AllySlot : LocalSlot; }
	/** Ce message n'intéresse que celui qui a agi (achat, coffre, pacte, convoi) : les autres ne le voient pas. */
	BESTSLAYER_API bool IsPersonalNotice(const FString& What);
	/** Portée des flèches de danger (m) : pleines en deçà de Near, éteintes au-delà de Far (hud_danger.gd). */
	constexpr float ThreatNearM = 6.f;
	constexpr float ThreatFarM = 26.f;
	/** Garde les Max dangers les plus pressants (boss, coup préparé, tir, proche), sans deux flèches superposées. */
	BESTSLAYER_API void PickThreats(TArray<FBSMatchThreat>& Threats, int32 Max);
	/** Opacité d'une flèche de danger selon la distance, jamais sous 0,25. */
	BESTSLAYER_API float ThreatAlpha(float DistM);

	/** Options d'adresse d'une partie complète ; un choix vide n'est pas écrit (« game=…?BSHero=severe?BSMap=radome »). */
	BESTSLAYER_API FString LaunchOptions(const FBSMatchLaunch& Launch);
	/** Étiquette Godot d'un coup du Fantassin (hud.json > end_recap). */
	BESTSLAYER_API FString HitTag(EBSHitTag Tag);
	/** Qui a porté ce coup : l'auteur encore debout, sinon celui noté au départ du tir ou de la zone ; vide : le décor. */
	BESTSLAYER_API FString StrikerOf(FName Standing, FName Noted, FName Tag);

	/** Identifiant du jeu d'un héros (« Sévère », « demain9 », « DEMAIN-9 » → severe, demain_9) ; vide si inconnu. */
	BESTSLAYER_API FString HeroIdOf(const FString& Text);
	/** Identifiant du jeu d'un boss (« crapaud » → mere_crachat, « recycleur » → grand_recycleur) ; vide si inconnu. */
	BESTSLAYER_API FString BossIdOf(const FString& Text);

	/** Héros et boss finaux au choix, dans l'ordre du menu (boss vide : celui du mode). */
	BESTSLAYER_API TArray<FString> Heroes();
	BESTSLAYER_API TArray<FString> Bosses();
	/** Nom affiché d'une arène ; son identifiant si elle n'a pas de nom. */
	BESTSLAYER_API FString ArenaName(const FString& Id);
	/** Voisin de Id dans List, en boucle ; le premier si Id n'y est pas. */
	BESTSLAYER_API FString Cycle(const TArray<FString>& List, const FString& Id, int32 Step);
	/** Noms affichés ; boss vide : « Boss du mode ». */
	BESTSLAYER_API FString HeroName(const FString& Id);
	BESTSLAYER_API FString BossLabel(const FString& Id);
	/** Un événement de la partie presse dans ses dernières secondes. */
	constexpr float EventUrgentS = 10.f;
	/** Refus d'une interaction, pour le joueur (codes `already_open`, `floor`…) ; une phrase déjà lisible reste telle quelle. */
	BESTSLAYER_API FString RefusalText(const FString& Code);
	/**
	 * Sous « K.O. » : temps avant le retour (WaitS < 0 : pas de retour tout seul), puis ce qui peut le relever. Solo : vies
	 * restantes. En équipe : relève en cours (Revive de 0 à 1), sinon l'aide possible s'il reste un allié connecté.
	 */
	BESTSLAYER_API FString DownText(float WaitS, bool bSolo, int32 Lives, int32 Allies, float Revive);
	/** Sous « Suspendre et quitter », quand c'est refusé ; vide si c'est possible. */
	BESTSLAYER_API FString SuspendText(EBSSuspendBar Bar);
	/** Ce qu'une suspension fait disparaître (S-22) ; vide si rien. EventLabel : événement en cours ; Rift : portail ou Faille. */
	BESTSLAYER_API FString SuspendLoss(const FString& EventLabel, const FString& Rift);

	/** Tous les modificateurs posés, stat par stat. */
	BESTSLAYER_API TArray<FBSMatchStatMod> ModsOf(const FBSHeroStats& Stats);
	/**
	 * Plan pour que le kit, qui porte Applied, porte Wanted. Une source qui n'a fait que grandir est complétée sans être
	 * retirée : retirer puis reposer un bonus de PV max ferait perdre des PV au passage.
	 */
	BESTSLAYER_API FBSMatchStatPlan PlanStats(const TArray<FBSMatchStatMod>& Applied, const TArray<FBSMatchStatMod>& Wanted);

	/** Fait partir les stats du catalogue des valeurs du Fantassin (PV, armure, critique, portée…), avant tout bonus. */
	BESTSLAYER_API void SeatFantassin(FBSHeroStats& Stats, const FBSCombatConfig& Base);
	/** Réglages de combat du Fantassin avec ses stats (player.gd > stat). Stats doit être passé par SeatFantassin. */
	BESTSLAYER_API FBSCombatConfig TuneFantassin(const FBSCombatConfig& Base, const FBSHeroStats& Stats);
	/** Stats de la compétence du Fantassin (lame boomerang, Emprise) d'après ses cartes et objets. */
	BESTSLAYER_API FBSFantassinStats FantassinKitStats(const FBSHeroStats& Stats);

	/** XP d'un ennemi : valeur du type × Élite × palier de temps, au moins 1. Exemple : 2 × 8 × 1,5 → 24. */
	BESTSLAYER_API int32 KillXp(double TypeXp, int32 XpMult, double XpScale);
	/** Événement en cours et temps qui lui reste, sous la ligne de vague : « Convoi Écrasé  ·  24 s ». */
	BESTSLAYER_API FString EventLine(const FString& Label, float SecondsLeft);
	/** Phrase de fin d'un événement que personne n'a conclu, d'après son type et le motif ; vide : rien à dire. */
	BESTSLAYER_API FString EventEndText(EBSMatchEventType Type, const FString& Why);
	/**
	 * Repère hors de l'image : direction de la flèche au bord, X vers la droite et Y vers le bas, longueur 1 ; nulle si le
	 * point est déjà visible. Local : point dans le repère de la caméra (X devant, Y à droite, Z en haut). Safe : part de
	 * l'image qui compte comme visible (0 à 1).
	 */
	BESTSLAYER_API FVector2D EdgeWay(const FVector& Local, float TanHalfWidth, float Aspect, float Safe);
	/** Heure d'une grande annonce : tout de suite, ou à la fin de la précédente (LastAt), sans attendre plus de deux annonces. */
	BESTSLAYER_API double AnnounceAt(double Now, double LastAt, double LifeS);
	/** Temps de partie : 754 → « 12:34 ». */
	BESTSLAYER_API FString ClockText(double Seconds);
	/** Temps restant d'une vague : « reste 0:42 », arrondi à la seconde du dessus ; vide si Seconds est négatif. */
	BESTSLAYER_API FString WaveLeftText(double Seconds);
	/** « Vague 3 / 20  ·  HORDE ! » ; Special vide : vague ordinaire. */
	BESTSLAYER_API FString WaveText(int32 Wave, int32 Total, const FString& Special);
	/**
	 * Porte de vague hors de l'image : sa place au bord, en part de l'écran (0 à 1), et sa direction dans l'image. Ellipse du
	 * bord, hors des bandes du haut et du bas ; une porte derrière le héros va dans le coin du demi-tour le plus court.
	 * Ahead, Right : vers la porte, au sol, dans le repère de la caméra. Aspect : largeur sur hauteur.
	 */
	BESTSLAYER_API FVector2D GateEdge(double Ahead, double Right, float Aspect, FVector2D& OutWay);
	/**
	 * Place d'un repère rond (centre At, rayon Radius) qui ne couvre pas les objets ramassés : au-dessus d'eux s'il les touchait.
	 * Mêmes unités partout ; Max.X nul : aucun objet à l'écran.
	 */
	BESTSLAYER_API FVector2D AboveFeed(const FVector2D& At, double Radius, const FVector2D& Min, const FVector2D& Max);
	/** Repère rond qui ne couvre aucun de ceux déjà posés (Placed) : il monte tant qu'il en touche un, sans dépasser Top. */
	BESTSLAYER_API FVector2D ApartFrom(const FVector2D& At, double Radius, const TArray<FVector2D>& Placed, double Top);
	/** Motif d'une défaite, pour le joueur (`no_lives`, `team_wiped`, `time`, `abandoned`, `boss_missing`). */
	BESTSLAYER_API FString ReasonText(const FString& Reason);
}
