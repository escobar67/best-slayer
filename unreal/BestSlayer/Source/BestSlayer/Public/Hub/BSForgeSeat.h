#pragma once

// Forge à plusieurs, SANS moteur : ce que l'hôte dit à un joueur de sa forge, ce qu'il lui demande, et qui forge en ce moment
// (match_server.gd > set_forge_open, break_busy_slots, buy_at_forge). L'hôte juge et encaisse ; l'invité affiche.

#include "CoreMinimal.h"
#include "Items/BSWeaponForge.h"

/** Bourse sur laquelle une session de forge encaisse. */
class BESTSLAYER_API IBSForgeTill
{
public:
	virtual ~IBSForgeTill() = default;
	virtual const FBSWallet& Held() const = 0;
	/** Retire ce prix ; faux : rien n'est retiré, et l'achat n'a pas lieu. */
	virtual bool Pay(const TArray<FBSResourceAmount>& Price) = 0;
};

/** État de la forge d'un joueur, envoyé par l'hôte à lui seul quand il change. */
struct BESTSLAYER_API FBSForgeSeatView
{
	FBSForgeAccess Access;
	/** Rangs, mutations, renforts posés et propositions déjà tirées : l'invité ne tire rien lui-même. */
	FBSForgeSnapshot Forge;
	bool operator==(const FBSForgeSeatView& O) const;
};

/** Demande d'achat en un seul texte : « track:<voie> », « <mutation> » ou « enchant|<objet>|<bonus> ». */
namespace BSForgeOrder
{
	BESTSLAYER_API FString Enchant(const FString& Item, const FString& Bonus);
	/** Faux si ce n'est pas un renfort bien formé. */
	BESTSLAYER_API bool ReadEnchant(const FString& Action, FString& OutItem, FString& OutBonus);
	/** Réponse de l'hôte sur le réseau : vide = acheté, sinon le numéro du refus. L'invité écrit la phrase lui-même. */
	BESTSLAYER_API FString Reply(EBSForgeRefusal Reason);
	/** Réponse illisible : Unavailable. */
	BESTSLAYER_API EBSForgeRefusal ReadReply(const FString& Told);
}

/** Sièges dont l'écran de forge est ouvert : entre deux vagues, la partie les attend (jusqu'à coop_break.hold_max). */
class BESTSLAYER_API FBSForgeBench
{
public:
	void Set(int32 Slot, bool bOpen);
	bool Has(int32 Slot) const { return Open.Contains(Slot); }
	const TArray<int32>& Seats() const { return Open; }
	void Clear() { Open.Reset(); }

private:
	TArray<int32> Open;
};
