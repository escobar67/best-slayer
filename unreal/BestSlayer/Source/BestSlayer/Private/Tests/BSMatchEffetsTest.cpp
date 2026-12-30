// Mutateurs, Uniques et transformations d'une partie (BestSlayer.MatchEffets.*), sur les vraies données du jeu et contre
// les sorties du vrai Godot. Cloud : bash unreal/tools/cloud-tests/run.sh match_effets

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSMatchEffetsGolden.h"
#include "BSMatchTestData.h"

#include "Match/BSMatchLoot.h"
#include "Match/BSMatchShow.h"
#include "Progression/BSProgressionNum.h"
#include "Progression/BSRunProgression.h"
#include "Vfx/BSVfxTypes.h"

#include <cmath>

namespace BSMatchEffetsTestUtil
{
	/** Partie d'un héros, branchée comme ABSMatchDirector le fait. */
	struct FShow
	{
		FBSFlatJson Items, Progression, Currencies, Mutators, StatsJson, Forge;
		FBSProgressionData Data;
		FBSHeroStats Stats;
		FBSMatchLoot Loot;
		TArray<FString> Errors;
		bool bOk = false;

		FShow()
		{
			BSMatchTestData::Load(TEXT("loot_items.json"), Items);
			BSMatchTestData::Load(TEXT("progression.json"), Progression);
			BSMatchTestData::Load(TEXT("currencies.json"), Currencies);
			BSMatchTestData::Load(TEXT("mutators.json"), Mutators);
			BSMatchTestData::Load(TEXT("stats.json"), StatsJson);
			BSMatchTestData::Load(TEXT("forge.json"), Forge);
			bOk = Data.Load(Items, Progression, Currencies, Mutators, StatsJson, Errors) && Loot.Load(Items, Forge, StatsJson, Errors);
			Stats.LoadCatalog(StatsJson);
		}
	};

	inline FString Number(double V) { return FString::FromInt(BSProgressionNum::Round(V)); }

	/** Même écriture que `_card` du script de référence. */
	inline FString Card(const FBSItemDef& Item)
	{
		if (!Item.IsUnique()) { return Item.Id; }
		FString Line;
		for (const FBSItemStat& S : Item.Stats) { Line = Line + (Line.IsEmpty() ? TEXT("") : TEXT("+")) + S.Key + TEXT("=") + Number(S.Value * 100.0); }
		return Item.Id + TEXT("/") + Item.Name + TEXT("/") + Item.Special + TEXT("/") + Line;
	}

	inline FBSItemDef Piece(const TCHAR* Id, const TCHAR* Family)
	{
		FBSItemDef D;
		D.Id = Id;
		D.Rarity = TEXT("commun");
		D.Family = Family;
		return D;
	}
}

BS_TEST(FBSMatchEffetsGoldenTest, "BestSlayer.MatchEffets.GoldenUniques")
{
	using namespace BSMatchEffetsTestUtil;
	int32 Uniques = 0;
	int32 Wins = 0;
	for (const BSMatchEffetsGolden::FRun& G : BSMatchEffetsGolden::Runs)
	{
		FShow Show;
		BS_TRUE("données lues", Show.bOk);
		FBSRunProgression Run(Show.Data);
		Run.Begin(static_cast<uint64>(G.Seed), TEXT("debordement")); // sans mutateur
		Show.Loot.Begin(Run, G.Hero);
		Run.AddPlayer(1, G.Hero);
		Run.AttachStats(1, &Show.Stats);
		FString Offers, Gained;
		int32 At = 0;
		Run.Events.ItemTaken = [&](int32, const FBSItemDef& Item)
		{
			for (const FBSTransformationDef& T : Show.Loot.Take(Item, Show.Stats))
			{
				Gained = Gained + (Gained.IsEmpty() ? TEXT("") : TEXT(",")) + FString::FromInt(At) + TEXT(":") + T.Id;
				++Wins;
			}
		};
		for (At = 0; At < 30; ++At)
		{
			const int32 Offer = Run.OpenOffer(1, At % 6 == 5);
			const TArray<FBSItemDef> Cards = Run.Offers().Find(Offer)->Cards;
			int32 Pick = At % 3;
			for (int32 i = Cards.Num() - 1; i >= 0; --i)
			{
				if (Cards[i].IsUnique()) { Pick = i; ++Uniques; }
			}
			for (int32 i = 0; i < Cards.Num(); ++i) { Offers = Offers + (i > 0 ? TEXT(",") : (At > 0 ? TEXT(";") : TEXT(""))) + Card(Cards[i]); }
			Run.Choose(1, Offer, Pick);
		}
		BS_TRUE("mêmes offres et mêmes Uniques que Godot", Offers == FString(G.Offers));
		BS_TRUE("mêmes transformations, au même moment", Gained == FString(G.Gained));
		FString End;
		for (const TCHAR* Name : {TEXT("max_health"), TEXT("damage_mult"), TEXT("move_speed_mult"), TEXT("crit_chance"), TEXT("luck"), TEXT("armor"), TEXT("attack_speed_mult")})
		{
			End = End + (End.IsEmpty() ? TEXT("") : TEXT(",")) + Name + TEXT("=") + Number(static_cast<double>(Show.Stats.Get(Name)) * 1000.0);
		}
		BS_TRUE("mêmes stats en fin de partie", End == FString(G.Stats));
	}
	BS_TRUE("les parties de référence contiennent des Uniques", Uniques >= 8);
	BS_TRUE("et des transformations", Wins >= 16);
	BS_PASS;
}

BS_TEST(FBSMatchEffetsOnceTest, "BestSlayer.MatchEffets.TroisiemeObjetUneSeuleFois")
{
	using namespace BSMatchEffetsTestUtil;
	FShow Show;
	FBSRunProgression Run(Show.Data);
	Run.Begin(12, TEXT("debordement"));
	Show.Loot.Begin(Run, TEXT("severe"));
	const float Before = Show.Stats.Get(TEXT("max_health"));
	BS_EQ("premier objet : rien", Show.Loot.Take(Piece(TEXT("a"), TEXT("vitalite")), Show.Stats).Num(), 0);
	BS_EQ("deuxième : rien", Show.Loot.Take(Piece(TEXT("a"), TEXT("vitalite")), Show.Stats).Num(), 0);
	BS_TRUE("la carte suivante l'annonce", Show.Loot.GetInventory().CardProgress(Piece(TEXT("b"), TEXT("vitalite"))).bCompletes);
	const TArray<FBSTransformationDef> Third = Show.Loot.Take(Piece(TEXT("b"), TEXT("vitalite")), Show.Stats);
	BS_EQ("troisième : une transformation", Third.Num(), 1);
	BS_TRUE("Colosse", Third[0].Id == TEXT("colosse") && Third[0].Special == TEXT("vampire_kill") && !Third[0].bAwakening);
	BS_NEAR("ses 30 PV sont posés", Show.Stats.Get(TEXT("max_health")) - Before, 30.f, 0.01f);
	BS_NEAR("corps agrandi", Show.Loot.BodyScale(), 1.06f, 0.001f);
	for (int32 i = 0; i < 6; ++i) { BS_EQ("plus jamais", Show.Loot.Take(Piece(TEXT("c"), TEXT("vitalite")), Show.Stats).Num(), 0); }
	BS_NEAR("ni ses PV", Show.Stats.Get(TEXT("max_health")) - Before, 30.f, 0.01f);
	Show.Loot.Begin(Run, TEXT("severe"));
	BS_EQ("nouvelle partie : compte remis à zéro", Show.Loot.Take(Piece(TEXT("a"), TEXT("vitalite")), Show.Stats).Num(), 0);
	BS_PASS;
}

BS_TEST(FBSMatchEffetsMutatorsTest, "BestSlayer.MatchEffets.CinqMutateurs")
{
	using namespace BSMatchEffetsTestUtil;
	FShow Show;
	FBSRunProgression Run(Show.Data);
	Run.Begin(12, TEXT("tranche"));
	BS_EQ("un mutateur par partie en tranche", Run.Mutators().Active().Num(), 1);
	Run.AddPlayer(1, TEXT("severe"));
	Run.AttachStats(1, &Show.Stats);
	const auto Play = [&](const TCHAR* Id) { Run.SetMutators({FString(Id)}); };
	Run.SetMutators({});
	const float Dash = Show.Stats.Get(TEXT("dash_cooldown_mult"));
	const float Taken = Show.Stats.Get(TEXT("damage_taken_mult"));

	Play(TEXT("gravite_lunaire"));
	BS_NEAR("gravité de moitié", Show.Stats.Get(TEXT("gravity_mult")), 0.5f, 0.001f);
	Play(TEXT("sang_chaud"));
	BS_NEAR("gravité rendue", Show.Stats.Get(TEXT("gravity_mult")), 1.f, 0.001f);
	BS_NEAR("dégâts subis", Show.Stats.Get(TEXT("damage_taken_mult")) - Taken, 0.5f, 0.001f);
	const float Pct = static_cast<float>(Run.Mutators().Hook(TEXT("on_kill_heal_pct"), 0.0));
	BS_NEAR("2 PV rendus par élimination", FBSMutatorSet::KillHeal(50.f, 100.f, Pct), 52.f, 0.001f);
	BS_NEAR("un mort reste mort", FBSMutatorSet::KillHeal(0.f, 100.f, Pct), 0.f, 0.001f);
	Play(TEXT("cadence_folle"));
	BS_NEAR("recharge du dash", Show.Stats.Get(TEXT("dash_cooldown_mult")) / Dash, 0.6f, 0.001f);
	FBSHeroStats Foe;
	Foe.LoadCatalog(Show.StatsJson);
	BS_NEAR("ennemis aussi", Run.Mutators().EnemyEffect(Foe).AttackCooldownMult, 0.6f, 0.001f);
	Play(TEXT("double_boss"));
	BS_NEAR("deux boss", static_cast<float>(Run.Mutators().Hook(TEXT("boss_count"), 1.0)), 2.f, 0.001f);
	BS_NEAR("à 60 % de leurs PV", static_cast<float>(Run.Mutators().Hook(TEXT("boss_health_mult"), 1.0)), 0.6f, 0.001f);
	Play(TEXT("nuit_neon"));
	BS_TRUE("nuit demandée", Run.Mutators().HasHook(TEXT("neon_night")));
	for (const FBSMutatorDef& M : Show.Data.Mutators.Mutators) { BS_TRUE("bannière complète", !M.Label.IsEmpty() && !M.Description.IsEmpty()); }
	BS_PASS;
}

BS_TEST(FBSMatchEffetsNightTest, "BestSlayer.MatchEffets.NuitNeon")
{
	using namespace BSMatchEffetsTestUtil;
	FShow Show;
	FBSMatchNightTuning Night;
	Night.Load(Show.Mutators);
	BS_NEAR("soleil", FBSMatchNightTuning::At(Night.SunMult, 1.f), 0.4f, 0.001f);
	BS_NEAR("rien au départ du fondu", FBSMatchNightTuning::At(Night.SunMult, 0.f), 1.f, 0.001f);
	BS_NEAR("portée en cm", Night.EnemyGlowRangeCm, 500.f, 0.01f);
	BS_NEAR("ambiante voulue si le ciel n'est pas capté", Night.SkyLightMult(1.f, 1.f), 0.75f, 0.001f);
	BS_NEAR("même ambiante quand la capture s'assombrit", Night.SkyLightMult(1.f, 0.4f) * 0.4f, 0.75f, 0.001f);
	BS_NEAR("un ennemi au repos luit encore", Night.EnemyGlow(0.f), 1.6f * 0.35f, 0.001f);
	BS_NEAR("plein quand il prépare son coup", Night.EnemyGlow(1.f), 1.6f, 0.001f);

	FBSMatchLampPool Pool(2);
	for (int32 i = 0; i < 30; ++i) { Pool.Tick({7, 8, 9}, 1.f / 30.f); }
	BS_TRUE("les deux plus proches", Pool.Get()[0].Id == 7 && Pool.Get()[1].Id == 8 && Pool.Get()[0].Level > 0.99f);
	Pool.Tick({8, 7}, 1.f / 30.f);
	BS_TRUE("un changement d'ordre ne déplace pas les lampes", Pool.Get()[0].Id == 7 && Pool.Get()[0].Level > 0.99f);
	Pool.Tick({8, 9}, 1.f / 30.f);
	BS_TRUE("un départ s'éteint en fondu", Pool.Get()[0].Id == 7 && Pool.Get()[0].Level > 0.8f && Pool.Get()[0].bLeaving);
	for (int32 i = 0; i < 30; ++i) { Pool.Tick({8, 9}, 1.f / 30.f); }
	BS_TRUE("puis la lampe sert au suivant", Pool.Get()[0].Id == 9);
	BS_PASS;
}

BS_TEST(FBSMatchEffetsAuraTest, "BestSlayer.MatchEffets.Aura")
{
	FBSMatchAura Aura;
	Aura.Add(FLinearColor(1.f, 0.f, 0.f));
	Aura.Add(FLinearColor(0.f, 0.f, 1.f));
	FVector Feet(0.0, 0.0, 0.0);
	for (int32 i = 0; i < 180; ++i) { Aura.Tick(1.f / 60.f, Feet, true); }
	FBSVfxMesh Glow;
	const FVector Eye(-600.0, 0.0, 200.0);
	Aura.Draw(Glow, Eye, 6.f);
	BS_TRUE("les deux transformations brillent", Glow.Vertices.Num() > 18 * 2 * 3 * 4);
	bool bFinite = true;
	bool bNear = true;
	for (const FVector& V : Glow.Vertices)
	{
		bFinite = bFinite && std::isfinite(V.X) && std::isfinite(V.Y) && std::isfinite(V.Z);
		bNear = bNear && std::hypot(V.X, V.Y) < 200.0 && V.Z > -5.0 && V.Z < 420.0;
	}
	BS_TRUE("positions finies", bFinite);
	BS_TRUE("autour du corps", bNear);
	BS_NEAR("lueur du mélange", Aura.LightColor().R, 0.5f, 0.001f);
	BS_TRUE("lueur allumée", Aura.LightEnergy() > 0.8f);
	for (int32 i = 0; i < 240; ++i) { Aura.Tick(1.f / 60.f, Feet, false); }
	FBSVfxMesh Dark;
	Aura.Draw(Dark, Eye, 6.f);
	BS_EQ("héros à terre : plus de braises", Dark.Vertices.Num(), 0);
	BS_NEAR("ni de lueur", Aura.LightEnergy(), 0.f, 0.001f);
	// Lueur du Foyer : plus discrète qu'une transformation, changée ou retirée sans toucher à celles de la partie
	const auto Seen = [&Eye, &Feet](FBSMatchAura& A)
	{
		for (int32 i = 0; i < 180; ++i) { A.Tick(1.f / 60.f, Feet, true); }
		FBSVfxMesh Out;
		A.Draw(Out, Eye, 6.f);
		return Out.Vertices.Num();
	};
	FBSMatchAura Form;
	Form.Add(FLinearColor(1.f, 0.f, 0.f));
	FBSMatchAura Glow1;
	Glow1.Wear({FLinearColor(0.f, 1.f, 0.f)});
	const int32 Quiet = Seen(Glow1);
	BS_TRUE("la lueur portée se voit, moitié moins qu'une transformation", Quiet > 0 && Quiet * 10 <= Seen(Form) * 6 && Glow1.LightEnergy() < 0.6f);
	Glow1.Add(FLinearColor(1.f, 0.f, 0.f));
	Glow1.Wear({});
	BS_EQ("retirée, la transformation reste", Glow1.Num(), 1);
	BS_NEAR("à sa couleur", Glow1.LightColor().R, 1.f, 0.001f);
	BS_PASS;
}

#endif
