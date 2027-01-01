#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSAaaFlip.h"

/** Boîte d'un corps à l'écran, en fractions de la hauteur d'image (origine au centre). */
struct BESTSLAYER_API FBSAaaScreenBox
{
	float X0 = 0.f, Y0 = 0.f, X1 = 0.f, Y1 = 0.f;

	float Width() const { return X1 - X0; }
	float Height() const { return Y1 - Y0; }
	/** Boîte d'un corps debout ; faux s'il est derrière la caméra. TanHalf : tangente du demi-champ vertical. */
	static bool Of(const FBSAaaView& View, const FVector& Feet, float HeightCm, float WidthCm, float TanHalf, FBSAaaScreenBox& Out);
	/** Part de cette boîte cachée par Other (0 à 1). */
	float CoveredBy(const FBSAaaScreenBox& Other) const;
};

/** Trou ouvert dans un grand corps, autour du héros seulement : centre et demi-tailles en tangentes du champ (M_AaaFade > HoleX, HoleY, HoleW, HoleH, HoleZ). */
struct BESTSLAYER_API FBSAaaHole
{
	/** Assez grand pour tout l'écran : le corps s'efface en entier. */
	static constexpr float Whole = 1000.f;
	float X = 0.f, Y = 0.f, W = Whole, H = Whole;
	/** Profondeur du héros (cm) : ce qui est derrière lui ne le cache pas et reste plein. */
	float Depth = 1.0e7f;

	/** Autour du héros ; Wider : marge, en part de sa boîte. */
	static FBSAaaHole Around(const FBSAaaScreenBox& Hero, float TanHalf, float Wider);
	/** Part du voile reçue par un point de l'écran (tangentes du champ) : 1 au centre, 0 passé le bord fondu. Même formule que M_AaaFade. */
	float OpenAt(float AtX, float AtY, float AtDepthCm = 0.f) const;
};

/** Occultation du héros (feedback.json > hero_readability > occlusion), sans moteur (`hero_occlusion.gd`). */
struct BESTSLAYER_API FBSAaaOcclusion
{
	bool bEnabled = true, bEnemies = true, bDecor = true;
	float HeroHeightCm = 190.f, HeroWidthCm = 90.f;
	float DepthMarginCm = 40.f, CenterBehindCm = 50.f;
	float WindupMax = 0.45f, EnemyMax = 0.65f, CoverageGain = 2.5f;
	float Near0Cm = 220.f, Near1Cm = 360.f;
	float BossPadCm = 40.f, BossInside = 0.75f;
	float RadiusScale = 1.35f, RadiusMin = 0.08f, RadiusMax = 0.3f, Aspect = 1.3f, DecorMarginCm = 70.f, Feather = 0.35f;
	float DecorNear0Cm = 35.f, DecorNear1Cm = 90.f;
	float InK = 18.f, OutK = 6.f;
	float RescanMoveCm = 75.f;
	float RescanS = 0.1f;

	bool Load(const FBSFlatJson& Feedback, TArray<FString>& OutErrors);
	/** Transparence visée d'un ennemi (0 = opaque). Coverage : part du héros cachée par lui. */
	float EnemyTarget(float EnemyDepthCm, float HeroDepthCm, float Coverage, bool bWindingUp) const;
	/** Un corps debout (pieds, taille, rayon) coupe-t-il la vue de l'objectif vers la poitrine du héros ? Vrai aussi quand l'objectif est dedans : sa boîte à l'écran n'existe plus alors. */
	bool Blocks(const FVector& Lens, const FVector& HeroFeet, const FVector& Feet, float HeightCm, float RadiusCm) const;
	/** Transparence d'un gros bloc selon sa distance à l'objectif (de sa face la plus proche) : 0 au loin. Posé contre la caméra, il remplissait l'écran sans même cacher le héros. */
	static float BlockNear(const FVector& Lens, const FVector& Center, float HalfCm);
	/** Transparence d'un corps qui bouche la vue : boss ou ennemi, un peu moins s'il prépare un coup. */
	static float BlockTarget(bool bWindingUp) { return bWindingUp ? 0.62f : 0.8f; }
	/** Un décor cache le héros si sa face avant est devant lui et que son centre ne passe pas derrière. */
	bool IsOccluder(float FrontCm, float CenterCm, float HeroCm) const;
	/** Rapproche Current de Target : vite pour s'effacer, lentement pour revenir. */
	float Approach(float Current, float Target, float Dt) const;
	/** Rayon (part de la hauteur d'image) de la fenêtre ouverte dans le décor autour du héros. */
	float DecorRadius(float HeroScreenHeight) const;
};

/** Lumière portée par un héros (feedback.json > hero_key_light, hero_accent ; heroes/<id>.json > look > glow_lights). */
struct BESTSLAYER_API FBSAaaGlowLight
{
	FString Node;
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
	float Energy = 0.5f, RangeCm = 200.f, Attenuation = 1.5f, Specular = 0.1f;
	FVector OffsetCm = FVector::ZeroVector;
};

struct BESTSLAYER_API FBSAaaHeroLights
{
	bool bKey = false, bAccent = false;
	float KeyEnergy = 0.6f, KeyDistanceCm = 400.f, KeyRangeCm = 800.f, KeyAngleDeg = 20.f, KeySideDeg = 50.f, KeyElevationDeg = 40.f, KeyTargetCm = 100.f, KeySpecular = 0.3f;
	float AccentEnergy = 2.f, AccentRangeCm = 500.f, AccentBackCm = 250.f, AccentUpCm = 180.f, AccentSideCm = 0.f, AccentSpecular = 0.4f;
	FLinearColor AccentColor = FLinearColor(0.f, 0.f, 0.f);
	TArray<FBSAaaGlowLight> Glows;

	bool Load(const FBSFlatJson& Feedback, const FBSFlatJson& Hero, TArray<FString>& OutErrors);
	/** Lueur de l'arme selon la chaleur de la Frappe au rebond (0 à 1) : elle monte, puis bat deux fois par seconde quand tout est plein. */
	static float WarmthOf(float Heat, double Seconds)
	{
		if (Heat < 1.f) { return 1.f + 0.6f * FMath::Max(Heat, 0.f); }
		return 2.6f + 0.8f * static_cast<float>(FMath::Sin(FMath::Fmod(Seconds, 1.0) * 4.0 * 3.14159265358979));
	}
	/** Place de la lumière clé (de côté et au-dessus de l'axe caméra) et du liseré (derrière le héros). */
	FVector KeyAt(const FVector& Feet, const FVector& CameraFwd) const;
	FVector AccentAt(const FVector& Feet, const FVector& CameraFwd) const;
};

/** Aura d'une arme (vfx_aaa.json > aura) : elle monte à peine pendant un coup (feedback.json > hero_light). */
struct BESTSLAYER_API FBSAaaAura
{
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f), Core = FLinearColor(0.f, 0.f, 0.f);
	float WidthCm = 1.2f, Intensity = 0.8f, Speed = 2.f, Density = 9.f, Swell = 0.2f, Energy = 1.6f;
	float Glint = 0.f, GlintFromCm = 0.f, GlintToCm = 100.f, GlintSpeed = 0.5f, GlintWidthCm = 7.f, MaskFromCm = -1.f, MaskToCm = 0.f;
	float PulseS = 0.3f, Mix = 0.25f, SwingPeak = 1.2f, FinisherPeak = 1.35f;

	bool Load(const FBSFlatJson& Aaa, const FBSFlatJson& Feedback, const FString& HeroId, TArray<FString>& OutErrors);
	/** Sursaut d'un coup ou d'une prise. */
	void Pulse(float Peak);
	void Step(float Dt) { PulseAge += Dt; }
	/** Force de l'aura à cet instant. */
	float Now() const;

private:
	float PulsePeak = 1.f, PulseAge = 1.0e6f;
};
