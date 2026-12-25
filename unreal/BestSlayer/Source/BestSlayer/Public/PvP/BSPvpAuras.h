#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpMatch.h"

/**
 * États d'objets de duel que tous voient sur les héros : bouclier, écorce, sabots, ralenti, armure fendue. Le même calcul chez l'hôte
 * et chez l'invité, nourri par les seuls évènements racontés. L'hôte les redit à un joueur qui revient (Recall). Sans moteur.
 */
class BESTSLAYER_API FBSPvpAuras
{
public:
	struct FAura
	{
		int32 Slot = 0;
		FString Kind;
		/** Secondes restantes ; Endless : tient jusqu'à ce qu'on la casse. */
		float Left = 0.f;
		/** Qui l'a posée, et avec quel objet. */
		int32 By = 0;
		FString Item;
	};
	static constexpr float Endless = 1.0e9f;

	/** Moment d'objet, en direct ou rappelé. Rend la sorte d'aura cassée ou finie par lui ; vide sinon. */
	FString Hear(const FBSPvpEvent& Event);
	void Step(float Dt);
	bool Has(int32 Slot, const TCHAR* Kind) const;
	const TArray<FAura>& List() const { return Auras; }

	/** Rappel d'un porteur : table rase d'abord (un état a pu finir pendant la coupure), puis chaque objet pris et son nombre. */
	static void RecallItems(int32 Slot, const TArray<FString>& Owned, TArray<FBSPvpEvent>& Out);
	/** Rappel des auras en cours, après celui de tous les porteurs. */
	void Recall(TArray<FBSPvpEvent>& Out) const;

private:
	void Wear(int32 Slot, const FString& Kind, float Seconds, int32 By, const FString& Item);

	TArray<FAura> Auras;
};
