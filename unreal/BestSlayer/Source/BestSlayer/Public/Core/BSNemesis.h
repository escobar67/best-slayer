#pragma once

#include "CoreMinimal.h"
#include "Core/BSSaveJson.h"
#include "Progression/BSItemCatalog.h"
#include "Waves/BSNemesisPlan.h"

#include <algorithm>

/**
 * Ton bourreau : ton dernier tueur t'attend dans la partie suivante, avec une de tes cartes. Reprends-la.
 *
 * Une seule place au profil (bloc « bourreau », ignoré par le jeu Godot, qui le garde). L'ennemi qui met fin à une partie solo la
 * prend et garde ta meilleure carte ; il revient une fois par partie, à la place d'une Élite et sans être plus fort qu'elle. Le
 * tuer rend la carte dans une offre et vide la place. S'il te tue encore, il garde la même carte et son compte monte.
 * Boss, décor, duel, abandon, graine saisie : la place ne bouge pas.
 *
 * Cfg est Data/foyer.json > bourreau ; absent : rien ne se passe. Pur, testé dans le cloud (module bourreau).
 */
namespace BSNemesis
{
	inline constexpr const char* Key = "bourreau";

	/** Ce qu'une partie perdue apporte ; Card vide : le joueur n'avait rien à lui prendre. */
	struct FFall
	{
		std::string Killer;
		std::string Hero;
		int32 Wave = 0;
		std::string Card;
		std::string CardName;
		std::string Rarity;
		/** Le coup venait du bourreau lui-même. */
		bool bByNemesis = false;
	};

	inline bool IsOn(const FBSSaveValue& Cfg) { return Cfg["types"].IsArray() && Cfg["types"].Num() > 0; }
	inline int32 Whole(const FBSSaveValue& V, int32 Fallback = 0) { return static_cast<int32>(std::clamp<int64>(V.AsInt(Fallback), 0, 1000000)); }

	/** Vague de son retour : la moitié de celle de la mort, arrondie au-dessus, dans les bornes des réglages. */
	inline int32 ReturnWave(int32 FallWave, const FBSSaveValue& Cfg)
	{
		const int32 First = std::max(Whole(Cfg["vague_min"], 3), 1);
		return std::clamp((FallWave + 1) / 2, First, std::max(Whole(Cfg["vague_max"], 10), First));
	}

	/**
	 * La carte qu'il prend : la plus rare de la partie, sans dépasser le plafond ; à égalité, la dernière prise. Jamais une carte
	 * propre à un héros (le joueur peut en changer) ni un mélange (il lui faudrait ses deux familles) ; nul : rien à prendre.
	 */
	inline const FBSItemDef* PickCard(const TArray<FBSItemDef>& Picked, const FBSSaveValue& Cfg)
	{
		const int32 Cap = FBSItemCatalog::RarityRank(BSSaveJson::FromUtf8(Cfg["rarete_max"].AsText("super_rare")));
		const FBSItemDef* Best = nullptr;
		for (const FBSItemDef& Card : Picked)
		{
			const int32 Rank = Card.RarityRank();
			if (Rank < 0 || Rank > Cap || Card.IsUnique() || Card.IsBlend() || !Card.Hero.IsEmpty()) { continue; }
			if (Best == nullptr || Rank >= Best->RarityRank()) { Best = &Card; }
		}
		return Best;
	}

	/** Partie solo perdue. Vrai si quelqu'un tient désormais une carte du joueur. */
	inline bool Fall(FBSSaveValue& Profile, const FFall& F, const FBSSaveValue& Cfg)
	{
		if (!IsOn(Cfg)) { return false; }
		const FBSSaveValue Held = Profile[Key];
		// Il gagne encore : le compte monte, la carte reste la même. Une vague plus courte le ramène plus tôt
		if (F.bByNemesis && !Held["type"].AsText().empty())
		{
			FBSSaveValue& Place = Profile.Edit(Key);
			Place.Set("fois", Whole(Held["fois"]) + 1);
			Place.Set("vague", F.Wave);
			Place.Set("heros", F.Hero);
			return true;
		}
		if (!Cfg["types"].ContainsText(F.Killer) || F.Card.empty() || F.Wave < Whole(Cfg["vague_vol"], 3)) { return false; }
		FBSSaveValue Place = FBSSaveValue::Object();
		Place.Set("type", F.Killer);
		Place.Set("heros", F.Hero);
		Place.Set("vague", F.Wave);
		Place.Set("carte", F.Card);
		Place.Set("nom", F.CardName);
		Place.Set("rarete", F.Rarity);
		Place.Set("fois", 1);
		Profile.Set(Key, Place);
		return true;
	}

	/** Tué : la place se vide. */
	inline void Clear(FBSSaveValue& Profile) { Profile.Set(Key, FBSSaveValue::Object()); }

	/** Le plan de la partie qui commence ; Stage None si personne n'attend ou si le réglage est éteint. */
	inline FBSNemesisPlan Plan(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
	{
		FBSNemesisPlan Out;
		const FBSSaveValue& Place = Profile[Key];
		if (!IsOn(Cfg) || !Cfg["types"].ContainsText(Place["type"].AsText()) || Place["carte"].AsText().empty()) { return Out; }
		Out.Stage = EBSNemesisStage::Waiting;
		Out.TypeId = BSSaveJson::FromUtf8(Place["type"].AsText());
		Out.Wave = ReturnWave(Whole(Place["vague"]), Cfg);
		Out.Times = std::max(Whole(Place["fois"]), 1);
		Out.Card = BSSaveJson::FromUtf8(Place["carte"].AsText());
		Out.CardName = BSSaveJson::FromUtf8(Place["nom"].AsText());
		Out.Rarity = BSSaveJson::FromUtf8(Place["rarete"].AsText("commun"));
		return Out;
	}
}
