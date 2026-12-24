// Non-régression de la base des boss (module cloud « boss ») : le filtre d'attaque ajouté pour le Grand Recycleur
// (CanUseAttack, Choose avec filtre) ne change RIEN au tirage du Contremaître, les seuils de phase sont ceux de Godot,
// et le gain direct de déséquilibre (AddAmount) se comporte comme boss_stagger.gd > add_amount.
// Unreal : Automation RunTests BestSlayer.Bosses ; cloud : bash unreal/tools/cloud-tests/run.sh boss

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSBossTestData.h"
#include "Bosses/BSBossHitTag.h"
#include "Bosses/BSBossLogic.h"
#include "Combat/BSHeroCombat.h"

namespace BSBossSharedTest
{
	/**
	 * Copie mot pour mot de FBSBossAttackSelector::Choose AVANT l'ajout du filtre (commit 6bb2328) : la référence
	 * contre laquelle la nouvelle version est comparée.
	 */
	FName ReferenceChoose(FBSBossAttackSelector& Sel, FRandomStream& Rng, int32 Phase, float DistM)
	{
		const TArray<FName> Options = Sel.ReadyAttacks(Phase, DistM);
		if (Options.Num() == 0)
		{
			return NAME_None;
		}
		float Total = 0.f;
		for (const FName& Id : Options)
		{
			Total += Sel.WeightOf(Id);
		}
		float Roll = Rng.FRand() * Total;
		FName Picked = Options.Last();
		for (const FName& Id : Options)
		{
			Roll -= Sel.WeightOf(Id);
			if (Roll < 0.f)
			{
				Picked = Id;
				break;
			}
		}
		Sel.Record(Picked);
		return Picked;
	}

	/** Distance de la pioche n (m) : balaie de 0 à 20 m pour couvrir les portées min/max des attaques. */
	float DistAt(int32 N) { return static_cast<float>((N * 37) % 200) / 10.f; }
}

BS_TEST(FBSBossSelectorUnchangedTest, "BestSlayer.Bosses.SelectorUnchanged")
{
	using namespace BSBossSharedTest;
	FBSBossData Boss;
	BS_TRUE("contremaitre lu dans bosses.json", BSBossTestData::Boss(TEXT("contremaitre"), Boss));
	const FBSBossCommonData Common = BSBossTestData::Common();
	int32 Draws = 0;
	int32 Mismatches = 0;
	int32 Nones = 0;
	for (const int32 Seed : {1, 7, 42, 1234, 987654})
	{
		for (int32 Phase = 1; Phase <= 2; ++Phase)
		{
			FBSBossAttackSelector Ref(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
			FBSBossAttackSelector New3(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
			FBSBossAttackSelector New4(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
			FRandomStream RngRef(Seed), RngNew3(Seed), RngNew4(Seed);
			for (int32 n = 0; n < 200; ++n)
			{
				// Quelques ticks entre deux tirages : les recharges comptent, comme en combat.
				for (int32 t = 0; t < (n % 5) * 20; ++t)
				{
					Ref.Tick();
					New3.Tick();
					New4.Tick();
				}
				const float Dist = DistAt(n);
				const FName A = ReferenceChoose(Ref, RngRef, Phase, Dist);
				const FName B = New3.Choose(RngNew3, Phase, Dist);
				const FName C = New4.Choose(RngNew4, Phase, Dist, [](FName) { return true; });
				++Draws;
				Nones += A.IsNone() ? 1 : 0;
				if (!(A == B) || !(A == C) || RngRef.GetCurrentSeed() != RngNew3.GetCurrentSeed()
					|| RngRef.GetCurrentSeed() != RngNew4.GetCurrentSeed())
				{
					++Mismatches;
				}
			}
		}
	}
	BS_EQ("2 000 tirages comparés", Draws, 2000);
	BS_EQ("Même attaque et même flux à chaque tirage", Mismatches, 0);
	BS_TRUE("Le scénario tire vraiment des attaques", Nones < Draws / 2);
	BS_PASS;
}

// Coop : PV et seuil suivent le nombre de joueurs (bosses.json > coop) ; à un seul, rien ne change
BS_TEST(FBSBossTeamSizeTest, "BestSlayer.Bosses.Equipe")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const float Solo = FBSBossStagger(Common, 1, 0.f).GetThreshold();
	BS_TRUE("réglage lu", Common.CoopHealthPerHero > 0.f && Common.CoopStaggerPerHero > 0.f);
	BS_TRUE("solo inchangé", BSBossRules::CoopHealthMult(1, Common.CoopHealthPerHero) == 1.f
		&& FBSBossStagger(Common, 1, Common.CoopStaggerPerHero).GetThreshold() == Solo);
	BS_TRUE("jamais sous le solo", BSBossRules::CoopHealthMult(0, Common.CoopHealthPerHero) == 1.f);
	for (int32 Heroes = 2; Heroes <= 4; ++Heroes)
	{
		const float More = static_cast<float>(Heroes - 1);
		BS_NEAR("PV", BSBossRules::CoopHealthMult(Heroes, Common.CoopHealthPerHero), 1.f + Common.CoopHealthPerHero * More, 0.001f);
		BS_NEAR("seuil", FBSBossStagger(Common, Heroes, Common.CoopStaggerPerHero).GetThreshold(), Solo * (1.f + Common.CoopStaggerPerHero * More), 0.01f);
	}
	BS_PASS;
}

BS_TEST(FBSBossSelectorFilterTest, "BestSlayer.Bosses.SelectorFilter")
{
	FBSBossData Boss;
	BS_TRUE("contremaitre lu dans bosses.json", BSBossTestData::Boss(TEXT("contremaitre"), Boss));
	const FBSBossCommonData Common = BSBossTestData::Common();
	FBSBossAttackSelector Sel(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
	FRandomStream Rng(5);
	const FName Banned(TEXT("pilon"));
	int32 Seen = 0;
	for (int32 n = 0; n < 300; ++n)
	{
		Sel.Tick();
		const FName Id = Sel.Choose(Rng, 2, 3.f, [&Banned](FName A) { return !(A == Banned); });
		Seen += (Id == Banned) ? 1 : 0;
	}
	BS_EQ("Une attaque refusée par le filtre n'est jamais tirée", Seen, 0);
	// Tout refusé : aucune attaque, et le flux n'est pas consommé (comme « aucune prête »).
	const auto Before = Rng.GetCurrentSeed();
	const FName None = Sel.Choose(Rng, 2, 3.f, [](FName) { return false; });
	BS_TRUE("Tout refusé : aucune attaque", None.IsNone());
	BS_TRUE("Tout refusé : flux intact", Rng.GetCurrentSeed() == Before);
	BS_PASS;
}

BS_TEST(FBSBossPhaseThresholdsTest, "BestSlayer.Bosses.PhaseThresholds")
{
	// boss_base.gd > phase_thresholds : « phases » si la liste existe, sinon phase2_at.
	FBSBossData Contremaitre, Recycleur;
	BS_TRUE("contremaitre lu", BSBossTestData::Boss(TEXT("contremaitre"), Contremaitre));
	BS_TRUE("grand_recycleur lu", BSBossTestData::Boss(TEXT("grand_recycleur"), Recycleur));
	BS_EQ("Contremaître : un seuil (phase2_at)", Contremaitre.PhaseThresholds.Num(), 1);
	BS_NEAR("Contremaître : 50 %", Contremaitre.PhaseThresholds[0], 0.5f, 1e-6);
	BS_EQ("Recycleur : deux seuils (phases)", Recycleur.PhaseThresholds.Num(), 2);
	BS_NEAR("Recycleur : 66 %", Recycleur.PhaseThresholds[0], 0.66f, 1e-6);
	BS_NEAR("Recycleur : 33 %", Recycleur.PhaseThresholds[1], 0.33f, 1e-6);

	// Trois phases sans saut : un coup énorme s'arrête au seuil suivant.
	FBSBossPhases P(Recycleur.PhaseThresholds);
	BS_EQ("3 phases", P.PhaseCount(), 3);
	const float Max = Recycleur.Health;
	BS_NEAR("Coup de 90 % : s'arrête à 66 %", P.ClampDamage(Max, Max, Max * 0.9f), Max * 0.34f, 1.0);
	P.Advance();
	BS_NEAR("Phase 2 : s'arrête à 33 %", P.ClampDamage(Max * 0.66f, Max, Max), Max * 0.33f, 1.0);
	P.Advance();
	BS_EQ("Phase 3 = dernière", P.Phase, 3);
	BS_TRUE("Dernière phase : plus de seuil", P.NextThresholdHP(Max) < 0.f);
	BS_PASS;
}

BS_TEST(FBSBossStaggerAddAmountCloudTest, "BestSlayer.Bosses.StaggerAddAmountCloud")
{
	// GDD Boss scriptés F2 / CA-06, sur les vraies valeurs de bosses.json > stagger (seuil solo).
	const FBSBossCommonData Common = BSBossTestData::Common();
	FBSBossStagger S(Common, 1, 0.f);
	const float Threshold = S.GetThreshold();
	BS_TRUE("Seuil lu", Threshold > 0.f);
	BS_FALSE("Gain nul : rien", S.AddAmount(0.f));
	BS_FALSE("Gain négatif : rien", S.AddAmount(-5.f));
	BS_NEAR("Jauge intacte", S.GetValue(), 0.f, 1e-6);
	BS_FALSE("Moitié : pas encore plein", S.AddAmount(Threshold * 0.5f));
	BS_NEAR("Moitié de la jauge", S.GetValue(), Threshold * 0.5f, 1e-4);
	BS_TRUE("Le reste : Étourdi", S.AddAmount(Threshold));
	BS_TRUE("Étourdi", S.IsStunned());
	BS_NEAR("Jauge plafonnée au seuil", S.GetValue(), Threshold, 1e-4);
	BS_FALSE("Pas de gain direct pendant l'Étourdi", S.AddAmount(10.f));
	// Le gain direct compte comme un coup pour le délai de décroissance : rien ne baisse pendant decay_delay.
	FBSBossStagger D(Common, 1, 0.f);
	D.AddAmount(Threshold * 0.5f);
	const int32 Delay = BSBossRules::ToTicks(Common.Stagger.FindRef(TEXT("decay_delay")));
	for (int32 t = 0; t < Delay; ++t)
	{
		D.Tick();
	}
	BS_NEAR("Pas de décroissance pendant le délai", D.GetValue(), Threshold * 0.5f, 1e-4);
	D.Tick();
	BS_TRUE("Puis elle baisse", D.GetValue() < Threshold * 0.5f);
	BS_PASS;
}

// Une étiquette du Fantassin par test : même nom et même gain que boss_stagger.gd (ABSBossBase::StaggerTagOf les reprend).

BS_TEST(FBSStaggerChargeThrustTest, "BestSlayer.Bosses.Stagger.TagChargeThrust")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const FName Tag(BSHeroTags::Name(EBSHitTag::ChargeThrust));
	BS_TRUE("Étiquette Godot", Tag == FName(TEXT("estoc_charge")));
	BS_NEAR("Gain de face", S.GainFor(Tag, false), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_NEAR("Gain dans le dos", S.GainFor(Tag, true), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_PASS;
}

BS_TEST(FBSStaggerRisingSlashTest, "BestSlayer.Bosses.Stagger.TagRisingSlash")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const FName Tag(BSHeroTags::Name(EBSHitTag::RisingSlash));
	BS_TRUE("Étiquette Godot", Tag == FName(TEXT("lame_montante")));
	BS_NEAR("Gain de face", S.GainFor(Tag, false), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_NEAR("Gain dans le dos", S.GainFor(Tag, true), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_PASS;
}

BS_TEST(FBSStaggerDevourTest, "BestSlayer.Bosses.Stagger.TagDevour")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const FName Tag(BSHeroTags::Name(EBSHitTag::Devour));
	BS_TRUE("Étiquette Godot", Tag == FName(TEXT("estoc_devorant")));
	BS_NEAR("Gain de face", S.GainFor(Tag, false), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_NEAR("Gain dans le dos", S.GainFor(Tag, true), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_PASS;
}

BS_TEST(FBSStaggerBladeTest, "BestSlayer.Bosses.Stagger.TagBlade")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const FName Tag(BSHeroTags::Name(EBSHitTag::Blade));
	BS_TRUE("Étiquette Godot", Tag == FName(TEXT("blade")));
	BS_NEAR("Gain de face", S.GainFor(Tag, false), Common.Stagger.FindRef(TEXT("gain_blade")), 1e-6);
	BS_NEAR("Gain dans le dos", S.GainFor(Tag, true), Common.Stagger.FindRef(TEXT("gain_blade_back")), 1e-6);
	BS_PASS;
}

BS_TEST(FBSStaggerBladeUltTest, "BestSlayer.Bosses.Stagger.TagBladeUlt")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const FName Tag(BSHeroTags::Name(EBSHitTag::BladeUlt));
	BS_TRUE("Étiquette Godot", Tag == FName(TEXT("blade_ult")));
	BS_NEAR("Gain de face", S.GainFor(Tag, false), Common.Stagger.FindRef(TEXT("gain_blade")), 1e-6);
	BS_NEAR("Gain dans le dos", S.GainFor(Tag, true), Common.Stagger.FindRef(TEXT("gain_blade_back")), 1e-6);
	BS_PASS;
}

// Coups des trois autres héros : le paquet porte Tag = Combo et l'étiquette Godot dans TagName. Le gain vient de
// bosses.json > stagger > tag_gains ; avec l'énumération seule, il retombait au gain normal.

BS_TEST(FBSStaggerBrecheTest, "BestSlayer.Bosses.Stagger.HeroBreche")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	for (const TCHAR* Tag : {TEXT("remparts"), TEXT("remparts_charges")})
	{
		const float* Gain = Common.StaggerTagGains.Find(FName(Tag));
		BS_TRUE("Gain présent dans bosses.json", Gain != nullptr);
		BS_NEAR("Gain des remparts", S.GainFor(BSBossHitTag::Of(FName(Tag), EBSHitTag::Combo), false), *Gain, 1e-6);
		BS_TRUE("Plus qu'un coup normal", *Gain > Common.Stagger.FindRef(TEXT("gain_normal")));
	}
	BS_PASS;
}

BS_TEST(FBSStaggerSevereTest, "BestSlayer.Bosses.Stagger.HeroSevere")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	for (const TCHAR* Tag : {TEXT("braise"), TEXT("detonation_braise")})
	{
		const float* Gain = Common.StaggerTagGains.Find(FName(Tag));
		BS_TRUE("Gain présent dans bosses.json", Gain != nullptr);
		BS_NEAR("Gain du sceau", S.GainFor(BSBossHitTag::Of(FName(Tag), EBSHitTag::Combo), false), *Gain, 1e-6);
		BS_TRUE("Plus qu'un coup normal", *Gain > Common.Stagger.FindRef(TEXT("gain_normal")));
	}
	BS_PASS;
}

BS_TEST(FBSStaggerDemain9Test, "BestSlayer.Bosses.Stagger.HeroDemain9")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	for (const TCHAR* Tag : {TEXT("aller"), TEXT("retour"), TEXT("retour_marque")})
	{
		const float* Gain = Common.StaggerTagGains.Find(FName(Tag));
		BS_TRUE("Gain présent dans bosses.json", Gain != nullptr);
		BS_NEAR("Gain de l'aller-retour", S.GainFor(BSBossHitTag::Of(FName(Tag), EBSHitTag::Combo), false), *Gain, 1e-6);
		BS_TRUE("Plus qu'un coup normal", *Gain > Common.Stagger.FindRef(TEXT("gain_normal")));
	}
	BS_PASS;
}

BS_TEST(FBSStaggerFantassinUnchangedTest, "BestSlayer.Bosses.Stagger.HeroFantassinUnchanged")
{
	// Gains du Fantassin avant la priorité à l'étiquette du paquet, coup par coup : finisher, lames, le reste normal.
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const float Normal = Common.Stagger.FindRef(TEXT("gain_normal"));
	for (uint8 I = 0; I <= static_cast<uint8>(EBSHitTag::RustBurst); ++I)
	{
		const EBSHitTag Kind = static_cast<EBSHitTag>(I);
		const bool bBlade = Kind == EBSHitTag::Blade || Kind == EBSHitTag::BladeUlt;
		const float Front = Kind == EBSHitTag::Finisher ? Common.Stagger.FindRef(TEXT("gain_finisher"))
			: bBlade ? Common.Stagger.FindRef(TEXT("gain_blade")) : Normal;
		const float Back = bBlade ? Common.Stagger.FindRef(TEXT("gain_blade_back")) : Front;
		const FName Named = BSBossHitTag::Of(FName(BSHeroTags::Name(Kind)), Kind); // paquet du composant
		const FName Bare = BSBossHitTag::Of(FName(), Kind);                        // paquet sans étiquette
		BS_NEAR("De face", S.GainFor(Named, false), Front, 1e-6);
		BS_NEAR("Dans le dos", S.GainFor(Named, true), Back, 1e-6);
		BS_NEAR("Sans étiquette : pareil", S.GainFor(Bare, false), Front, 1e-6);
	}
	// Orbe renvoyé (BSEnemyProjectile) : l'étiquette passe devant la nature du coup
	BS_NEAR("Orbe renvoyé", S.GainFor(BSBossHitTag::Of(FName(TEXT("reflect")), EBSHitTag::Combo), false),
		Common.Stagger.FindRef(TEXT("gain_reflect")), 1e-6);
	BS_PASS;
}

BS_TEST(FBSStaggerRustBurstTest, "BestSlayer.Bosses.Stagger.TagRustBurst")
{
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossStagger S(Common, 1, 0.f);
	const FName Tag(BSHeroTags::Name(EBSHitTag::RustBurst));
	BS_TRUE("Étiquette Godot", Tag == FName(TEXT("rust_burst")));
	BS_NEAR("Gain de face", S.GainFor(Tag, false), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_NEAR("Gain dans le dos", S.GainFor(Tag, true), Common.Stagger.FindRef(TEXT("gain_normal")), 1e-6);
	BS_PASS;
}

#endif
