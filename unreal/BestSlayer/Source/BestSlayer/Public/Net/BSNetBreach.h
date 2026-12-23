#pragma once

#include "CoreMinimal.h"

struct FBSNetConfig;

/** Brèches du Débordement : ouvertes, ou annoncées. */
struct BESTSLAYER_API FBSNetBreachState
{
	bool bOpen = false;
	bool bWarn = false;
	bool operator==(const FBSNetBreachState& O) const { return bOpen == O.bOpen && bWarn == O.bWarn; }
	bool operator!=(const FBSNetBreachState& O) const { return !(*this == O); }
};

/** Changement annoncé, à appliquer au tick Due de l'hôte. */
struct BESTSLAYER_API FBSNetBreachChange
{
	FBSNetBreachState State;
	int64 Due = 0;
};

/**
 * Hôte : annonce chaque changement des Brèches pvp_breach_notice_ticks à l'avance, avec son tick d'effet (portage de
 * host_replicator.gd > _watch_breach). Le héros prédit d'un invité vit en avance sur l'hôte : sans date, un portail
 * s'ouvrirait chez lui après être passé au travers chez l'hôte. Tick d'effet : premier tick dont le pas des héros voit la
 * nouvelle collision, le directeur passant après eux.
 */
class BESTSLAYER_API FBSNetBreachNotice
{
public:
	/** Un changement arrivé plus de EarlyTicks avant son tick annoncé est renvoyé, daté d'aujourd'hui. */
	static constexpr int32 EarlyTicks = 2;
	/** Ticks relus au plus par passage. */
	static constexpr int32 ScanTicks = 6;

	explicit FBSNetBreachNotice(const FBSNetConfig& Config);
	/** À chaque envoi. Ahead(n) : état des Brèches dans n ticks d'après l'horaire. Renvoie les annonces à pousser. */
	TArray<FBSNetBreachChange> Watch(int64 Tick, TFunctionRef<FBSNetBreachState(int32)> Ahead);
	/** Changement réel au tick ; vrai et Out rempli s'il n'avait pas été annoncé. */
	bool Unannounced(int64 Tick, const FBSNetBreachState& State, FBSNetBreachChange& Out);

private:
	int32 Notice;
	int64 Seen = -1;
	int64 Due = 0;
	FBSNetBreachState Sent;
};

/** Invité : garde les changements annoncés et les applique au tick de sa prédiction (portage de debordement_mirror.gd). */
class BESTSLAYER_API FBSNetBreachPlan
{
public:
	/** Remplace les annonces de même date ou plus tardives. */
	void Add(const FBSNetBreachChange& Change);
	/** Vrai si l'état change au tick de l'hôte simulé par le héros local (FBSNetGuestSession::PredictedHostTick). */
	bool Advance(double HostTick, FBSNetBreachState& Out);
	bool IsEmpty() const { return Plan.Num() == 0; }
	void Reset() { Plan.Reset(); }

private:
	TArray<FBSNetBreachChange> Plan;
};
