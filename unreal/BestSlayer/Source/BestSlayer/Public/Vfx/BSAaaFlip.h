#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

/** Point de vue de la caméra de jeu (axes unitaires, cm). */
struct BESTSLAYER_API FBSAaaView
{
	FVector At = FVector::ZeroVector;
	FVector Fwd = FVector(1, 0, 0);
	FVector Right = FVector(0, 1, 0);
	FVector Up = FVector(0, 0, 1);

	/** Profondeur d'un point (cm, devant = positif). */
	float Depth(const FVector& P) const { return static_cast<float>(FVector::DotProduct(P - At, Fwd)); }
	/** Regarde de Eye vers Target. */
	static FBSAaaView LookAt(const FVector& Eye, const FVector& Target);
};

/** Quadrilatères d'une planche : données lues par M_AaaFlipAdd et M_AaaFlipMix. */
struct BESTSLAYER_API FBSAaaQuads
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	/** Teinte linéaire, opacité dans A. */
	TArray<FLinearColor> Colors;
	/** UV0 : place dans l'image (0 à 1). UV1 : image courante (0 à 63), lueur du dessous. */
	TArray<FVector2D> UV0, UV1;
	/** UV2 : teinte froide, cœur blanc. UV3 : seuil d'érosion, énergie. */
	TArray<FVector2D> UV2, UV3;

	void Reset();
	void Pad(int32 Capacity);
	/** Valeurs communes aux quatre coins d'un quadrilatère. */
	struct FCorner { FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); FVector2D Frame = FVector2D::ZeroVector, Look = FVector2D::ZeroVector, Fade = FVector2D::ZeroVector; };
	/** Coins dans l'ordre : haut gauche, haut droit, bas droit, bas gauche. */
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FCorner& Data);
};

/** Une planche 8 × 8 (feedback.json > flipbooks > sheets). */
struct BESTSLAYER_API FBSAaaSheet
{
	FString Name;
	bool bAdd = true;
	float Loops = 1.f;
	int32 Cap = 6;
	float Cold = 0.35f;
	float CoreWhite = 0.6f;
};

/** Une couche d'un effet (feedback.json > flipbooks > effects > <effet> > <rang>), en cm. */
struct BESTSLAYER_API FBSAaaLayer
{
	enum class EDir : uint8 { Up, Hit, Back };

	int32 Sheet = 0;
	int32 Count = 1;
	float Life = 0.4f;
	float Size0 = 100.f, Size1 = 100.f;
	float Speed0 = 0.f, Speed1 = 0.f;
	float Gravity = 0.f;
	float SpreadDeg = 30.f;
	float Damp = 2.f;
	float Radius = 10.f;
	/** Naissance sur une couronne ; Ring1 = 0 : dans une boule de rayon Radius. */
	float Ring0 = 0.f, Ring1 = 0.f;
	float Grow0 = 1.f, Grow1 = 1.f;
	float Up = 0.f, Back = 0.f;
	float Energy = 1.f, Alpha = 1.f, White = 0.f;
	float Erode0 = 0.f, Erode1 = 0.85f;
	float Cold = 0.35f, CoreWhite = 0.6f;
	float UnderEnergy = 0.f, UnderUntil = 0.4f;
	EDir Dir = EDir::Up;
	bool bRot = true;
	bool bFlash = false;
	bool bOwnColor = false;
	FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
};

/** Anneau d'une planche écartée (règle « ni cercle ni anneau au sol ») : à jouer en onde d'air. */
struct BESTSLAYER_API FBSAaaRing
{
	FVector At = FVector::ZeroVector;
	float DiameterCm = 100.f;
	float LifeS = 0.36f;
};

/** Réglages des planches animées. */
struct BESTSLAYER_API FBSAaaFlipConfig
{
	struct FEffect { FString Name; TArray<FBSAaaLayer> Layers; TArray<FBSAaaRing> Rings; bool bHeroCover = false; };

	bool bEnabled = true;
	TArray<FBSAaaSheet> Sheets;
	TArray<FEffect> Effects;
	int32 PoolMax = 8;
	float Near0 = 60.f, Near1 = 160.f;
	float PhotoEnergy = 0.5f;
	float CoverFade = 1.f, CoverRadius = 100.f, CoverChest = 90.f;
	float ExplosionRef = 300.f, ZoneRef = 150.f, ZoneRefreshS = 0.6f, OrbRef = 28.f;
	int32 OrbMax = 24;
	FLinearColor ExplosionColor = FLinearColor(0.f, 0.f, 0.f), Underglow = FLinearColor(0.f, 0.f, 0.f);
	FBSAaaLayer OrbCore, OrbTrail;
	float Gain = 1.5f, MixGlow = 0.12f;
	/** Type de dégâts → effet ; nature de zone → effet. */
	FBSVfxSheet Elements, Zones;

	/** feedback.json > flipbooks et Data/vfx_aaa.json > flip. Faux et erreurs nommées si une valeur manque. */
	bool Load(const FBSFlatJson& Feedback, const FBSFlatJson& Aaa, TArray<FString>& OutErrors);
	const FEffect* Find(const FString& Name) const;
	int32 SheetOf(const FString& Name) const;
	/** Effet d'un coup du héros (`fx_impact.gd > flipbook_effect`). */
	static const TCHAR* HitEffect(bool bAreaHit, bool bCrit, bool bFinisher, bool bHeavy);
	/** Échelle d'une zone de RadiusCm. */
	float ZoneScale(float RadiusCm) const;
};

/**
 * Planches animées (`src/vfx/aaa/fx_flipbooks.gd`), sans moteur : particules à images, érosion et lueur calculées ici,
 * lues telles quelles par les matériaux. Présentation seule : jamais le hasard de la partie.
 */
class BESTSLAYER_API FBSAaaFlip
{
public:
	FBSAaaFlipConfig Config;
	bool bPhotosensitive = false;
	/** Coups ennemis en cours (FBSVfxSim::GetFoeBlows), à redonner avant chaque Build : les planches de coup du héros s'effacent autour. */
	TArray<FBSVfxFoeBlow> FoeBlows;

	/**
	 * Joue un effet. Scale : part des particules gardée (budget de lisibilité) ; SizeMult : échelle des tailles. Rend le
	 * nombre de particules nées ; OutRings reçoit les anneaux à jouer en onde d'air.
	 */
	int32 Play(const FString& Effect, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Scale = 1.f, float SizeMult = 1.f,
		TArray<FBSAaaRing>* OutRings = nullptr);
	/** Orbe en vol, à nourrir à chaque image : cœur qui tourne et volutes derrière lui. */
	/** Taille d'une orbe selon sa distance à la caméra : exacte de près, grossie de loin pour rester lisible. */
	static float OrbScale(float DistanceCm) { return 1.35f * FMath::Clamp(FMath::Sqrt(FMath::Max(DistanceCm, 0.f) / 700.f), 1.f, 1.5f); }
	void FeedOrb(int32 Key, const FVector& At, float RadiusCm, const FLinearColor& Color, float Dt);
	/** Arrêt sur image : tout se fige, sauf ce qui vient de naître. */
	void SetFrozen(bool bOn);
	void Step(float Dt);
	void Clear();
	/** Remplit une couche par planche. HeroFeet : ce qui passe entre la caméra et lui s'efface (nul = pas de héros). */
	void Build(const FBSAaaView& View, const FVector* HeroFeet, TArray<FBSAaaQuads>& Out) const;

	int32 Num() const { return Particles.Num(); }
	int32 CountOf(const FString& SheetName) const;
	int32 NumOrbs() const { return Orbs.Num(); }

	/** Présence d'une particule : montée en 6 % de sa vie, tenue, puis fondu des 20 derniers %. */
	static float Ramp(float Age01);

private:
	struct FParticle
	{
		int32 Sheet = 0;
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f, Life = 1.f, Size = 100.f, Gravity = 0.f, Damp = 0.f, Grow0 = 1.f, Grow1 = 1.f;
		float RotDeg = 0.f;
		float Energy = 1.f, Alpha = 1.f, Erode0 = 0.f, Erode1 = 0.85f, Cold = 0.35f, CoreWhite = 0.6f, UnderEnergy = 0.f, UnderUntil = 0.4f;
		/** Étirement le long de Vel, à l'écran (1 : rond). */
		float Stretch = 1.f;
		FLinearColor Color = FLinearColor(0.f, 0.f, 0.f);
		bool bCover = false;
		/** Planche d'un coup du héros : elle cède la place à un coup ennemi. */
		bool bYields = false;
		bool bNoRamp = false;
		bool bFree = false;
	};
	struct FOrbState { int32 Key = 0; FVector At = FVector::ZeroVector, Way = FVector::ZeroVector; float Clock = 0.f, Debt = 0.f, RadiusCm = 28.f; FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); bool bFed = false; };

	TArray<FParticle> Particles;
	TArray<FOrbState> Orbs;
	int32 Serial = 0;
	FBSVfxShare HitShare;
	bool bFrozen = false;

	float Rand(int32 Channel) const;
	void Born(const FBSAaaLayer& L, const FVector& At, const FVector& Flat, const FLinearColor& Color, float SizeMult, bool bCover);
	void Emit(const FParticle& P, const FBSAaaView& View, const FVector* HeroFeet, FBSAaaQuads& Out) const;
};
