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
	/** Fenêtre quand l'écran est surchargé (merge_window_overload_s). */
	float MergeWindowBusyS = 0.5f;
	float MergeMaxS = 0.6f;
	float StackMergeS = 0.6f;
	/** Hauteur maximale (px pour 1080 px de haut). */
	float MaxHeightPx = 56.f;
	int32 MaxOnScreen = 6;
	float FontPx = 42.f;
	float CritFontPx = 64.f;
	float GrowPerHit = 0.08f;
	float GrowMax = 1.6f;
	float RiseM = 0.45f;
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
	/** Placement sans recouvrement (hero_readability > numbers) ; px pour 1080 px de haut. */
	bool bLayout = true;
	float GapPx = 4.f;
	float HeroMarginPx = 6.f;
	float MaxUpPx = 70.f;
	float MaxSidePx = 90.f;
	float HeroHeightM = 1.9f;
	float HeroWidthM = 0.9f;
	/** Transparence d'un chiffre qui passe sur le héros, et vitesse du fondu (1/s). */
	float OverHero = 0.8f;
	float OverHeroFadePerS = 10.f;
	/** Part des dégâts bruts sous laquelle le chiffre est gris. */
	float ReducedRatio = 0.5f;

	/** Kept : part des dégâts que l'armure, la résistance et le bouclier laissent passer. */
	/** Own : couleur du héros quand Type est son propre type de dégâts (Brèche, Demain-9) ; le violet reste à la Faille. */
	FLinearColor ColorOf(FName Type, float Kept, const FLinearColor* Own = nullptr) const;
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
	static constexpr int32 MaxVertices = 3 * (MaxSparks * 2 + MaxFlashes * 16 + MaxArcs * ArcSegments * ((ArcRows - 1) * 2 + 2));

	/** Impact : éclat, entaille (si Tier.Cut > 0) et gerbe dans le sens du coup. At en cm, Dir unitaire. */
	void AddImpact(const FBSCombatFxConfig& Cfg, const FBSImpactTier& Tier, bool bHeavy, const FVector& At, const FVector& Dir, const FLinearColor& Color);
	/** Faux quand les planches animées (ABSAaaWorld) dessinent l'éclat et l'entaille : il ne reste que la gerbe. */
	bool bFlares = true;
	/** Sous cette distance à la caméra, un effet s'efface (vfx.json > clear_view > eye_cm) : nul à 0,4 fois cette distance. */
	float EyeCm = 330.f;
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
	struct FSpark { FVector Pos = FVector::ZeroVector; FVector Vel = FVector::ZeroVector; float Age = 0.f; float Life = 0.f; FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); };
	struct FFlash { FVector Pos = FVector::ZeroVector; FVector Dir = FVector::ZeroVector; float Age = 0.f; float Life = 0.f; float SizeCm = 0.f; float Spin = 0.f; bool bCut = false; FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); };
	struct FArc { FVector Center = FVector::ZeroVector; FVector Dir = FVector::ZeroVector; float Radius = 0.f; float HalfDeg = 0.f; float Side = 0.f; float TiltDeg = 0.f; float Width = 0.f; float Age = 0.f; float Life = 0.f; FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); };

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
	/** Côté du chiffre quand le placement est coupé. */
	float Side = 1.f;
	FVector At = FVector::ZeroVector;
	/** Montée arrêtée par un coup ajouté (cm) ; négative : il monte encore. */
	float HeldRiseCm = -1.f;
	/** Écart choisi à la naissance (px pour 1080 px de haut). */
	FVector2D Offset = FVector2D(0.0, 0.0);
	bool bPlaced = false;
	/** Écart visé après un coup ajouté, et la place réservée (largeur et hauteur, px) qui l'a fait choisir. */
	FVector2D Goal = FVector2D(0.0, 0.0);
	FVector2D Kept = FVector2D(0.0, 0.0);
	/** Transparence du moment au-dessus du héros. */
	float Veil = 0.f;
};

/** Aspect d'un chiffre à un instant. */
struct BESTSLAYER_API FBSDamageNumberLook
{
	float SizePx = 0.f;
	float Pop = 1.f;
	float RiseCm = 0.f;
	float Alpha = 1.f;
};

/** Rectangle à l'écran, y vers le bas (px pour 1080 px de haut). */
struct BESTSLAYER_API FBSScreenBox
{
	double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;

	bool HasArea() const { return W > 0.0 && H > 0.0; }
	double Overlap(const FBSScreenBox& O) const;
	/** Zone balayée en montant de RisePx. */
	FBSScreenBox Swept(double RisePx) const;
	FBSScreenBox Grown(double Px) const { return {X - Px, Y - Px, W + 2.0 * Px, H + 2.0 * Px}; }
	/** Chiffre centré en Center ; largeur estimée à 0,6 × la hauteur par caractère, comme Godot. */
	static FBSScreenBox Label(const FVector2D& Center, float SizePx, int32 Letters);
};

/** Placement des chiffres (`number_layout.gd`) : mêmes places, choisies au moindre recouvrement et du côté de sa cible (Neighbours : les autres). */
namespace BSNumberLayout
{
	BESTSLAYER_API FVector2D Place(const FBSScreenBox& Label, const TArray<FBSScreenBox>& Occupied, float GapPx, float RisePx, float MaxUpPx, float MaxSidePx,
		const TArray<FVector2D>& Neighbours = TArray<FVector2D>());
}

/** Vue d'un chiffre à l'écran, fournie par le moteur (px pour 1080 px de haut). */
struct BESTSLAYER_API FBSNumberView
{
	bool bVisible = false;
	/** Point visé, sans la montée. */
	FVector2D Anchor = FVector2D(0.0, 0.0);
	float PxPerCm = 0.f;
};

/** Regroupement et plafond des chiffres de dégâts (`damage_number_model.gd`). */
class BESTSLAYER_API FBSDamageNumbers
{
public:
	FBSDamageNumberConfig Cfg;

	/** Enregistre un coup ; renvoie le total affiché, 0 si le chiffre n'apparaît pas (plafond). */
	int32 Add(int32 TargetId, float NowS, float Amount, bool bCrit, const FVector& At, const FLinearColor& Color = FLinearColor(1.f, 1.f, 1.f));
	void Prune(float NowS);
	/** Le dernier boss tombe : plus un chiffre par-dessus sa mort, que le ralenti garderait à l'écran. */
	void Clear() { Items.Reset(); }
	/** Pose les nouveaux chiffres et voile ceux qui passent sur le héros. Views : un par chiffre, même ordre. */
	void Arrange(float NowS, float Dt, float Scale, const TArray<FBSNumberView>& Views, const FBSScreenBox& Hero);
	/** Écran surchargé : les coups se regroupent plus longtemps. */
	bool bBusy = false;
	FBSDamageNumberLook Look(const FBSDamageNumber& N, float NowS) const;
	const TArray<FBSDamageNumber>& GetItems() const { return Items; }
	/** Chiffres nés depuis le début : un coup ajouté à un chiffre ne le change pas. */
	int32 GetBorn() const { return Born; }

private:
	TArray<FBSDamageNumber> Items;
	int32 Born = 0;
};
