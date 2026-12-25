#pragma once

#include "CoreMinimal.h"
#include "Progression/BSRunProgression.h"
#include "UI/BSOfferModels.h"
#include "Core/BSLangue.h"

/** Carte de l'hôte, prête à dessiner : même mise en forme en coop (UBSNetGuestRunWidget) et au Débordement (FBSNetPvpDesk). */
namespace BSNetOfferCards
{
	inline void Cut(const FString& Text, TCHAR Sep, TArray<FString>& Out)
	{
		const TCHAR* Chars = *Text;
		int32 From = 0;
		for (int32 I = 0; I <= Text.Len(); ++I)
		{
			if (I < Text.Len() && Chars[I] != Sep) { continue; }
			if (I > From) { Out.Add(Text.Mid(From, I - From)); }
			From = I + 1;
		}
	}

	inline FBSOfferCard CardOf(const FBSItemDef& Item, const FBSPlayerProgress& Mine)
	{
		FBSOfferCard C;
		C.Id = Item.Id;
		C.Name = BSLangue::Tr(Item.Name);
		C.Rarity = static_cast<EBSRarity>(FMath::Max(Item.RarityRank(), 0));
		Cut(BSLangue::ShowLines(Item.Description), TEXT('\n'), C.EffectLines);
		for (const FBSItemStat& Line : Item.Stats) { Cut(Line.Key, TEXT('_'), C.Tokens); }
		Cut(Item.Special, TEXT('_'), C.Tokens);
		C.KitPiece = Item.Kit;
		C.bHeroAugment = !Item.Hero.IsEmpty();
		C.Owned = Mine.Inventory.Count(Item.Id);
		return C;
	}
}
