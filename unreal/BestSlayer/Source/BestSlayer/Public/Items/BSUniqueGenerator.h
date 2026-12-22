#pragma once

#include "CoreMinimal.h"
#include "Items/BSItemBudget.h"
#include "Items/BSItemStatMap.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSItemCatalog.h"

/**
 * Générateur d'objets Uniques (GDD Objets & raretés F4, R9), porté de `src/gameplay/items/unique_generator.gd` et de
 * `item_database.gd > generate_unique`. Un effet propre au héros, une stat principale en couche mult, une stat secondaire
 * et un nom tiré sans remise ; budget de 6 à 8 points. Mêmes tirages que Godot pour la même graine.
 *
 * Exemple (tirage d'une offre, flux « uniques:<emplacement> ») :
 *   FBSItemDef U = Generator.Next(*Rng.Stream(TEXT("uniques"), Slot), Slot, Rng.UniqueState(TEXT("uniques:1")), Hero, Blocked);
 */
class BESTSLAYER_API FBSUniqueGenerator
{
public:
	/** Lit `unique_generator` et `special_heroes` ; Budget, StatMap et Catalog sont copiés pour rester valables. */
	bool Load(const FBSFlatJson& LootItems, const FBSItemBudget& InBudget, const FBSItemStatMap& InStatMap,
		const FBSItemCatalog& InCatalog, TArray<FString>& OutErrors);

	/**
	 * Unique suivant d'un joueur : avance le compteur et la liste des noms de State. BlockedEffects : effets dont le
	 * joueur a déjà atteint le maximum. Les effets réservés à un autre héros sont toujours exclus.
	 */
	FBSItemDef Next(FBSGameRng& Rng, int32 Slot, FBSUniqueState& State, const FString& HeroId,
		const TArray<FString>& BlockedEffects) const;
	/** Même tirage avec un numéro imposé et une liste de noms tenue par l'appelant. */
	FBSItemDef Generate(FBSGameRng& Rng, int32 Slot, int32 Number, TArray<FString>& UsedNames, const FString& HeroId,
		const TArray<FString>& BlockedEffects) const;

	/** « Lame » + « le Forgeron » → « Lame du Forgeron » ; voyelle ou h muet → « d' ». */
	static FString ComposeName(const FString& Prefix, const FString& Owner);

	int32 BudgetMin = 0;
	int32 BudgetMax = 0;
	int32 EffectMaxPoints = 0;
	double PrimaryShare = 0.0;
	TArray<FString> Prefixes;
	TArray<FString> Owners;
	TArray<FString> MainPool;
	TArray<FString> SecondaryPool;
	TArray<FString> ExcludedEffects;
	/** Héros → effet de compétence de ses Uniques. */
	TArray<FBSTextPair> SkillEffects;

private:
	FString DrawName(FBSGameRng& Rng, TArray<FString>& UsedNames) const;

	FBSItemBudget Budget;
	FBSItemStatMap StatMap;
	FBSItemCatalog Catalog;
};
