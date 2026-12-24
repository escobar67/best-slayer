#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpForgeSeat.h"

class UBSMatchHeroRig;
class UBSProgressionSubsystem;
struct FBSPlayerProgress;

/**
 * Forges d'une partie de Débordement : une par combattant, tenues par le directeur. Le joueur de ce poste achète dans la
 * bande du HUD (FBSPvpForgeBand), les bots achètent seuls ; un poste distant est servi par Ask, AccessOf, StateOf et
 * StampOf avec son emplacement. Elles posent aussi les transformations gagnées avec les cartes, pour les quatre combattants.
 *
 * Usage : Open une fois la progression lancée, Seat par combattant, See puis Step à chaque pas, Close dès la partie décidée.
 */
class BESTSLAYER_API FBSPvpForge
{
public:
	FBSPvpForge() = default;
	FBSPvpForge(const FBSPvpForge&) = delete; // MSVC instancie la copie d'une classe exportée : interdite par les TUniquePtr
	FBSPvpForge& operator=(const FBSPvpForge&) = delete;
	void Open(UWorld& World, int32 InLocalSlot);
	/** Plus de forge pour personne ; AccessOf répond « fermée ». */
	void Close();
	/** bAuto : un bot, qui achète seul. */
	void Seat(int32 Slot, const FString& HeroId, UBSMatchHeroRig& Rig, bool bAuto);
	/** Son joueur est parti pour de bon : il achète désormais seul. */
	void SetAuto(int32 Slot);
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
	/** Tout ce qui s'achète, prêt à dessiner ; faux sans forge. */
	bool SheetOf(int32 Slot, FBSForgeSheet& Out);
	/** Clé de la phrase qui dit pourquoi elle est fermée pour ce combattant ; vide s'il n'y a rien à dire. */
	FString WhyShut(int32 Slot) const;

	/** Le joueur de ce poste peut payer quelque chose, chez lui : le HUD montre la touche. */
	bool IsWorthOpening() const { return bWorth; }
	const FBSPvpForgeConfig& GetConfig() const { return Cfg; }

	/** Transformation gagnée par ce combattant, stats déjà posées : effet spécial, lueur et son sont au directeur. */
	TFunction<void(int32 Slot, const FBSTransformationDef& Form)> OnForm;
	/** Achat payé ; bGreat : mutation ou enchantement. Gerbe, vibration et son sont au directeur. */
	TFunction<void(int32 Slot, bool bGreat)> OnForged;

private:
	struct FPlace
	{
		TWeakObjectPtr<UBSMatchHeroRig> Rig;
		TUniquePtr<FBSForgeSession> Session;
		TUniquePtr<FBSPvpForgeSeat> Seat;
	};

	FPlace* Find(int32 Slot);
	const FBSPvpForgeSeat* SeatOf(int32 Slot) const;
	const FBSPlayerProgress* PlayerOf(int32 Slot) const;
	FBSPvpForgeSeat::FHand HandOf(int32 Slot, const FBSPlayerProgress& Player) const;
	void Follow(FPlace& P, const FBSPlayerProgress& Player);

	TArray<TUniquePtr<FPlace>> Places;
	TWeakObjectPtr<UBSProgressionSubsystem> Progress;
	FBSPvpForgeConfig Cfg;
	int32 LocalSlot = 1;
	float WorthIn = 0.f;
	bool bWorth = false;
};
