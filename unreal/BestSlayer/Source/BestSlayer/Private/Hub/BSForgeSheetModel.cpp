#include "Hub/BSForgeSheetModel.h"

#include "Progression/BSProgressionNum.h"
#include "Progression/BSStatTools.h"
#include "UI/Menus/BSMenuTexts.h"
#include "Core/BSLangue.h"

namespace BSForgeSheetModelDetail
{
	struct FStatRow
	{
		const TCHAR* Stat;
		/** Libellé français, ou clé de fr.po (« sheet.… »). */
		const TCHAR* Label;
		const TCHAR* Format;
	};

	/** STAT_ROWS puis AUGMENT_ROWS de hud_model.gd, dans le même ordre : la première qui change est montrée. */
	const TArray<FStatRow>& Rows()
	{
		static const TArray<FStatRow> List = {
			{TEXT("max_health"), BS_N("PV max"), TEXT("int")},
			{TEXT("damage_mult"), BS_N("Dégâts"), TEXT("mult")},
			{TEXT("attack_speed_mult"), BS_N("Vitesse d'attaque"), TEXT("mult")},
			{TEXT("move_speed_mult"), BS_N("Vitesse de déplacement"), TEXT("mult")},
			{TEXT("crit_chance"), BS_N("Chance de critique"), TEXT("pct")},
			{TEXT("crit_damage"), BS_N("Dégâts critiques"), TEXT("mult")},
			{TEXT("armor"), BS_N("Armure"), TEXT("armor")},
			{TEXT("pickup_radius_add"), BS_N("Rayon de ramassage de l’XP"), TEXT("m")},
			{TEXT("skill_damage_mult"), BS_N("Dégâts de compétence"), TEXT("mult")},
			{TEXT("skill_cooldown_mult"), BS_N("Recharge de compétence"), TEXT("mult")},
			{TEXT("dash_cooldown_mult"), BS_N("Recharge du dash"), TEXT("mult")},
			{TEXT("luck"), BS_N("Chance"), TEXT("num")},
			{TEXT("knockback_resist"), BS_N("Résistance au recul"), TEXT("pct")},
			{TEXT("resist_physique"), BS_N("Résistance physique"), TEXT("pct")},
			{TEXT("resist_feu"), BS_N("Résistance feu"), TEXT("pct")},
			{TEXT("resist_foudre"), BS_N("Résistance foudre"), TEXT("pct")},
			{TEXT("resist_faille"), BS_N("Résistance faille"), TEXT("pct")},
			{TEXT("plunge_damage_mult"), TEXT("sheet.plunge_damage"), TEXT("mult")},
			{TEXT("ram_damage_mult"), TEXT("sheet.ram_damage"), TEXT("mult")},
			{TEXT("eruption_damage_mult"), TEXT("sheet.eruption_damage"), TEXT("mult")},
			{TEXT("pique_damage_mult"), TEXT("sheet.pique_damage"), TEXT("mult")},
			{TEXT("rempart_range_mult"), BS_N("Portée des remparts"), TEXT("mult")},
			{TEXT("seisme_radius_mult"), BS_N("Portée du séisme"), TEXT("mult")},
			{TEXT("rempart_guard_mult"), BS_N("Impact maximal stocké"), TEXT("mult")},
			{TEXT("blade_range_mult"), BS_N("Portée de la lame"), TEXT("mult")},
			{TEXT("blade_return_mult"), BS_N("Dégâts de retour de la lame"), TEXT("mult")},
			{TEXT("blade_count_add"), TEXT("sheet.blades"), TEXT("int")},
			{TEXT("braise_radius_mult"), BS_N("Rayon du Sceau de braise"), TEXT("mult")},
			{TEXT("braise_detonation_mult"), BS_N("Dégâts de base de la détonation"), TEXT("mult")},
			{TEXT("crescent_count_add"), BS_N("Croissants par enchaînement"), TEXT("int")},
			{TEXT("anchor_time_mult"), BS_N("Fenêtre de retour"), TEXT("mult")},
			{TEXT("echo_damage_mult"), BS_N("Dégâts des échos"), TEXT("mult")},
			{TEXT("runner_heal_mult"), BS_N("Soin de Temps volé"), TEXT("mult")},
			{TEXT("runner_dash_refund"), BS_N("Recharge de dash récupérée au retour"), TEXT("pct")},
			{TEXT("ram_wave_mult"), BS_N("Rayon de l’onde du Bélier"), TEXT("mult")},
			{TEXT("braise_interval_mult"), BS_N("Intervalle entre les pulsations"), TEXT("mult")},
			{TEXT("recall_cut_mult"), BS_N("Dégâts bonus de base du coup de rappel"), TEXT("mult")},
			{TEXT("sword_reach_mult"), TEXT("sheet.sword_reach"), TEXT("mult")},
			{TEXT("rust_marks_add"), TEXT("sheet.rust_marks"), TEXT("int")},
			{TEXT("armor_power_mult"), TEXT("sheet.armor_power_cap"), TEXT("pct")},
			{TEXT("guard_armor_add"), TEXT("sheet.guard_armor"), TEXT("int")},
			{TEXT("shard_count_add"), TEXT("sheet.shards"), TEXT("int")},
			{TEXT("ember_count_add"), TEXT("sheet.embers"), TEXT("int")},
			{TEXT("couronne_echo_mult"), TEXT("sheet.crown_echo"), TEXT("pct")},
			{TEXT("kick_cooldown_cut"), TEXT("sheet.kick_cooldown"), TEXT("s")},
			{TEXT("recall_rust_marks"), TEXT("sheet.recall_marks"), TEXT("int")},
			{TEXT("perfect_guard_time"), TEXT("sheet.perfect_guard"), TEXT("s")},
			{TEXT("citadel_stock_mult"), TEXT("sheet.citadel_stock"), TEXT("mult")},
			{TEXT("braise_pulses_add"), TEXT("sheet.seal_pulses"), TEXT("int")},
			{TEXT("seal_contained_mult"), TEXT("sheet.seal_contained"), TEXT("pct")},
			{TEXT("return_skill_refund"), TEXT("sheet.loop_refund"), TEXT("pct")}};
		return List;
	}

	const FString& Nbsp()
	{
		static const FString S(TEXT("\u00A0"));
		return S;
	}
	const FString& Minus()
	{
		static const FString S(TEXT("−"));
		return S;
	}
	/** « 25 % » ou « 3 PV » ; l'anglais colle le pour-cent et écrit « 3 HP ». */
	FString WithUnit(const FString& Number, const FString& Unit)
	{
		return Unit == TEXT("%") ? BSLangue::Percent(Number) : Number + Nbsp() + BSLangue::Tr(Unit);
	}
	double RoundTo(double Value, int32 Decimals)
	{
		const double K = std::pow(10.0, Decimals);
		// Le même demi-cran que « %.2f » de Godot à l'arrondi du double près : 0,005 affiché vers le haut
		return std::round(Value * K + (Value >= 0.0 ? 1.0e-7 : -1.0e-7)) / K;
	}
}

FString BSForgeSheetModel::Digits(double Value, int32 Decimals)
{
	using namespace BSForgeSheetModelDetail;
	int64 Scale = 1;
	for (int32 I = 0; I < Decimals; ++I) { Scale *= 10; }
	const double Shown = RoundTo(Value, Decimals);
	const int64 Whole = static_cast<int64>(std::llround(std::fabs(Shown) * static_cast<double>(Scale)));
	FString Out = Shown < 0.0 && Whole != 0 ? Minus() : FString();
	Out = Out + FString::FromInt(static_cast<int32>(Whole / Scale));
	int64 Rest = Whole % Scale;
	if (Rest != 0)
	{
		Out = Out + BSLangue::Comma();
		for (int64 Unit = Scale / 10; Unit > 0 && Rest != 0; Unit /= 10)
		{
			Out = Out + FString::FromInt(static_cast<int32>(Rest / Unit));
			Rest %= Unit;
		}
	}
	return Out;
}

FBSForgeShown BSForgeSheetModel::Show(const FString& Format, double Value)
{
	using namespace BSForgeSheetModelDetail;
	FBSForgeShown Out;
	if (Format == TEXT("mult"))
	{
		Out.Number = RoundTo(Value, 2);
		Out.Text = FString(TEXT("×")) + Digits(Value, 2);
		Out.bMult = true;
		return Out;
	}
	Out.bHasDelta = true;
	if (Format == TEXT("pct"))
	{
		Out.Number = RoundTo(Value * 100.0, 2);
		Out.Unit = TEXT("%");
	}
	else if (Format == TEXT("int"))
	{
		Out.Number = RoundTo(Value, 0);
	}
	else if (Format == TEXT("num"))
	{
		Out.Number = RoundTo(Value, 1);
	}
	else if (Format == TEXT("armor"))
	{
		Out.Number = RoundTo(Value, 0);
		const double Cut = static_cast<double>(BSStatTools::ArmorReduction(static_cast<float>(Value))) * 100.0;
		Out.DetailHead = Minus() + BSLangue::Percent(Digits(Cut, 0));
		Out.DetailTail = BS_TR("dégâts physiques");
	}
	else
	{
		Out.Number = RoundTo(Value, 2);
		Out.Unit = Format;
	}
	Out.Text = Digits(Out.Number, 2);
	if (!Out.Unit.IsEmpty()) { Out.Text = WithUnit(Out.Text, Out.Unit); }
	return Out;
}

FString BSForgeSheetModel::Delta(const FBSForgeShown& Before, const FBSForgeShown& After)
{
	using namespace BSForgeSheetModelDetail;
	if (Before.bMult && After.bMult && Before.Number > 0.0)
	{
		// ×1,2 → ×1,5 : le joueur gagne 25 %, ce que ni l'un ni l'autre nombre ne dit
		const double Share = RoundTo((After.Number / Before.Number - 1.0) * 100.0, 0);
		return std::fabs(Share) < 0.5 ? FString() : (Share > 0.0 ? FString(TEXT("+")) : FString()) + BSLangue::Percent(Digits(Share, 0));
	}
	const double Gap = RoundTo(After.Number - Before.Number, 2);
	if (!Before.bHasDelta || !After.bHasDelta || !(Before.Unit == After.Unit) || std::fabs(Gap) < 0.005)
	{
		return FString();
	}
	FString Out = (Gap > 0.0 ? FString(TEXT("+")) : FString()) + Digits(Gap, 2);
	if (!After.Unit.IsEmpty()) { Out = WithUnit(Out, After.Unit); }
	return Out;
}

// --- Mesures du héros ----------------------------------------------------------------------------------------------

void FBSForgeStatScales::Put(const TCHAR* Stat, double Mul, double Add, const TCHAR* Format, double Floor)
{
	FScale S;
	S.Stat = Stat;
	S.Mul = Mul;
	S.Add = Add;
	S.Format = Format;
	S.Floor = Floor;
	Scales.Add(S);
}

const FBSForgeStatScales::FScale* FBSForgeStatScales::Find(const FString& Stat) const
{
	for (const FScale& S : Scales)
	{
		if (S.Stat == Stat) { return &S; }
	}
	return nullptr;
}

void FBSForgeStatScales::Load(const FBSFlatJson& HeroJson, float PickupRadiusM)
{
	Scales.Reset();
	const auto Num = [&HeroJson](const TCHAR* Key, double Default) { return BSProgressionNum::Exact(HeroJson.NumberOr(Key, static_cast<float>(Default))); };
	// Une mesure absente du fichier du héros laisse le multiplicateur s'afficher : jamais une valeur inventée
	const auto Measure = [this, &HeroJson, &Num](const TCHAR* Stat, const TCHAR* Key, const TCHAR* Format)
	{
		if (HeroJson.Has(Key)) { Put(Stat, Num(Key, 0.0), 0.0, Format); }
	};
	Measure(TEXT("move_speed_mult"), TEXT("stats.move_speed"), TEXT("m/s"));
	Measure(TEXT("skill_cooldown_mult"), TEXT("skill.cooldown"), TEXT("s"));
	if (HeroJson.Has(TEXT("stats.dash_cooldown")))
	{
		// Plancher : durée du dash + 0,25 s (dash_cooldown_min)
		const double DashS = Num(TEXT("dash.ticks"), 9.6) / 60.0;
		Put(TEXT("dash_cooldown_mult"), Num(TEXT("stats.dash_cooldown"), 0.0), 0.0, TEXT("s"), DashS + Num(TEXT("dash.cooldown_min_extra_seconds"), 0.25));
	}
	Put(TEXT("pickup_radius_add"), 1.0, BSProgressionNum::Exact(PickupRadiusM), TEXT("m"));
	Measure(TEXT("braise_interval_mult"), TEXT("skill.pulse_interval"), TEXT("s"));
	Measure(TEXT("braise_radius_mult"), TEXT("skill.radius"), TEXT("m"));
	Measure(TEXT("braise_detonation_mult"), TEXT("skill.detonation_damage"), TEXT("num"));
	Put(TEXT("crescent_count_add"), 1.0, 2.0, TEXT("int"));
	Put(TEXT("blade_count_add"), 1.0, 1.0, TEXT("int"));
	Measure(TEXT("blade_range_mult"), TEXT("skill.range"), TEXT("m"));
	Measure(TEXT("rempart_range_mult"), TEXT("attack.range"), TEXT("m"));
	Measure(TEXT("rempart_guard_mult"), TEXT("skill.impact_cap"), TEXT("pts"));
	Measure(TEXT("ram_wave_mult"), TEXT("dash_attack.radius"), TEXT("m"));
	Measure(TEXT("seisme_radius_mult"), TEXT("ultimate.distance"), TEXT("m"));
	Measure(TEXT("anchor_time_mult"), TEXT("skill.return_time"), TEXT("s"));
	Measure(TEXT("recall_cut_mult"), TEXT("skill.return_cut_bonus"), TEXT("num"));
	Measure(TEXT("sword_reach_mult"), TEXT("attack.range"), TEXT("m"));
	Put(TEXT("rust_marks_add"), 1.0, Num(TEXT("passive.max_marks"), 3.0), TEXT("int"));
	Measure(TEXT("armor_power_mult"), TEXT("passive.armor_damage_cap"), TEXT("pct"));
	Measure(TEXT("guard_armor_add"), TEXT("skill.guard_armor_step"), TEXT("int"));
	Put(TEXT("kick_cooldown_cut"), 1.0, 0.0, TEXT("s"));
	Put(TEXT("recall_rust_marks"), 1.0, 1.0, TEXT("int"));
	Put(TEXT("braise_pulses_add"), 1.0, Num(TEXT("skill.pulses"), 3.0), TEXT("int"));
}

// --- Aperçu --------------------------------------------------------------------------------------------------------

FBSForgeStatLine BSForgeSheetModel::Preview(const FBSItemStatMap& StatMap, const FBSHeroStats& Stats, const TArray<FBSItemStat>& ItemStats,
	const FBSForgeStatScales& Scales, const FBSMenuTexts& Texts, int32 Times)
{
	FBSForgeStatLine Out;
	if (ItemStats.IsEmpty())
	{
		return Out;
	}
	FBSHeroStats Copy = Stats;
	StatMap.Apply(Copy, ItemStats, TEXT("item:forge_preview"), Times);
	for (const BSForgeSheetModelDetail::FStatRow& Row : BSForgeSheetModelDetail::Rows())
	{
		const FString Stat(Row.Stat);
		if (!Stats.Has(Stat))
		{
			continue;
		}
		const double Before = BSProgressionNum::Exact(Stats.Get(Stat));
		const double After = BSProgressionNum::Exact(Copy.Get(Stat));
		bool bAimed = false;
		for (const FBSItemStat& S : ItemStats)
		{
			const FBSItemStatTarget* Target = StatMap.Find(S.Key);
			bAimed = bAimed || (Target != nullptr && Target->Stat == Stat);
		}
		if (!bAimed && std::fabs(After - Before) < 1.0e-5)
		{
			continue;
		}
		FString Format(Row.Format);
		double Mul = 1.0;
		double Add = 0.0;
		double Floor = -1.0e30;
		if (const FBSForgeStatScales::FScale* Scale = Scales.Find(Stat))
		{
			Format = Scale->Format;
			Mul = Scale->Mul;
			Add = Scale->Add;
			Floor = Scale->Floor;
		}
		const FBSForgeShown A = Show(Format, FMath::Max(Before * Mul + Add, Floor));
		const FBSForgeShown B = Show(Format, FMath::Max(After * Mul + Add, Floor));
		const FString Label(Row.Label);
		Out.bValid = true;
		Out.Label = Label.StartsWith(TEXT("sheet.")) ? Texts.Get(Label) : BSLangue::Tr(Label);
		Out.Before = A.Text;
		Out.After = B.Text;
		Out.Delta = Delta(A, B);
		if (!A.DetailHead.IsEmpty())
		{
			Out.DetailBefore = A.DetailHead + TEXT(" ") + A.DetailTail;
			Out.Detail = A.DetailHead + TEXT(" → ") + B.DetailHead + TEXT(" ") + B.DetailTail;
		}
		return Out;
	}
	return Out;
}

FString BSForgeSheetModel::ItemEmblem(const FBSFlatJson& CardArt, const FBSItemDef& Item)
{
	if (!Item.Emblem.IsEmpty()) { return Item.Emblem; }
	const FString Fallback = CardArt.TextOr(TEXT("fallback"), TEXT("defaut"));
	FString Key;
	if (Item.IsUnique())
	{
		Key = CardArt.TextOr(TEXT("unique"), Fallback);
	}
	else
	{
		Key = CardArt.TextOr(FString(TEXT("items.")) + Item.Id, FString());
		if (Key.IsEmpty() && !Item.Hero.IsEmpty())
		{
			Key = CardArt.TextOr(FString(TEXT("heroes.")) + Item.Hero, FString());
			if (!Key.IsEmpty() && CardArt.Texts(TEXT("hero_kits")).Contains(Item.Kit)) { Key = Key + FString(TEXT("_")) + Item.Kit; }
		}
		if (Key.IsEmpty() && !Item.Family.IsEmpty()) { Key = CardArt.TextOr(FString(TEXT("families.")) + Item.Family, FString()); }
		if (Key.IsEmpty()) { Key = Fallback; }
	}
	return FString(TEXT("cards/emblem_")) + Key + TEXT(".png");
}

// --- Choix de la ligne et de l'objet montrés -------------------------------------------------------------------------

int32 FBSForgeSheet::Pick(const TArray<FBSForgeSheetRow>& List, const FString& Action)
{
	for (int32 I = 0; I < List.Num(); ++I)
	{
		if (!Action.IsEmpty() && List[I].Action == Action) { return I; }
	}
	for (int32 I = 0; I < List.Num(); ++I)
	{
		if (List[I].Kind != EBSForgeRowKind::Locked && !List[I].bDone) { return I; }
	}
	return List.IsEmpty() ? -1 : 0;
}

int32 FBSForgeSheet::PickItem(const FString& Id) const
{
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (!Id.IsEmpty() && Items[I].Id == Id) { return I; }
	}
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (!Items[I].bEnchanted) { return I; }
	}
	return Items.IsEmpty() ? -1 : 0;
}

FString FBSForgeSheet::ItemsHint() const
{
	if (Items.IsEmpty()) { return TEXT("forge.enchant_none"); }
	for (const FBSForgeSheetItem& Item : Items)
	{
		if (!Item.bEnchanted) { return TEXT("forge.enchant_open"); }
	}
	return TEXT("forge.enchant_done");
}
