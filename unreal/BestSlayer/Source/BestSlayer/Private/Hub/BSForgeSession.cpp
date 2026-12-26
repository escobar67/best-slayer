#include "Hub/BSForgeSession.h"
#include "Core/BSLangue.h"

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
	Forge.SetCatalog(&Data.Items.Catalog);
}

bool FBSForgeSession::ReadBurn(const FString& Request, FString& OutItem)
{
	const FString Prefix = TEXT("burn:");
	if (!Request.StartsWith(Prefix) || Request.Contains(TEXT("|"))) { return false; }
	OutItem = Request.Mid(Prefix.Len(), Request.Len() - Prefix.Len());
	return !OutItem.IsEmpty();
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
		const bool bServed = !Forge.IsBasic() && ((Def.Id == TEXT("ash") && Config.BurnAsh.Num() > 0) || (Def.Id == TEXT("rift_dust") && Config.DebtDust.Num() > 0));
		if (Held > 0 || bServed || BSForgeSessionDetail::IsForgeResource(Def.Id))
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
		Row.bBarred = Why == EBSForgeRefusal::MaxRank || Why == EBSForgeRefusal::RankRequired || Why == EBSForgeRefusal::WeaponUnfinished
			|| Why == EBSForgeRefusal::PathClosed || Why == EBSForgeRefusal::MutationMax;
		// Arme au rang maximal : il n'y a plus de prochain rang, donc plus de prix à réclamer
		if (Why != EBSForgeRefusal::MaxRank) { Row.Cost = CostRows(Price); }
		Row.Refusal = Row.bDone ? FString() : RefusalOf(Why, Price);
	};
	// --- Arme : une ligne par voie ---
	if (const FBSForgeHero* Hero = Config.FindHero(HeroId))
	{
		Out.Weapon = BSLangue::Tr(Hero->Weapon);
		for (const FBSForgeTrack& Track : Hero->Tracks)
		{
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Track;
			Row.Action = Track.Action();
			Row.Id = Track.Id;
			Row.Label = BSLangue::Tr(Track.Label);
			Row.Desc = BSLangue::Tr(Track.Desc);
			if (!Config.MasteryLine.IsEmpty()) { Row.Desc += FString(TEXT(" ")) + BSLangue::Tr(Config.MasteryLine); }
			Row.Art = FString(TEXT("v3/forge_")) + HeroId + TEXT("_") + Track.Id + TEXT(".png");
			Row.Rank = Forge.TrackRank(Track.Id);
			Row.Max = Track.MaxRank;
			Row.bDone = Row.Rank >= Row.Max;
			Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Forge.NextRankStats(Track), Scales, Data.Texts);
			PriceRow(Row);
			Out.Rows.Add(Row);
		}
	}
	// --- Mutations : une ligne verrouillée tant que la première est hors d'atteinte ---
	const int32 Active = Forge.Mutations().Num();
	const int32 Required = Config.MutationRankFor(Active);
	Out.MutationsHeld = Active;
	Out.MutationMax = Config.MutationMax;
	const bool bOwn = !Forge.IsBasic() && Config.HasOwnMutations(HeroId);
	if (bOwn)
	{
		// Les siennes ont leur onglet, trois paires qui s'excluent : chaque ligne reste lisible même fermée, on choisit en sachant
		for (const FBSForgeMutation* Mutation : Forge.MutationsFor(HeroId))
		{
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Mutation;
			Row.Action = Mutation->Id;
			Row.Id = Mutation->Id;
			Row.Pair = Mutation->Pair;
			Row.Label = BSLangue::Tr(Mutation->Label);
			Row.Desc = BSLangue::Tr(Mutation->Desc);
			Row.Toll = Mutation->Toll.IsEmpty() ? FString() : BSLangue::Tr(Mutation->Toll);
			if (!Row.Toll.IsEmpty()) { Row.Note = BS_SAY("En échange : %s.", Row.Toll); }
			Row.Art = FString(TEXT("../../unreal/BestSlayer/Data/forge/mut_")) + Mutation->Id + TEXT(".png");
			Row.Required = Required;
			Row.bDone = Forge.Mutations().Contains(Mutation->Id);
			// Un geste se montre par son image ; sa contrepartie s'écrit, elle ne se lit pas comme un gain
			if (Mutation->Special.IsEmpty()) { Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Mutation->Stats, Scales, Data.Texts); }
			PriceRow(Row);
			Out.Mutations.Add(Row);
		}
	}
	else if (Active == 0 && Out.WeaponRank < Required && !Config.Mutations.IsEmpty())
	{
		FBSForgeSheetRow Row;
		Row.Kind = EBSForgeRowKind::Locked;
		Row.Id = TEXT("mutations");
		Row.Required = Required;
		Out.Rows.Add(Row);
	}
	else
	{
		for (const FBSForgeMutation* Common : Forge.MutationsFor(HeroId))
		{
			const FBSForgeMutation& Mutation = *Common;
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Mutation;
			Row.Action = Mutation.Id;
			Row.Id = Mutation.Id;
			Row.Label = BSLangue::Tr(Mutation.Label);
			Row.Desc = Data.Texts.Get(TEXT("forge.mutations_open"));
			Row.Art = FString(TEXT("v3/forge_mut_")) + Mutation.Id + TEXT(".png");
			Row.Required = Required;
			Row.bDone = Forge.Mutations().Contains(Mutation.Id);
			Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Mutation.Stats, Scales, Data.Texts);
			PriceRow(Row);
			Out.Rows.Add(Row);
		}
	}

	// --- Dette de la Faille, puis relance : au bas de l'onglet de l'arme ---
	if (!Forge.IsBasic() && Config.DebtDust.Num() > 0)
	{
		FBSForgeSheetRow Row;
		const bool bEither = !Config.PactSpecial.IsEmpty();
		Row.Kind = EBSForgeRowKind::Debt;
		Row.Action = TEXT("debt");
		Row.Id = Row.Action;
		Row.Label = BS_TR("Dette de la Faille");
		Row.Desc = BS_TR("Ton prochain coup mortel est effacé : tu te relèves et tout recule.");
		Row.Note = bEither ? BS_TR("Payée tout de suite, jusqu’à la fin. Si tu la signes, l’autre dette se ferme.")
			: BS_TR("La Faille se paie tout de suite, sur tes PV max, jusqu’à la fin de la partie.");
		Row.Art = TEXT("../../unreal/BestSlayer/Data/forge/dette.png");
		Row.Rank = Forge.Snapshot().Debts;
		Row.Max = Config.DebtDust.Num();
		Row.bDone = Row.Rank >= Row.Max;
		FBSItemStat Price;
		Price.Key = TEXT("max_health_x");
		Price.Value = Config.DebtHealth;
		Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, {Price}, Scales, Data.Texts);
		PriceRow(Row);
		Out.Rows.Add(Row);
		if (bEither)
		{
			FBSForgeSheetRow Other;
			Other.Kind = EBSForgeRowKind::Debt;
			Other.Action = TEXT("pact");
			Other.Id = Other.Action;
			Other.Label = BSLangue::Tr(Config.PactLabel);
			Other.Desc = BSLangue::Tr(Config.PactDesc);
			Other.Note = Row.Note;
			Other.Art = TEXT("../../unreal/BestSlayer/Data/forge/dette_ombre.png");
			Other.Rank = Forge.HasPact() ? 1 : 0;
			Other.Max = 1;
			Other.bDone = Other.Rank > 0;
			Price.Value = Config.PactHealth();
			Other.Line = BSForgeSheetModel::Preview(StatMap, Stats, {Price}, Scales, Data.Texts);
			PriceRow(Other);
			Out.Rows.Add(Other);
		}
	}
	if (!Forge.IsBasic() && Config.RerollGold > 0.0)
	{
		FBSForgeSheetRow Row;
		Row.Kind = EBSForgeRowKind::Reroll;
		Row.Action = TEXT("reroll");
		Row.Id = Row.Action;
		Row.Label = BS_TR("Relance de cartes");
		Row.Desc = BS_TR("Une relance de plus pour tes prochains niveaux.");
		Row.Note = BS_TR("Vulcain en vend tant que tu as de l’or, chaque fois plus cher.");
		Row.Art = TEXT("../../unreal/BestSlayer/Data/forge/relance.png");
		Row.Rank = Forge.Snapshot().Rerolls;
		Row.Required = Config.RerollRankNeeded();
		PriceRow(Row);
		Out.Rows.Add(Row);
	}

	// --- Objets détenus et leurs bonus ---
	for (const FBSForgeItemRow& Owned : Forge.EnchantRows(Items))
	{
		FBSForgeSheetItem Item;
		Item.Id = Owned.Id;
		Item.Name = BSLangue::Tr(Owned.Name);
		Item.Count = Owned.Count;
		Item.bEnchanted = !Owned.EnchantId.IsEmpty();
		if (const FBSItemDef* Def = Items.Owned(Owned.Id)) { Item.Emblem = BSForgeSheetModel::ItemEmblem(Data.CardArt, *Def); }
		int32 Rank = 0;
		for (const FBSRarityDef& Rarity : Data.Items.Catalog.Rarities)
		{
			if (Rarity.Id == Owned.Rarity)
			{
				Item.RarityRank = Rank;
				Item.RarityLabel = BSLangue::Tr(Rarity.Label);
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
			Row.Label = BSLangue::Tr(Def->Label);
			Row.Desc = BSLangue::Tr(Def->Desc);
			Row.Art = BSForgeSessionDetail::EnchantArt(Id);
			Row.bDone = Item.bEnchanted;
			const TArray<FBSItemStat> Gain = Config.Enchants.StatsFor(Id, Owned.Rarity);
			Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Gain, Scales, Data.Texts);
			Row.Cost = CostRows(Config.Enchants.Cost);
			Row.Refusal = Row.bDone ? FString() : EnchantRefusalOf(Owned.Id, Id, Access, Stats);
			Item.Rows.Add(Row);
		}
		const FBSItemDef* Fuel = Items.Owned(Owned.Id);
		const FString Ember = Fuel ? Forge.EmberOf(*Fuel) : FString();
		if (!Ember.IsEmpty())
		{
			const TArray<FBSResourceAmount> Price = Forge.BurnCost();
			FBSForgeSheetRow Row;
			Row.Kind = EBSForgeRowKind::Burn;
			Row.Action = FString(TEXT("burn:")) + Owned.Id;
			Row.Id = Ember;
			Row.Label = BSLangue::Tr(FBSItemCatalog::TextOf(Config.EmberNames, Fuel->Family, BS_N("Brûler")));
			Row.Desc = BSLangue::Tr(FBSItemCatalog::TextOf(Config.EmberTexts, Fuel->Family, FString()));
			// Ce qui part, ce qui reste : la règle exacte de FBSWeaponForge::Burn
			const bool bGesture = !Fuel->Special.IsEmpty();
			const FString Lost = Owned.Count > 1
				? (bGesture ? BS_SAY("Un exemplaire de %s perd ses bonus et son effet pour toute la partie.", Item.Name) : BS_SAY("Un exemplaire de %s perd ses bonus pour toute la partie.", Item.Name))
				: (bGesture ? BS_SAY("%s perd ses bonus et son effet pour toute la partie.", Item.Name) : BS_SAY("%s perd ses bonus pour toute la partie.", Item.Name));
			Row.Note = Lost + TEXT(" ") + (Item.bEnchanted ? BS_TR("La carte compte encore pour tes transformations et garde son bonus de sève.") : BS_TR("La carte compte encore pour tes transformations."));
			Row.Art = FString(TEXT("../../unreal/BestSlayer/Data/forge/braise_")) + Fuel->Family + TEXT(".png");
			Row.bDone = Forge.IsBurned(Owned.Id);
			if (!Row.bDone) { Row.Line = BSForgeSheetModel::Preview(StatMap, Stats, Fuel->Stats, Scales, Data.Texts, -1); }
			Row.Cost = CostRows(Price);
			Row.Refusal = Row.bDone ? FString() : RefusalOf(Forge.BurnRefusal(Owned.Id, Access, Items), Price);
			Item.Rows.Add(Row);
		}
		Out.Items.Add(Item);
	}
	return Out;
}

bool FBSForgeSession::ReadEnchant(const FString& Request, FString& OutItem, FString& OutBonus)
{
	int32 Cut = 0;
	while (Cut < Request.Len() && !(Request.Mid(Cut, 1) == TEXT("|"))) { ++Cut; }
	if (Cut == 0 || Cut + 1 >= Request.Len())
	{
		return false;
	}
	const FString Bonus = Request.Mid(Cut + 1, Request.Len() - Cut - 1);
	if (Bonus.Contains(TEXT("|")))
	{
		return false;
	}
	OutItem = Request.Mid(0, Cut);
	OutBonus = Bonus;
	return true;
}

FBSForgeAnswer FBSForgeSession::Ask(const FString& Request, const FBSForgeAccess& Access, FBSHeroStats& Stats, IBSForgeTill& Till)
{
	const auto Before = Till.Held().Snapshot();
	Mirror.Restore(Before);
	FString Item;
	FString Bonus;
	const bool bEnchant = ReadEnchant(Request, Item, Bonus);
	const bool bBurn = ReadBurn(Request, Item);
	EBSForgeRefusal Reason = bEnchant ? Forge.EnchantBuyRefusal(Item, Bonus, Access, Items, Stats)
		: bBurn ? Forge.BurnRefusal(Item, Access, Items) : Forge.BuyRefusal(Request, Access, HeroId, Stats);
	if (Reason != EBSForgeRefusal::None)
	{
		return Told(Request, Reason);
	}
	const TArray<FBSResourceAmount> Price = PriceOf(Request);
	// L'argent d'abord : la vraie bourse a le dernier mot, et un refus ne laisse aucune trace
	if (!Till.Pay(Price))
	{
		return Told(Request, EBSForgeRefusal::Cost);
	}
	// Mêmes règles, même copie de bourse qu'à l'instant : cet achat ne peut plus être refusé. La copie est reposée, car un
	// écran prévenu du paiement a pu redemander la page, et Build recopie la bourse déjà débitée
	Mirror.Restore(Before);
	Reason = bEnchant ? Forge.BuyEnchant(Item, Bonus, Access, Items, Stats)
		: bBurn ? Forge.Burn(Item, Access, Items, Stats) : Forge.Buy(Request, Access, HeroId, Stats);
	FBSForgeAnswer Out = Told(Request, Reason);
	if (Out.bOk)
	{
		Out.Paid = Price;
		if (Request == TEXT("reroll")) { Till.GrantReroll(); }
	}
	else
	{
		Till.GiveBack(Price);
		Out.bGivenBack = true;
	}
	return Out;
}

FBSForgeAnswer FBSForgeSession::Told(const FString& Request, EBSForgeRefusal Reason) const
{
	FString Item;
	FString Bonus;
	const bool bEnchant = ReadEnchant(Request, Item, Bonus);
	FBSForgeAnswer Out;
	Out.Reason = Reason;
	Out.bOk = Reason == EBSForgeRefusal::None;
	if (Out.bOk)
	{
		const bool bMutation = Forge.GetConfig().FindMutation(Request) != nullptr;
		if (ReadBurn(Request, Item)) { Out.Text = BS_TR("L’objet a brûlé. Sa braise est à toi."); }
		else if (Request == TEXT("debt")) { Out.Text = BS_TR("La Faille te doit une mort."); }
		else if (Request == TEXT("pact")) { Out.Text = BS_TR("Ton ombre marche avec toi."); }
		else if (Request == TEXT("reroll")) { Out.Text = BS_TR("Une relance de plus."); }
		else { Out.Text = Data.Texts.Get(bEnchant ? TEXT("forge.enchanted") : bMutation ? TEXT("forge.mutated") : TEXT("forge.bought")); }
	}
	else
	{
		Out.Text = RefusalOf(Reason, PriceOf(Request));
	}
	return Out;
}

TArray<FBSResourceAmount> FBSForgeSession::PriceOf(const FString& Request) const
{
	FString Item;
	FString Bonus;
	return ReadEnchant(Request, Item, Bonus) ? Forge.GetConfig().Enchants.Cost : ReadBurn(Request, Item) ? Forge.BurnCost() : Forge.CostOf(Request);
}

bool FBSForgeSession::CanAffordSomething(const FBSForgeAccess& Access, const FBSHeroStats& Stats, const FBSWallet& Purse)
{
	// Sans flux de hasard : consulter ne tire jamais les propositions
	const FBSForgeSheet Sheet = Build(Access, Stats, Purse, nullptr);
	for (const FBSForgeSheetRow& Row : Sheet.Rows)
	{
		// La relance est toujours là : la rappeler à chaque pause lasserait
		if (Row.CanBuy() && Row.Kind != EBSForgeRowKind::Reroll) { return true; }
	}
	if (Sheet.MutationReady()) { return true; }
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		for (const FBSForgeSheetRow& Row : Item.Rows)
		{
			if (Row.Kind == EBSForgeRowKind::Burn && Row.CanBuy()) { return true; }
		}
	}
	if (!Mirror.CanAfford(Forge.GetConfig().Enchants.Cost)) { return false; }
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		if (Item.bEnchanted) { continue; }
		// Propositions pas encore tirées : l'une d'elles au moins peut servir. Tirées : il en faut une qui change quelque chose
		bool bDrawn = false;
		bool bUseful = false;
		for (const FBSForgeSheetRow& Row : Item.Rows)
		{
			bDrawn = bDrawn || Row.Kind == EBSForgeRowKind::Enchant;
			bUseful = bUseful || Row.CanBuy();
		}
		bUseful = bUseful || !bDrawn;
		if (bUseful) { return true; }
	}
	return false;
}
