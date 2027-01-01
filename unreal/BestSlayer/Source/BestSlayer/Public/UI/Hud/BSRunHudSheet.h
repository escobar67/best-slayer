#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Hud/BSRunHudStats.h"

/**
 * Fiche du héros (hud.gd > stat_sheet), tenue ouverte pendant la partie : le héros sur son étendard, sa bourse, ses
 * cartes, six grands chiffres et leur première source, puis seulement ce que la partie a changé.
 * SANS moteur.
 */

struct FBSRunHudMutator
{
	FString Name;
	FString Effect;
	FBSMenuColor Color = FBSMenuColor::Hex(0xBE8CFF);
	/** Image peinte, relative à assets/ui ; vide : le texte seul. */
	FString Emblem = FString();
	/** Achat de la forge (« Mutation », « Braise », « Dette ») : sa part de la pause, avec image, effet seul et prix. */
	FString Kind = FString();
	FString Art = FString();
	FString Bare = FString();
	FString Toll = FString();
};

struct FBSRunHudSheetView
{
	FString HeroName;
	FString Role;
	FString Art;
	/** Le héros détouré, posé sur son étendard. */
	FString Cut;
	FBSMenuRect FaceUv{0.f, 0.f, 1.f, 1.f};
	FBSMenuColor Ground;
	FBSMenuColor Color;
	int32 Level = 1;
	int32 Xp = 0;
	int32 XpNeeded = 0;
	float Health = 0.f;
	float MaxHealth = 0.f;
	TArray<FBSRunHudResource> Resources;
	TArray<FBSRunHudMutator> Mutators;
	/** Transformations gagnées (« Bourreau ») et leur effet. */
	TArray<FBSRunHudMutator> Forms;
	/** Graine de la partie, à partager ; vide : cachée. */
	FString Seed;
	/** Relances de cartes restantes ; −1 : cachées. */
	int32 Rerolls = -1;
	/** Augments et objets, triés du plus rare au plus courant. */
	TArray<FBSRunHudItem> Items;
	TArray<FBSRunHudStatRow> Stats;
	/** Touche tenue pour garder la fiche ouverte. */
	FString Key;
};

namespace BSRunHudSheet
{
	/** Largeur de dessin : en dessous, toute la fiche rapetisse au lieu de se chevaucher. */
	inline constexpr float DesignWidth = 1840.f;
	/** Sur un écran étroit (4:3), les colonnes se resserrent jusque-là avant que tout ne rapetisse. */
	inline constexpr float NarrowWidth = 1440.f;
	/** Shown : ouverture 0 à 1. */
	BESTSLAYER_API void Paint(IBSMenuCanvas& C, const FBSRunHudSheetView& V, float Shown, bool bReduceMotion);
}
