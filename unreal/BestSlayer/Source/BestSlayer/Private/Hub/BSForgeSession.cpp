#include "Hub/BSForgeSession.h"

namespace BSForgeSessionDetail
{
	struct FEnchantArt { const TCHAR* Id; const TCHAR* Path; };
	/** Illustration de chaque bonus : icônes peintes du jeu, choisies pour ce que le bonus change. */
	static const FEnchantArt EnchantArts[] = {{TEXT("fil_astre"), TEXT("cards/emblem_puissance.png")}, {TEXT("foudre"), TEXT("cards/emblem_cadence.png")},
		{TEXT("vif_argent"), TEXT("cards/emblem_mobilite.png")}, {TEXT("oeil_faille"), TEXT("v3/forge_mut_tranchant.png")},
		{TEXT("braise"), TEXT("cards/emblem_item_finisher_explosif.png")}, {TEXT("acier_rouille"), TEXT("cards/emblem_armure.png")},
		{TEXT("seve_vive"), TEXT("cards/emblem_vitalite.png")}, {TEXT("echo"), TEXT("cards/emblem_recharge.png")},
		{TEXT("dash_vif"), TEXT("v3/icon_dash.png")}, {TEXT("competence_forte"), TEXT("cards/emblem_canalisation.png")}};

	FString EnchantArt(const FString& Id)
	{
		for (const FEnchantArt& A : EnchantArts)
		{
			if (Id == A.Id) { return A.Path; }
		}
		return TEXT("astral/res_seve.png");
	}

	/** Ces ressources sont toujours dans la bourse affichée ; les autres seulement si le joueur en a. */
	bool IsForgeResource(const FString& Id)
	{
		return Id == TEXT("gold") || Id == TEXT("ferrite") || Id == TEXT("bones") || Id == TEXT("sap");
	}
}

FBSForgeSession::FBSForgeSession(const FBSForgeData& InData, const FString& InHeroId, const FBSFlatJson& HeroJson, float PickupRadiusM)
	: Data(InData), HeroId(InHeroId), Mirror(InData.Wallet), Forge(InData.Items.Forge, InData.Items.StatMap, Mirror)
{
	Scales.Load(HeroJson, PickupRadiusM);
	Items.Configure(Data.Items.StatMap, Data.Items.Transformations, HeroId);
}

TArray<FString> FBSForgeSession::EnchantArtFiles()
{
	TArray<FString> Out;
	for (const BSForgeSessionDetail::FEnchantArt& A : BSForgeSessionDetail::EnchantArts)
	{
		Out.Add(A.Path);
	}
	return Out;
}

void FBSForgeSession::NoteItem(const FBSItemDef& Item)
{
	FBSHeroStats Elsewhere;
	Items.Add(Item, Elsewhere, true);
}

void FBSForgeSession::NoteAll(const TArray<FBSItemDef>& Picked)
{
	for (; Noted < Picked.Num(); ++Noted) { NoteItem(Picked[Noted]); }
}

void FBSForgeSession::Reattach(FBSHeroStats& Stats)
{
	for (const FString& Id : Items.Transformations())
	{
		if (const FBSTransformationDef* Def = Data.Items.Transformations.Find(Id))
		{
			Stats.RemoveSource(Def->Source());
			Data.Items.StatMap.Apply(Stats, Def->Stats, Def->Source());
		}
	}
	Forge.Apply(Stats, HeroId);
}

void FBSForgeSession::Restore(const FBSForgeSnapshot& Saved, FBSHeroStats& Stats)
{
	Forge.Restore(Saved);
	Reattach(Stats);
}

TArray<FBSForgeCost> FBSForgeSession::CostRows(const TArray<FBSResourceAmount>& Cost) const
{
	TArray<FBSForgeCost> Out;
	// Dans l'ordre de la bourse : or, ferrite, sève, os
	for (const FBSResourceDef& Def : Data.Wallet.Resources)
	{
		const int32 Need = BSResources::Get(Cost, Def.Id);
		if (Need > 0)
		{
			FBSForgeCost C;
			C.Id = Def.Id;
			C.Icon = FString(TEXT("astral/")) + Def.Icon + TEXT(".png");
			C.Need = Need;
			C.Held = Mirror.Amount(Def.Id);
			Out.Add(C);
		}
	}
	return Out;
}

FString FBSForgeSession::RefusalOf(EBSForgeRefusal Reason, const TArray<FBSResourceAmount>& Cost) const
{
	if (Reason == EBSForgeRefusal::RankRequired)
	{
		return Data.Texts.Format(TEXT("forge.mutation_requires"), {FString::FromInt(Forge.GetConfig().MutationRankFor(Forge.Mutations().Num()))});
	}
	return Forge.RefusalText(Reason, Cost);
}

FString FBSForgeSession::EnchantRefusalOf(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access, const FBSHeroStats& Stats) const
{
	const FBSEnchantments& Rules = Forge.GetConfig().Enchants;
	return RefusalOf(Forge.EnchantBuyRefusal(ItemId, EnchantId, Access, Items, Stats), Rules.Cost);
}

FBSForgeSheet FBSForgeSession::Build(const FBSForgeAccess& Access, const FBSHeroStats& Stats, const FBSWallet& Purse, FBSGameRng* Craft)
{
	Mirror.Restore(Purse.Snapshot());
	const FBSForgeConfig& Config = Forge.GetConfig();
	const FBSItemStatMap& StatMap = Data.Items.StatMap;
	FBSForgeSheet Out;
	Out.HeroId = HeroId;
	Out.WeaponRank = Forge.WeaponRank();
	Out.WeaponMax = Config.MaxRank;
	Out.Sap = Mirror.Amount(TEXT("sap"));
	for (const FBSResourceDef& Def : Data.Wallet.Resources)
	{
		const int32 Held = Mirror.Amount(Def.Id);
		if (Held > 0 || BSForgeSessionDetail::IsForgeResource(Def.Id))
		{
			FBSForgeCost C;
			C.Id = Def.Id;
			C.Icon = FString(TEXT("astral/")) + Def.Icon + TEXT(".png");
			C.Held = Held;
			Out.Purse.Add(C);
		}
	}

	const auto PriceRow = [&](FBSForgeSheetRow& Row)
	{
		const TArray<FBSResourceAmount> Price = Forge.CostOf(Row.Action);
		const EBSForgeRefusal Why = Row.bDone ? EBSForgeRefusal::None : Forge.BuyRefusal(Row.Action, Access, HeroId, Stats);
		Row.bBarred = Why == EBSForgeRefusal::MaxRank || Why == EBSForgeRefusal::RankRequired;
		// Arme au rang maximal : il n'y a plus de prochain rang, donc plus de prix à réclamer
		if (Why != EBSForgeRefusal::MaxRank) { Row.Cost = CostRows(Price); }
		Row.Refusal = Row.bDone ? FString() : RefusalOf(Why, Price);
	};
	// --- Arme : une ligne par voie ---
	if (const FBSForgeHero* Hero = Config.FindHero(HeroId))
	{
		Out.Weapon = Hero->Weapon;
		for (const FBSForgeTrack& Track : Hero->Tracks)
		{
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Track;
			Row.Action = Track.Action();
			Row.Id = Track.Id;
			Row.Label = Track.Label;
			Row.Desc = Track.Desc;
			Row.Art = FString(TEXT("v3/forge_")) + HeroId + TEXT("_") + Track.Id + TEXT(".png");
			Row.Rank = Forge.TrackRank(Track.Id);
			Row.Max = Track.MaxRank;
			Row.bDone = Row.Rank >= Row.Max;
			Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Track.Stats, Scales, Data.Texts);
			PriceRow(Row);
			Out.Rows.Add(Row);
		}
	}
	// --- Mutations : une ligne verrouillée tant que la première est hors d'atteinte ---
	const int32 Active = Forge.Mutations().Num();
	const int32 Required = Config.MutationRankFor(Active);
	if (Active == 0 && Out.WeaponRank < Required && !Config.Mutations.IsEmpty())
	{
		FBSForgeSheetRow Row;
		Row.Kind = EBSForgeRowKind::Locked;
		Row.Id = TEXT("mutations");
		Row.Required = Required;
		Out.Rows.Add(Row);
	}
	else
	{
		for (const FBSForgeMutation& Mutation : Config.Mutations)
		{
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Mutation;
			Row.Action = Mutation.Id;
			Row.Id = Mutation.Id;
			Row.Label = Mutation.Label;
			Row.Desc = Data.Texts.Get(TEXT("forge.mutations_open"));
			Row.Art = FString(TEXT("v3/forge_mut_")) + Mutation.Id + TEXT(".png");
			Row.Required = Required;
			Row.bDone = Forge.Mutations().Contains(Mutation.Id);
			Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Mutation.Stats, Scales, Data.Texts);
			PriceRow(Row);
			Out.Rows.Add(Row);
		}
	}

	// --- Objets détenus et leurs bonus ---
	for (const FBSForgeItemRow& Owned : Forge.EnchantRows(Items))
	{
		FBSForgeSheetItem Item;
		Item.Id = Owned.Id;
		Item.Name = Owned.Name;
		Item.Count = Owned.Count;
		Item.bEnchanted = !Owned.EnchantId.IsEmpty();
		if (const FBSItemDef* Def = Items.Owned(Owned.Id)) { Item.Emblem = BSForgeSheetModel::ItemEmblem(Data.CardArt, *Def); }
		int32 Rank = 0;
		for (const FBSRarityDef& Rarity : Data.Items.Catalog.Rarities)
		{
			if (Rarity.Id == Owned.Rarity)
			{
				Item.RarityRank = Rank;
				Item.RarityLabel = Rarity.Label;
				Item.RarityColor = Rarity.Color;
			}
			++Rank;
		}
		TArray<FString> Choices;
		if (Item.bEnchanted) { Choices.Add(Owned.EnchantId); }
		else { Choices = Forge.EnchantChoices(Owned.Id, Items, Craft); }
		for (const FString& Id : Choices)
		{
			const FBSEnchantDef* Def = Config.Enchants.Find(Id);
			if (Def == nullptr) { continue; }
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Enchant;
			Row.Action = Id;
			Row.Id = Id;
			Row.Label = Def->Label;
			Row.Desc = Def->Desc;
			Row.Art = BSForgeSessionDetail::EnchantArt(Id);
			Row.bDone = Item.bEnchanted;
			const TArray<FBSItemStat> Gain = Config.Enchants.StatsFor(Id, Owned.Rarity);
			Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Gain, Scales, Data.Texts);
			Row.Cost = CostRows(Config.Enchants.Cost);
			Row.Refusal = Row.bDone ? FString() : EnchantRefusalOf(Owned.Id, Id, Access, Stats);
			Item.Rows.Add(Row);
		}
		Out.Items.Add(Item);
	}
	return Out;
}

FBSForgeAnswer FBSForgeSession::Buy(const FString& Action, const FBSForgeAccess& Access, FBSHeroStats& Stats, const FBSWallet& Purse)
{
	Mirror.Restore(Purse.Snapshot());
	FBSForgeAnswer Out;
	const TArray<FBSResourceAmount> Price = Forge.CostOf(Action);
	const FBSForgeMutation* Mutation = Forge.GetConfig().FindMutation(Action);
	Out.Reason = Forge.Buy(Action, Access, HeroId, Stats);
	Out.bOk = Out.Reason == EBSForgeRefusal::None;
	if (Out.bOk) { Out.Paid = Price; }
	Out.Text = Out.bOk ? Data.Texts.Get(Mutation != nullptr ? TEXT("forge.mutated") : TEXT("forge.bought")) : RefusalOf(Out.Reason, Price);
	return Out;
}

FBSForgeAnswer FBSForgeSession::Enchant(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access, FBSHeroStats& Stats, const FBSWallet& Purse)
{
	Mirror.Restore(Purse.Snapshot());
	FBSForgeAnswer Out;
	const FBSEnchantments& Rules = Forge.GetConfig().Enchants;
	Out.Reason = Forge.BuyEnchant(ItemId, EnchantId, Access, Items, Stats);
	Out.bOk = Out.Reason == EBSForgeRefusal::None;
	if (Out.bOk) { Out.Paid = Rules.Cost; }
	Out.Text = Out.bOk ? Data.Texts.Get(TEXT("forge.enchanted")) : RefusalOf(Out.Reason, Rules.Cost);
	return Out;
}

FBSForgeAnswer FBSForgeSession::Ask(const FString& Request, const FBSForgeAccess& Access, FBSHeroStats& Stats, const FBSWallet& Purse)
{
	int32 Cut = 0;
	while (Cut < Request.Len() && !(Request.Mid(Cut, 1) == TEXT("|"))) { ++Cut; }
	return Cut < Request.Len() ? Enchant(Request.Mid(0, Cut), Request.Mid(Cut + 1, Request.Len() - Cut - 1), Access, Stats, Purse)
		: Buy(Request, Access, Stats, Purse);
}

FBSForgeAnswer FBSForgeSession::Told(const FString& Request, EBSForgeRefusal Reason) const
{
	const bool bEnchant = Request.Contains(TEXT("|"));
	FBSForgeAnswer Out;
	Out.Reason = Reason;
	Out.bOk = Reason == EBSForgeRefusal::None;
	if (Out.bOk)
	{
		const bool bMutation = Forge.GetConfig().FindMutation(Request) != nullptr;
		Out.Text = Data.Texts.Get(bEnchant ? TEXT("forge.enchanted") : bMutation ? TEXT("forge.mutated") : TEXT("forge.bought"));
	}
	else
	{
		Out.Text = RefusalOf(Reason, bEnchant ? Forge.GetConfig().Enchants.Cost : Forge.CostOf(Request));
	}
	return Out;
}

bool FBSForgeSession::CanAffordSomething(const FBSForgeAccess& Access, const FBSHeroStats& Stats, const FBSWallet& Purse)
{
	// Sans flux de hasard : consulter ne tire jamais les propositions
	const FBSForgeSheet Sheet = Build(Access, Stats, Purse, nullptr);
	for (const FBSForgeSheetRow& Row : Sheet.Rows)
	{
		if (Row.CanBuy()) { return true; }
	}
	if (!Mirror.CanAfford(Forge.GetConfig().Enchants.Cost)) { return false; }
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		if (Item.bEnchanted) { continue; }
		// Propositions pas encore tirées : l'une d'elles au moins peut servir. Tirées : il en faut une qui change quelque chose
		bool bUseful = Item.Rows.IsEmpty();
		for (const FBSForgeSheetRow& Row : Item.Rows) { bUseful = bUseful || Row.CanBuy(); }
		if (bUseful) { return true; }
	}
	return false;
}
