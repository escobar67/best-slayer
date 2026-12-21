#pragma once

#include "CoreMinimal.h"
#include "Combat/BSCombatConfig.h"

class FJsonObject;

/**
 * Remplit FBSCombatConfig depuis les JSON du jeu Godot (`assets/data/`) : la fiche du héros, `hero_controller.json`,
 * `feedback.json` et `stats.json`. Une clé obligatoire absente est signalée par son fichier et son nom.
 */
class BESTSLAYER_API FBSCombatDataLoader
{
public:
	/** Lit tout pour le héros HeroId (`fantassin`) dans DataDir. */
	static bool Load(const FString& DataDir, FName HeroId, FBSCombatConfig& Out, TArray<FString>& OutErrors);

	/** Lecture depuis des JSON déjà ouverts (tests). */
	static bool Parse(const TSharedPtr<FJsonObject>& Hero, const TSharedPtr<FJsonObject>& Controller,
		const TSharedPtr<FJsonObject>& Feedback, const TSharedPtr<FJsonObject>& Stats,
		FBSCombatConfig& Out, TArray<FString>& OutErrors);
};
