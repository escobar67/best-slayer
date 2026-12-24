#pragma once

#include "CoreMinimal.h"
#include "Hub/BSForgeSession.h"
#include "PvP/BSPvpForgeRules.h"

/**
 * Forge d'UN combattant du Débordement, sans moteur : objets et bourse suivis, transformations et forge posées sur ses
 * stats, achats. Les transformations passent par ici pour les quatre combattants : la partie PvP n'a pas d'inventaire à elle.
 */
class BESTSLAYER_API FBSPvpForgeSeat
{
public:
	/** Ce que le combattant possède à cet instant (FBSPlayerProgress). */
	struct FHand
	{
		const TArray<FBSItemDef>& Picked;
		FBSHeroStats& Stats;
		const FBSWallet& Purse;
		FBSGameRng* Craft = nullptr;
	};
	struct FNews
	{
		/** Des stats viennent d'être posées : les donner au corps du héros. */
		bool bStats = false;
		/** Transformations gagnées à l'instant, chacune une seule fois. */
		TArray<FBSTransformationDef> Forms;
	};

	/** InSession doit vivre autant que lui. */
	FBSPvpForgeSeat(int32 InSlot, bool bInAuto, FBSForgeSession& InSession, const FBSPvpForgeConfig& InCfg);

	/** Objets pris, bourse et stats recréées depuis le dernier appel. */
	FNews Follow(const FHand& Hand);
	FBSForgeSheet Look(const FHand& Hand);
	/** Achat demandé, encaissé par Till avant d'être posé. */
	FBSForgeAnswer Ask(const FString& Request, const FHand& Hand, IBSForgeTill& Till);
	/** Bot : ce qu'il achète à ce pas ; vide la plupart du temps. */
	FString BotWant(float Dt, const FHand& Hand);
	/** Quelque chose est payable chez soi ; un coup reçu n'y change rien, le repère clignoterait dans la mêlée. */
	bool HasOffer(const FHand& Hand);

	void See(const FBSPvpForgeSeen& Now);
	void NoteHurt() { Seen.SinceHurtS = 0.f; }
	void Age(float Dt) { Seen.SinceHurtS += Dt; }
	FBSForgeAccess Access() const { return BSPvpForgeRules::Access(Seen, Cfg); }
	FString WhyClosed() const { return BSPvpForgeRules::WhyClosed(Seen, Cfg); }

	const FBSForgeSnapshot& State() const { return Session.GetForge().Snapshot(); }
	/** Change à chaque fois que l'écran est à refaire. */
	int32 Stamp() const { return Stamped; }
	const int32 Slot;
	/** Un bot l'occupe : il achète seul. */
	bool bAuto;

private:
	const FBSPvpForgeConfig Cfg;
	FBSForgeSession& Session;
	FBSPvpForgeSeen Seen;
	const FBSHeroStats* Stats = nullptr;
	int32 Noted = -1;
	int32 Formed = 0;
	/** Ce que valait la bourse au dernier regard. */
	uint64 PurseMark = 0;
	int32 Stamped = 0;
	float BotIn = 0.f;
};
