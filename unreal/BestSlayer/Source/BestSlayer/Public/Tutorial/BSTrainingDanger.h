#pragma once

// Ce qui menace le héros à l'Entraînement, SANS moteur : coup reçu et son côté, dangers hors de l'image, entrée d'un boss.
// Même rôle que PaintEdges, PaintHurt, PaintThreats et PaintBossShow du HUD de partie, qui ne dessine rien sans directeur.

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuDraw.h"

/** Danger hors de l'image. Way : direction depuis le centre de l'écran (x à droite, y en bas), longueur 1. */
struct FBSTrainingThreat
{
	enum class EKind : uint8 { Boss, Windup, Shot, Foe };
	EKind Kind = EKind::Foe;
	FBSMenuPoint Way;
	float DistM = 0.f;
	/** Coup préparé qui sera un tir : vert acide avant même que l'orbe parte. */
	bool bRanged = false;
};

/** Durées et tailles de la mise en scène des boss (feedback.json > boss_show). */
struct FBSTrainingShowTuning
{
	float CardS = 3.f;
	float BandPx = 64.f;
	float BandS = 0.35f;
	float NamePx = 64.f;
	float EpithetPx = 20.f;
	float IntroFlash = 0.5f;
	float PhaseFlash = 0.55f;
	float DeathFlash = 0.7f;
};

class BESTSLAYER_API FBSTrainingDanger
{
public:
	/** Teintes de danger, déjà adaptées au mode daltonien du joueur. */
	FBSMenuColor Melee = FBSMenuColor::Hex(0xE0331F);
	FBSMenuColor Shot = FBSMenuColor::Hex(0x9BFF3C);
	FBSTrainingShowTuning Show;
	/** Au plus quatre, les plus pressants d'abord. */
	TArray<FBSTrainingThreat> Threats;
	/** Vie basse : les bords rougissent (part de vie restante). */
	float Health = 1.f;
	/** Vrai pendant l'entrée du boss : bandes de cinéma. */
	bool bIntro = false;

	/** Coup reçu ; TurnDeg : côté d'où il vient, relatif au regard (0 devant, 90 à droite). */
	void NoteHurt(float TurnDeg);
	/** Coup sans origine connue : tout le cadre rougit. */
	void NoteHurtAround() { NoteHurt(0.f); bAround = true; }
	/** Le boss se découvre : son nom, son épithète et un éclat à sa couleur. */
	void NoteReveal(const FString& Name, const FString& Epithet, const FBSMenuColor& Accent);
	void NotePhase() { Flash(Show.PhaseFlash); }
	void NoteDeath();
	/** Terrain vidé : plus rien n'est annoncé. */
	void Clear();

	void Tick(float Dt);
	/** Présence de la barre du boss : elle attend que son nom ait fini de se présenter. */
	float BarAlpha() const;
	/** Bandes de cinéma (0..1) : le HUD s'efface pendant l'entrée. */
	float BandsIn() const { return Bands; }
	/** Sous le HUD : bords rouges, bandes et éclat. Room : largeur que le panneau laisse libre. */
	void PaintUnder(IBSMenuCanvas& C, const FBSMenuEnv& Env) const;
	/** Sur le HUD : côté du coup, dangers hors de l'image, carte du boss. */
	void PaintOver(IBSMenuCanvas& C, const FBSMenuEnv& Env, float Room, float Zoom = 1.f) const;

private:
	float Clock = 0.f;
	float HurtAge = 99.f;
	float HurtTurn = 0.f;
	bool bAround = false;
	float Bands = 0.f;
	float FlashAge = 99.f;
	float FlashA = 0.f;
	float CardAge = 99.f;
	FString CardName;
	FString CardSub;
	FBSMenuColor CardTint;
	void Flash(float Alpha) { FlashAge = 0.f; FlashA = Alpha; }
};
