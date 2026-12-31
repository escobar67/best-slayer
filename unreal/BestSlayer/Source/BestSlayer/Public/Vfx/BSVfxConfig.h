#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSBrokenGround.h"
#include "Vfx/BSVfxSim.h"

/** Ressenti d'une attaque de boss (feedback.json > boss_impacts > attacks > <boss>.<feel>). */
struct BESTSLAYER_API FBSVfxBossAttack
{
	FString Key;
	float Trauma = 0.f;
	float RadiusM = 1.f;
	float KickM = 0.f;
	bool bCrater = false;
	/** Son propre ; bOwnSound faux = son de la signature ; vide = silence voulu. */
	FString Sound;
	bool bOwnSound = false;
	/** Matière propre à cette attaque (boss_impacts > signatures) ; vide = celle du boss. */
	FString Signature;
};

/** Secousse d'un gros impact ennemi (feedback.json > shake_near). */
struct BESTSLAYER_API FBSVfxNearShake
{
	float Trauma = 0.f;
	float RadiusM = 1.f;
	/** trauma × (1 − d / r)², 0 au-delà. */
	float At(float DistanceM) const;
};

/** Réglages communs des impacts de boss (feedback.json > boss_impacts). */
struct BESTSLAYER_API FBSVfxBossTuning
{
	float FlashShare = 0.35f;
	float LightRangeShare = 1.2f;
	float LightS = 0.25f;
	float MinShare = 0.15f;
	float SectorStepM = 2.2f;
	float RectStepM = 1.5f;
	float CrushS = 0.2f;
	float WallHeightM = 2.5f;
	float WaveFadeOutS = 0.15f;
	float WaveDebris = 56.f;
	float WaveDust = 28.f;
	float CraterLife = 8.f;
	float CraterAlpha = 0.75f;
	int32 CraterMax = 6;
	FLinearColor CraterColor = FLinearColor(0.f, 0.f, 0.f);
};

/** Corps des coups forts d'un héros (vfx.json > heavy > <héros>) ; valeurs par défaut : rien de plus qu'avant. */
struct BESTSLAYER_API FBSVfxHeavy
{
	/** Largeur des lances, langues et lames des coups forts. */
	float Girth = 1.f;
	/** Force du volume bref ajouté au coup fort ; 0 : aucun. */
	float Body = 0.f;
	/** Force de la pièce maîtresse de l'ultime ; 0 : aucune. */
	float Ultimate = 0.f;
};

/** Dépouille d'un boss qui touche terre, puis récompense (feedback.json > boss_death). */
struct BESTSLAYER_API FBSVfxCorpseLook
{
	FLinearColor Dust = FLinearColor(0.f, 0.f, 0.f), Reward = FLinearColor(0.f, 0.f, 0.f);
	/** Portée de la vague de poussière, en mètres par unité d'échelle du boss, et sa durée. */
	float WaveM = 4.5f;
	float WaveS = 0.7f;
};

/** Gerbes types (vfx.json > bursts). */
struct BESTSLAYER_API FBSVfxBursts
{
	FBSVfxBurst Sparks, Embers, Smoke, Flare, Debris, Rock, Scrap;
};

/** Énergie aspirée avant l'ultime (vfx.json > ultimate_draw). */
struct BESTSLAYER_API FBSVfxDrawLook
{
	/** Filets ; 0 = éteint. */
	int32 Count = 0;
	/** Départs autour du héros (cm) : rayon, puis hauteur par rapport au centre. */
	float Radius0 = 130.f, Radius1 = 280.f;
	float Rise0 = -35.f, Rise1 = 130.f;
	float SwirlRad = 2.3f;
	/** Longueur d'un filet, en temps de course (s). */
	float LengthS = 0.13f;
	float WidthCm = 15.f;
	float Energy = 2.f;
	/** Étincelles à l'entrée de chaque filet dans l'arme. */
	int32 Sparks = 0;
	/** Plus près de l'œil que ceci (cm), un filet s'efface. */
	float NearCm = 0.f;
	/** Lueur sur l'arme, qui grossit à chaque arrivée. */
	float Glow = 1.f;
	/** À-coups de la course ; 0 : d'un trait. */
	int32 Pulse = 0;
};

/** Couleurs de l'orbe du Tireur (feedback.json > enemy_orb). */
struct BESTSLAYER_API FBSVfxOrbLook
{
	FBSVfxRamp Enemy;
	FBSVfxRamp Reflected;
};

/** JSON aplatis dont les effets ont besoin. */
struct BESTSLAYER_API FBSVfxSources
{
	FBSFlatJson Feedback;
	FBSFlatJson Fantassin;
	FBSFlatJson Severe;
	FBSFlatJson Demain9;
	FBSFlatJson Breche;
	/** Data/vfx.json du projet Unreal. */
	FBSFlatJson Vfx;
};

/** Tous les réglages des effets, lus une fois. */
struct BESTSLAYER_API FBSVfxConfig
{
	FBSVfxBursts Bursts;
	FBSVfxBossTuning Boss;
	FBSVfxCorpseLook Corpse;
	TArray<FBSVfxBossAttack> Attacks;
	FBSVfxNearShake PetardShake, TankShake;
	FBSVfxOrbLook Orb;
	/** Un par héros : Fantassin, Sévère, Demain-9, Brèche. */
	FBSVfxDrawLook Draws[4];
	FBSVfxZoneKind Fire, Lightning, Acid;
	/** feedback.json > hero_readability > marks_max_height_px : hauteur des losanges d'Emprise pour 1080 px (0 = sans plafond). */
	float MarksMaxPx = 0.f;
	FBSVfxRamp FantassinRamp, SevereRamp, BrecheRamp, DemainRamp;
	/** Reflets du tissu de Demain-9 (vfx.json > colors.demain_9.silk) ; vide : une seule teinte. */
	TArray<FLinearColor> DemainSilk;
	/** Sa teinte au reflet I : le cœur et le corps n'ont pas la même, comme son pan de tissu quand il tourne. */
	FBSVfxRamp DemainAt(int32 I) const;
	FLinearColor Soot = FLinearColor(0.f, 0.f, 0.f), Gem = FLinearColor(0.f, 0.f, 0.f), Stone = FLinearColor(0.f, 0.f, 0.f), Metal = FLinearColor(0.f, 0.f, 0.f);
	FBSVfxBudget Budget;
	float CandelaPerEnergy = 12.f;
	float Gain = 8.f;
	/** Force de la tranche incandescente des dalles brisées. */
	float SlabGain = 5.5f;
	float FarM = 45.f;

	/** heroes/<id>.json > vfx, et vfx.json > petard, orb, tank_slam, ram_start, wall_crash, items. */
	FBSVfxSheet Fantassin, Severe, Demain9, Breche, Petard, OrbSheet, TankSlam, RamStart, WallCrash, Items, SevereCharge, MatchRift;
	/** vfx.json > breche_moves : appui du Bond du bélier, bord des remparts en charge. */
	FBSVfxSheet BrecheMoves;
	FBSVfxHeavy FantassinHeavy, SevereHeavy, BrecheHeavy, DemainHeavy;
	/** vfx.json > demain_9 : effets tenus de Demain-9 (BSDemainFx). */
	FBSVfxSheet DemainHeld;

	/**
	 * Lit tout. Palette et Mode : couleurs de danger adaptées au daltonisme (orbe, Pétard, zones), comme
	 * `danger_palette.gd` ; Palette nulle = couleurs d'origine. Faux et erreurs nommées si une valeur manque.
	 */
	bool Load(const FBSVfxSources& Src, TArray<FString>& OutErrors, const FBSDangerPalette* Palette = nullptr,
		EBSColorblindMode Mode = EBSColorblindMode::None);

	/** Pierre des dalles brisées d'un lieu : fonderie, cour_nuit, cour_jour ou radome (vfx.json > broken_ground). Lieu inconnu : la Fonderie. */
	FBSGroundStone GroundStone(const FString& Place) const;
	/** Morceaux d'un ennemi (vfx.json > remains) ; nul s'il n'en a pas : débris communs de sa matière. */
	const FBSVfxRemains* RemainsOf(const FString& EnemyId) const;
	/** Matière d'un boss ; « forge » si l'id est inconnu. */
	const FBSVfxSignature& SignatureOf(const FString& BossId) const;
	/** Matière d'une attaque : la fonte garde son orange de feu, tout le reste prend la matière du boss (`grand_recycleur.gd` : "fonte"). */
	const FBSVfxSignature& SignatureFor(const FString& BossId, const FString& Feel) const;
	/** Son du choc : celui de l'attaque (« sound »), sinon celui de sa propre matière, sinon celui du boss. */
	FString SoundFor(const FString& BossId, const FString& Feel) const;
	const FBSVfxSignature* SignatureNamed(const FString& Name) const;
	/** Attaque « boss.feel » ; nul si le ressenti n'est pas dans la table (l'impact se joue sans secousse). */
	const FBSVfxBossAttack* AttackOf(const FString& BossId, const FString& Feel) const;
	/** Trauma ressenti à DistanceM : max((1 − d / r)², part minimale) (`fx_boss_impact.gd > felt_trauma`). */
	static float FeltTrauma(float Trauma, float RadiusM, float DistanceM, float MinShare);
	static float FeltKick(float KickM, float RadiusM, float DistanceM);

private:
	struct FPlace { FString Name; FBSGroundStone Stone; };
	TArray<FPlace> Places;
	TArray<FBSVfxRemains> Remains;
	struct FNamed { FString Name; FBSVfxSignature Look; };
	struct FBossLook { FString Boss; FString Signature; };
	TArray<FNamed> Signatures;
	TArray<FBossLook> BossLooks;
	FBSVfxSignature Default;
};
