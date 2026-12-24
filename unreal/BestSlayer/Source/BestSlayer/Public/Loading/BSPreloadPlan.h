#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Ce que l'on sait de la partie au moment de charger. */
struct FBSPreloadRun
{
	/** Héros en jeu ; vide : pas encore choisi (accueil, coop, Débordement), ils se chargent tous. */
	TArray<FString> Heroes;
	/** Arène (arena_maps.json) ; vide : pas encore choisie, aucune n'est chargée d'avance. */
	FString Arena;
};

/** Un héros et les dossiers de ses modèles, relatifs à /Game/BestSlayer (presentation.json). */
struct FBSPreloadHero
{
	FString Id;
	TArray<FString> Folders;
};

/** Data/prechargement.json : quoi charger avant une partie. Logique pure. */
struct BESTSLAYER_API FBSPreloadRules
{
	struct FArena { FString Id; TArray<FString> Paths; };

	TArray<FString> Always;
	TArray<FArena> Arenas;
	TArray<FString> NotInRun;
	float MaxWaitS = 60.f;
	int32 InFlight = 48;
	int32 InFlightHome = 6;

	/** Racine des assets du jeu, avec sa barre finale. */
	static const TCHAR* Root() { return TEXT("/Game/BestSlayer/"); }

	bool Load(const FBSFlatJson& Json, const TArray<FString>& ArenaIds, TArray<FString>& OutErrors);
	/** Débuts de chemin à charger, le héros d'abord : c'est lui que le joueur regarde. */
	TArray<FString> Prefixes(const FBSPreloadRun& Run, const TArray<FBSPreloadHero>& Heroes) const;
	/** Parmi tous les assets importés (`/Game/BestSlayer/…`), ceux de cette partie, sans doublon, dans l'ordre des débuts. */
	TArray<FString> Choose(const TArray<FString>& Everything, const FBSPreloadRun& Run, const TArray<FBSPreloadHero>& Heroes) const;
	/** Cet asset ne sert qu'au hub ou à l'ouverture d'une carte. */
	bool IsOutsideRun(const FString& Package) const;
};

/** Avancement du chargement, et décision de lever le voile. Logique pure. */
struct BESTSLAYER_API FBSPreloadGate
{
	int32 Total = 0;
	int32 Done = 0;
	/** Temps passé sur la nouvelle carte (s). */
	float Waited = 0.f;

	bool IsComplete() const { return Done >= Total; }
	float Share() const { return Total > 0 ? FMath::Clamp(static_cast<float>(Done) / static_cast<float>(Total), 0.f, 1.f) : 1.f; }
	/** Vrai : la partie doit encore attendre. */
	bool Holds(float MaxWaitS) const { return !IsComplete() && Waited < MaxWaitS; }
};
