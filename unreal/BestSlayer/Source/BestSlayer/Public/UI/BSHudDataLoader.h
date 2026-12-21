#pragma once

#include "CoreMinimal.h"
#include "UI/BSHudModels.h"
#include "UI/BSOfferModels.h"

class FJsonObject;

/**
 * Remplit FBSHudTuning depuis les JSON du jeu Godot : `hud.json` (vie, bannière, fondu sous les cartes, forged_hud)
 * et `progression.json` (verrou anti-clic, relances, stick). Lit aussi les cartes de `loot_items.json` (nom, rareté,
 * effets, mots des stats pour les étiquettes). Une clé obligatoire absente est signalée par son fichier et son nom.
 */
class BESTSLAYER_API FBSHudDataLoader
{
public:
	static bool Load(const FString& DataDir, FBSHudTuning& Out, TArray<FString>& OutErrors);
	static bool Parse(const TSharedPtr<FJsonObject>& Hud, const TSharedPtr<FJsonObject>& Progression,
		FBSHudTuning& Out, TArray<FString>& OutErrors);

	/** Mise en scène du boss vue par le HUD : `feedback.json > boss_show > phase_card_seconds`, `boss_arrival > reveal_share`. */
	static bool ParseFeedback(const TSharedPtr<FJsonObject>& Feedback, FBSHudTuning& Out, TArray<FString>& OutErrors);

	/** Palette daltonienne des codes danger (`feedback.json > colorblind`). */
	static bool LoadPalette(const FString& DataDir, FBSDangerPalette& Out, TArray<FString>& OutErrors);

	/** Toutes les cartes d'objet de `loot_items.json > items` (dans l'ordre du fichier). */
	static bool LoadCards(const FString& DataDir, TArray<FBSOfferCard>& Out, TArray<FString>& OutErrors);
	static bool ParseCards(const TSharedPtr<FJsonObject>& LootItems, TArray<FBSOfferCard>& Out, TArray<FString>& OutErrors);

	/** Mots d'une clé de stat ou d'effet : « crit_chance » → [crit, chance] (minuscules). */
	static void AppendTokens(const FString& Key, TArray<FString>& Out);
};
