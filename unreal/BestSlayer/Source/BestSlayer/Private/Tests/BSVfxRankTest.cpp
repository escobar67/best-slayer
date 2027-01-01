// Étages de lecture des effets (audit V9) : danger, coup fort, ambiance. Cloud : unreal/tools/cloud-tests/run.sh vfx.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Vfx/BSSoftLamp.h"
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
	BS_NEAR("Un cinquième de lumière", C.Budget.QuietShare, 0.2f, 0.001f);
	BS_NEAR("À moins de 5 m", C.Budget.QuietCm, 500.f, 0.1f);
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
	BS_TRUE("Objet collé au danger : il s'efface sans disparaître", Near > 0.04f && Near < 0.3f);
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
	// Particules : un nuage de danger, puis trois fois le plafond en ambiance et en coups
	FBSVfxSim Cloud;
	Cloud.Budget = C.Budget;
	const FBSVfxEmit Many = [] { FBSVfxEmit E; E.Count = 60; return E; }();
	{
		const FBSVfxTierScope Threat(Cloud, EBSVfxTier::Danger);
		Cloud.Burst(C.Bursts.Embers, Many, Origin, Ahead, FLinearColor(1.f, .1f, .05f));
	}
	const int32 Omens = Cloud.CountParticles(EBSVfxTier::Danger);
	BS_TRUE("Le danger a ses braises", Omens > 20);
	for (int32 I = 0; I < 3 * C.Budget.Particles / 60; ++I)
	{
		const FBSVfxTierScope Other(Cloud, I % 2 ? EBSVfxTier::Ambient : EBSVfxTier::Strike);
		Cloud.Burst(C.Bursts.Embers, Many, Origin, Ahead, FLinearColor(.2f, .5f, 1.f));
	}
	BS_EQ("Aucune braise de danger évincée", Cloud.CountParticles(EBSVfxTier::Danger), Omens);
	BS_TRUE("Les coups passent avant l'ambiance", Cloud.CountParticles(EBSVfxTier::Strike) > 4 * Cloud.CountParticles(EBSVfxTier::Ambient));
	// Lampes : le danger d'abord, même plus faible
	TArray<FBSVfxLight> Lamps;
	const auto Lamp = [&Lamps](EBSVfxTier Tier, float Energy) { FBSVfxLight L; L.Tier = Tier; L.Energy = Energy; L.Life = 1.f; L.Rise = 0.f; Lamps.Add(L); };
	Lamp(EBSVfxTier::Ambient, 9.f);
	Lamp(EBSVfxTier::Strike, 5.f);
	Lamp(EBSVfxTier::None, 8.f);
	Lamp(EBSVfxTier::Danger, 1.f);
	Lamp(EBSVfxTier::Danger, 2.f);
	FBSVfxSim::RankLights(Lamps);
	BS_TRUE("Lampes : dangers, puis coups, puis ambiance", Lamps[0].Energy == 2.f && Lamps[1].Energy == 1.f && Lamps[2].Energy == 8.f && Lamps[3].Energy == 5.f && Lamps[4].Energy == 9.f);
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
	const float Fantassin = Span(Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::FantassinStormRelease(S, K, Origin, Origin, Ahead, 8); }))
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

BS_TEST(FBSVfxRankSightTest, "BestSlayer.Vfx.Etages.UltimeNeCacheNiEnnemiNiDanger")
{
	using namespace BSVfxRankKit;
	FBSVfxConfig C;
	BS_TRUE("Réglages", Load(C));
	// Caméra de jeu : 3,9 m derrière, 1,1 m à droite, regard 10° plus bas. Trente ennemis de 5 à 20 m, un danger au sol à 11 m
	FBSVfxSight Sight;
	Sight.Eye = FVector(-384, 110, 228);
	for (int32 I = 0; I < 30; ++I)
	{
		const FVector D = BSVfxMath::Yaw(Ahead, -48.f + 96.f * BSVfxMath::Hash(I, 5));
		Sight.Points.Add(D * static_cast<double>(FMath::Lerp(500.f, 2000.f, BSVfxMath::Hash(I, 6))) + FVector(0, 0, 100));
	}
	Sight.Points.Add(FVector(1100, 150, 0));
	const auto Hidden = [&](const FBSVfxSim& Sim)
	{
		int32 N = 0;
		for (const FVector& Point : Sight.Points)
		{
			bool bLost = false;
			for (const FBSVfxSpike& Wall : Sim.GetSpikes()) { bLost = bLost || (Wall.bSolid && Sight.Hides(Wall, Point)); }
			N += bLost ? 1 : 0;
		}
		return N;
	};
	const auto Under = [&](const FBSVfxSight& Seen, auto Play)
	{
		FBSVfxSim Sim;
		Sim.Budget = C.Budget;
		Sim.Sight = Seen;
		Play(Sim, C);
		return Sim;
	};
	const auto Citadel = [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::BrecheCitadelWalls(S, K, Origin, Ahead, 830.f, .48f); };
	const FBSVfxSim Blind = Under(FBSVfxSight(), Citadel), Open = Under(Sight, Citadel);
	BS_TRUE("Sans la règle, les pans cachent une partie de la horde", Hidden(Blind) >= 5);
	BS_EQ("Avec elle, tout reste visible", Hidden(Open), 0);
	int32 Tall = 0;
	for (const FBSVfxSpike& Wall : Open.GetSpikes())
	{
		BS_TRUE("Un pan baissé fait 1,4 m au plus", Wall.HeightCm <= 140.f || Sight.LowestOver(Wall) < 0.f || Sight.LowestOver(Wall) >= Wall.HeightCm);
		Tall += Wall.HeightCm > 200.f ? 1 : 0;
	}
	BS_TRUE("La citadelle garde des tours hautes là où rien n'est caché", Tall >= 5);
	const FBSVfxSim Needles = Under(Sight, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::DemainUltimate(S, K, Origin, 0.f); });
	const FBSVfxSim Crown = Under(Sight, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::SevereWave(S, K, Origin, Ahead, 1050.f, 33.f, .34f, false); });
	const FBSVfxSim Jaws = Under(Sight, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::FantassinStormRelease(S, K, Origin, Origin, Ahead, 8); });
	BS_EQ("Demain-9", Hidden(Needles), 0);
	BS_EQ("Sévère", Hidden(Crown), 0);
	BS_EQ("Fantassin", Hidden(Jaws), 0);
	// Une pierre qui annonce un coup ennemi ne se baisse jamais
	FBSVfxSpike Omen = Blind.GetSpikes()[0];
	Omen.Omen = 7;
	const float Tallness = Omen.HeightCm;
	Under(Sight, [&Omen](FBSVfxSim& S, const FBSVfxConfig&) { S.Fit(Omen); });
	BS_NEAR("Danger intact", Omen.HeightCm, Tallness, 0.1f);
	BS_PASS;
}

BS_TEST(FBSVfxRankStormTest, "BestSlayer.Vfx.Etages.TempeteLaisseVoirEnnemisEtHeros")
{
	using namespace BSVfxRankKit;
	FBSVfxConfig C;
	BS_TRUE("Réglages", Load(C));
	FBSVfxSight Sight;
	Sight.Eye = FVector(-384, 110, 228);
	for (int32 I = 0; I < 30; ++I)
	{
		const FVector D = BSVfxMath::Yaw(Ahead, -48.f + 96.f * BSVfxMath::Hash(I, 5));
		Sight.Points.Add(D * static_cast<double>(FMath::Lerp(500.f, 2000.f, BSVfxMath::Hash(I, 6))) + FVector(0, 0, 100));
	}
	const auto Storm = [&C](const FBSVfxSight& Seen)
	{
		FBSVfxSim Sim;
		Sim.Budget = C.Budget;
		Sim.Sight = Seen;
		BSVfxRecipes::FantassinStormRelease(Sim, C, FVector(0, 0, 50), Origin, Ahead, 8);
		return Sim;
	};
	const auto End = [](const FBSVfxSpear& L) { return L.From + L.Dir * static_cast<double>(L.LengthCm); };
	const FBSVfxSim Open = Storm(FBSVfxSight()), Crowd = Storm(Sight);
	int32 Before = 0;
	BS_TRUE("Même nombre de lames avec ou sans foule", Open.GetSpears().Num() == Crowd.GetSpears().Num());
	FBSVfxSight Head = Sight;
	Head.Points.Reset();
	Head.Points.Add(FVector(0, 0, 50 + 165)); // sa tête, en l'air
	for (int32 I = 0; I < Crowd.GetSpears().Num(); ++I)
	{
		const FBSVfxSpear& Free = Open.GetSpears()[I];
		const FBSVfxSpear& Shy = Crowd.GetSpears()[I];
		BS_TRUE("Aucune traînée large : 60 cm au plus", Free.WidthCm <= 60.f);
		if (Shy.WidthCm < Free.WidthCm)
		{
			++Before;
			BS_TRUE("Devant un ennemi : moins de moitié en largeur et en lumière", Shy.WidthCm < 0.5f * Free.WidthCm && Shy.Energy < 0.5f * Free.Energy);
			BS_TRUE("Et seulement devant un ennemi", Sight.Veils(Free.From, End(Free), Free.WidthCm));
		}
		BS_FALSE("Aucune lame ne passe devant la tête du héros", Head.Veils(Shy.From, End(Shy), 0.f));
	}
	BS_TRUE("Plusieurs lames s'effacent devant la foule", Before >= 2);
	// Le temps fort : une seule grande lame, dans le sens de l'épée (droite vers gauche), puis la pierre quand il retombe
	int32 Low = 0;
	for (const FBSVfxBlade& B : Crowd.GetBlades())
	{
		// Les autres sont la Tempête : elle s'ouvre au-dessus des têtes, jusque sur ses bords penchés
		const double Lowest = B.Center.Z - B.R1 * FMath::Sin(FMath::DegreesToRadians(FMath::Abs(B.TiltDeg))) - B.ThickCm;
		if (Lowest < 195.0) { ++Low; }
	}
	BS_EQ("À hauteur d'homme, une grande lame, pas une gerbe", Low, 1);
	BS_TRUE("Au-dessus, la Tempête garde sa forme : trois étages", Crowd.GetBlades().Num() >= 4);
	// Vu en jeu le 2027-01-01 : cinq étages tenus une demi-seconde barraient le haut de l'écran et volaient la vedette à l'épée
	for (const FBSVfxBlade& B : Crowd.GetBlades()) { BS_TRUE("Elle passe, elle ne reste pas à l'écran", B.DelayS + B.Life <= 0.4f); }
	const FBSVfxBlade& Great = Crowd.GetBlades()[0];
	BS_TRUE("De sa droite à sa gauche", Great.Side < 0.f && FVector::DotProduct(Great.Dir, Ahead) > 0.95);
	BS_TRUE("Passée quand l'épée a fini sa fauche (0,1 s)", Great.DelayS + Great.Life * Great.Sweep < 0.12f);
	BS_TRUE("Jamais un anneau", Great.HalfDeg < 115.f);
	for (const FBSVfxSpike& Chip : Crowd.GetSpikes()) { BS_TRUE("La pierre attend le retour au sol", Chip.DelayS >= 0.15f && Chip.DelayS < 0.25f); }
	// La pierre du premier plan : des esquilles, pas des blocs
	for (const FBSVfxSpike& Chip : Crowd.GetSpikes())
	{
		const double Far = FMath::Sqrt(Chip.Base.X * Chip.Base.X + Chip.Base.Y * Chip.Base.Y);
		BS_TRUE("Près du héros, rien de plus haut que 30 cm", Far > 400.0 || Chip.HeightCm <= 30.f);
	}
	const FBSVfxSim Combo = Played(C, [](FBSVfxSim& S, const FBSVfxConfig& K) { BSVfxRecipes::FantassinFinisher(S, K, Origin, Ahead, 320.f); });
	for (const FBSVfxSpike& Scrap : Combo.GetSpikes())
	{
		BS_TRUE("Fin de combo : rognures de moins de 25 cm de large", !Scrap.bSolid || Scrap.WidthCm < 25.f);
	}
	BS_PASS;
}

BS_TEST(FBSSoftLampTest, "BestSlayer.Vfx.Etages.LampeSansBrulure")
{
	const FVector Feet(0, 0, 0);
	const auto Lux = [&Feet](float Intensity, const FVector& At, float RangeCm)
	{
		const FVector Near(0, 0, FMath::Clamp(At.Z, 0.0, static_cast<double>(BSSoftLamp::BodyCm)));
		return BSSoftLamp::Spare(Intensity, At, RangeCm, Feet) * BSSoftLamp::Share(static_cast<float>((At - Near).Size()), RangeCm);
	};
	BS_TRUE("Dans sa main ou à ses pieds, le héros reste lisible", Lux(120.f, FVector(20, 0, 100), 500.f) <= BSSoftLamp::HeroLux * 1.01f && Lux(120.f, Feet, 500.f) <= BSSoftLamp::HeroLux * 1.01f);
	BS_NEAR("Une petite lampe garde son intensité", BSSoftLamp::Spare(5.f, FVector(20, 0, 100), 200.f, Feet), 5.f, 0.001f);
	BS_NEAR("Un danger loin de lui aussi", BSSoftLamp::Spare(120.f, FVector(900, 0, 50), 500.f, Feet), 120.f, 0.001f);
	BS_NEAR("Pleine lumière au contact", BSSoftLamp::Share(0.f, 400.f), 1.f, 0.001f);
	BS_NEAR("Rien au bord de la portée", BSSoftLamp::Share(400.f, 400.f), 0.f, 0.001f);
	BS_PASS;
}
