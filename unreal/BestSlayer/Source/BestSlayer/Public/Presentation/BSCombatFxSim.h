#pragma once

#include "CoreMinimal.h"

/** Palier d'un impact (feedback.json > impact > aaa > light / heavy / crit / finisher / area). */
struct BESTSLAYER_API FBSImpactTier
{
	float FlareM = 1.f;
	/** Longueur de l'entaille, en part de CutSizeM ; 0 = pas d'entaille. */
	float Cut = 0.f;
	int32 Sparks = 10;
	float SparkSpeed = 1.f;
	float LightEnergy = 0.6f;
};

/** Traînée de lame d'une nature de coup (heroes/fantassin.json > vfx > slash_aaa). */
struct BESTSLAYER_API FBSSlashLook
{
	float WidthM = 0.85f;
	float LifeS = 0.3f;
};

/** Chiffres de dégâts (feedback.json > numbers). */
struct BESTSLAYER_API FBSDamageNumberConfig
{
	float MergeWindowS = 0.25f;
	float MergeMaxS = 0.6f;
	float StackMergeS = 0.6f;
	/** Hauteur maximale (px pour 1080 px de haut). */
	float MaxHeightPx = 56.f;
	int32 MaxOnScreen = 6;
	float FontPx = 42.f;
	float CritFontPx = 64.f;
	float GrowPerHit = 0.08f;
	float GrowMax = 1.6f;
	float RiseM = 1.f;
	float LifeS = 0.6f;
	float CritLifeS = 0.85f;
	float CritPopFrom = 1.8f;
	float CritPopS = 0.14f;
	/** Couleurs par type de dégâts (numbers > colors) ; critique > réduit > type. */
	FLinearColor Color = FLinearColor(1.f, 1.f, 1.f);
	FLinearColor Fire = FLinearColor(1.f, 0.2542f, 0.0137f);
	FLinearColor Lightning = FLinearColor(0.0497f, 0.3916f, 1.f);
	FLinearColor Rift = FLinearColor(0.3278f, 0.0742f, 1.f);
	FLinearColor Reduced = FLinearColor(0.3231f, 0.3515f, 0.3813f);
	FLinearColor CritColor = FLinearColor(1.f, 0.7f, 0.03f);
	/** Part des dégâts bruts sous laquelle le chiffre est gris. */
	float ReducedRatio = 0.5f;

	/** Kept : part des dégâts que l'armure, la résistance et le bouclier laissent passer. */
	FLinearColor ColorOf(FName Type, float Kept) const;
	/** Part laissée par une résistance, une armure (coup physique seulement) et un bouclier (`combat_math.gd`, F1). */
	static float KeptShare(FName Type, float Resistance, float Armor, float ShieldReduction);
};

/** Réglages des effets de coup, lus dans feedback.json (impact, sparks, death_burst). */
struct BESTSLAYER_API FBSCombatFxConfig
{
	FBSImpactTier Light, Heavy, Crit, Finisher, Area;
	float SpreadLightDeg = 30.f;
	float SpreadHeavyDeg = 45.f;
	float SparkLifeS = 0.28f;
	/** Vitesse de base des étincelles (m/s, sparks > speed). */
	float SparkSpeedMS = 10.f;
	float CutSizeM = 1.2f;
	float FlareLifeS = 0.12f;
	float FlareWhite = 0.35f;
	float FlareAlpha = 1.f;
	float LightRangeM = 4.2f;
	float LightLifeS = 0.22f;
	int32 LightsMax = 4;
	int32 HurtSparks = 9;
	int32 DeathSparks = 16;
	float DeathSpeedMS = 7.5f;
	float DeathLifeS = 0.45f;
	FLinearColor HeroColor = FLinearColor(0.05f, 0.9f, 0.7f);
	FLinearColor HurtColor = FLinearColor(0.75f, 0.03f, 0.01f);
	FLinearColor DeathColor = FLinearColor(1.f, 0.81f, 0.55f);
	FBSSlashLook SlashCombo, SlashFinisher, SlashDash, SlashSpin;
	/** Inclinaison des coups 1, 2 et du finisher (degrés). */
	float TiltDeg[3] = {22.f, -18.f, 72.f};
	FBSDamageNumberConfig Numbers;
	bool bLoaded = false;

	/** Lit feedback.json et heroes/fantassin.json dans le dossier des données du jeu. */
	static bool Load(const FString& DataDirectory, FBSCombatFxConfig& Out);
};

/** Triangles additifs d'une image (cm, monde) : couleur linéaire 0 à 1, opacité dans A. */
struct BESTSLAYER_API FBSFxMesh
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FLinearColor> Colors;

	void Reset();
	/** Complète à Capacity sommets par des triangles nuls : la section du maillage garde une taille fixe. */
	void Pad(int32 Capacity, const FVector& At);
	void Tri(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc);
};

/**
 * Effets de coup sans moteur : traits d'étincelles, éclat en étoile, entaille, croissant de lame.
 * Présentation seulement : la dispersion vient d'un hachage de compteur, jamais du hasard de la partie (ADR-0007).
 */
class BESTSLAYER_API FBSCombatFxSim
{
public:
	static constexpr int32 MaxSparks = 240;
	static constexpr int32 MaxFlashes = 24;
	static constexpr int32 MaxArcs = 4;
	static constexpr int32 ArcSegments = 24;
	static constexpr int32 ArcRows = 5;
	/** Sommets au plus dans une image. */
	static constexpr int32 MaxVertices = 3 * (MaxSparks + MaxFlashes * 8 + MaxArcs * ArcSegments * ((ArcRows - 1) * 2 + 2));

	/** Impact : éclat, entaille (si Tier.Cut > 0) et gerbe dans le sens du coup. At en cm, Dir unitaire. */
	void AddImpact(const FBSCombatFxConfig& Cfg, const FBSImpactTier& Tier, bool bHeavy, const FVector& At, const FVector& Dir, const FLinearColor& Color);
	/** Faux quand les planches animées (ABSAaaWorld) dessinent l'éclat et l'entaille : il ne reste que la gerbe. */
	bool bFlares = true;
	/** Gerbe seule. SpreadDeg 180 = dans toutes les directions. */
	void AddSparks(const FVector& At, const FVector& Dir, float SpreadDeg, int32 Count, float SpeedCmS, float LifeS, const FLinearColor& Color);
	/** Croissant de lame : Side +1 / −1 = sens du balayage, HalfAngleDeg 180 = tour complet. */
	void AddArc(const FVector& Center, const FVector& Dir, float RadiusCm, float HalfAngleDeg, float Side, float TiltDeg, float WidthCm, float LifeS, const FLinearColor& Color);

	void Step(float Dt);
	void Build(const FVector& CameraLocation, FBSFxMesh& Out) const;
	bool IsEmpty() const { return Sparks.Num() == 0 && Flashes.Num() == 0 && Arcs.Num() == 0; }
	int32 NumSparks() const { return Sparks.Num(); }
	int32 NumFlashes() const { return Flashes.Num(); }
	int32 NumArcs() const { return Arcs.Num(); }

private:
	struct FSpark { FVector Pos; FVector Vel; float Age; float Life; FLinearColor Color; };
	struct FFlash { FVector Pos; FVector Dir; float Age; float Life; float SizeCm; float Spin; bool bCut; FLinearColor Color; };
	struct FArc { FVector Center; FVector Dir; float Radius; float HalfDeg; float Side; float TiltDeg; float Width; float Age; float Life; FLinearColor Color; };

	float Hash(int32 I, int32 K) const;

	TArray<FSpark> Sparks;
	TArray<FFlash> Flashes;
	TArray<FArc> Arcs;
	int32 Burst = 0;
};

/** Un chiffre de dégâts affiché (regroupe les coups rapprochés sur une même cible). */
struct BESTSLAYER_API FBSDamageNumber
{
	int32 TargetId = 0;
	float Total = 0.f;
	int32 Hits = 0;
	float FirstS = 0.f;
	float LastS = 0.f;
	bool bCrit = false;
	/** Couleur du dernier coup ajouté ; un critique garde la sienne. */
	FLinearColor Color = FLinearColor(1.f, 1.f, 1.f);
	float Side = 1.f;
	FVector At = FVector::ZeroVector;
};

/** Aspect d'un chiffre à un instant. */
struct BESTSLAYER_API FBSDamageNumberLook
{
	float SizePx = 0.f;
	float Pop = 1.f;
	float RiseCm = 0.f;
	float Alpha = 1.f;
};

/** Regroupement et plafond des chiffres de dégâts (`damage_number_model.gd`). */
class BESTSLAYER_API FBSDamageNumbers
{
public:
	FBSDamageNumberConfig Cfg;

	/** Enregistre un coup ; renvoie le total affiché, 0 si le chiffre n'apparaît pas (plafond). */
	int32 Add(int32 TargetId, float NowS, float Amount, bool bCrit, const FVector& At, const FLinearColor& Color = FLinearColor(1.f, 1.f, 1.f));
	void Prune(float NowS);
	FBSDamageNumberLook Look(const FBSDamageNumber& N, float NowS) const;
	const TArray<FBSDamageNumber>& GetItems() const { return Items; }

private:
	TArray<FBSDamageNumber> Items;
	int32 Born = 0;
};
