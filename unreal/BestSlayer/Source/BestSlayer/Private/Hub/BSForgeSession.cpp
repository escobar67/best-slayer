#include "Hub/BSForgeSession.h"

namespace BSForgeSessionDetail
{
	/** Affiché sur un service que le kit Unreal ne sait pas encore jouer (BSForgeSheetModel::IsPortGap). */
	const FString& SoonText()
	{
		static const FString S(TEXT("Bientôt disponible"));
		return S;
	}

	/** Illustration d'un bonus : icônes peintes du jeu, choisies pour ce que le bonus change. */
	FString EnchantArt(const FString& Id)
	{
		struct FArt { const TCHAR* Id; const TCHAR* Path; };
		static const TArray<FArt> List = {{TEXT("fil_astre"), TEXT("cards/emblem_puissance.png")}, {TEXT("foudre"), TEXT("cards/emblem_cadence.png")},
			{TEXT("vif_argent"), TEXT("cards/emblem_mobilite.png")}, {TEXT("oeil_faille"), TEXT("v3/forge_mut_tranchant.png")},
			{TEXT("braise"), TEXT("cards/emblem_item_finisher_explosif.png")}, {TEXT("acier_rouille"), TEXT("cards/emblem_armure.png")},
			{TEXT("seve_vive"), TEXT("cards/emblem_vitalite.png")}, {TEXT("echo"), TEXT("cards/emblem_recharge.png")},
			{TEXT("dash_vif"), TEXT("v3/icon_dash.png")}, {TEXT("competence_forte"), TEXT("cards/emblem_canalisation.png")}};
		for (const FArt& A : List)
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

TArray<FBSTransformationDef> FBSForgeSession::TakeItem(const FBSItemDef& Item, FBSHeroStats& Stats)
{
	return Items.Add(Item, Stats, true).Gained;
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

FString FBSForgeSession::RefusalOf(EBSForgeRefusal Reason, const TArray<FBSResourceAmount>& Cost, bool bGap) const
{
	if (Reason == EBSForgeRefusal::MutationActive || Reason == EBSForgeRefusal::TrackMax || Reason == EBSForgeRefusal::Enchanted)
	{
		return Forge.RefusalText(Reason, Cost);
	}
	if (bGap)
	{
		return BSForgeSessionDetail::SoonText();
	}
	if (Reason == EBSForgeRefusal::RankRequired)
	{
		return Data.Texts.Format(TEXT("forge.mutation_requires"), {FString::FromInt(Forge.GetConfig().MutationRankFor(Forge.Mutations().Num()))});
	}
	return Forge.RefusalText(Reason, Cost);
}

FString FBSForgeSession::EnchantRefusalOf(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access) const
{
	const FBSEnchantments& Rules = Forge.GetConfig().Enchants;
	const FBSEnchantDef* Def = Rules.Find(EnchantId);
	const bool bGap = Def != nullptr && BSForgeSheetModel::IsPortGap(HeroId, Data.Items.StatMap, Def->Stats);
	return RefusalOf(Forge.EnchantRefusal(ItemId, EnchantId, Access, Items), Rules.Cost, bGap);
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
			const bool bGap = BSForgeSheetModel::IsPortGap(HeroId, StatMap, Track.Stats);
			if (!bGap) { Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Track.Stats, Scales, Data.Texts); }
			const TArray<FBSResourceAmount> Price = Forge.CostOf(Row.Action);
			Row.Cost = CostRows(Price);
			Row.Refusal = Row.bDone ? FString() : RefusalOf(Forge.BuyRefusal(Row.Action, Access, HeroId, Stats), Price, bGap);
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
			const bool bGap = BSForgeSheetModel::IsPortGap(HeroId, StatMap, Mutation.Stats);
			if (!bGap) { Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Mutation.Stats, Scales, Data.Texts); }
			const TArray<FBSResourceAmount> Price = Forge.CostOf(Row.Action);
			Row.Cost = CostRows(Price);
			Row.Refusal = Row.bDone ? FString() : RefusalOf(Forge.BuyRefusal(Row.Action, Access, HeroId, Stats), Price, bGap);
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
			if (!BSForgeSheetModel::IsPortGap(HeroId, StatMap, Gain))
			{
				Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Gain, Scales, Data.Texts);
			}
			Row.Cost = CostRows(Config.Enchants.Cost);
			Row.Refusal = Row.bDone ? FString() : EnchantRefusalOf(Owned.Id, Id, Access);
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
	const TArray<FBSItemStat>* Gain = Mutation != nullptr ? &Mutation->Stats : nullptr;
	if (const FBSForgeHero* Hero = Forge.GetConfig().FindHero(HeroId))
	{
		for (const FBSForgeTrack& Track : Hero->Tracks)
		{
			if (Track.Action() == Action) { Gain = &Track.Stats; }
		}
	}
	const bool bGap = Gain != nullptr && BSForgeSheetModel::IsPortGap(HeroId, Data.Items.StatMap, *Gain);
	Out.Reason = bGap ? EBSForgeRefusal::NoEffect : Forge.Buy(Action, Access, HeroId, Stats);
	Out.bOk = Out.Reason == EBSForgeRefusal::None;
	if (Out.bOk) { Out.Paid = Price; }
	Out.Text = Out.bOk ? Data.Texts.Get(Mutation != nullptr ? TEXT("forge.mutated") : TEXT("forge.bought")) : RefusalOf(Out.Reason, Price, bGap);
	return Out;
}

FBSForgeAnswer FBSForgeSession::Enchant(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access, FBSHeroStats& Stats, const FBSWallet& Purse)
{
	Mirror.Restore(Purse.Snapshot());
	FBSForgeAnswer Out;
	const FBSEnchantments& Rules = Forge.GetConfig().Enchants;
	const FBSEnchantDef* Def = Rules.Find(EnchantId);
	const bool bGap = Def != nullptr && BSForgeSheetModel::IsPortGap(HeroId, Data.Items.StatMap, Def->Stats);
	Out.Reason = bGap ? EBSForgeRefusal::NoEffect : Forge.BuyEnchant(ItemId, EnchantId, Access, Items, Stats);
	Out.bOk = Out.Reason == EBSForgeRefusal::None;
	if (Out.bOk) { Out.Paid = Rules.Cost; }
	Out.Text = Out.bOk ? Data.Texts.Get(TEXT("forge.enchanted")) : RefusalOf(Out.Reason, Rules.Cost, bGap);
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
		if (!Item.bEnchanted) { return true; }
	}
	return false;
}
