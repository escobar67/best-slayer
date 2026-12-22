#pragma once

#include "CoreMinimal.h"

#include <list>

/**
 * Hasard à graine du jeu (ADR-0007, GDD Hasard à graine), porté de `src/core/game_rng.gd` et `src/core/rng.gd`.
 * Mêmes tirages que Godot, au bit près : même graine maître = mêmes offres, mêmes drops, mêmes mutateurs dans les deux
 * versions du jeu (vérifié contre des sorties du vrai Godot 4.7.2, BSProgressionGolden.h).
 *
 * Exemple :
 *   FBSRngStreams Rng;
 *   Rng.BeginMatch(Seed);
 *   if (FBSGameRng* R = Rng.Stream(TEXT("loot:1"))) { const int32 Roll = R->IntRange(1, 6); }
 */

/** Élément d'un tirage pondéré. */
struct BESTSLAYER_API FBSWeighted
{
	FString Id;
	int32 Weight = 0;
	/** Libre pour l'appelant (indice dans sa propre liste). */
	int32 Payload = -1;
};

/** Un flux de hasard : PCG32 de Godot (RandomNumberGenerator), tirages de 32 bits seulement. */
class BESTSLAYER_API FBSGameRng
{
public:
	explicit FBSGameRng(uint64 Seed = 0) { SetSeed(Seed); }

	void SetSeed(uint64 Seed);
	uint64 GetState() const { return State; }
	void SetState(uint64 InState) { State = InState; }

	/** Tirage brut de 32 bits (`randi`). */
	uint32 Next();
	/** Entier dans [Lo, Hi] compris, sans biais. Lo == Hi : aucun tirage ; Hi < Lo : Lo. */
	int32 IntRange(int32 Lo, int32 Hi);
	/** Réel dans [0, 1). */
	double Float01();
	/** Réel dans [Lo, Hi). */
	double RangeF(double Lo, double Hi);
	/** Vrai avec la probabilité P (consomme toujours un tirage). */
	bool Chance(double P);

	/** Indice au hasard dans une liste de Num éléments ; −1 sans tirage si elle est vide. */
	int32 PickIndex(int32 Num);
	/**
	 * Tirage pondéré : trie par identifiant (l'ordre fourni ne change rien), renvoie l'indice dans Items.
	 * −1 sans tirage si le poids total est nul.
	 */
	int32 PickWeighted(const TArray<FBSWeighted>& Items);
	/** Tirage pondéré par des poids réels, dans l'ordre fourni ; −1 sans tirage si le poids total est nul. */
	int32 PickWeightedValues(const TArray<double>& Weights);

	/** Mélange de Fisher–Yates sur place. */
	template <typename T>
	void Shuffle(TArray<T>& Items)
	{
		for (int32 i = Items.Num() - 1; i > 0; --i)
		{
			const int32 j = IntRange(0, i);
			const T Tmp = Items[i];
			Items[i] = Items[j];
			Items[j] = Tmp;
		}
	}

private:
	uint64 State = 0;
	uint64 Inc = 0;
};

/** Noms et numéro des Uniques d'un flux « uniques:<emplacement> » : remis à zéro à chaque partie. */
struct BESTSLAYER_API FBSUniqueState
{
	int32 Count = 0;
	TArray<FString> UsedNames;
};

/** État de tous les flux (suspension, rejeu). */
struct BESTSLAYER_API FBSRngSnapshot
{
	struct FStreamState { FString Key; uint64 State = 0; };
	struct FUniqueEntry { FString Key; FBSUniqueState State; };
	uint64 Master = 0;
	TArray<FStreamState> Streams;
	TArray<FUniqueEntry> Uniques;
};

/**
 * Flux nommés d'une partie : une graine maître, une graine dérivée par flux (SHA-256). Un système ne décale jamais les
 * tirages d'un autre. Flux simples : arena, waves, spawns, enemy_ai, boss, mutators, events, combat, rift. Flux par
 * joueur (« nom:1 » à « nom:10 ») : loot, loot_reroll, uniques, drops, merchant, craft.
 * Une instance par partie, tenue par l'autorité. Les pointeurs rendus restent valables jusqu'à BeginMatch, EndMatch ou
 * Restore.
 */
class BESTSLAYER_API FBSRngStreams
{
public:
	static constexpr int32 MaxSlot = 10;

	void BeginMatch(uint64 InMaster);
	void EndMatch();
	bool IsSeeded() const { return bSeeded; }
	uint64 MasterSeed() const { return Master; }

	/** Un client ne tire jamais de hasard de gameplay (ADR-0006) : Stream renvoie alors nullptr. */
	void SetAuthority(bool bInAuthority) { bAuthority = bInAuthority; }
	bool IsAuthority() const { return bAuthority; }

	/** Le flux Key ; nullptr si aucune partie, sans autorité, nom inconnu ou emplacement invalide. */
	FBSGameRng* Stream(const FString& Key);
	/** Flux par joueur : Stream(TEXT("loot"), 2) = « loot:2 ». */
	FBSGameRng* Stream(const FString& Name, int32 Slot) { return Stream(SlotKey(Name, Slot)); }
	/** Compteur et noms des Uniques du flux Key (créé au premier appel). */
	FBSUniqueState& UniqueState(const FString& Key);

	FBSRngSnapshot Snapshot() const;
	void Restore(const FBSRngSnapshot& Data);

	static FString SlotKey(const FString& Name, int32 Slot) { return Name + TEXT(":") + FString::FromInt(Slot); }
	/** F1 : graine d'un flux = 8 premiers octets de SHA-256(« BSRNG1 » + maître + nom + emplacement). */
	static uint64 DeriveSeed(uint64 InMaster, const FString& Name, int32 Slot = 0);
	/** Découpe et valide « nom » ou « nom:emplacement ». */
	static bool ParseKey(const FString& Key, FString& OutName, int32& OutSlot);

private:
	struct FStream { FString Key; FBSGameRng Rng; };
	struct FUnique { FString Key; FBSUniqueState State; };
	// std::list : l'adresse d'un flux ne bouge pas quand un autre est créé
	std::list<FStream> Streams;
	std::list<FUnique> Uniques;
	uint64 Master = 0;
	bool bSeeded = false;
	bool bAuthority = true;
};
