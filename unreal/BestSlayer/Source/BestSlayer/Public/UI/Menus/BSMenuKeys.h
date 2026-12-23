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
	const FString& Message() const { return Session.GetMessage(); }
	/** Temps restant pour choisir, de 1 à 0. */
	float TimeShare() const { return Session.GetTimeLeft() / FBSRebindSession::TimeoutS; }
	void ResetAll() { Store.Reset(EBSSettingsPart::Bindings); }

private:
	FBSSettingsStore& Store;
	std::function<FBSKeyLayout()> Layout;
	FBSRebindSession Session;
};
