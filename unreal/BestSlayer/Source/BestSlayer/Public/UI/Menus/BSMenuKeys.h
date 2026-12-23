#pragma once

#include "CoreMinimal.h"
#include "Core/BSSettingsStore.h"
#include <functional>
#include <utility>

/** Une commande et ses deux touches, prêtes à afficher. */
struct FBSMenuKeyRow
{
	FString Id;
	FString Group;
	FString Label;
	/** Clavier et souris, puis manette ; « — » : aucune touche. */
	FString Keys[2];
	/** L'action avait une touche ici au départ et n'en a plus : à signaler au joueur. */
	bool bLost[2] = {false, false};
	/** Touches fixes qui répondent en plus de celle affichée (« B » pour le dash), vide sinon. */
	FString Also[2];
};

/** Touches du joueur pour l'écran des options : lignes, capture d'une touche, échange, retour aux touches d'origine. Sans moteur. */
class BESTSLAYER_API FBSMenuKeyEditor
{
public:
	/** Les réglages doivent vivre plus longtemps que l'écran. InLayout : disposition du clavier, relue à chaque usage. */
	FBSMenuKeyEditor(FBSSettingsStore& InStore, std::function<FBSKeyLayout()> InLayout) : Store(InStore), Layout(std::move(InLayout)), Session(InStore) {}

	/** Les commandes que le jeu lit, dans l'ordre et les groupes des réglages. */
	TArray<FBSMenuKeyRow> Rows() const;
	void Begin(const FString& Id, bool bPad);
	/** Propose la touche d'origine d'une case ; faux si elle l'a déjà ou n'en avait pas. */
	bool Restore(const FString& Id, bool bPad);
	/** Ce que vider cette case ferait perdre, à confirmer (attaque, saut, dash, déplacements) ; vide : rien d'essentiel. */
	FString ClearLoss(const FString& Id, bool bPad) const;
	/** Laisse une case sans touche ; faux si elle l'est déjà. */
	bool Clear(const FString& Id, bool bPad);
	/** Touche enfoncée, en nom de FKey. */
	void Press(const FString& KeyName);
	void Answer(bool bSwap) { Session.Answer(bSwap); }
	void Tick(float Dt) { Session.Tick(Dt); }
	/** Attend une touche : toutes vont à la capture. */
	bool IsWaiting() const { return Session.GetState() == FBSRebindSession::EState::Waiting; }
	/** Touche déjà prise : attend la réponse du joueur. */
	bool IsAsking() const { return Session.GetState() == FBSRebindSession::EState::AskSwap; }
	bool IsForPad() const { return Session.GetSlot() == EBSBindSlot::Gamepad; }
	FString ActionLabel() const;
	/** Touche actuelle de l'action en cours, « — » sans touche. */
	FString CurrentLabel() const;
	/** Bouton réservé qui annule à la manette, nommé comme partout dans les réglages. */
	FString PadCancelLabel() const;
	/** L'échange proposé laisserait une autre action sans rien. */
	bool IsLossy() const { return bLossy; }
	/** Consigne, refus expliqué, ou ce que l'échange donnera à chaque action. */
	const FString& Message() const { return Note.IsEmpty() ? Session.GetMessage() : Note; }
	/** Temps restant pour choisir, de 1 à 0. */
	float TimeShare() const { return Session.GetTimeLeft() / FBSRebindSession::TimeoutS; }
	void ResetAll() { Store.Reset(EBSSettingsPart::Bindings); }

private:
	FBSSettingsStore& Store;
	std::function<FBSKeyLayout()> Layout;
	FBSRebindSession Session;
	bool bLossy = false;
	FString Note;

	void PressPhysical(const std::string& Key, const FBSKeyLayout& Now);
	/** « Saut prendra E. Ultime prendra J. » */
	FString Outcome(const std::string& Key) const;
};
