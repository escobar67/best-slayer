#pragma once

#include "CoreMinimal.h"

/**
 * Tenues d'un ennemi (V7) ou d'un boss, logique pure : ce que ses règles disent de lui (sursaut, garde rompue, plaques perdues, deuxième
 * attaque) → part de chaque tenue réglée dans `animation.json > body_motion > profiles > <id> > postures`. Tout vient d'états
 * déjà envoyés aux invités : le corps se lit pareil sur chaque écran.
 */
enum class EBSBodyPosture : uint8
{
	/** Sursaut : le geste se ferme. Boss : le coup d'exécution le renverse. */
	Flinch,
	/** Jauge rompue : garde ouverte, tête basse. Boss : étourdi. */
	Broken,
	/** Plaques perdues : la tenue s'affaisse, une part par plaque. */
	Worn,
	/** Deuxième attaque : préparation, puis coup. */
	LateWindup,
	LateStrike,
	Count,
};

struct BESTSLAYER_API FBSFoeMood
{
	bool bFlinch = false;
	bool bBroken = false;
	/** Marche de lui-même : ni sursaut, ni étourdi. */
	bool bWalks = true;
	/** Regarde sa cible ; faux : la tête retombe avec la tenue. */
	bool bLooks = true;
	/** Sens du coup d'un sursaut (monde) ; nul : pris de face. */
	FVector Push = FVector::ZeroVector;
	int32 LostPlates = 0;
	/** Deuxième attaque en cours, et son moment. */
	bool bLate = false;
	bool bWindup = false;
	bool bActive = false;
	/** Avancée vraie de la préparation, 0..1. */
	float Telegraph = 0.f;

	/** Nom de la tenue dans les réglages. */
	static const TCHAR* Key(EBSBodyPosture Posture);
	/** Boss étourdi, et le coup de son exécution reçu dans le sens BlowWay (monde). */
	static FBSFoeMood OfBoss(bool bStunned, bool bStruck, const FVector& BlowWay);
	/** Parts voulues, dans l'ordre de EBSBodyPosture ; le corps y va à la vitesse de chaque tenue. */
	void Shares(float Out[static_cast<int32>(EBSBodyPosture::Count)]) const;
};
