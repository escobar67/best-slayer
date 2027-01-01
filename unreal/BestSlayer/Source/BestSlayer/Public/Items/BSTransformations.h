#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"

class FBSFlatJson;

/**
 * Transformations de build (GDD Objets & raretés R14, R15, F5), portées de `src/gameplay/items/transformations.gd`.
 *  - Famille : trois exemplaires d'objets d'une même famille (3 × Puissance → Bourreau).
 *  - Éveil : trois augments de kit DIFFÉRENTS du héros → transformation propre au héros.
 * Une transformation n'est gagnée qu'une fois par partie.
 */
struct BESTSLAYER_API FBSTransformationDef
{
	FString Id;
	FString Name;
	/** Ligne d'explication de la bannière. */
	FString Sub;
	/** Ce qui change à l'écran, en une phrase courte : la carte la montre avant le choix. */
	FString Look;
	FString Color;
	TArray<FBSItemStat> Stats;
	/** Effet spécial gagné ; vide sans effet. */
	FString Special;
	/** Taille du corps (Colosse : 1,06). */
	float Scale = 1.f;
	/** Famille, ou identifiant du héros pour un Éveil. */
	FString Owner;
	bool bAwakening = false;

	/** Source des modificateurs posés sur le héros : « transfo:<id> ». */
	FString Source() const { return FString(TEXT("transfo:")) + Id; }
};

/** Ligne de progression d'une carte d'offre (« Puissance 2/3 → Bourreau »). */
struct BESTSLAYER_API FBSTransformationProgress
{
	/** Vide : l'objet ne mène à aucune transformation. */
	FString Text;
	/** Nom français de ce que la carte apporte : la fiche le montre seul. */
	FString Gain;
	/** Ce qui changera à l'écran ; vide si la transformation est déjà gagnée. */
	FString Look;
	FString Color;
	/** Prendre cette carte déclenche la transformation. */
	bool bCompletes = false;
};

class BESTSLAYER_API FBSTransformations
{
public:
	bool Load(const FBSFlatJson& LootItems, TArray<FString>& OutErrors);

	int32 Threshold = 1;
	int32 AwakeningThreshold = 1;
	/** Triées par famille, comme l'ordre des gains de Godot. */
	TArray<FBSTransformationDef> Families;
	TArray<FBSTransformationDef> Awakenings;
	TArray<FBSTextPair> FamilyLabels;

	/** Exemplaires possédés de la famille ; augments de kit et objets sans famille ne comptent pas. */
	static int32 FamilyCount(const TArray<FBSItemDef>& Picked, const FString& Family);
	/** Augments de kit différents du héros. */
	static int32 KitCount(const TArray<FBSItemDef>& Picked, const FString& HeroId);

	const FBSTransformationDef* FamilyDef(const FString& Family) const;
	const FBSTransformationDef* AwakeningDef(const FString& HeroId) const;
	const FBSTransformationDef* Find(const FString& Id) const;

	/** Transformations atteintes et pas encore gagnées : familles triées, puis Éveil. */
	TArray<FBSTransformationDef> NewlyReached(const TArray<FBSItemDef>& Picked, const FString& HeroId,
		const TArray<FString>& Gained) const;
	/** Ce que prendre Item apporterait. */
	FBSTransformationProgress CardProgress(const TArray<FBSItemDef>& Picked, const FString& HeroId, const FBSItemDef& Item) const;
};
