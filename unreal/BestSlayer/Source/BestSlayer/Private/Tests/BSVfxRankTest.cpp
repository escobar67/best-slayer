// Étages de lecture des effets (audit V9) : danger, coup fort, ambiance. Cloud : unreal/tools/cloud-tests/run.sh vfx.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxSim.h"

namespace BSVfxRankKit
{
	const FVector Ahead(1, 0, 0);
	const FVector Origin(0, 0, 0);

	bool Load(FBSVfxConfig& C)
	{
		FBSVfxSources S;
		TArray<FString> Errors;
		return BSVfxTestData::LoadAll(S) && C.Load(S, Errors) && Errors.Num() == 0;
	}

	/** Énergie moyenne des sommets dessinés : ce que l'œil reçoit de l'effet. */
	float Drawn(FBSVfxSim& Sim)
	{
		FBSVfxMesh Glow, Dust, Solid;
		Sim.Build(FVector(-560, 60, 330), Glow, Dust, Solid);
		double Sum = 0.0;
		for (const FLinearColor& Tint : Glow.Colors) { Sum += Tint.A; }
		return static_cast<float>(Sum);
	}

	/** Plus grande étendue des formes jouées, en cm. */
	float Span(const FBSVfxSim& Sim)
	{
		FVector Low(1.0e9, 1.0e9, 1.0e9);
		FVector High(-1.0e9, -1.0e9, -1.0e9);
		const auto Take = [&Low, &High](const FVector& P)
		{
			Low = FVector(FMath::Min(Low.X, P.X), FMath::Min(Low.Y, P.Y), FMath::Min(Low.Z, P.Z));
			High = FVector(FMath::Max(High.X, P.X), FMath::Max(High.Y, P.Y), FMath::Max(High.Z, P.Z));
		};
		for (const FBSVfxTongue& T : Sim.GetTongues()) { Take(T.Base); Take(T.Base + FVector(0, 0, T.HeightCm)); }
		for (const FBSVfxSpear& L : Sim.GetSpears()) { Take(L.From); Take(L.From + L.Dir * static_cast<double>(L.LengthCm)); }
		for (const FBSVfxSpike& P : Sim.GetSpikes()) { Take(P.Base); Take(P.Base + P.Dir * static_cast<double>(P.HeightCm)); }
		for (const FBSVfxBlade& B : Sim.GetBlades())
		{
			for (int32 I = -4; I <= 4; ++I) { Take(B.Center + BSVfxMath::Yaw(B.Dir, B.HalfDeg * static_cast<float>(I) / 4.f) * static_cast<double>(B.R1)); }
		}
		return static_cast<float>(FMath::Max(High.X - Low.X, FMath::Max(High.Y - Low.Y, High.Z - Low.Z)));
	}

	/** Largeur (cm) de la plus grosse forme lumineuse : le volume du coup. */
	float Thickest(const FBSVfxSim& Sim)
	{
		float Most = 0.f;
		for (const FBSVfxTongue& T : Sim.GetTongues()) { Most = FMath::Max(Most, T.RadiusCm * 2.f); }
		for (const FBSVfxSpear& L : Sim.GetSpears()) { Most = FMath::Max(Most, L.WidthCm); }
		for (const FBSVfxBlade& B : Sim.GetBlades()) { Most = FMath::Max(Most, B.WidthCm); }
		return Most;
	}

	template <typename FPlay>
	FBSVfxSim Played(const FBSVfxConfig& C, FPlay Play)
	{
		FBSVfxSim Sim;
		Sim.Budget = C.Budget;
		Play(Sim, C);
		return Sim;
	}
}

BS_TEST(FBSVfxRankQuietTest, "BestSlayer.Vfx.Etages.AmbianceBaisseePresDuDanger")
{
	using namespace BSVfxRankKit;
	FBSVfxConfig C;
	BS_TRUE("Réglages", Load(C));
	BS_NEAR("Moitié de lumière", C.Budget.QuietShare, 0.5f, 0.001f);
	BS_NEAR("À moins de 4 m", C.Budget.QuietCm, 400.f, 0.1f);
	const auto Light = [&C](bool bItem, double DangerX, bool bRule)
	{
		FBSVfxSim Sim;
		Sim.Budget = C.Budget;
		if (!bRule) { Sim.Budget.QuietShare = 1.f; }
		if (DangerX >= 0.0) { Sim.SetDangers([DangerX](const FVector& P) { return static_cast<float>(FMath::Abs(P.X - DangerX)); }); }
		for (int32 I = 0; I < 12; ++I) { Sim.BeginFrame(); Sim.Step(1.f / 60.f); }
		if (bItem) { BSVfxRecipes::ItemBurst(Sim, C, Origin, 120.f, FLinearColor(1.f, .4f, .2f), 1.f); }
		else { BSVfxRecipes::SevereHit(Sim, C, FVector(0, 0, 90), Ahead, true); }
		for (int32 I = 0; I < 5; ++I) { Sim.BeginFrame(); Sim.Step(1.f / 60.f); }
		return Drawn(Sim);
	};
	const float Calm = Light(true, -1.0, true);
	BS_TRUE("L'objet éclaire", Calm > 1.f);
	const float Near = Light(true, 60.0, true) / Calm;
	BS_TRUE("Objet collé au danger : la moitié", Near > 0.42f && Near < 0.6f);
	BS_NEAR("Objet à 9 m du danger : intact", Light(true, 900.0, true) / Calm, 1.f, 0.01f);
	BS_NEAR("Règle absente : intact", Light(true, 60.0, false) / Calm, 1.f, 0.01f);
	BS_NEAR("Coup fort au même endroit : intact", Light(false, 60.0, true) / Light(false, -1.0, true), 1.f, 0.01f);
	BS_PASS;
}

BS_TEST(FBSVfxRankBudgetTest, "BestSlayer.Vfx.Etages.DangerJamaisEvince")
{
	using namespace BSVfxRankKit;
	FBSVfxConfig C;
	BS_TRUE("Réglages", Load(C));
	FBSVfxSim Sim;
	Sim.Budget = C.Budget;
	{
		const FBSVfxTierScope Threat(Sim, EBSVfxTier::Danger);
		for (int32 I = 0; I < 6; ++I)
		{
			FBSVfxSpear L;
			L.From = FVector(100.0 * I, 0, 0);
			L.Life = 5.f;
			Sim.Add(L);
		}
	}
	for (int32 I = 0; I < 60; ++I)
	{
		BSVfxRecipes::ItemWhirl(Sim, C, Origin, 300.f, FLinearColor(.3f, .6f, 1.f));
		BSVfxRecipes::DemainKick(Sim, C, Origin, Ahead, I % 3, true);
	}
	int32 Threats = 0, Strikes = 0;
	for (const FBSVfxSpear& L : Sim.GetSpears()) { Threats += L.Tier == EBSVfxTier::Danger ? 1 : 0; Strikes += L.Tier == EBSVfxTier::Strike ? 1 : 0; }
	BS_TRUE("Le budget est plein", Sim.GetSpears().Num() == Sim.Budget.Spears);
	BS_TRUE("Les six dangers sont tous là", Threats == 6);
	BS_TRUE("Le reste va d'abord aux coups forts", Strikes >= Sim.Budget.Spears - 6 - 24);
	BS_PASS;
}

BS_TEST(FBSVfxRankHeavyTest, "BestSlayer.Vfx.Etages.CoupsFortsOntDuCorps")
{
	using namespace BSVfxRankKit;
	FBSVfxConfig C;
	BS_TRUE("Réglages", Load(C));
	FBSVfxConfig Old = C;
	Old.FantassinHeavy = Old.SevereHeavy = Old.BrecheHeavy = Old.DemainHeavy = FBSVfxHeavy();
	const auto Kick = [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::DemainKick(S, K, Origin, Ahead, 2, true); };
	const auto Fire = [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::SevereHit(S, K, FVector(0, 0, 90), Ahead, true); };
	const auto Cut = [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::FantassinFinisher(S, K, Origin, Ahead, 320.f); };
	const auto Slam = [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::BrecheHit(S, K, Origin, Ahead, true); };
	BS_NEAR("Demain-9 avant : lame de 39 cm", Thickest(Played(Old, Kick)), 39.f, 0.5f);
	BS_TRUE("Demain-9 après : au moins 60 cm", Thickest(Played(C, Kick)) >= 60.f);
	BS_NEAR("Sévère avant : flamme de 32 cm", Thickest(Played(Old, Fire)), 32.f, 0.5f);
	BS_TRUE("Sévère après : au moins 60 cm", Thickest(Played(C, Fire)) >= 60.f);
	BS_NEAR("Fantassin avant : éclats de 17 cm", Thickest(Played(Old, Cut)), 17.f, 0.5f);
	BS_TRUE("Fantassin après : au moins 80 cm", Thickest(Played(C, Cut)) >= 80.f);
	BS_TRUE("Brèche avant : aucune dalle au coup fort", Played(Old, Slam).GetSpikes().Num() == 0);
	BS_TRUE("Brèche après : un pan de cinq dalles", Played(C, Slam).GetSpikes().Num() >= 5);
	// Bref : aucune forme du coup fort ne reste plus d'un tiers de seconde
	const FBSVfxSim Brief = Played(C, Kick);
	for (const FBSVfxSpear& L : Brief.GetSpears()) { BS_TRUE("Coup bref", L.DelayS + L.Life <= 0.34f); }
	BS_PASS;
}

BS_TEST(FBSVfxRankUltimateTest, "BestSlayer.Vfx.Etages.UltimesTroisFoisPlusGrands")
{
	using namespace BSVfxRankKit;
	FBSVfxConfig C;
	BS_TRUE("Réglages", Load(C));
	const float Demain = Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::DemainUltimate(S, K, Origin, 0.f); }))
		/ Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::DemainKick(S, K, Origin, Ahead, 0, false); }));
	const float Severe = Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::SevereWave(S, K, Origin, Ahead, 1050.f, 33.f, .34f, false); }))
		/ Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::SevereHit(S, K, Origin, Ahead, false); }));
	const float Fantassin = Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::FantassinStormRelease(S, K, Origin, Origin, 8); }))
		/ Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::FantassinReturnSlash(S, K, FVector(0, 0, 115), Ahead, 240.f, 60.f, 1.f, 20.f); }));
	const float Breche = Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::BrecheDisc(S, K, Origin, Ahead, 830.f, .48f, 1.f); BSVfxRecipes::BrecheCitadelWalls(S, K, Origin, Ahead, 830.f, .48f); }))
		/ Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::BrecheSwing(S, K, Origin, Ahead, 0); }));
	BS_TRUE("Demain-9 : trois aiguilles", Demain >= 3.f);
	BS_TRUE("Sévère : la couronne", Severe >= 3.f);
	BS_TRUE("Fantassin : les mâchoires", Fantassin >= 3.f);
	BS_TRUE("Brèche : la citadelle", Breche >= 3.f);
	// La vague de Sévère reste dans la zone qui touche : ses pointes ne dépassent pas la portée
	const FBSVfxSim Crown = Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::SevereWave(S, K, Origin, Ahead, 1050.f, 33.f, .34f, false); });
	for (const FBSVfxTongue& T : Crown.GetTongues())
	{
		BS_TRUE("Pointe dans la portée", FMath::Sqrt(T.Base.X * T.Base.X + T.Base.Y * T.Base.Y) <= 1050.0);
	}
	BS_PASS;
}
