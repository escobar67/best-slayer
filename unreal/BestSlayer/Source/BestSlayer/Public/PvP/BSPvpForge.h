#pragma once

#include "CoreMinimal.h"
#include "Hub/BSForgeRemote.h"
#include "Hub/BSForgeSession.h"
#include "PvP/BSPvpForgeRules.h"

class UBSForgeSubsystem;
class UBSMatchHeroRig;
class UBSProgressionSubsystem;

/**
 * Forges d'une partie de Débordement : une par combattant, tenues par le directeur. Le joueur de ce poste passe par l'écran
 * habituel (UBSForgeSubsystem), qui lit et demande ici comme il le ferait chez un hôte ; les bots achètent seuls ; un poste
 * distant est servi par Ask, AccessOf, StateOf et StampOf avec son emplacement.
 *
 * Usage : Open une fois la progression lancée, Seat par combattant, See puis Step à chaque pas, Close avant la fin du monde.
 */
class BESTSLAYER_API FBSPvpForge : public IBSForgeRemote
{
public:
	FBSPvpForge() = default;
	virtual ~FBSPvpForge() override { Close(); }
	FBSPvpForge(const FBSPvpForge&) = delete;
	FBSPvpForge& operator=(const FBSPvpForge&) = delete;

	/** Branche l'écran du joueur de ce poste. Sans données de forge, la partie se joue sans elle. */
	void Open(UWorld& World, int32 InLocalSlot);
	void Close();
	/** bAuto : un bot, qui achète seul. */
	void Seat(int32 Slot, const FString& HeroId, UBSMatchHeroRig& Rig, bool bAuto);
	void See(int32 Slot, const FBSPvpForgeSeen& Seen);
	/** Ce combattant vient de prendre un coup. */
	void NoteHurt(int32 Slot);
	/** Un pas de partie : suit objets et bourses, laisse les bots acheter. */
	void Step(float Dt);

	/** Achat de Slot, payé sur sa bourse et posé aussitôt sur son héros. None : fait. */
	EBSForgeRefusal Ask(int32 Slot, const FString& Request);
	FBSForgeAccess AccessOf(int32 Slot) const;
	/** Rangs, mutations, renforts et propositions ; nul sans forge. */
	const FBSForgeSnapshot* StateOf(int32 Slot) const;
	int32 StampOf(int32 Slot) const;

	/** Le joueur de ce poste peut payer quelque chose, chez lui : le HUD montre la touche. */
	bool IsWorthOpening() const { return bWorth; }
	/** Clé de la phrase à montrer après un refus d'ouvrir ; vide sinon. Lue une fois. */
	FString TakeWord();
	/** Clé de la phrase qui dit pourquoi l'écran du joueur vient d'être refermé ; vide s'il l'a fermé lui-même. */
	FString WhyShut() const;

	// --- Écran du joueur de ce poste ---
	virtual const FBSPlayerProgress* ForgePlayer() const override { return PlayerOf(LocalSlot); }
	virtual FBSForgeAccess ForgeAccess() const override { return AccessOf(LocalSlot); }
	virtual const FBSForgeSnapshot& ForgeState() const override;
	virtual int32 ForgeStamp() const override { return StampOf(LocalSlot); }
	/** Toujours : l'avis « entre deux vagues » n'a pas sa place ici, le HUD du Débordement porte la touche. */
	virtual bool IsAtStall() const override { return true; }
	virtual bool IsInteractTaken() const override { return false; }
	virtual void TellForgeShown(bool bShown) override {}
	virtual bool AskForge(const FString& Request) override;
	virtual void SayForge(const FString& Text) override;

private:
	struct FSeat
	{
		int32 Slot = 0;
		bool bAuto = false;
		TWeakObjectPtr<UBSMatchHeroRig> Rig;
		TUniquePtr<FBSForgeSession> Session;
		FBSPvpForgeSeen Seen;
		const FBSHeroStats* Stats = nullptr;
		int32 Noted = -1;
		/** Ce que valait la bourse au dernier regard. */
		int64 Purse = -1;
		int32 Stamp = 0;
		float BotIn = 0.f;
	};

	FSeat* Find(int32 Slot);
	const FSeat* Find(int32 Slot) const;
	const FBSPlayerProgress* PlayerOf(int32 Slot) const;
	FBSForgeSheet Look(FSeat& S, const FBSPlayerProgress& Player);
	void Follow(FSeat& S);

	TArray<TUniquePtr<FSeat>> Seats;
	TWeakObjectPtr<UBSProgressionSubsystem> Progress;
	TWeakObjectPtr<UBSForgeSubsystem> Shop;
	FBSPvpForgeConfig Cfg;
	FString Word;
	int32 LocalSlot = 1;
	float WorthIn = 0.f;
	bool bWorth = false;
};
