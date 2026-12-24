#pragma once

#include "CoreMinimal.h"

/**
 * Logique pure de l'Astrarique (GDD design/gdd/boss-scriptes.md ; reprise de astrarique.gd, boss_guard.gd,
 * boss_guard_shell.gd et de la géométrie de boss_zones.gd). Sans moteur : testée au cloud et sur le PC.
 * Longueurs dans l'unité de l'appelant (cm dans l'acteur, m dans les tests), temps en s, angles en radians.
 */
namespace BSAstrariqueMath
{
	/** Part des dégâts encaissée fermée quand bosses.json ne la donne pas (jamais 0 : elle n'est jamais intouchable). */
	constexpr float DefaultClosedMult = 0.1f;

	/** Multiplicateur de la garde : ClosedMult borné à 0..1 si elle est fermée, 1 sinon. */
	BESTSLAYER_API float GuardMult(bool bClosed, float ClosedMult);
	/** Fondu linéaire vers Target en FadeS secondes ; FadeS ≤ 0 : saut direct. */
	BESTSLAYER_API float Approach(float Current, float Target, float Dt, float FadeS);
	/** Direction au sol d'un angle : (cos, sin, 0). */
	BESTSLAYER_API FVector DirFromAngle(float AngleRad);
	/** Point dans le couloir qui part d'Origin vers Dir (hauteur ignorée, bords compris). */
	BESTSLAYER_API bool InCorridor(const FVector& P, const FVector& Origin, const FVector& Dir, float Length, float HalfWidth);
	/** Point dans le secteur [Start, Start + Width] du disque de rayon Radius (hauteur ignorée). */
	BESTSLAYER_API bool InSector(const FVector& P, const FVector& Center, float Start, float Width, float Radius);
	/** Cadran : le quartier Index détone-t-il à l'étape Stage ? (0 : un sur deux, en premier ; 1 : les autres). */
	BESTSLAYER_API bool InDialStage(int32 Index, int32 Stage);
	/** Cadran : vrai si P est dans un quartier de l'étape Stage. */
	BESTSLAYER_API bool DialHits(const FVector& P, const FVector& Center, float Start, int32 Sectors, float Radius, int32 Stage);
	/** Axes (bissectrices) des quartiers qui frappent au temps Stage. */
	BESTSLAYER_API TArray<FVector> DialDirs(float Start, int32 Sectors, int32 Stage);
	/** Bord cassé (visuel) : part du rayon montrée à la plaque Plate, entre 1 − MaxInset et 1, stable d'une image à l'autre. */
	BESTSLAYER_API float BrokenEdge(int32 Plate, float MaxInset);
	/** Hachage visuel 0..1 d'un entier (hors du hasard de jeu). */
	BESTSLAYER_API float VisualHash(int32 Value);
	/** Alignement : centre de la marque Index parmi Count, réparties le long de Dir autour de Through. */
	BESTSLAYER_API FVector AlignMark(const FVector& Through, const FVector& Dir, int32 Index, int32 Count, float Gap);
	/** Alignement : nombre de marques allumées à l'avancement T (0..1) de la préparation (la première dès T = 0). */
	BESTSLAYER_API int32 AlignMarksLit(float T, int32 Count);
	/** Alignement : remplissage de la droite (0..1), négatif tant qu'elle n'est pas dessinée. */
	BESTSLAYER_API float AlignLineProgress(float T);
	/** Secousse ressentie à Dist du choc (boss_impact_fx.gd > felt_trauma) : pleine au centre, plancher MinShare. */
	BESTSLAYER_API float FeltTrauma(float Trauma, float RadiusM, float DistM, float MinShare);
}

/** Un anneau d'orbes-lunes (bosses.json > astrarique > attacks > orbits > rings, ring_phase2). */
struct BESTSLAYER_API FBSAstrariqueRing
{
	float Radius = 0.f;
	int32 Count = 0;
	/** Places vides : les Gaps premiers indices, les trous où se glisser. */
	int32 Gaps = 0;
	float SpeedDeg = 0.f;
};

/** Orbites : anneaux qui tournent autour d'un centre figé au début de la préparation. */
struct BESTSLAYER_API FBSAstrariqueOrbits
{
	struct FOrb
	{
		int32 Ring = 0;
		int32 Index = 0;
	};

	/**
	 * Repère : Godot (x, z) → Unreal (X = −z, Y = x). Une place d'angle a dans Godot a l'angle a + 90° ici et tourne
	 * dans le même sens : les trous s'ouvrent aux mêmes endroits de l'arène.
	 */
	static constexpr float StartAngle = 1.57079632679f;

	FVector Center = FVector::ZeroVector;
	TArray<FBSAstrariqueRing> Rings;
	TArray<FOrb> Orbs;

	void Begin(const FVector& InCenter, const TArray<FBSAstrariqueRing>& InRings);
	void Clear();
	/** Position au sol de l'orbe OrbIndex, Time secondes après le départ (0 : place de départ). */
	FVector Position(int32 OrbIndex, float Time) const;
	/** Direction de marche de l'orbe (tangente à l'anneau). */
	FVector Tangent(int32 OrbIndex, float Time) const;
	/** Premier orbe dont le centre est à Reach au plus de P (au sol), −1 sinon. */
	int32 Touching(const FVector& P, float Time, float Reach) const;
};

/** Pendule : des lignes successives passant par un héros, chacune annoncée puis balayée par le poids. */
struct BESTSLAYER_API FBSAstrariquePendulum
{
	struct FLine
	{
		int32 Id = 0;
		FVector From = FVector::ZeroVector;
		FVector Dir = FVector::ZeroVector;
		/** Annonce et frappe, sur l'horloge du Pendule (négative pendant la préparation, 0 au départ). */
		float MadeAt = 0.f;
		float StrikeAt = 0.f;
		bool bStruck = false;
	};

	int32 Total = 3;
	float Gap = 0.5f;
	float Telegraph = 0.7f;
	float Length = 24.f;
	float HalfWidth = 1.25f;
	/** Toutes les lignes annoncées, dans l'ordre ; les frappées restent (chemin du poids). */
	TArray<FLine> Lines;

	void Clear() { Lines.Reset(); }
	/** Première ligne : annoncée au début de la préparation, frappe au départ. */
	const FLine& AddFirst(const FVector& Through, float AngleRad, float WindupS);
	/** Faut-il annoncer la ligne suivante à l'instant Clock ? */
	bool WantsLine(float Clock) const;
	/** Ligne suivante, annoncée maintenant ; elle frappe après le télégraphe. */
	const FLine& AddNext(const FVector& Through, float AngleRad, float Clock);
	/** Lignes qui frappent à l'instant Clock (chacune une seule fois). */
	TArray<FLine> TakeDue(float Clock);
	/** Remplissage du télégraphe d'une ligne (0..1). */
	static float Progress(const FLine& Line, float Clock);
	bool HasPending() const;
	/** Terminé : plus rien d'annoncé, et toutes les lignes faites ou plus personne à viser. */
	bool IsFinished(bool bHasTarget) const;
	/**
	 * Poids (visuel) : place sur la ligne en cours, au milieu à l'instant exact du coup ; entre deux balayages il glisse
	 * vers le départ du suivant, très haut : il ne frappe pas, il ne doit pas en avoir l'air. OutHeight : 0 au plus bas
	 * (milieu de ligne), 1 aux bouts, GlideHeight au retour. Faux sans ligne.
	 */
	bool WeightAt(float Clock, float SwingS, FVector& OutAt, float& OutHeight) const;
	static constexpr float GlideHeight = 5.f;
	/** Point d'accroche du fil, à la verticale du milieu de la ligne ; il passe d'une ligne à l'autre pendant le retour. */
	FVector AnchorAt(float Clock, float SwingS) const;
	/** Fin du dernier balayage. */
	float LastSwingEnd(float SwingS) const;

private:
	const FLine& Add(const FVector& Through, float AngleRad, float MadeAt, float StrikeAt);
	int32 NextId = 1;
};

/** Débris d'un choc (visuel) : pierres et braises lancées du sol, qui retombent, rebondissent une fois et se résorbent. */
struct BESTSLAYER_API FBSAstrariqueDebris
{
	struct FPiece
	{
		FVector At = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		float Size = 0.f;
		/** Vitesse de rotation (rad/s) et angle cumulé : un rebond ralentit la rotation sans la faire sauter. */
		float Spin = 0.f;
		float Turn = 0.f;
		float Age = 0.f;
		/** ≤ Age : éteint, place libre. */
		float Life = 0.f;
	};

	float Gravity = 1600.f;
	TArray<FPiece> Pieces;

	/** Places fixes : un nouveau choc réutilise les plus anciennes. */
	void Reserve(int32 Count);
	/** Lance un éclat depuis At ; Seed choisit sa direction, sa taille et sa durée (hachage, aucun hasard de jeu). */
	void Throw(const FVector& At, float SpeedCm, float SizeCm, int32 Seed);
	void Tick(float Dt, float GroundZ);
	bool AnyAlive() const;
	/** Taille montrée (0 : éteint). */
	static float ShownSize(const FPiece& Piece);

private:
	int32 NextSlot = 0;
};

/** Coque de garde (boss_guard_shell.gd) : présente fermée, éclat d'ouverture, s'illumine à chaque coup encaissé fermé. */
struct BESTSLAYER_API FBSAstrariqueShell
{
	float FadeS = 0.25f;
	float HitFlashS = 0.3f;
	float OpenBurst = 1.6f;

	float Alpha = 0.f;
	float Flash = 0.f;

	/** bStaged : entrée en scène (pas de coque sur une place encore vide). bHit : PV perdus depuis l'image précédente. */
	void Tick(bool bClosed, bool bStaged, bool bDead, bool bHit, float Dt);
	/** Opacité montrée : la coque, ou l'éclat s'il est plus fort. */
	float ShownAlpha() const;
	bool IsVisible() const { return Alpha > 0.001f || Flash > 0.001f; }

private:
	bool bWasClosed = true;
};
