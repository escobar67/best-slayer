#pragma once

// Partie de test pour la forge : vraies données, un héros, une bourse. Sert aux tests et aux aperçus.

#include "Core/BSLangue.h"
#include "Hub/BSForgeSession.h"
#include "../../Items/Tests/BSItemsTestData.h"

#ifndef BS_CLOUD_TESTS
#include "Data/BSGameDataSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#else
#include "BSForgeFixture.h"
#include "BSMenuFixture.h"
#include <string>
#endif

namespace BSForgeTestUtil
{
	/** bTuned : avec les réglages d'Unreal (cloud seulement). */
	inline const FBSForgeData& ForgeData(bool bTuned = false)
	{
		static FBSForgeData Both[2];
		static int32 Read[2] = {0, 0}; // relu quand la langue change
		FBSForgeData& D = Both[bTuned ? 1 : 0];
		if (Read[bTuned ? 1 : 0] != BSLangue::Revision())
		{
			Read[bTuned ? 1 : 0] = BSLangue::Revision();
			D = FBSForgeData();
			const BSItemsTestData::FShipped Shipped(bTuned);
			D.Items = Shipped.Data;
			D.Wallet = Shipped.WalletConfig;
#ifdef BS_CLOUD_TESTS
			D.Texts.ParsePo(FString(BSMenuFixture::Po()));
			for (const BSForgeFixture::FEntry& E : BSForgeFixture::CardArt)
			{
				if (E.Text != nullptr) { D.CardArt.AddText(FString(E.Key), FString(E.Text)); }
				else { D.CardArt.AddNumber(FString(E.Key), E.Number); }
			}
#else
			const FString Assets = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT(".."));
			FString Po;
			TArray<FString> Errors;
			const bool bPo = FFileHelper::LoadFileToString(Po, *FPaths::Combine(Assets, TEXT("i18n"), TEXT("fr.po")));
			D.Texts.ParsePo(Po);
			const bool bArt = BSFlatJsonLoader::LoadFile(FPaths::Combine(Assets, TEXT("ui"), TEXT("cards"), TEXT("card_art.json")), D.CardArt, Errors);
			ensure(bPo && bArt);
#endif
		}
		return D;
	}

	inline FBSFlatJson HeroJson(const TCHAR* HeroId)
	{
		FBSFlatJson J;
#ifdef BS_CLOUD_TESTS
		const auto It = BSMenuFixture::Files().find(std::string("heroes/") + HeroId + ".json");
		if (It != BSMenuFixture::Files().end())
		{
			for (const BSMenuFixture::FEntry& E : It->second)
			{
				if (E.Text != nullptr) { J.AddText(FString(E.Key), FString(E.Text)); }
				else { J.AddNumber(FString(E.Key), E.Number); }
			}
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), HeroId), J, Errors);
#endif
		return J;
	}

	/** Bourse d'essai ; bRefuse : le paiement échoue alors que la bourse affichée suffit. */
	struct FTestTill : IBSForgeTill
	{
		FBSWallet& Purse;
		bool bRefuse = false;
		explicit FTestTill(FBSWallet& In) : Purse(In) {}
		virtual const FBSWallet& Held() const override { return Purse; }
		virtual bool Pay(const TArray<FBSResourceAmount>& Price) override { return !bRefuse && Purse.Spend(Price); }
		virtual void GiveBack(const TArray<FBSResourceAmount>& Price) override
		{
			for (const FBSResourceAmount& One : Price) { Purse.SetAmount(One.Id, Purse.Amount(One.Id) + One.Amount); }
		}
	};

	/** Un joueur entre deux vagues. */
	struct FForgeRun
	{
		const BSItemsTestData::FShipped& Shipped;
		FBSHeroStats Stats;
		FBSWallet Purse;
		FBSGameRng Craft;
		FBSForgeAccess Access;
		FBSForgeSession Session;

		const FBSForgeData& Data;

		explicit FForgeRun(const TCHAR* HeroId, bool bTuned = false)
			: Shipped(BSItemsTestData::FShipped::Once(bTuned)), Stats(Shipped.FreshStats()), Purse(ForgeData(bTuned).Wallet), Craft(4242),
			Session(ForgeData(bTuned), HeroId, HeroJson(HeroId), 2.5f), Data(ForgeData(bTuned))
		{
			Match.Configure(Data.Items.StatMap, Data.Items.Transformations, HeroId);
		}
		void Give(int32 Gold, int32 Ferrite, int32 Bones, int32 Sap)
		{
			Purse.SetAmount(TEXT("gold"), Gold);
			Purse.SetAmount(TEXT("ferrite"), Ferrite);
			Purse.SetAmount(TEXT("bones"), Bones);
			Purse.SetAmount(TEXT("sap"), Sap);
		}
		/** Inventaire de la partie (FBSMatchLoot) : lui seul pose les transformations. */
		FBSHeroInventory Match;
		/** Comme la partie : la progression pose les stats de l'objet, son inventaire les transformations ; la forge note l'objet. */
		int32 Take(const TCHAR* Id)
		{
			const FBSItemDef Item = Shipped.Item(Id);
			Data.Items.StatMap.Apply(Stats, Item.Stats, FString(TEXT("item:")) + Id);
			const int32 Gained = Match.Add(Item, Stats, true).Gained.Num();
			Session.NoteItem(Item);
			return Gained;
		}
		FBSForgeSheet Build() { return Session.Build(Access, Stats, Purse, &Craft); }
		FBSForgeAnswer Buy(const TCHAR* Action)
		{
			FTestTill Till(Purse);
			return Session.Ask(Action, Access, Stats, Till);
		}
		FBSForgeAnswer Enchant(const FString& Item, const FString& Id)
		{
			FTestTill Till(Purse);
			return Session.Ask(Item + TEXT("|") + Id, Access, Stats, Till);
		}
	};
}
