#include "Hub/BSForgeSession.h"

namespace BSForgeSessionDetail
{
	/** Bonus qui ont leur icône peinte, à la couleur de ce qu'elle dit (unreal/tools/enchant_icons.py). */
	const TCHAR* const PaintedEnchants[] = {TEXT("fil_astre"), TEXT("foudre"), TEXT("vif_argent"), TEXT("oeil_faille"), TEXT("braise"), TEXT("acier_rouille"),
		TEXT("seve_vive"), TEXT("echo"), TEXT("dash_vif"), TEXT("competence_forte")};

	FString EnchantArt(const FString& Id)
	{
		for (const TCHAR* Known : PaintedEnchants)
		{
			if (Id == Known) { return FString(TEXT("../../unreal/BestSlayer/Data/forge/enchant_")) + Id + TEXT(".png"); }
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
	for (const TCHAR* Id : BSForgeSessionDetail::PaintedEnchants)
	{
		Out.Add(BSForgeSessionDetail::EnchantArt(Id));
	}
	return Out;
}

void FBSForgeSession::NoteItem(const FBSItemDef& Item)
{
	FBSHeroStats Elsewhere;
	Items.Add(Item, Elsewhere, true);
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
		for (const FBSRarityDef& Rarity : Data.Items.Catalog.Rarities)
		{
			if (Rarity.Id == Owned.Rarity)
			{
				Item.RarityLabel = Rarity.Label;
				Item.RarityColor = Rarity.Color;
			}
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

FBSForgeAnswer FBSForgeSession::Buy(const FString& Action, const FBSForgeAccess& Access, FBSHeroStats& Stats, IBSForgeTill& Till)
{
	Mirror.Restore(Till.Held().Snapshot());
	FString Item;
	FString Bonus;
	const bool bEnchant = BSForgeOrder::ReadEnchant(Action, Item, Bonus);
	EBSForgeRefusal Reason = bEnchant ? Forge.EnchantBuyRefusal(Item, Bonus, Access, Items, Stats) : Forge.BuyRefusal(Action, Access, HeroId, Stats);
	if (Reason != EBSForgeRefusal::None)
	{
		return Word(Action, Reason);
	}
	const TArray<FBSResourceAmount> Price = bEnchant ? Forge.GetConfig().Enchants.Cost : Forge.CostOf(Action);
	// L'argent d'abord : la vraie bourse a le dernier mot, et un refus ne laisse aucune trace
	if (!Till.Pay(Price))
	{
		return Word(Action, EBSForgeRefusal::Cost);
	}
	// Mêmes règles, même copie de bourse qu'à l'instant : cet achat ne peut plus être refusé
	Reason = bEnchant ? Forge.BuyEnchant(Item, Bonus, Access, Items, Stats) : Forge.Buy(Action, Access, HeroId, Stats);
	FBSForgeAnswer Out = Word(Action, Reason);
	Out.Paid = Price;
	return Out;
}

FBSForgeAnswer FBSForgeSession::Word(const FString& Action, EBSForgeRefusal Reason) const
{
	FString Item;
	FString Bonus;
	const bool bEnchant = BSForgeOrder::ReadEnchant(Action, Item, Bonus);
	FBSForgeAnswer Out;
	Out.Reason = Reason;
	Out.bOk = Reason == EBSForgeRefusal::None;
	if (!Out.bOk) { Out.Text = RefusalOf(Reason, bEnchant ? Forge.GetConfig().Enchants.Cost : Forge.CostOf(Action)); }
	else if (bEnchant) { Out.Text = Data.Texts.Get(TEXT("forge.enchanted")); }
	else { Out.Text = Data.Texts.Get(Forge.GetConfig().FindMutation(Action) != nullptr ? TEXT("forge.mutated") : TEXT("forge.bought")); }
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
