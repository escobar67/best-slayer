#pragma once

// Vraies données du jeu pour les tests d'Items/ : lues par BSFlatJsonLoader dans Unreal, par la fixture
// unreal/tools/cloud-tests/modules/items.fixture.sh dans le cloud.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSItemsData.h"
#include "Progression/BSWallet.h"

#ifdef BS_CLOUD_TESTS
#include "BSItemsJsonFixture.h"
#include <cstring>
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

namespace BSItemsTestData
{
	inline bool LoadJson(const TCHAR* File, FBSFlatJson& Out)
	{
#ifdef BS_CLOUD_TESTS
		for (const BSItemsJsonFixture::FEntry& E : BSItemsJsonFixture::Entries)
		{
			if (std::strcmp(E.File, File) != 0) { continue; }
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return Out.Entries.Num() > 0;
#else
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadDataFile(File, Out, Errors);
#endif
	}

	/** Données livrées, prêtes à servir ; Errors reste vide si tout est lisible. */
	struct FShipped
	{
		FBSFlatJson Loot;
		FBSFlatJson Forge;
		FBSFlatJson StatsJson;
		FBSItemsData Data;
		FBSWalletConfig WalletConfig;
		TArray<FString> Errors;

		/** bTuned : avec les réglages d'Unreal (Data/reglages) ; au cloud seulement, le PC lit toujours les données de Godot. */
		explicit FShipped(bool bTuned = false)
		{
			FBSFlatJson Currencies;
			LoadJson(bTuned ? TEXT("reglages/loot_items.json") : TEXT("loot_items.json"), Loot);
			LoadJson(bTuned ? TEXT("reglages/forge.json") : TEXT("forge.json"), Forge);
			LoadJson(bTuned ? TEXT("reglages/stats.json") : TEXT("stats.json"), StatsJson);
			LoadJson(bTuned ? TEXT("reglages/currencies.json") : TEXT("currencies.json"), Currencies);
			Data.Load(Loot, Forge, StatsJson, Errors);
			WalletConfig.Load(Currencies, Errors);
		}
		/** Données partagées, lues une seule fois : l'équilibre joue des milliers de combats. */
		static const FShipped& Once(bool bTuned)
		{
			static const FShipped Tuned(true);
			static const FShipped Godot(false);
			return bTuned ? Tuned : Godot;
		}
		FBSHeroStats FreshStats() const
		{
			FBSHeroStats S;
			S.LoadCatalog(StatsJson);
			return S;
		}
		/** Objet du catalogue ; objet vide s'il n'existe pas. */
		FBSItemDef Item(const TCHAR* Id) const
		{
			const FBSItemDef* Found = Data.Catalog.Find(Id);
			return Found ? *Found : FBSItemDef();
		}
	};
}
