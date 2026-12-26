#pragma once

#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "CoreMinimal.h"
#include "Match/BSMatchPlay.h"
#include "PvP/BSPvpCanvas.h"
#include "PvP/BSPvpConfig.h"
#include "UI/BSHudModels.h"
#include "UI/Menus/BSMenuTexts.h"

/**
 * Partie « combat » du HUD du Débordement, sans moteur. Le HUD du solo est la référence : lame de vie et plaques
 * (BSRunHudGauges), barre du boss (FBSRunHudBoss), vies des monstres, niveau, bourse et cartes en réserve
 * (FBSRunHudBoard) sont ses propres dessins, à ses places. Restent ici le viseur, le sens du dernier coup, les flèches
 * de danger, le repère de la forge, le K.O. et la question d'abandon.
 */

/** Une capacité relevée à cette image. */
struct BESTSLAYER_API FBSPvpAbility
{
	/** 0 à 1 (prête) ; négatif : le héros ne l'a pas. */
	float Ready = -1.f;
	/** Icône d'assets/ui. */
	FString Icon;
	/** Touche affichée. */
	FString Key;
	/** Ultime : se charge en pour-cent au lieu de compter des secondes. */
	bool bGauge = false;
};

/** Une ressource de la bourse, à droite du niveau. */
struct BESTSLAYER_API FBSPvpPurse
{
	/** Icône d'assets/ui. */
	FString Icon;
	int32 Held = 0;
};

/** Relevé de l'acteur à chaque image. */
struct BESTSLAYER_API FBSPvpVitalsFrame
{
	float Health = 1.f;
	float MaxHealth = 1.f;
	bool bDown = false;
	/** Secondes avant le retour. */
	float BackS = 0.f;
	int32 Level = 1;
	/** Largeur de l'écran (base 1080) : les barres de monstres évitent la barre du boss et l'horloge. */
	float ScreenW = 1920.f;
	float XpShare = 0.f;
	/** Cartes en réserve et touche qui les ouvre. */
	int32 Offers = 0;
	FString OfferKey = TEXT("C");
	/** Forge qui vaut le détour, et touche qui l'ouvre ; bForgeShut : un coup vient de tomber, elle refuserait. */
	bool bForge = false;
	bool bForgeShut = false;
	/** Ce que la forge accepte. */
	TArray<FBSPvpPurse> Purse;
	FString ForgeKey = TEXT("F");
	/** Dash, compétence, ultime. */
	FBSPvpAbility Abilities[3];
	/** Boss commun. */
	bool bBoss = false;
	float BossHealth = 0.f;
	float BossMaxHealth = 1.f;
	FString BossName;
	/** Monstres vus (FBSFoeBarsSight) ; bSent et Tint : envoyés, à la couleur de l'équipe qui les a payés. */
	TArray<FBSRunHudFoe> Monsters;
	/** Héros à l'écran et viseur (base 1080), pour les barres des monstres. */
	FBSMenuRect Hero;
	FBSMenuPoint Reticle{-1.f, -1.f};
	/** Dangers hors de l'image, déjà triés (BSMatchPlay::PickThreats). */
	TArray<FBSMatchThreat> Threats;
	/** Viseur montré ; ennemi visé et à portée ; secondes depuis la dernière attaque. */
	bool bAim = true;
	bool bAimed = false;
	/** Place du viseur sous le centre (part de la demi-hauteur) quand un boss lève les bras. */
	float AimDrop = 0.f;
	/** Pince posée sur la cible verrouillée. */
	FBSLockSpot Lock;
	/** Forge ouverte : les flèches de danger s'arrêtent avant son panneau. */
	bool bForgeOpen = false;
	/** Bande de cartes ouverte ; et menu d'envois ouvert, qui prend la place du niveau et de la bourse. */
	bool bBandOpen = false;
	bool bSendsOpen = false;
	/** Un accord d'allié est demandé à l'écran : les sons écrits lui laissent la ligne. */
	bool bAsked = false;
	float SinceAttackS = 100.f;
	/** Rythme de la Frappe au rebond, comme en solo. */
	FBSRunHudBeat Beat;
	/** Sens du dernier coup reçu (rad, 0 devant, horaire) et son âge (s). */
	float HurtRad = 0.f;
	float HurtAgeS = 100.f;
	/** Menu d'abandon ouvert, « Oui » choisi. */
	bool bQuitAsk = false;
	bool bQuitYes = false;
	/** Partie en ligne tenue par ce joueur : la quitter l'arrête pour tous. */
	bool bHosts = false;
	bool bPad = false;
	/** Sons écrits (option), et l'oreille du joueur. */
	bool bCaptions = false;
	FVector Ear = FVector::ZeroVector;
	float EarYaw = 0.f;
};

/** Réglages (`hud.json`). */
struct BESTSLAYER_API FBSPvpVitalsConfig
{
	FBSHudTuning Tuning;
	FBSPvpPalette Pal;
	/** Lame de vie entamée (ivoire) ; basse, elle prend le rouge d'alerte. */
	FBSMenuColor LifeMid = FBSMenuColor::Hex(0xE8DFC6);
	/** Vie d'un monstre envoyé à la couleur de l'envoyeur (pvp.json > enemy_bar > sent_team_color). */
	bool bSentTeamColor = true;
	/** Tri des barres des monstres (hud.json > foe_bars), le même qu'en solo. */
	FBSRunHudTuning Run;
	struct FAim
	{
		FBSMenuColor Color{0.96f, 0.93f, 0.86f, 1.f};
		float Size = 1.3f, Alpha = 0.7f, DotPx = 1.5f, TickPx = 6.f, GapPx = 4.f, WidthPx = 1.5f, OutlinePx = 0.75f, OutlineAlpha = 0.45f;
		float SpreadPx = 7.f, SpreadHoldS = 0.08f, SpreadBackS = 0.15f, TargetPx = 16.f, TargetWidthPx = 1.5f, TargetAlpha = 0.85f;
		float FadeS = 0.15f, TargetFadeS = 0.08f, TargetRangeM = 40.f;
	} Aim;
	/** Réglages lus dans hud.json. */
	static FBSPvpVitalsConfig Load(const IBSPvpNumbers& Hud, const FBSHudTuning& InTuning);
	/** Icône d'une capacité (« dash », « skill », « ult ») d'un héros ; vide si hud.json n'en donne pas. */
	static FString IconOf(const IBSPvpNumbers& Hud, const FString& HeroId, const FString& Ability);
};

/** État affiché : traînées, éclats, recharges en secondes. */
class BESTSLAYER_API FBSPvpVitals
{
public:
	struct FCell
	{
		FBSPvpAbility Now;
		float SinceReadyS = 100.f;
		/** Secondes restantes, estimées sur la vitesse de recharge ; 0 : inconnues. */
		float LeftS = 0.f;
	};

	FBSPvpVitals(const FBSPvpVitalsConfig& InCfg, const FBSMenuTexts& InTexts, const FBSMenuColor& InAlly, const FBSMenuColor& InEnemy);

	void SetComfort(bool bInReduceMotion, bool bInPhotosensitive) { bReduceMotion = bInReduceMotion; bPhotosensitive = bInPhotosensitive; Health.SetReduceMotion(bInReduceMotion); }
	/** Nouveau boss commun : seuils de phase et durée d'entrée. */
	void StartBoss(const TArray<float>& Thresholds, float IntroS) { Boss.Start(Thresholds, IntroS, IntroS * 0.35f); }
	void Update(float Dt, const FBSPvpVitalsFrame& InFrame);
	/** Dessous (viseur, vies des monstres), avant le bandeau. */
	void DrawWorld(IBSPvpCanvas& C) const;
	/** Vie, capacités, boss, K.O., avec le bandeau. */
	void DrawScreen(IBSPvpCanvas& C) const;

	/** Taille de HUD choisie par le joueur : lame, capacités, Rancune, niveau, bourse et sons écrits, depuis le bas de l'écran. */
	static float Zoom();
	/** Bloc du héros (lame, plaques et touches), à droite du milieu comme en solo : envois, cartes et messages s'arrêtent à lui. */
	static FBSMenuRect Block(float W);
	/** Une plaque : 0 esquive, 1 compétence, 2 ultime, 3 la Rancune (BSPvpHudView). */
	static FBSMenuRect Slot(float W, int32 Index);
	/** Coin du niveau, de la bourse et des cartes en réserve, à la marge près. */
	static FBSMenuRect Corner(float W);
	/** Réponse à la question d'abandon, pour la souris : 0 « Non », 1 « Oui ». */
	static FBSMenuRect QuitButton(float W, int32 Index);
	/** Centre d'une flèche de danger : sur un ovale autour du héros, hors des jauges et du menu d'envois. RightX > 0 : bord gauche de la forge ouverte, elle reste devant. */
	static FBSMenuPoint ThreatAt(float W, const FVector2D& Way, float RightX = 0.f);

	/** Couleur de la vie d'un monstre envoyé. */
	FBSMenuColor SentTint(bool bByAlly) const { return bByAlly ? Ally : Enemy; }

	FBSPvpVitalsConfig Cfg;
	FBSPvpVitalsFrame Frame;
	FBSHealthBarModel Health;
	FBSBossBarModel Boss;
	FCell Cells[3];
	/** Niveau, bourse, cartes en réserve et barres des monstres : le tableau du solo. */
	FBSRunHudBoard Board;
	/** Sons écrits, au-dessus de la lame. */
	FBSRunHudCaptions Captions;

private:
	void DrawHealth(IBSPvpCanvas& C) const;
	void DrawForgeSign(IBSPvpCanvas& C) const;
	void DrawAim(IBSPvpCanvas& C) const;
	/** Autour du viseur : rythme, esquive, capacité qui revient, comme en solo. */
	void DrawNear(IBSPvpCanvas& C) const;
	void DrawHurt(IBSPvpCanvas& C) const;
	void DrawThreats(IBSPvpCanvas& C) const;
	void DrawCaptions(IBSPvpCanvas& C) const;
	void DrawDown(IBSPvpCanvas& C) const;
	void DrawQuit(IBSPvpCanvas& C) const;

	const FBSMenuTexts* Texts;
	FBSMenuColor Ally;
	FBSMenuColor Enemy;
	FBSRunHudFocus Focus;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
	float TimeS = 0.f;
	float AimShown = 0.f;
	float AimTarget = 0.f;
	float DownShown = 0.f;
	float QuitShown = 0.f;
	/** Repère de la forge : âge depuis qu'un achat est à portée. */
	float ForgeAge = 0.f;
};
