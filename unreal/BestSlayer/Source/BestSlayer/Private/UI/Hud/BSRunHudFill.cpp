#include "UI/Hud/BSRunHudFill.h"
#include "Core/BSLangue.h"

#include "Progression/BSStatTools.h"
#include "UI/BSCardArt.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"

namespace BSRunHudFillDetail
{
	int32 HexDigit(TCHAR C)
	{
		if (C >= '0' && C <= '9') { return C - '0'; }
		if (C >= 'a' && C <= 'f') { return C - 'a' + 10; }
		return C >= 'A' && C <= 'F' ? C - 'A' + 10 : -1;
	}

	bool Before(const FBSRunHudItem& A, const FBSRunHudItem& B)
	{
		const int32 Ra = BSMenuRarity::Order(A.Rarity);
		const int32 Rb = BSMenuRarity::Order(B.Rarity);
		if (Ra != Rb) { return Ra < Rb; }
		if (A.Count != B.Count) { return A.Count > B.Count; }
		return A.Name < B.Name;
	}
}

FBSMenuColor BSRunHudFill::Hex(const FString& Text)
{
	const int32 From = Text.StartsWith(TEXT("#")) ? 1 : 0;
	const TCHAR* P = *Text;
	uint32 Rgb = 0;
	if (Text.Len() < From + 6) { return BSMenuTint::Ink; }
	for (int32 I = From; I < From + 6; ++I)
	{
		const int32 D = BSRunHudFillDetail::HexDigit(P[I]);
		if (D < 0) { return BSMenuTint::Ink; }
		Rgb = Rgb * 16u + static_cast<uint32>(D);
	}
	return FBSMenuColor::Hex(Rgb);
}

FBSRunHudItem BSRunHudFill::Item(const FBSItemDef& Def, int32 Count, const FBSFlatJson& CardArt)
{
	FBSRunHudItem Out;
	Out.Id = Def.Id;
	Out.Name = BSLangue::Tr(Def.Name);
	Out.Rarity = Def.Rarity;
	Out.Description = BSRunHudFormat::Clean(BSLangue::Tr(Def.Description));
	Out.Emblem = BSRunHudArt::Emblem(CardArt, Def);
	Out.Count = Count;
	Out.bAugment = Def.IsKitItem();
	return Out;
}

TArray<FBSRunHudItem> BSRunHudFill::Items(const TArray<FBSItemDef>& Picked, const FBSFlatJson& CardArt)
{
	TArray<FBSRunHudItem> Out;
	for (const FBSItemDef& Def : Picked)
	{
		bool bKnown = false;
		for (FBSRunHudItem& I : Out)
		{
			if (I.Id == Def.Id)
			{
				++I.Count;
				bKnown = true;
			}
		}
		if (!bKnown) { Out.Add(Item(Def, 1, CardArt)); }
	}
	for (int32 A = 1; A < Out.Num(); ++A)
	{
		for (int32 K = A; K > 0 && BSRunHudFillDetail::Before(Out[K], Out[K - 1]); --K)
		{
			const FBSRunHudItem Swap = Out[K];
			Out[K] = Out[K - 1];
			Out[K - 1] = Swap;
		}
	}
	return Out;
}

TArray<FBSRunHudResource> BSRunHudFill::Resources(const FBSWallet& Wallet, const FBSWalletConfig& Config, const TArray<FString>& Always, bool bAll)
{
	TArray<FBSRunHudResource> Out;
	for (const FBSResourceDef& Def : Config.Resources)
	{
		const int32 Count = Wallet.Amount(Def.Id);
		if (!bAll && Count <= 0 && !Always.Contains(Def.Id)) { continue; }
		FBSRunHudResource R;
		R.Id = Def.Id;
		R.Label = BSLangue::Tr(Def.Label);
		R.Count = Count;
		R.Cap = Def.Cap;
		R.Usage = BSLangue::Tr(Def.Usage);
		R.Color = Hex(Def.Color);
		if (!Def.Icon.IsEmpty()) { R.Icon = FString(TEXT("astral/")) + Def.Icon + TEXT(".png"); }
		Out.Add(R);
	}
	return Out;
}

TArray<FBSRunHudKeyRow> BSRunHudFill::KeyRows(const FBSFlatJson& Tutorial, const FBSMenuTexts& Texts, const TFunction<TArray<FString>(const TArray<FString>&)>& KeysOf)
{
	TArray<FBSRunHudKeyRow> Out;
	const int32 N = Tutorial.ArrayNum(TEXT("keys"));
	for (int32 I = 0; I < N; ++I)
	{
		const FString Row = FBSFlatJson::Key(TEXT("keys"), I);
		FBSRunHudKeyRow K;
		K.Label = Texts.Get(Tutorial.TextOr(FBSFlatJson::Key(Row, FString(TEXT("label"))), FString()));
		K.Keys = KeysOf(Tutorial.Texts(FBSFlatJson::Key(Row, FString(TEXT("actions")))));
		if (K.Keys.Num() > 0) { Out.Add(K); }
	}
	return Out;
}

TArray<FBSRunHudSource> BSRunHudFill::Sources(const TArray<FBSItemDef>& Picked, const FBSMutatorSet& Mutators, const FBSTransformations& Forms)
{
	TArray<FBSRunHudSource> Out;
	for (const FBSItemDef& Def : Picked) { Out.Add(FBSRunHudSource{FString(TEXT("item:")) + Def.Id, BSLangue::Tr(Def.Name), Def.Rarity}); }
	for (const FBSMutatorDef& M : Mutators.Active()) { Out.Add(FBSRunHudSource{FString(TEXT("mutator:")) + M.Id, BSLangue::Tr(M.Label), FString()}); }
	for (const FBSTransformationDef& T : Forms.Families) { Out.Add(FBSRunHudSource{T.Source(), BSLangue::Tr(T.Name), FString()}); }
	for (const FBSTransformationDef& T : Forms.Awakenings) { Out.Add(FBSRunHudSource{T.Source(), BSLangue::Tr(T.Name), FString()}); }
	return Out;
}

TArray<FBSRunHudMutator> BSRunHudFill::Gained(const FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSTransformations& Forms)
{
	TArray<FBSRunHudMutator> Out;
	for (const TArray<FBSTransformationDef>* Defs : {&Forms.Awakenings, &Forms.Families})
	{
		for (const FBSTransformationDef& T : *Defs)
		{
			bool bOn = false;
			for (const FBSItemStat& S : T.Stats)
			{
				const FBSStatValue* V = Stats.Find(BSStatTools::TargetStat(StatsJson, S.Key));
				if (!V) { continue; }
				for (const FBSStatValue::FMod& M : V->Mods) { bOn = bOn || M.Source == T.Source(); }
			}
			if (bOn) { Out.Add(FBSRunHudMutator{BSLangue::Tr(T.Name), BSLangue::Tr(T.Sub), Hex(T.Color)}); }
		}
	}
	return Out;
}

void BSRunHudFill::MarkForge(FBSRunHudView& View, const FBSForgeSnapshot& Forge)
{
	for (FBSRunHudItem& Item : View.Items)
	{
		Item.Burned = 0;
		for (const FString& Id : Forge.Burned) { Item.Burned += Id == Item.Id ? 1 : 0; }
	}
	View.Debts = Forge.Debts;
	View.DebtsLeft = FMath::Max(Forge.Debts - Forge.DebtsSpent, 0);
}

uint32 BSRunHudFill::SignOf(const TArray<FBSItemDef>& Picked)
{
	uint32 Sign = 2166136261u;
	for (const FBSItemDef& Item : Picked)
	{
		const FString Word = Item.Id + TEXT("/") + Item.Rarity + TEXT("/") + Item.Name + TEXT("/");
		for (const TCHAR* Letter = *Word; *Letter; ++Letter) { Sign = (Sign ^ static_cast<uint32>(*Letter)) * 16777619u; }
	}
	return Sign;
}

TArray<FBSMenuPicked> BSRunHudFill::Cards(const TArray<FBSItemDef>& Picked, const FBSFlatJson& CardArt)
{
	TArray<FBSMenuPicked> Out;
	for (const FBSItemDef& Item : Picked)
	{
		int32 Same = 0;
		while (Same < Out.Num() && !(Out[Same].Id == Item.Id)) { ++Same; }
		if (Same < Out.Num())
		{
			++Out[Same].Count;
			continue;
		}
		FBSMenuPicked Card;
		Card.Id = Item.Id;
		Card.Name = Item.Name;
		Card.Rarity = Item.Rarity;
		Card.Description = Item.Description;
		Card.Special = Item.Special;
		Card.Kit = Item.Kit;
		Card.bAugment = Item.IsKitItem();
		Card.Emblem = BSRunHudArt::Emblem(CardArt, Item);
		Out.Add(Card);
	}
	return Out;
}

void BSRunHudFill::MarkPause(FBSMenuRun& Out, const FBSForgeSnapshot& Forge)
{
	for (FBSMenuPicked& Card : Out.Picked)
	{
		Card.Burned = 0;
		for (const FString& Id : Forge.Burned) { Card.Burned += Id == Card.Id ? 1 : 0; }
	}
}

void BSRunHudFill::AddForge(TArray<FBSRunHudMutator>& Out, const TArray<FBSForgeNote>& Notes)
{
	for (const FBSForgeNote& N : Notes) { Out.Add(FBSRunHudMutator{N.Name, N.Told(), FBSMenuColor::Hex(0xE8A25Au), FString(), N.Kind, N.Art, N.Effect, N.Toll}); }
}

TArray<FBSRunHudMutator> BSRunHudFill::Active(const FBSMutatorSet& Mutators, const FBSFlatJson& CardArt)
{
	TArray<FBSRunHudMutator> Out;
	for (const FBSMutatorDef& M : Mutators.Active())
	{
		FBSRunHudMutator Line{BSLangue::Tr(M.Label), BSLangue::Tr(M.Description)};
		Line.Emblem = BSCardArt::Mutator(CardArt, M.Id);
		Out.Add(Line);
	}
	return Out;
}

bool BSRunHudFill::RulesMoved(const FBSMutatorSet& Mutators, TArray<FString>& Seen)
{
	const auto& Now = Mutators.Active();
	bool bSame = Seen.Num() == Now.Num();
	for (int32 I = 0; bSame && I < Now.Num(); ++I) { bSame = Seen[I] == Now[I].Id; }
	if (bSame) { return false; }
	Seen.Reset();
	for (const FBSMutatorDef& M : Now) { Seen.Add(M.Id); }
	return true;
}

void BSRunHudFill::Pause(FBSMenuRun& Out, const TArray<FBSRunHudStatRow>& Rows, const TArray<FBSRunHudMutator>& Forms, const TArray<FBSRunHudMutator>& Mutators)
{
	Out.Headline.Reset();
	for (const TCHAR* Key : {TEXT("damage_mult"), TEXT("move_speed_mult"), TEXT("skill_cooldown_mult")})
	{
		for (const FBSRunHudStatRow& R : Rows)
		{
			if (R.Key == FString(Key)) { Out.Headline.Add(FBSMenuStat{R.Label, R.Value, !R.bChanged ? 0 : (R.bBetter ? 1 : -1)}); }
		}
	}
	Out.Forms.Reset();
	Out.Mutators.Reset();
	Out.Forge.Reset();
	for (const FBSRunHudMutator& M : Forms)
	{
		if (M.Kind.IsEmpty()) { Out.Forms.Add(FBSMenuNote{M.Name, M.Effect, M.Color, M.Emblem}); }
		else { Out.Forge.Add(FBSMenuNote{M.Name, M.Bare, M.Color, M.Art, M.Kind, M.Toll}); }
	}
	for (const FBSRunHudMutator& M : Mutators) { Out.Mutators.Add(FBSMenuNote{M.Name, M.Effect, M.Color, M.Emblem}); }
}

FBSRunOfferExtra BSRunHudFill::Extra(const FBSPlayerProgress& Player, const FBSItemDef& Def, const FBSFlatJson& CardArt, const FBSRunHudStatBook& Book,
	const FBSFlatJson& StatsJson, const FBSTransformations& Forms, const FBSHeroStats* Stats)
{
	FBSRunOfferExtra Out;
	Out.Emblem = BSRunHudArt::Emblem(CardArt, Def);
	Out.Ground = CardArt.TextOr(TEXT("ground"), FString());
	if (Stats) { Out.Previews = Book.Preview(*Stats, StatsJson, Def, Player.Specials.Count(TEXT("twin_boomerang"))); }
	if (Def.IsBlend())
	{
		Out.Families = BSLangue::Tr(FBSItemCatalog::TextOf(Forms.FamilyLabels, Def.Family, Def.Family)) + TEXT("  +  ") + BSLangue::Tr(FBSItemCatalog::TextOf(Forms.FamilyLabels, Def.With, Def.With));
	}
	const FBSTransformationProgress P = Forms.CardProgress(Player.Picked, Player.HeroId, Def);
	// Transformation gagnée avec cette carte : son nom d'abord, le compte n'apprend plus rien
	Out.Progress = P.bCompletes ? BS_SAY("Transformation : %s !", BSLangue::Tr(P.Gain)) : BSLangue::Show(P.Text);
	Out.Look = BSLangue::Tr(P.Look);
	Out.ProgressColor = Hex(P.Color);
	Out.bCompletes = P.bCompletes;
	return Out;
}
