#include "UI/Hud/BSRunHudStats.h"
#include "Core/BSLangue.h"

#include "Progression/BSStatTools.h"
#include "UI/BSCardArt.h"

namespace BSRunHudStatsDetail
{
	using EGroup = EBSRunHudStatGroup;

	struct FRowDef
	{
		const TCHAR* Key;
		/** Texte français, ou clé de fr.po (« sheet.… »). */
		const TCHAR* Label;
		const TCHAR* Format;
		EGroup Group;
		/** Héros à qui la ligne est réservée ; nullptr : tous. */
		const TCHAR* Hero;
	};

	const FRowDef RowDefs[] = {
		{TEXT("damage_mult"), BS_N("Dégâts"), TEXT("mult"), EGroup::Attack, nullptr},
		{TEXT("attack_speed_mult"), BS_N("Vitesse d'attaque"), TEXT("mult"), EGroup::Attack, nullptr},
		{TEXT("crit_chance"), BS_N("Chance de critique"), TEXT("pct"), EGroup::Attack, nullptr},
		{TEXT("crit_damage"), BS_N("Dégâts critiques"), TEXT("mult"), EGroup::Attack, nullptr},
		{TEXT("skill_damage_mult"), BS_N("Dégâts de compétence"), TEXT("mult"), EGroup::Attack, nullptr},
		{TEXT("skill_cooldown_mult"), BS_N("Recharge de compétence"), TEXT("mult"), EGroup::Attack, nullptr},
		{TEXT("plunge_damage_mult"), TEXT("sheet.plunge_damage"), TEXT("mult"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("sword_reach_mult"), TEXT("sheet.sword_reach"), TEXT("mult"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("blade_count_add"), TEXT("sheet.blades"), TEXT("int"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("blade_range_mult"), BS_N("Portée de la lame"), TEXT("mult"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("blade_return_mult"), BS_N("Dégâts de retour de la lame"), TEXT("mult"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("recall_cut_mult"), BS_N("Bonus du coup de rappel"), TEXT("mult"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("rust_marks_add"), TEXT("sheet.rust_marks"), TEXT("int"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("recall_rust_marks"), TEXT("sheet.recall_marks"), TEXT("int"), EGroup::Kit, TEXT("fantassin")},
		{TEXT("eruption_damage_mult"), TEXT("sheet.eruption_damage"), TEXT("mult"), EGroup::Kit, TEXT("severe")},
		{TEXT("crescent_count_add"), BS_N("Croissants par enchaînement"), TEXT("int"), EGroup::Kit, TEXT("severe")},
		{TEXT("shard_count_add"), TEXT("sheet.shards"), TEXT("int"), EGroup::Kit, TEXT("severe")},
		{TEXT("braise_radius_mult"), BS_N("Rayon du Sceau de braise"), TEXT("mult"), EGroup::Kit, TEXT("severe")},
		{TEXT("braise_detonation_mult"), BS_N("Dégâts de la détonation"), TEXT("mult"), EGroup::Kit, TEXT("severe")},
		{TEXT("braise_interval_mult"), BS_N("Temps entre les pulsations"), TEXT("mult"), EGroup::Kit, TEXT("severe")},
		{TEXT("braise_pulses_add"), TEXT("sheet.seal_pulses"), TEXT("int"), EGroup::Kit, TEXT("severe")},
		{TEXT("ember_count_add"), TEXT("sheet.embers"), TEXT("int"), EGroup::Kit, TEXT("severe")},
		{TEXT("seal_contained_mult"), TEXT("sheet.seal_contained"), TEXT("pct"), EGroup::Kit, TEXT("severe")},
		{TEXT("couronne_echo_mult"), TEXT("sheet.crown_echo"), TEXT("pct"), EGroup::Kit, TEXT("severe")},
		{TEXT("pique_damage_mult"), TEXT("sheet.pique_damage"), TEXT("mult"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("anchor_time_mult"), BS_N("Fenêtre de retour"), TEXT("mult"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("echo_damage_mult"), BS_N("Dégâts des échos"), TEXT("mult"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("runner_heal_mult"), BS_N("Soin de Temps volé"), TEXT("mult"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("runner_dash_refund"), BS_N("Dash rendu au retour"), TEXT("pct"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("return_skill_refund"), TEXT("sheet.loop_refund"), TEXT("pct"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("kick_cooldown_cut"), TEXT("sheet.kick_cooldown"), TEXT("s"), EGroup::Kit, TEXT("demain_9")},
		{TEXT("ram_damage_mult"), TEXT("sheet.ram_damage"), TEXT("mult"), EGroup::Kit, TEXT("breche")},
		{TEXT("ram_wave_mult"), BS_N("Rayon de l’onde du Bélier"), TEXT("mult"), EGroup::Kit, TEXT("breche")},
		{TEXT("rempart_range_mult"), BS_N("Portée des remparts"), TEXT("mult"), EGroup::Kit, TEXT("breche")},
		{TEXT("rempart_guard_mult"), BS_N("Impact maximal stocké"), TEXT("mult"), EGroup::Kit, TEXT("breche")},
		{TEXT("seisme_radius_mult"), BS_N("Portée du séisme"), TEXT("mult"), EGroup::Kit, TEXT("breche")},
		{TEXT("citadel_stock_mult"), TEXT("sheet.citadel_stock"), TEXT("mult"), EGroup::Kit, TEXT("breche")},
		{TEXT("armor_power_mult"), TEXT("sheet.armor_power_cap"), TEXT("pct"), EGroup::Kit, TEXT("breche")},
		{TEXT("guard_armor_add"), TEXT("sheet.guard_armor"), TEXT("int"), EGroup::Kit, TEXT("breche")},
		{TEXT("perfect_guard_time"), TEXT("sheet.perfect_guard"), TEXT("s"), EGroup::Kit, TEXT("breche")},
		{TEXT("max_health"), BS_N("PV max"), TEXT("int"), EGroup::Defense, nullptr},
		{TEXT("armor"), BS_N("Armure"), TEXT("armor"), EGroup::Defense, nullptr},
		{TEXT("knockback_resist"), BS_N("Résistance au recul"), TEXT("pct"), EGroup::Defense, nullptr},
		{TEXT("resist_physique"), BS_N("Résistance physique"), TEXT("pct"), EGroup::Defense, nullptr},
		{TEXT("resist_feu"), BS_N("Résistance feu"), TEXT("pct"), EGroup::Defense, nullptr},
		{TEXT("resist_foudre"), BS_N("Résistance foudre"), TEXT("pct"), EGroup::Defense, nullptr},
		{TEXT("resist_faille"), BS_N("Résistance Faille"), TEXT("pct"), EGroup::Defense, nullptr},
		{TEXT("move_speed_mult"), BS_N("Vitesse de déplacement"), TEXT("mult"), EGroup::Utility, nullptr},
		{TEXT("dash_cooldown_mult"), BS_N("Recharge du dash"), TEXT("mult"), EGroup::Utility, nullptr},
		{TEXT("pickup_radius_add"), BS_N("Rayon de ramassage de l’XP"), TEXT("m"), EGroup::Utility, nullptr},
		{TEXT("luck"), BS_N("Chance"), TEXT("pct"), EGroup::Utility, nullptr},
	};
	constexpr int32 RowCount = static_cast<int32>(sizeof(RowDefs) / sizeof(RowDefs[0]));

	/** Une valeur plus basse aide le héros. */
	bool LowIsGood(const FString& Key)
	{
		return Key.EndsWith(TEXT("cooldown_mult")) || Key == FString(TEXT("braise_interval_mult"));
	}

	/** Bonus de départ du héros : ils ne comptent pas comme un changement. */
	bool IsInnate(const FString& Source)
	{
		return Source == FString(TEXT("hero")) || Source == FString(TEXT("base"));
	}

	FString NameOf(const FString& Source, const TArray<FBSRunHudSource>& Names, FString& OutRarity)
	{
		for (const FBSRunHudSource& N : Names)
		{
			if (N.Source == Source)
			{
				OutRarity = N.Rarity;
				return N.Name;
			}
		}
		if (Source.StartsWith(TEXT("level:"))) { return BS_TR("Niveaux"); }
		if (Source.StartsWith(TEXT("event:"))) { return BS_TR("Événement"); }
		if (Source == FString(TEXT("forge:arme"))) { return BS_TR("Forge"); }
		if (Source == FString(TEXT("streak"))) { return BS_TR("Série d'éliminations"); }
		if (Source == FString(TEXT("wave")) || Source == FString(TEXT("growth"))) { return BS_TR("Croissance"); }
		// Jamais un identifiant de code à l'écran
		return BS_TR("Autre bonus");
	}

	double AbsD(double V) { return V < 0.0 ? -V : V; }

	/** Ce que donneraient les bonus additionnés tels qu'annoncés, sans rendements décroissants. */
	double Announced(const FBSStatValue& Stat)
	{
		const FBSStatBreakdown B = BSStatTools::Breakdown(Stat);
		double Sum = 0.0;
		double Mult = 1.0;
		for (const FBSStatValue::FMod& M : B.Mods)
		{
			if (M.Layer == EBSStatLayer::Add) { Sum += static_cast<double>(M.Value); }
			else if (M.Layer == EBSStatLayer::Mult) { Mult *= static_cast<double>(M.Value); }
		}
		return static_cast<double>(B.Base) * (1.0 + Sum) * Mult;
	}
}

// --- Nombres --------------------------------------------------------------------------------------------------------

FString BSRunHudFormat::Decimal(double Value, int32 Digits, bool bTrim)
{
	int64 Unit = 1;
	for (int32 I = 0; I < Digits; ++I) { Unit *= 10; }
	const bool bNeg = Value < 0.0;
	const int64 All = static_cast<int64>((bNeg ? -Value : Value) * static_cast<double>(Unit) + 0.5);
	FString Out = BSMenuFormat::GroupDigits(All / Unit);
	int64 Rest = All % Unit;
	int32 Left = Digits;
	while (bTrim && Left > 0 && Rest % 10 == 0)
	{
		Rest /= 10;
		--Left;
	}
	if (Left > 0)
	{
		const FString Tail = FString::FromInt(static_cast<int32>(Rest));
		FString Zeros;
		for (int32 I = Tail.Len(); I < Left; ++I) { Zeros = Zeros + FString(TEXT("0")); }
		Out = Out + FString(BSLangue::Comma()) + Zeros + Tail;
	}
	return bNeg && All > 0 ? FString(TEXT("−")) + Out : Out;
}

FString BSRunHudFormat::Stat(const FString& Format, double Value)
{
	if (Format == FString(TEXT("mult"))) { return FString(TEXT("×")) + Decimal(Value, 2); }
	if (Format == FString(TEXT("pct"))) { return Decimal(Value * 100.0, 1, true) + FString(BSLangue::PercentSign()); }
	if (Format == FString(TEXT("int")) || Format == FString(TEXT("armor"))) { return Decimal(Value, 0); }
	if (Format == FString(TEXT("num"))) { return Decimal(Value, 1); }
	// Des points entiers (« 8 PV ») ; des secondes toujours au centième, pour comparer « 2,87 s » et « 2,10 s » sans relire
	if (Format == FString(TEXT("pts"))) { return Decimal(Value, 0) + FString(TEXT(" ")) + BSLangue::Tr(Format); }
	return Decimal(Value, 2, Format != FString(TEXT("s"))) + FString(TEXT(" ")) + BSLangue::Tr(Format);
}

FString BSRunHudFormat::Modifier(EBSStatLayer Layer, double Value, const FString& Format)
{
	if (Layer == EBSStatLayer::Mult) { return FString(TEXT("×")) + Decimal(Value, 2, true); }
	const FString Sign = Value < 0.0 ? FString(TEXT("−")) : FString(TEXT("+"));
	const double V = BSRunHudStatsDetail::AbsD(Value);
	if (Layer == EBSStatLayer::Add || Format == FString(TEXT("pct")) || Format == FString(TEXT("mult"))) { return Sign + Decimal(V * 100.0, 1, true) + FString(BSLangue::PercentSign()); }
	if (Format == FString(TEXT("int")) || Format == FString(TEXT("armor"))) { return Sign + Decimal(V, 0); }
	return Sign + Stat(Format, V);
}

FString BSRunHudFormat::Clean(const FString& Text)
{
	FString Out;
	const TCHAR* P = *Text;
	int32 From = 0;
	for (int32 I = 0; I < Text.Len(); ++I)
	{
		const bool bUnit = P[I] == ' ' && P[I + 1] == '%';
		const bool bMinus = P[I] == '-' && (I == 0 || P[I - 1] == ' ') && P[I + 1] >= '0' && P[I + 1] <= '9';
		if (!bUnit && !bMinus) { continue; }
		Out = Out + Text.Mid(From, I - From) + FString(bUnit ? TEXT("\u00A0") : TEXT("−"));
		From = I + 1;
	}
	return Out + Text.Mid(From, Text.Len() - From);
}

FString BSRunHudFormat::Named(const FString& Template, const TArray<FString>& Pairs)
{
	const TCHAR* P = *Template;
	const int32 N = Template.Len();
	FString Out;
	int32 From = 0;
	for (int32 I = 0; I < N; ++I)
	{
		if (P[I] != '{') { continue; }
		int32 End = I + 1;
		while (End < N && P[End] != '}') { ++End; }
		const FString Name = Template.Mid(I + 1, End - I - 1);
		for (int32 K = 0; K + 1 < Pairs.Num(); K += 2)
		{
			if (End < N && Pairs[K] == Name)
			{
				Out = Out + Template.Mid(From, I - From) + Pairs[K + 1];
				From = End + 1;
				I = End;
				break;
			}
		}
	}
	return From < N ? Out + Template.Mid(From, N - From) : Out;
}

// --- Emblèmes -------------------------------------------------------------------------------------------------------

TArray<FString> BSRunHudArt::AllEmblems(const FBSFlatJson& CardArt, const FBSFlatJson* Loot, EFor For, const FString& Hero)
{
	TArray<FString> Out;
	const auto Once = [&Out](const FString& File) { if (!Out.Contains(File)) { Out.Add(File); } };
	const auto Put = [&Once, &CardArt](const FString& Key) { Once(BSCardArt::File(CardArt, Key)); };
	// Objets du butin, avec le héros à qui chacun est réservé
	const FString Items = FString(TEXT("items."));
	TMap<FString, FString> Owners;
	for (int32 I = 0; Loot && I < Loot->ArrayNum(TEXT("items")); ++I)
	{
		const FString Row = FBSFlatJson::Key(TEXT("items"), I);
		const FString Owner = Loot->TextOr(FBSFlatJson::Key(Row, FString(TEXT("hero"))), FString());
		Owners.Add(Loot->TextOr(FBSFlatJson::Key(Row, FString(TEXT("id"))), FString()), Owner);
		const FString Own = Loot->TextOr(FBSFlatJson::Key(Row, FString(TEXT("emblem"))), FString());
		if (!Own.IsEmpty() && (Hero.IsEmpty() || Owner.IsEmpty() || Owner == Hero)) { Once(Own); }
	}
	Put(CardArt.TextOr(TEXT("fallback"), TEXT("defaut")));
	Put(CardArt.TextOr(TEXT("unique"), TEXT("unique")));
	const TArray<FString> Kits = CardArt.Texts(TEXT("hero_kits"));
	for (const FBSFlatJson::FEntry& Entry : CardArt.Entries)
	{
		if (Entry.bIsNumber) { continue; }
		if (Entry.Key.StartsWith(TEXT("heroes.")))
		{
			if (!Hero.IsEmpty() && Entry.Key != FString(TEXT("heroes.")) + Hero) { continue; }
			for (const FString& Piece : Kits) { Put(Entry.Text + FString(TEXT("_")) + Piece); }
			Put(Entry.Text);
		}
		else if (Entry.Key.StartsWith(Items))
		{
			const FString* Owner = Owners.Find(Entry.Key.Mid(Items.Len(), Entry.Key.Len() - Items.Len()));
			if (For == EFor::Run && Loot && !Owner) { continue; } // objet du PvP
			if (Owner && !Owner->IsEmpty() && !Hero.IsEmpty() && *Owner != Hero) { continue; }
			Put(Entry.Text);
		}
		else if (Entry.Key.StartsWith(TEXT("families.")) || Entry.Key.StartsWith(TEXT("uniques.")) || (For == EFor::All && Entry.Key.StartsWith(TEXT("mutators.")))) { Put(Entry.Text); }
	}
	const FString Ground = CardArt.TextOr(TEXT("ground"), FString());
	if (!Ground.IsEmpty()) { Out.Add(Ground); }
	return Out;
}

FString BSRunHudArt::Emblem(const FBSFlatJson& CardArt, const FBSItemDef& Item)
{
	if (!Item.Emblem.IsEmpty()) { return Item.Emblem; }
	const auto Path = [&CardArt](const FString& Name) { return BSCardArt::File(CardArt, Name); };
	if (Item.IsUnique()) { return BSCardArt::Unique(CardArt, Item.Name); }
	FString Key;
	if (CardArt.Text(FString(TEXT("items.")) + Item.Id, Key)) { return Path(Key); }
	if (!Item.Hero.IsEmpty() && CardArt.Text(FString(TEXT("heroes.")) + Item.Hero, Key))
	{
		for (const FString& Piece : CardArt.Texts(TEXT("hero_kits")))
		{
			if (Piece == Item.Kit) { return Path(Key + FString(TEXT("_")) + Piece); }
		}
		return Path(Key);
	}
	if (!Item.Family.IsEmpty() && CardArt.Text(FString(TEXT("families.")) + Item.Family, Key)) { return Path(Key); }
	return Path(CardArt.TextOr(TEXT("fallback"), TEXT("defaut")));
}

// --- Fiche ----------------------------------------------------------------------------------------------------------

void FBSRunHudStatBook::Load(const FString& InHeroId, const FBSFlatJson& J, const FBSFlatJson& StatsJson, float PickupBaseM, const FBSMenuTexts& Texts)
{
	using namespace BSRunHudStatsDetail;
	Hero = InHeroId;
	Measures.Reset();
	Starts.Reset();
	Labels.Reset();
	for (const FRowDef& D : RowDefs)
	{
		const FString L = D.Label;
		const FString Word = L.StartsWith(TEXT("sheet.")) ? Texts.Get(L) : BSLangue::Tr(L);
		// Même mot que dans « +40 max HP », mais il ouvre ici la ligne : « Max HP »
		Labels.Add(BSLangue::Upper(Word.Mid(0, 1)) + Word.Mid(1, Word.Len() - 1));
	}
	PowerLabel = Texts.Get(TEXT("sheet.armor_power"));
	SoftCapLabel = Texts.Get(TEXT("sheet.source_soft_cap"));
	GuardLabel = Texts.Get(TEXT("sheet.source_guard_armor"));

	for (const TCHAR* Name : {TEXT("max_health"), TEXT("armor"), TEXT("crit_chance"), TEXT("knockback_resist")})
	{
		const float Catalog = StatsJson.NumberOr(FString(TEXT("stats.")) + Name + TEXT(".base"), 0.f);
		Starts.Add({FString(Name), Catalog, J.NumberOr(FString(TEXT("stats.")) + Name, Catalog)});
	}
	const auto Scaled = [this, &J](const TCHAR* Stat, const TCHAR* Field, const TCHAR* Unit, float Default)
	{
		FMeasure M;
		M.Key = Stat;
		M.Scale = static_cast<double>(J.NumberOr(Field, Default));
		M.Unit = Unit;
		// Une mesure absente du fichier laisse le multiplicateur brut plutôt qu'un zéro trompeur
		if (M.Scale > 0.0) { Measures.Add(M); }
	};
	const auto Shifted = [this](const TCHAR* Stat, double Offset, const TCHAR* Unit)
	{
		FMeasure M;
		M.Key = Stat;
		M.Offset = Offset;
		M.Unit = Unit;
		Measures.Add(M);
	};
	Scaled(TEXT("move_speed_mult"), TEXT("stats.move_speed"), TEXT("m/s"), 0.f);
	Scaled(TEXT("skill_cooldown_mult"), TEXT("skill.cooldown"), TEXT("s"), 0.f);
	Scaled(TEXT("dash_cooldown_mult"), TEXT("stats.dash_cooldown"), TEXT("s"), 0.f);
	if (Measures.Num() > 0 && Measures.Last().Key == FString(TEXT("dash_cooldown_mult")))
	{
		// hero_rush.gd > cooldown_min : jamais sous la durée du dash + 0,25 s
		Measures.Last().Floor = static_cast<double>(J.NumberOr(TEXT("dash.ticks"), 9.f)) / 60.0 + 0.25;
	}
	Shifted(TEXT("pickup_radius_add"), static_cast<double>(PickupBaseM), TEXT("m"));
	Scaled(TEXT("braise_interval_mult"), TEXT("skill.pulse_interval"), TEXT("s"), 0.f);
	Scaled(TEXT("braise_radius_mult"), TEXT("skill.radius"), TEXT("m"), 0.f);
	Scaled(TEXT("braise_detonation_mult"), TEXT("skill.detonation_damage"), TEXT("int"), 0.f);
	Scaled(TEXT("blade_range_mult"), TEXT("skill.range"), TEXT("m"), 0.f);
	Scaled(TEXT("rempart_range_mult"), TEXT("attack.range"), TEXT("m"), 0.f);
	Scaled(TEXT("rempart_guard_mult"), TEXT("skill.impact_cap"), TEXT("pts"), 0.f);
	Scaled(TEXT("ram_wave_mult"), TEXT("dash_attack.radius"), TEXT("m"), 0.f);
	Scaled(TEXT("seisme_radius_mult"), TEXT("ultimate.distance"), TEXT("m"), 0.f);
	Scaled(TEXT("anchor_time_mult"), TEXT("skill.return_time"), TEXT("s"), 0.f);
	Scaled(TEXT("recall_cut_mult"), TEXT("skill.return_cut_bonus"), TEXT("int"), 0.f);
	Scaled(TEXT("sword_reach_mult"), TEXT("attack.range"), TEXT("m"), 0.f);
	Scaled(TEXT("armor_power_mult"), TEXT("passive.armor_damage_cap"), TEXT("pct"), 0.f);
	Scaled(TEXT("guard_armor_add"), TEXT("skill.guard_armor_step"), TEXT("int"), 0.f);
	Shifted(TEXT("crescent_count_add"), 2.0, TEXT("int"));
	Shifted(TEXT("blade_count_add"), 1.0, TEXT("int"));
	Shifted(TEXT("rust_marks_add"), static_cast<double>(J.NumberOr(TEXT("passive.max_marks"), 3.f)), TEXT("int"));
	Shifted(TEXT("recall_rust_marks"), 1.0, TEXT("int"));
	Shifted(TEXT("braise_pulses_add"), static_cast<double>(J.NumberOr(TEXT("skill.pulses"), 3.f)), TEXT("int"));

	PowerPerPoint = J.NumberOr(TEXT("passive.armor_damage_per_point"), 0.f);
	PowerCap = J.NumberOr(TEXT("passive.armor_damage_cap"), 0.f);
	PowerBaseArmor = J.NumberOr(TEXT("stats.armor"), 0.f);
}

FBSHeroStats FBSRunHudStatBook::Seated(const FBSHeroStats& Stats) const
{
	FBSHeroStats Out = Stats;
	for (const FStart& S : Starts)
	{
		FBSStatValue* V = Out.Find(S.Key);
		if (!V || FMath::Abs(V->Def.Base - S.Catalog) > 1.0e-4f) { continue; } // le kit a déjà posé sa base
		bool bInnate = false;
		for (const FBSStatValue::FMod& M : V->Mods) { bInnate = bInnate || BSRunHudStatsDetail::IsInnate(M.Source); }
		if (!bInnate) { V->Def.Base = S.Value; }
	}
	return Out;
}

FString FBSRunHudStatBook::Text(const FString& Key, const FString& Format, double Value) const
{
	for (const FMeasure& M : Measures)
	{
		if (M.Key == Key) { return BSRunHudFormat::Stat(M.Unit, FMath::Max(Value * M.Scale + M.Offset, M.Floor)); }
	}
	return BSRunHudFormat::Stat(Format, Value);
}

float FBSRunHudStatBook::ArmorPower(const FBSHeroStats& Stats) const
{
	const float Scale = Stats.GetOr(TEXT("armor_power_mult"), 1.f);
	return FMath::Clamp((Stats.Get(TEXT("armor")) - PowerBaseArmor) * PowerPerPoint * Scale, 0.f, PowerCap * Scale);
}

TArray<FBSRunHudStatRow> FBSRunHudStatBook::Rows(const FBSHeroStats& Given, const TArray<FBSRunHudSource>& Names, int32 Twins) const
{
	using namespace BSRunHudStatsDetail;
	const FBSHeroStats Stats = Seated(Given);
	TArray<FBSRunHudStatRow> Out;
	for (int32 I = 0; I < RowCount; ++I)
	{
		const FRowDef& D = RowDefs[I];
		const FBSStatValue* Stat = (D.Hero == nullptr || Hero == D.Hero) ? Stats.Find(D.Key) : nullptr;
		if (!Stat || !Labels.IsValidIndex(I)) { continue; }
		const FBSStatBreakdown B = BSStatTools::Breakdown(*Stat);
		const FString Format = D.Format;
		const bool bBlades = FString(D.Key) == FString(TEXT("blade_count_add"));
		FBSRunHudStatRow Row;
		Row.Key = D.Key;
		Row.Label = Labels[I];
		Row.Group = D.Group;
		Row.Value = Text(Row.Key, Format, static_cast<double>(B.Value) + (bBlades ? static_cast<double>(Twins) : 0.0));
		const bool bLow = LowIsGood(Row.Key);
		if (Format == FString(TEXT("armor")) && B.Value > 0.f)
		{
			Row.Note = BS_SAY("−%s %% de dégâts physiques", BSRunHudFormat::Decimal(static_cast<double>(BSStatTools::ArmorReduction(B.Value)) * 100.0, 0));
		}

		// Une ligne par source et par couche : les niveaux s'additionnent, trois exemplaires d'un objet aussi
		struct FSum { FString Name; FString Rarity; EBSStatLayer Layer; double Value; bool bLevels; };
		TArray<FSum> Sums;
		for (const FBSStatValue::FMod& M : B.Mods)
		{
			if (IsInnate(M.Source)) { continue; }
			FString Rarity;
			const FString Name = M.Source == FString(TEXT("kit:blindage_reactif")) ? GuardLabel : NameOf(M.Source, Names, Rarity);
			bool bFound = false;
			for (FSum& S : Sums)
			{
				if (S.Name == Name && S.Layer == M.Layer)
				{
					S.Value = M.Layer == EBSStatLayer::Mult ? S.Value * static_cast<double>(M.Value) : S.Value + static_cast<double>(M.Value);
					bFound = true;
					break;
				}
			}
			if (!bFound) { Sums.Add(FSum{Name, Rarity, M.Layer, static_cast<double>(M.Value), M.Source.StartsWith(TEXT("level:"))}); }
		}
		const double Base = AbsD(static_cast<double>(B.Base)) > 1.0e-4 ? AbsD(static_cast<double>(B.Base)) : 1.0;
		for (const FSum& S : Sums)
		{
			FBSRunHudStatPart P;
			P.Name = S.Name;
			P.Rarity = S.Rarity;
			P.bLevels = S.bLevels;
			P.Text = BSRunHudFormat::Modifier(S.Layer, S.Value, Format);
			const double Push = S.Layer == EBSStatLayer::Mult ? S.Value - 1.0 : (S.Layer == EBSStatLayer::Flat ? S.Value / Base : S.Value);
			if (AbsD(Push) < 1.0e-5) { continue; }
			P.Weight = static_cast<float>(AbsD(Push));
			P.bGood = (Push > 0.0) != bLow;
			Row.Parts.Add(P);
		}
		if (bBlades && Twins > 0)
		{
			// hero_skill.gd : le Boomerang Jumeau ajoute sa lame au lancer, à côté de la stat
			FBSRunHudStatPart P;
			P.Name = NameOf(TEXT("item:boomerang_jumeau"), Names, P.Rarity);
			P.Text = BSRunHudFormat::Modifier(EBSStatLayer::Flat, static_cast<double>(Twins), Format);
			P.Weight = static_cast<float>(Twins);
			Row.Parts.Add(P);
		}
		// Tri par insertion : stable, donc le même ordre à chaque image
		for (int32 A = 1; A < Row.Parts.Num(); ++A)
		{
			for (int32 K = A; K > 0 && Row.Parts[K].Weight > Row.Parts[K - 1].Weight + 1.0e-5f; --K)
			{
				const FBSRunHudStatPart Swap = Row.Parts[K];
				Row.Parts[K] = Row.Parts[K - 1];
				Row.Parts[K - 1] = Swap;
			}
		}
		if (B.SoftCapDelta < -1.0e-3f)
		{
			// Dernière, et négative : elle explique l'écart entre la somme des bonus et la valeur réelle
			FBSRunHudStatPart Soft;
			Soft.Name = SoftCapLabel;
			Soft.Text = BSRunHudFormat::Modifier(EBSStatLayer::Add, static_cast<double>(B.SoftCapDelta), Format);
			Soft.Weight = -B.SoftCapDelta;
			Soft.bGood = false;
			Soft.bSoftCap = true;
			Row.Parts.Add(Soft);
		}
		Row.bChanged = Row.Parts.Num() > 0;
		Row.bBetter = bLow ? B.Value <= B.Base : B.Value >= B.Base;
		Row.bAtCap = Row.bChanged && (bLow ? B.bAtFloor : B.bAtCap);
		Out.Add(Row);

		if (Row.Key == FString(TEXT("armor")) && PowerPerPoint > 0.f)
		{
			const float Gain = ArmorPower(Stats);
			FBSRunHudStatRow Power;
			Power.Key = TEXT("armor_power");
			Power.Label = PowerLabel;
			Power.Group = EGroup::Defense;
			Power.Value = FString(TEXT("+")) + BSRunHudFormat::Stat(TEXT("pct"), static_cast<double>(Gain));
			Power.bChanged = Gain > 1.0e-4f;
			Power.bAtCap = Gain >= PowerCap * Stats.GetOr(TEXT("armor_power_mult"), 1.f) - 1.0e-4f;
			Out.Add(Power);
		}
	}
	return Out;
}

TArray<FBSRunHudPreview> FBSRunHudStatBook::Preview(const FBSHeroStats& Given, const FBSFlatJson& StatsJson, const FBSItemDef& Item, int32 Twins) const
{
	using namespace BSRunHudStatsDetail;
	const FBSHeroStats Before = Seated(Given);
	FBSHeroStats After = Before;
	BSStatTools::ApplyItem(After, StatsJson, Item, TEXT("preview"));
	TArray<FBSRunHudPreview> Out;
	bool bArmor = false;
	for (int32 I = 0; I < RowCount; ++I)
	{
		const FRowDef& D = RowDefs[I];
		if ((D.Hero != nullptr && Hero != D.Hero) || !Before.Has(D.Key) || !Labels.IsValidIndex(I)) { continue; }
		bool bAsked = false;
		for (const FBSItemStat& S : Item.Stats) { bAsked = bAsked || BSStatTools::TargetStat(StatsJson, S.Key) == FString(D.Key); }
		const bool bBlades = FString(D.Key) == FString(TEXT("blade_count_add"));
		const bool bTwin = bBlades && Item.Special == FString(TEXT("twin_boomerang"));
		const float V0 = Before.Get(D.Key) + (bBlades ? static_cast<float>(Twins) : 0.f);
		const float V1 = After.Get(D.Key) + (bBlades ? static_cast<float>(Twins + (bTwin ? 1 : 0)) : 0.f);
		const bool bSame = FMath::Abs(V1 - V0) < 1.0e-5f;
		if (bSame && !bAsked) { continue; }
		bArmor = bArmor || FString(D.Key) == FString(TEXT("armor")) || FString(D.Key) == FString(TEXT("armor_power_mult"));
		FBSRunHudPreview P;
		P.Label = Labels[I];
		P.Before = Text(D.Key, D.Format, static_cast<double>(V0));
		P.After = Text(D.Key, D.Format, static_cast<double>(V1));
		P.bSame = bSame || P.Before == P.After;
		P.bBetter = LowIsGood(D.Key) ? V1 < V0 : V1 > V0;
		if (const FBSStatValue* Now = Before.Find(D.Key))
		{
			const FBSStatValue* Then = After.Find(D.Key);
			P.bReduced = !P.bSame && !bTwin && Then && AbsD(static_cast<double>(V1 - V0)) < 0.97 * AbsD(Announced(*Then) - Announced(*Now));
		}
		Out.Add(P);
	}
	if (bArmor && PowerPerPoint > 0.f)
	{
		const float G0 = ArmorPower(Before);
		const float G1 = ArmorPower(After);
		FBSRunHudPreview P;
		P.Label = PowerLabel;
		P.Before = FString(TEXT("+")) + BSRunHudFormat::Stat(TEXT("pct"), static_cast<double>(G0));
		P.After = FString(TEXT("+")) + BSRunHudFormat::Stat(TEXT("pct"), static_cast<double>(G1));
		P.bSame = P.Before == P.After;
		P.bBetter = G1 > G0;
		Out.Add(P);
	}
	return Out;
}
