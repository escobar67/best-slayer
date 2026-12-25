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

	/** Pause d'avant sa vague ; OutRule : ce qu'il tient. Vide : rien à dire. */
	inline FString Prowls(const FBSNemesisPlan& Plan, FString& OutRule)
	{
		OutRule = FString();
		const FString Name = ShortName(Plan.TypeId);
		if (Name.IsEmpty()) { return FString(); }
		const FString Card = BSLangue::Tr(Plan.CardName);
		OutRule = Plan.Times > 1 ? BS_SAY("Il t'a eu %d fois et garde « %s ». Tue-le pour la reprendre.", Plan.Times, Card)
			: BS_SAY("Il garde « %s ». Tue-le pour la reprendre.", Card);
		return BS_SAY("Ton tueur rôde : %s", BSLangue::Tr(Name));
	}

	/** Titre et ligne de l'annonce quand il sort, en français pour BSLangue::Show. */
	inline FString ArrivesTitle() { return BS_N("Ton tueur"); }
	inline FString Arrives(const FBSNemesisPlan& Plan) { return BS_PACK("%s. Il a « %s »", ShortName(Plan.TypeId), Plan.CardName); }
	inline FString AvengedTitle() { return BS_N("Revanche"); }
	inline FString Avenged(const FBSNemesisPlan& Plan) { return BS_PACK("Reprends « %s »", Plan.CardName); }
	/** Parti sans être vaincu ; le Pétard ne s'en va pas, il explose. */
	inline FString Escapes(const FBSNemesisPlan& Plan)
	{
		return Plan.TypeId == TEXT("petard") ? BS_PACK("Il a sauté avec « %s ». Il reviendra.", Plan.CardName) : BS_PACK("Il s'en va avec « %s ». Il reviendra.", Plan.CardName);
	}

	/** Écran de fin : la cause quand il gagne encore (Killer : « Un Tireur »), puis ce qu'il emporte (Card déjà dans la langue du joueur). */
	inline FString Again(const FString& Killer, int32 Beaten) { return BS_SAY("%s t'a eu %d fois", Killer, Beaten); }
	inline FString Keeps(const FString& Card) { return BS_SAY("Ton tueur garde « %s ». Reprends-la.", Card); }
}
