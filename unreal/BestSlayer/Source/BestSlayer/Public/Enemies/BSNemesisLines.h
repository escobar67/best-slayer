#pragma once

#include "CoreMinimal.h"
#include "Core/BSLangue.h"
#include "Enemies/BSBestiaryLines.h"
#include "Waves/BSNemesisPlan.h"

/** Ce que dit « Ton bourreau » : l'annonce, la pause et l'écran de fin. À l'écran, « Ton tueur » : « Bourreau » y nomme déjà la transformation de la Puissance. Pur, testé dans le cloud (module match_deroule). */
namespace BSNemesisLines
{
	/** « Tireur », en français ; vide si ce type n'a pas de nom. */
	inline FString ShortName(const FString& TypeId)
	{
		const BSBestiaryLines::FLesson* L = BSBestiaryLines::Lesson(TypeId);
		return L ? FString(L->Short) : FString();
	}

	/** Pause d'avant sa vague ; OutRule : ce qu'il tient, ou comment le battre s'il est aussi le seul nouveau (NewIds, voir BSBestiaryLines::Coming). Vide : rien à dire. */
	inline FString Prowls(const FBSNemesisPlan& Plan, FString& OutRule, const FString& NewIds = FString())
	{
		OutRule = FString();
		const FString Name = ShortName(Plan.TypeId);
		if (Name.IsEmpty()) { return FString(); }
		const FString Card = BSLangue::Tr(Plan.CardName);
		if (NewIds == Plan.TypeId) { OutRule = BSLangue::Tr(FString(BSBestiaryLines::Lesson(Plan.TypeId)->Rule)); } // son annonce dira la carte
		else if (Plan.Times > 2) { OutRule = BS_SAY("Il t'a eu %d fois et garde « %s ». Tue-le pour la reprendre.", Plan.Times, Card); }
		else if (Plan.Times == 2) { OutRule = BS_SAY("Il t'a eu deux fois et garde « %s ». Tue-le pour la reprendre.", Card); }
		else { OutRule = BS_SAY("Il garde « %s ». Tue-le pour la reprendre.", Card); }
		return BS_SAY("Ton tueur rôde : %s", BSLangue::Tr(Name));
	}

	/** Titre et ligne de l'annonce quand il sort, en français pour BSLangue::Show. */
	inline FString ArrivesTitle() { return BS_N("Ton tueur"); }
	inline FString Arrives(const FBSNemesisPlan& Plan) { return BS_PACK("%s. Il a « %s »", ShortName(Plan.TypeId), Plan.CardName); }
	inline FString AvengedTitle() { return BS_N("Revanche"); }
	/** bMaxed : le joueur a déjà cette carte au maximum, l'offre ne peut pas la contenir. */
	inline FString Avenged(const FBSNemesisPlan& Plan, bool bMaxed = false)
	{
		return bMaxed ? BS_PACK("« %s » est au maximum : prends-en une autre", Plan.CardName) : BS_PACK("Reprends « %s »", Plan.CardName);
	}
	/** Parti sans être vaincu ; le Pétard ne s'en va pas, il explose. */
	inline FString Escapes(const FBSNemesisPlan& Plan)
	{
		return Plan.TypeId == TEXT("petard") ? BS_PACK("Il a sauté avec « %s ». Il reviendra.", Plan.CardName) : BS_PACK("Il s'en va avec « %s ». Il reviendra.", Plan.CardName);
	}

	/** Écran de fin : la cause quand il gagne encore (Killer : « Un Tireur »), puis ce qu'il emporte (Card déjà dans la langue du joueur). */
	inline FString Again(const FString& Killer, int32 Beaten) { return Beaten == 2 ? BS_SAY("%s t'a eu deux fois", Killer) : BS_SAY("%s t'a eu %d fois", Killer, Beaten); }
	inline FString Keeps(const FString& Card) { return BS_SAY("Ton tueur garde « %s ». Reprends-la.", Card); }
}
