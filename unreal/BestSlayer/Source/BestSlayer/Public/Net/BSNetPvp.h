#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetTime.h"

struct FBSNetConfig;

/**
 * Rembobinage borné des coups directs entre héros (portage de pvp_rewind.gd) : l'hôte juge le coup d'un invité contre
 * la position que cet invité voyait. Le plafond protège la victime (net.json > pvp_rewind_max_ms).
 */
class BESTSLAYER_API FBSNetPvpRewind
{
public:
	explicit FBSNetPvpRewind(const FBSNetConfig& InConfig);

	/** Retard d'affichage du Débordement : jamais moins de deux périodes d'instantané. */
	static double InterpMs(const FBSNetConfig& Cfg, int32 Hz);
	static double RewindMs(double RttMs, const FBSNetConfig& Cfg, int32 Hz);
	/** Ticks de rembobinage, arrondis vers le bas. */
	static int32 TicksFor(double RttMs, const FBSNetConfig& Cfg, int32 Hz);

	/** Aller-retour mesuré d'un invité. */
	void SetRtt(int32 Slot, double RttMs, int32 Hz);
	/** Nouvelle partie : ni positions ni aller-retour. */
	void Reset();
	/** Oublie un emplacement (départ). */
	void Forget(int32 Slot);
	/** Fin du tick : positions des héros (Id = emplacement) et état des Brèches. */
	void Record(int64 Tick, const TArray<FBSNetPositionHistory::FEntry>& Heroes, bool bDuelsOpen);
	/** Position de Victim vue par Attacker ; Current sans rembobinage. */
	FVector PastPosition(int32 Victim, int32 Attacker, const FVector& Current) const;
	/** Les duels étaient-ils ouverts au tick que voyait Attacker ? */
	bool DuelOpenAt(int32 Attacker, bool bFallback) const;
	int32 TicksOf(int32 Slot) const { return Slot >= 0 && Slot < 9 ? Ticks[Slot] : 0; }

private:
	struct FDuel { int64 Tick = 0; bool bOpen = false; };
	const FBSNetConfig& Config;
	FBSNetPositionHistory History;
	TArray<FDuel> Duels;
	int64 Now = 0;
	int32 Ticks[9] = {};
};
