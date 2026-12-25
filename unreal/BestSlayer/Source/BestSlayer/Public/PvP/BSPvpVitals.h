#pragma once

#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "CoreMinimal.h"
#include "Match/BSMatchPlay.h"
#include "PvP/BSPvpCanvas.h"
#include "PvP/BSPvpConfig.h"
#include "UI/BSHudModels.h"
#include "UI/Menus/BSMenuTexts.h"

/**
 * Partie « combat » du HUD du Débordement, sans moteur : vie et niveau dans leur cadre de fer, trois capacités, barre du
 * boss commun, vies des monstres touchés, viseur, sens du dernier coup, K.O. et cartes en réserve (portage de
 * `hud_forge_skin.gd`, `hud_ability_icon.gd`, `hud_boss_bar.gd`, `hud_aim_cursor.gd` et `offer_indicator.gd`). Mêmes
 * places qu'en Godot, d'où le bandeau et le menu d'envois (BSPvpHudView) sont calés. L'or n'y paraît que sur sa pièce : il est aux récompenses.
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

/** Vie d'un monstre au-dessus de sa tête (base 1080p). */
struct BESTSLAYER_API FBSPvpMonsterBar
{
	int32 Id = 0;
	FBSMenuPoint At;
	float Ratio = 1.f;
	/** Largeur (px), selon la distance et la taille. */
	float WidthPx = 60.f;
	bool bElite = false;
	/** Envoi : à la couleur de l'équipe qui l'a payé. */
	bool bSent = false;
	bool bSentByAlly = false;
};

/** Une ressource de la bourse, au-dessus de la vie. */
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
	TArray<FBSPvpMonsterBar> Monsters;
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
	FBSMenuColor BossFill = FBSMenuColor::Hex(0xC4201A), BossTop = FBSMenuColor::Hex(0xFF5A3C), BossTrail = FBSMenuColor::Hex(0xF4E6C8);
	FBSMenuColor BossBack = FBSMenuColor::Hex(0x120C0E), BossFrame = FBSMenuColor::Hex(0xB9A88A);
	/** Vie d'un monstre envoyé à la couleur de l'envoyeur (pvp.json > enemy_bar > sent_team_color). */
	bool bSentTeamColor = true;
	FBSMenuColor BarFill = FBSMenuColor::Hex(0xA89F92), BarTrail = FBSMenuColor::Hex(0xEDE4D3), BarEmpty = FBSMenuColor::Hex(0x15131A);
	float AbilityGapPx = 18.f;
	struct FAim
	{
		FBSMenuColor Color{0.96f, 0.93f, 0.86f, 1.f};
		float Size = 1.3f, Alpha = 0.7f, DotPx = 1.5f, TickPx = 6.f, GapPx = 4.f, WidthPx = 1.5f, OutlinePx = 0.75f, OutlineAlpha = 0.45f;
		float SpreadPx = 7.f, SpreadHoldS = 0.08f, SpreadBackS = 0.15f, TargetPx = 16.f, TargetWidthPx = 1.5f, TargetAlpha = 0.85f;
		float FadeS = 0.15f, TargetFadeS = 0.08f, TargetRangeM = 40.f;
	} Aim;
	/** Réglages lus dans hud.json ; les couleurs des vies de monstres viennent de pvp.json (FBSPvpMatchConfig). */
	static FBSPvpVitalsConfig Load(const IBSPvpNumbers& Hud, const FBSHudTuning& InTuning);
	/** Vies des monstres et du boss commun : une seule famille ivoire, le rouge reste au danger et à la vie du héros. */
	void SetFoeBars(const FBSMenuColor& Fill, const FBSMenuColor& Trail, const FBSMenuColor& Empty);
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
	struct FMonster
	{
		FBSPvpMonsterBar Now;
		float Trail = 1.f;
		float SinceHitS = 100.f;
		bool bTouched = false;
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

	FBSMenuRect VitalsRect() const;
	FBSMenuRect AbilityRect(float W, int32 Index) const;
	/** Place des trois capacités : le menu et la Rancune s'y calent. */
	FBSMenuRect SkillsRect(float W) const;
	/** Réponse à la question d'abandon, pour la souris : 0 « Non », 1 « Oui ». */
	static FBSMenuRect QuitButton(float W, int32 Index);
	/** Centre d'une flèche de danger : sur un ovale autour du héros, hors des jauges et du menu d'envois. RightX > 0 : bord gauche de la forge ouverte, elle reste devant. */
	static FBSMenuPoint ThreatAt(float W, const FVector2D& Way, float RightX = 0.f);
	/** Une vie se montre une fois le monstre touché, toujours pour une Élite, jamais à zéro (`combat_hud_model.gd`). */
	static bool IsBarShown(float Ratio, bool bTouched, bool bElite) { return Ratio > 0.f && (bElite || bTouched); }

	FBSPvpVitalsConfig Cfg;
	FBSPvpVitalsFrame Frame;
	FBSHealthBarModel Health;
	FBSBossBarModel Boss;
	FCell Cells[3];
	TArray<FMonster> Monsters;
	/** Sons écrits, au-dessus de la vie. */
	FBSRunHudCaptions Captions;

private:
	void DrawHealth(IBSPvpCanvas& C) const;
	void DrawAbility(IBSPvpCanvas& C, int32 Index) const;
	void DrawBoss(IBSPvpCanvas& C) const;
	/** Déséquilibre du boss commun, ou son étourdissement, sous sa vie. */
	void DrawStagger(IBSPvpCanvas& C, float Top) const;
	void DrawAim(IBSPvpCanvas& C) const;
	/** Autour du viseur : rythme, esquive, capacité qui revient, et la vie quand elle baisse. Le bas de l'écran appartient aux cartes et aux envois. */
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
	/** Part montrée de la vie sous le viseur. */
	float NearLife = 0.f;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
	float TimeS = 0.f;
	float AimShown = 0.f;
	float AimTarget = 0.f;
	float DownShown = 0.f;
	float QuitShown = 0.f;
	float LevelFlash = 0.f;
	/** Repère de la forge : âge depuis qu'un achat est à portée. */
	float ForgeAge = 0.f;
	/** Éclat de chaque ressource gagnée. */
	TArray<float> PurseFlash;
};
