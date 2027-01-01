#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/BSHudModels.h"

/** Outils sans moteur des effets visuels (module Vfx/). Unités : cm, s, degrés ; Z vers le haut. */
namespace BSVfxMath
{
	constexpr float CmPerM = 100.f;

	/** « #RRGGBB » en sRGB 0..1 ; faux si le texte n'est pas une couleur. */
	BESTSLAYER_API bool ParseHex(const FString& Hex, FBSRgb& Out);
	/** sRGB → linéaire (même courbe que `FLinearColor(FColor)`). */
	inline bool Same(const FLinearColor& A, const FLinearColor& B) { return A.R == B.R && A.G == B.G && A.B == B.B && A.A == B.A; }
	BESTSLAYER_API FLinearColor ToLinear(const FBSRgb& C);
	BESTSLAYER_API FLinearColor HexToLinear(const FString& Hex, const FLinearColor& Fallback);

	BESTSLAYER_API float SmoothStep(float Edge0, float Edge1, float X);
	/** Reste positif de X modulo M (`fposmod`). */
	BESTSLAYER_API float Wrap(float X, float M);
	/** Valeur stable dans [0, 1[ : présentation seule, jamais le hasard de la partie (ADR-0007). */
	BESTSLAYER_API float Hash(int32 I, int32 K);
	BESTSLAYER_API FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float T);
	BESTSLAYER_API FLinearColor WithAlpha(const FLinearColor& C, float A);
	/** Direction à plat, unitaire ; Fallback si Dir est vertical ou nul. */
	BESTSLAYER_API FVector Flat(const FVector& Dir, const FVector& Fallback = FVector(1, 0, 0));
	/** Distance à plat (cm) d'un point à un cône posé en Feet, tourné vers Fwd ; 0 dedans. HalfDeg 180 : disque. */
	BESTSLAYER_API float ConeGap(const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, const FVector& Point);
	/** Dir tournée de Deg degrés autour de la verticale. */
	BESTSLAYER_API FVector Yaw(const FVector& Dir, float Deg);
	/** Deux axes unitaires perpendiculaires à Axis (unitaire). */
	BESTSLAYER_API void Basis(const FVector& Axis, FVector& OutU, FVector& OutV);
}

/** Coup d'un ennemi qui vient de tomber : pendant une demi-seconde, la lumière des coups du héros cède la place autour de lui. */
struct BESTSLAYER_API FBSVfxFoeBlow
{
	static constexpr float LifeS = 0.65f;
	FVector At = FVector::ZeroVector;
	float ReachCm = 0.f;
	float Age = 0.f;
	/** Part de lumière laissée au héros en P : 1 loin, 0,2 au cœur du coup. */
	static float Left(const TArray<FBSVfxFoeBlow>& Blows, const FVector& P);
};

/** Lumière partagée par les impacts tombés presque ensemble au même endroit : le premier est entier, les suivants baissent. */
struct BESTSLAYER_API FBSVfxShare
{
	/** Part du coup posé en At ; le compte pour les suivants. */
	float Take(const FVector& At);
	void Step(float Dt);
	void Reset() { Recent.Reset(); }

private:
	struct FMark { FVector At = FVector::ZeroVector; float Age = 0.f; };
	TArray<FMark> Recent;
};

/** Place d'un coup du héros parmi ceux du même instant : un seul coup entier à l'écran, deux rappels, puis rien que le corps qui réagit. */
enum class EBSVfxHitRole : uint8 { Full, Echo, Mute };

/** Plafond des impacts simultanés : la cible du joueur garde son coup entier, les voisins touchés du même geste s'effacent devant elle. */
struct BESTSLAYER_API FBSVfxHitRoles
{
	/** Durée (s) pendant laquelle un coup entier tient les suivants à l'état de rappel. */
	static constexpr float HoldS = 0.14f;
	static constexpr int32 EchoMax = 2;
	/** bAimed : cible dans l'axe du héros ; Weight : 0 léger à 3 fin de combo. Un coup mieux visé ou plus fort reprend la place entière, une fois. */
	EBSVfxHitRole Take(double NowS, bool bAimed, int32 Weight);
	/** Cible dans l'axe : moins de 20° du regard du héros. */
	static bool Aimed(const FVector& Hero, const FVector& Facing, const FVector& Target);
	void Reset() { *this = FBSVfxHitRoles(); }

private:
	double FullAtS = -1.0e9;
	bool bFullAimed = false;
	int32 FullWeight = 0, Echoes = 0, Fulls = 0;
};

/** Dégradé d'une énergie : cœur (le plus chaud), corps, bord. */
struct BESTSLAYER_API FBSVfxRamp
{
	FLinearColor Core = FLinearColor(1.f, 1.f, 1.f);
	FLinearColor Body = FLinearColor(1.f, 1.f, 1.f);
	FLinearColor Deep = FLinearColor(0.5f, 0.5f, 0.5f);
	FLinearColor Dust = FLinearColor(0.2f, 0.2f, 0.2f);
};

/** Triangles d'une couche (sommets non partagés). Couleur linéaire, opacité dans A. */
struct BESTSLAYER_API FBSVfxMesh
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FLinearColor> Colors;
	/**
	 * U = position en travers (−1 à 1), V = position le long (0 à 1) + 10 × graine quand le matériau doit déchirer la
	 * forme par un bruit ; V < 0 : forme nette (étincelle). Dust : U, V de 0 à 1 dans la bouffée.
	 */
	TArray<FVector2D> UVs;
	/**
	 * Pierre brisée dessinée avec cette couche (Vfx/BSBrokenGround.h), posée par ABSVfxWorld sur Glow : opaque, éclairée ;
	 * A = part incandescente ; UV en mètres, propres à chaque dalle.
	 */
	FBSVfxMesh* Stone = nullptr;
	/** Matière opaque et éclairée dessinée avec cette couche (Vfx/BSBuildForms.h), posée par ABSVfxWorld sur Glow ; nul : absente. */
	FBSVfxMesh* Metal = nullptr;

	void Reset();
	void Tri(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc,
		const FVector2D& Ua, const FVector2D& Ub, const FVector2D& Uc);
	/** Quadrilatère A B C D dans l'ordre du tour. */
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Ca, const FLinearColor& Cb,
		const FLinearColor& Cc, const FLinearColor& Cd, const FVector2D& Ua, const FVector2D& Ub, const FVector2D& Uc, const FVector2D& Ud);
	/** Complète à Capacity sommets par des triangles nuls (taille de section fixe). */
	void Pad(int32 Capacity);
	/** Palier de sommets pour Count : multiple de 3, doublé depuis Floor. Une section n'est recréée qu'au changement de palier. */
	static int32 Tier(int32 Count, int32 Floor);
};

/** Taille d'une section dessinée : elle monte aussitôt, et ne redescend qu'après QuietS secondes d'un besoin plus petit. */
struct BESTSLAYER_API FBSVfxTier
{
	static constexpr float QuietS = 4.f;
	int32 Size = 0;
	/** Vrai si la section doit être recréée à la nouvelle taille. */
	bool Fit(int32 Count, int32 Floor, float Dt);

private:
	/** Plus grand palier demandé depuis le début du calme. */
	int32 Peak = 0;
	float Quiet = 0.f;
};

/**
 * Sous-arbre d'un JSON du jeu, gardé petit pour être lu à chaque effet. Une clé absente rend le repli et reste notée
 * dans Missing : les tests exigent une liste vide après avoir joué tous les effets.
 */
struct BESTSLAYER_API FBSVfxSheet
{
	FBSFlatJson Json;
	FString Name;
	mutable TArray<FString> Missing;

	/** Garde les clés de Source qui commencent par « Prefix. », sans ce préfixe. */
	void Take(const FBSFlatJson& Source, const FString& Prefix, const FString& InName);
	float N(const FString& Key, float Fallback = 0.f) const;
	int32 I(const FString& Key, int32 Fallback = 0) const;
	FString S(const FString& Key, const FString& Fallback = FString()) const;
	FLinearColor Color(const FString& Key, const FLinearColor& Fallback = FLinearColor(1.f, 1.f, 1.f)) const;

private:
	void Note(const FString& Key) const;
};
