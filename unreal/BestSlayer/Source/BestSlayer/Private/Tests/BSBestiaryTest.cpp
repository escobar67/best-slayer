// Arpenteur, Bourdon et Glaneur : ce qu'ils demandent au joueur, leur arrivée dans les vagues et leur poids, joués sur les
// données réglées pour Unreal. Cloud seulement : bash unreal/tools/cloud-tests/run.sh bestiaire.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSBestiaryRig.h"
#include "Enemies/BSBestiaryLines.h"

using namespace BSBestiaryTest;

// ---------------------------------------------------------------- Arpenteur

BS_TEST(FBSBestiaryDashWatch, "BestSlayer.Bestiary.DashWatchKeepsTheWholePath")
{
	FBSDashWatch W;
	BS_FALSE("au repos", W.Step(false, FVector(0, 0, 0)));
	BS_FALSE("il part", W.Step(true, FVector(40, 0, 0)));
	BS_FALSE("il file", W.Step(true, FVector(300, 0, 0)));
	BS_TRUE("il finit", W.Step(false, FVector(420, 0, 0)));
	BS_NEAR("départ d'avant le premier pas", W.From.X, 0.0, 0.01);
	BS_NEAR("arrivée", W.To.X, 420.0, 0.01);
	BS_FALSE("une seule fois", W.Step(false, FVector(430, 0, 0)));
	BS_PASS;
}

BS_TEST(FBSBestiaryTrace, "BestSlayer.Bestiary.DashPathIsCut")
{
	auto B = Arpenteur();
	B.Run(2.f);
	BS_EQ("sans esquive, rien au début", static_cast<int32>(B.Struck.size()), 0);
	const FVector From(600, -200, 0), To(600, 250, 0);
	BS_TRUE("esquive relevée", B.Brain.NoteDash(B.At, From, To));
	B.Hero = To;
	BS_TRUE("il répond", B.RunUntilStrike(1.2f));
	BS_TRUE("entaille", B.Struck.back() == EBSBestiaryAttack::Trace);
	BS_TRUE("resté à l'arrivée : touché", Inside(B.StruckAt, To));
	BS_TRUE("au milieu du tracé : touché", Inside(B.StruckAt, (From + To) * 0.5));
	const double Half = B.Brain.T.Trace.HalfWidth;
	BS_FALSE("un pas de côté suffit", Inside(B.StruckAt, To + FVector(Half + 5.0, 0, 0)));
	// Le pas de côté prend bien moins que la préparation, à la marche
	BS_TRUE("le temps de sortir", (Half + B.Brain.T.PadCm) / HeroWalk < 0.4 * B.LastWindup);
	// L'allié d'en face, resté sur le tracé, prend l'entaille
	BS_TRUE("la horde aussi", Inside(B.StruckAt, FVector(620, 0, 0)) && B.Brain.T.Trace.FoeShare > 0.f);
	BS_PASS;
}

BS_TEST(FBSBestiaryOneCut, "BestSlayer.Bestiary.OneDashOpensOneCut")
{
	// Deux Arpenteurs regardent la même esquive, chacun jouant tous ses pas d'un trait : un pas par image à 60 images/s, deux à 30
	for (const int32 Steps : {1, 2, 3})
	{
		FBody<FBSArpenteurBrain> Pair[2] = {Arpenteur(), Arpenteur()};
		FBSDashWatch Watch[2];
		Pair[1].At = FVector(1200, 500, 0);
		int32 Cuts = 0;
		for (int32 Image = 0; Image < 200 / Steps; ++Image)
		{
			// Une esquive de 0,2 s après 1,3 s de calme ; le corps avance une fois par image
			const float Now = static_cast<float>(Image * Steps) * Dt;
			const bool bDash = Now >= 1.3f && Now < 1.5f;
			const FVector Hero(600.0, -200.0 + 450.0 * static_cast<double>(FMath::Clamp((Now - 1.3f) / 0.2f, 0.f, 1.f)), 0.0);
			for (int32 Me = 0; Me < 2; ++Me)
			{
				FBody<FBSArpenteurBrain>& B = Pair[Me];
				B.Hero = Hero;
				for (int32 S = 0; S < Steps; ++S)
				{
					if (Watch[Me].Step(bDash, Hero) && B.Phase == EBSEnemyPhase::Move && B.Brain.IsReady()
						&& !Pair[1 - Me].Brain.Holds(Watch[Me].From, Watch[Me].To, 120.f))
					{
						B.Brain.NoteDash(B.At, Watch[Me].From, Watch[Me].To);
					}
					Cuts += B.Step() && B.Struck.back() == EBSBestiaryAttack::Trace ? 1 : 0;
				}
			}
		}
		BS_EQ("une esquive, une entaille", Cuts, 1);
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryTraceLimits, "BestSlayer.Bestiary.OnlyRealDashesCount")
{
	auto B = Arpenteur();
	BS_FALSE("trop courte", B.Brain.NoteDash(B.At, FVector(500, 0, 0), FVector(600, 0, 0)));
	BS_FALSE("trop loin", B.Brain.NoteDash(B.At, FVector(1900, 0, 0), FVector(1900, 400, 0)));
	// Relevée pendant sa pause : oubliée, il ne frappe pas à retardement
	B.Run(2.f);
	B.Brain.NoteDash(B.At, FVector(500, 0, 0), FVector(500, 400, 0));
	B.RunUntilStrike(1.5f);
	B.Brain.NoteDash(B.At, FVector(500, 0, 0), FVector(500, 400, 0));
	for (int32 i = 0; i < 150; ++i) { B.Step(); }
	BS_EQ("une esquive pendant la pause est gratuite", static_cast<int32>(B.Struck.size()), 1);
	BS_PASS;
}

BS_TEST(FBSBestiaryPoint, "BestSlayer.Bestiary.StandingStillIsPointedAt")
{
	auto B = Arpenteur();
	bool bHit = false;
	int32 At = 0;
	for (int32 i = 0; i < 600 && !bHit; ++i) { bHit = B.Step(); At = i; }
	BS_TRUE("il pointe", bHit && B.Struck.back() == EBSBestiaryAttack::Point);
	BS_TRUE("pas avant idle_time", static_cast<float>(At) * Dt >= B.Brain.T.IdleS);
	BS_TRUE("vers le héros", Inside(B.StruckAt, B.Hero));
	const FVector Side(-B.Forward.Y, B.Forward.X, 0.0);
	BS_FALSE("un pas de côté l'évite", Inside(B.StruckAt, B.Hero + Side * static_cast<double>(B.Brain.T.Point.HalfWidth + 5.f)));
	// Axe figé : il reste assez de temps pour sortir à pied
	const float Left = B.LastWindup * (1.f - B.Brain.T.Point.LockShare);
	BS_TRUE("le temps de sortir", B.Brain.T.Point.HalfWidth / HeroWalk < Left);
	const double Dist = (B.Hero - B.At).Size();
	BS_TRUE("il tient ses distances", Dist >= B.Brain.T.MinDistance - 80.f && Dist <= B.Brain.T.MaxDistance + 80.f);
	BS_PASS;
}

// ---------------------------------------------------------------- Bourdon

namespace BSBestiaryTest
{
	/** Frappe un Bourdon à intervalle régulier par salves : Burst coups, puis Rest s de pause. Hit : dégâts d'un coup. */
	struct FBellRun { int32 Overloads = 0; float KillS = 0.f; };
	FBellRun Ring(int32 Burst, float Gap, float Rest, float Hit, float Health)
	{
		auto B = Bourdon();
		FBellRun Out;
		const float Full = Health;
		float Next = 0.f;
		int32 Done = 0;
		for (int32 i = 0; i < 60 * 60 && Health > 0.f; ++i)
		{
			Next -= Dt;
			B.Brain.Gauge.Step(B.Brain.T, Dt);
			if (Next <= 0.f)
			{
				Health -= Hit * B.Brain.Gauge.Strike(B.Brain.T, Blow(1, EBSBellGesture::Swing, Hit / Full)).Mult;
				++Done;
				Next = Done % Burst == 0 ? Rest : Gap;
			}
			if (Health > 0.f && B.Step() && B.Struck.back() == EBSBestiaryAttack::Overload) { ++Out.Overloads; }
			Out.KillS = static_cast<float>(i) * Dt;
		}
		return Out;
	}
}

BS_TEST(FBSBestiaryBell, "BestSlayer.Bestiary.HammeringMakesTheBellAnswer")
{
	// PV et puissance réels des quatre héros : à aucune vague il ne meurt avant d'avoir répondu
	const int32 Waves[] = {3, 10, 15, 20};
	const char* const Names[] = {"Fantassin", "Sévère", "Demain-9", "Brèche"};
	for (const int32 W : Waves)
	{
		const float Health = BellHealth(W);
		BS_TRUE("PV de la vague", Health > 100.f);
		for (int32 H = 0; H < 4; ++H)
		{
			const float Hit = HeroDps(H, W) * 0.3f;
			const FBellRun Mash = Ring(1000, 0.3f, 0.3f, Hit, Health);
			std::printf("  vague %d, %s : %.0f PV, %.0f/s ; avant, mort en %.1f s ; marteler : %d note(s), mort en %.1f s\n",
				W, Names[H], Health, HeroDps(H, W), Health / HeroDps(H, W), Mash.Overloads, Mash.KillS);
			BS_TRUE("il répond avant de mourir", Mash.Overloads >= 1);
			BS_TRUE("il ne devient pas un sac", Mash.KillS < 9.f);
		}
	}
	// Un geste, puis se taire : jamais de note (le temps que ça coûte : KeepingSilentIsNotSlower, sur les vrais kits)
	const float Early = BellHealth(3);
	const float Hit = HeroDps(0, 3) * 0.3f;
	const FBellRun Calm = Ring(1, 0.85f, 0.85f, Hit, Early);
	BS_EQ("souffler à temps : jamais de note", Calm.Overloads, 0);
	BS_PASS;
}

BS_TEST(FBSBestiaryGauge, "BestSlayer.Bestiary.GaugeRules")
{
	const FBSBourdonTuning T = FBSBourdonTuning::FromData(FGet{"bourdon"});
	FBSBellGauge G;
	const auto Wait = [&](float S) { for (int32 i = 0; i < FMath::RoundToInt(S * 60.f); ++i) { G.Step(T, Dt); } };
	BS_TRUE("intact : dans le silence", G.IsSilent(T));
	const FBSBellAnswer First = G.Strike(T, Blow());
	BS_TRUE("premier coup dans le silence", First.bRang && First.bInSilence);
	BS_NEAR("il porte plus", First.Mult, T.SilentMult, 1e-4);
	const FBSBellAnswer Second = G.Strike(T, Blow());
	BS_FALSE("deux touches du même geste comptent pour une", Second.bRang || Second.bInSilence);
	BS_NEAR("mais toutes portent le bonus", Second.Mult, T.SilentMult, 1e-4);
	Wait(0.2f);
	BS_FALSE("une zone posée, un écho, un objet : rien", G.Strike(T, Blow(1, EBSBellGesture::Silent, 0.4f)).bRang);
	BS_TRUE("elle ne sonne pas, mais ses dégâts usent la cloche", G.GetRung(T) >= 4 && !G.IsFull(T));
	Wait(T.SilenceS + 0.02f);
	G.Strike(T, Blow());
	Wait(0.2f);
	for (int32 i = 0; i < 4; ++i) { Wait(0.2f); G.Strike(T, Blow()); }
	BS_TRUE("cinq gestes : pleine", G.IsFull(T));
	BS_EQ("cinq fêlures", G.Cracks(T), 5);
	BS_NEAR("pleine, elle encaisse", G.Strike(T, Blow()).Mult, T.Brace, 1e-4);
	BS_NEAR("les zones aussi", G.Strike(T, Blow(0, EBSBellGesture::Silent, 0.1f)).Mult, T.Brace, 1e-4);
	Wait(2.f);
	BS_TRUE("pleine, elle ne se tait plus", G.IsFull(T));
	G.Close();
	BS_FALSE("elle sonne : fermée", G.Strike(T, Blow()).bRang);
	BS_TRUE("elle encaisse tant que la note monte", G.IsBraced(T));
	G.Release();
	BS_NEAR("la note partie, elle est à découvert", G.Strike(T, Blow()).Mult, 1.0, 1e-4);
	BS_FALSE("pas de coup de silence gratuit", G.IsSilent(T));
	G.Reopen();
	// Étourdie : elle n'entend rien, même longtemps
	Wait(1.f);
	G.SetDeaf(true);
	BS_FALSE("étourdie : pas de cran", G.Strike(T, Blow()).bRang);
	BS_EQ("jauge vide", G.GetRung(T), 0);
	G.SetDeaf(false);
	// Une part de ses PV compte autant que des gestes
	G.Reopen();
	G.Strike(T, Blow());
	Wait(0.2f);
	const FBSBellAnswer Big = G.Strike(T, Blow(1, EBSBellGesture::Ultimate, 1.2f));
	BS_TRUE("un énorme coup en plein vacarme la remplit d'un seul geste", Big.bRang && G.IsFull(T));
	BS_TRUE("et ne la tue pas avant sa note", Big.Mult * 1.2f < 1.f);
	G.Close();
	G.Reopen();
	// Sceau posé, échos, objets : ils ne rompent pas le silence, et l'usent jusqu'à la note
	for (int32 i = 0; i < 3; ++i) { Wait(0.4f); G.Strike(T, Blow(1, EBSBellGesture::Silent, 0.1f)); }
	BS_TRUE("une zone posée ne rompt pas le silence", G.IsSilent(T));
	FBSBellBlow Fresh = Blow(1, EBSBellGesture::Ultimate, 0.4f);
	Fresh.Number = 9; // un nouvel ultime, pas la suite du précédent
	const FBSBellAnswer Born = G.Strike(T, Fresh);
	BS_TRUE("le geste né dans le silence traverse en entier", Born.bInSilence && FMath::Abs(Born.Mult - T.SilentMult) < 1e-4f && !G.IsFull(T));
	G.Strike(T, Blow(1, EBSBellGesture::Silent, 0.1f));
	BS_TRUE("les coups muets la font déborder", G.IsFull(T));
	BS_NEAR("la suite du geste garde son bonus", G.Strike(T, Fresh).Mult, T.SilentMult, 1e-4);
	G.Close();
	G.Reopen();
	Wait(0.2f);
	G.Strike(T, Blow());
	Wait(0.2f);
	G.Strike(T, Blow(2));
	BS_EQ("à deux, elle en encaisse plus", G.Limit(T), T.Hits + T.HitsPerHero);
	Wait(T.SilenceS + 0.02f);
	BS_EQ("le silence l'apaise", G.GetRung(T), 0);
	BS_PASS;
}

BS_TEST(FBSBestiaryOverload, "BestSlayer.Bestiary.OverloadConeCanBeTurned")
{
	auto B = Bourdon();
	for (int32 i = 0; i < 5; ++i) { for (int32 k = 0; k < 12; ++k) { B.Brain.Gauge.Step(B.Brain.T, Dt); } B.Brain.Gauge.Strike(B.Brain.T, Blow()); }
	BS_TRUE("elle répond", B.RunUntilStrike(1.5f));
	BS_TRUE("la note de trop", B.Struck.back() == EBSBestiaryAttack::Overload);
	const FBSBestiaryMove& M = B.Brain.T.Overload;
	// Au contact, sortir par le côté se fait à pied une fois l'axe figé
	const double Aside = 200.0 * FMath::Sin(FMath::DegreesToRadians(M.HalfAngle));
	BS_TRUE("sortir du cône au contact", Aside / HeroWalk < M.Windup * (1.f - M.LockShare));
	BS_TRUE("un allié derrière le héros est pris", Inside(B.StruckAt, B.Hero + B.Forward * 300.0));
	BS_FALSE("derrière lui, on est à l'abri", Inside(B.StruckAt, B.At - B.Forward * 150.0));
	BS_TRUE("elle étourdit la horde", M.FoeStunS > 1.f && M.FoeShare > 0.f);
	BS_EQ("la jauge repart de zéro", B.Brain.Gauge.GetRung(B.Brain.T), 0);
	// La note qui déborde pendant un coup normal n'attend pas la fin de sa récupération
	auto C = Bourdon();
	C.RunUntilStrike(3.f);
	for (int32 i = 0; i < 5; ++i) { for (int32 k = 0; k < 8; ++k) { C.Brain.Gauge.Step(C.Brain.T, Dt); } C.Brain.Gauge.Strike(C.Brain.T, Blow()); }
	int32 Ticks = 0;
	while (C.Brain.GetAttack() != EBSBestiaryAttack::Overload && Ticks < 60) { C.Step(); ++Ticks; }
	BS_TRUE("elle passe devant", Ticks < 20);
	BS_PASS;
}

// ---------------------------------------------------------------- Glaneur

BS_TEST(FBSBestiaryGleaner, "BestSlayer.Bestiary.GleanerFeedsOnDeathsNearHim")
{
	auto B = Glaneur();
	BS_FALSE("mort trop loin : rien", B.Brain.Reach(950.f));
	const auto Wait = [&](float S) { int32 N = 0; for (int32 i = 0; i < FMath::RoundToInt(S * 60.f); ++i) { N += B.Brain.StepLoad(Dt); } return N; };
	BS_TRUE("mort proche", B.Brain.Reach(500.f));
	BS_FALSE("deux morts d'un coup : une seule pièce", B.Brain.Reach(500.f));
	BS_EQ("le débris vole d'abord", Wait(0.5f), 0);
	BS_EQ("puis tombe dans la hotte", Wait(0.25f), 1);
	for (int32 i = 0; i < 8; ++i) { B.Brain.Reach(300.f); Wait(0.8f); }
	BS_EQ("cinq pièces au plus", B.Brain.GetLoad(), FBSGlaneurTuning::MaxLoad);
	BS_NEAR("pleine, elle pare devant", B.Brain.Guard(1.f, false), 0.5f, 0.001f);
	BS_NEAR("pas les zones", B.Brain.Guard(1.f, true), 1.f, 0.001f);
	BS_TRUE("le dos est ouvert", B.Brain.Guard(-1.f, false) > 1.f);
	BS_NEAR("renversée, elle écrase ses voisins", B.Brain.SpillShare(5), B.Brain.T.SpillCap, 0.001f);
	BS_EQ("et se vide", B.Brain.Spill(), 5);
	BS_EQ("vide", B.Brain.GetLoad(), 0);
	BS_PASS;
}

BS_TEST(FBSBestiaryDump, "BestSlayer.Bestiary.DumpGrowsWithTheLoad")
{
	auto B = Glaneur();
	B.bAllies = true;
	B.Hero = FVector(520, 0, 0);
	B.Run(6.f);
	BS_EQ("léger, il reste en retrait", static_cast<int32>(B.Struck.size()), 0);
	const double Dist = (B.Hero - B.At).Size();
	BS_TRUE("à distance", Dist > 330.0 && Dist < 720.0);
	B.Brain.SetLoad(3);
	BS_TRUE("chargé, il vient déverser", B.RunUntilStrike(6.f) && B.Struck.back() == EBSBestiaryAttack::Dump);
	const float Far3 = B.StruckAt[0].FarCm, Mult3 = B.Brain.DamageMult();
	auto C = Glaneur();
	C.Hero = FVector(520, 0, 0);
	C.Brain.SetLoad(5);
	BS_TRUE("plein", C.RunUntilStrike(6.f) && C.Struck.back() == EBSBestiaryAttack::Dump);
	BS_TRUE("plus loin et plus fort", C.StruckAt[0].FarCm > Far3 + 100.f && C.Brain.DamageMult() > Mult3 + 0.3f);
	BS_TRUE("le temps de sortir de l'axe à pied", B.Brain.T.Dump.HalfWidth / HeroWalk < B.Brain.T.Dump.Windup * (1.f - B.Brain.T.Dump.LockShare));
	auto D = Glaneur();
	D.Hero = FVector(200, 0, 0);
	BS_TRUE("sans charge ni allié : le croc", D.RunUntilStrike(3.f) && D.Struck.back() == EBSBestiaryAttack::Hook);
	BS_PASS;
}

// ---------------------------------------------------------------- Communs

BS_TEST(FBSBestiaryDanger, "BestSlayer.Bestiary.AmbienceYieldsToTheirZones")
{
	// Un corps, un pas à la fois : le danger lu par les effets est la zone qui frappera, et rien d'autre avant ni après
	const auto Follow = [](auto Body, EBSBestiaryAttack Kind)
	{
		int32 Warned = 0;
		for (int32 i = 0; i < 60 * 8 && Body.Struck.empty(); ++i)
		{
			Body.Step();
			const TArray<FBSAttackZone> Now = Body.Brain.Dangers(Body.Phase, Body.At, Body.Forward);
			if (Body.Phase == EBSEnemyPhase::Move && Now.Num() > 0) { return false; }
			if (Body.Phase == EBSEnemyPhase::Windup)
			{
				++Warned;
				const FBSAttackZone& Z = Now[0];
				const FVector Side(-Z.Dir.Y, Z.Dir.X, 0.0);
				if (Z.GapCm(Z.Middle()) > 0.1f || FBSAttackZone::GapTo(Now, Z.Middle() + Side * 4000.0) < 2000.f) { return false; }
			}
		}
		while (Body.Phase != EBSEnemyPhase::Recover && Body.Ticks < 60 * 10) { Body.Step(); }
		return Warned > 10 && !Body.Struck.empty() && Body.Struck[0] == Kind && Body.Brain.Dangers(Body.Phase, Body.At, Body.Forward).Num() == 0;
	};
	auto Cut = Arpenteur();
	Cut.Hero = FVector(700, 0, 0);
	Cut.Run(2.f);
	BS_TRUE("l'Arpenteur relève l'esquive", Cut.Brain.NoteDash(Cut.At, Cut.Hero, Cut.Hero + FVector(0, 380, 0)));
	BS_TRUE("Arpenteur : l'entaille posée sur l'esquive", Follow(Cut, EBSBestiaryAttack::Trace));
	auto Bell = Bourdon();
	Bell.Hero = FVector(170, 0, 0);
	BS_TRUE("Bourdon : le coup de cloche", Follow(Bell, EBSBestiaryAttack::Swing));
	auto Full = Glaneur();
	Full.Hero = FVector(520, 0, 0);
	Full.Brain.SetLoad(5);
	BS_TRUE("Glaneur : la hotte déversée", Follow(Full, EBSBestiaryAttack::Dump));
	BS_PASS;
}

BS_TEST(FBSBestiaryLongRun, "BestSlayer.Bestiary.LongRunsKeepLegalPhases")
{
	std::mt19937 Rng(3);
	auto A = Arpenteur();
	auto B = Bourdon();
	auto G = Glaneur();
	FVector Hero(500, 0, 0);
	for (int32 i = 0; i < 60 * 120; ++i)
	{
		Hero = Hero + FVector(static_cast<double>(Rng() % 21) - 10.0, static_cast<double>(Rng() % 21) - 10.0, 0.0);
		A.Hero = B.Hero = G.Hero = Hero;
		if (i % 200 == 0) { A.Brain.NoteDash(A.At, Hero, Hero + FVector(0, 380, 0)); }
		if (i % 17 == 0 && i % 600 < 300) { B.Brain.Gauge.Strike(B.Brain.T, Blow()); }
		if (i % 90 == 0) { G.Brain.Reach(200.f); }
		B.Brain.Gauge.Step(B.Brain.T, Dt);
		G.Brain.StepLoad(Dt);
		A.Step();
		B.Step();
		G.Step();
	}
	std::set<EBSBestiaryAttack> Seen(A.Struck.begin(), A.Struck.end());
	Seen.insert(B.Struck.begin(), B.Struck.end());
	Seen.insert(G.Struck.begin(), G.Struck.end());
	BS_TRUE("leurs coups sortent tous", Seen.size() >= 5);
	BS_TRUE("ils ne restent jamais bloqués", A.Struck.size() > 20 && B.Struck.size() > 20 && G.Struck.size() > 15);
	BS_PASS;
}

BS_TEST(FBSBestiaryElites, "BestSlayer.Bestiary.ElitesChangeTheQuestion")
{
	FBSEliteTables T;
	TArray<FString> Errors;
	BS_TRUE("table des Élites", FBSEliteTables::Build(Foes(), T, Errors));
	const FBSEliteAffixPair Worn;
	FBSArpenteurBrain A;
	A.T = FBSArpenteurTuning::FromData(FGet{"arpenteur"});
	BS_EQ("une entaille", A.TraceZones(FVector(0, 0, 0), FVector(400, 0, 0)).Num(), 1);
	BSEliteRules::Tune(A.T, T.ModsOf(TEXT("arpenteur")), Worn, T);
	const TArray<FBSAttackZone> Cross = A.TraceZones(FVector(0, 0, 0), FVector(400, 0, 0));
	BS_EQ("l'Élite croise la sienne", Cross.Num(), 2);
	BS_TRUE("au milieu du tracé", Cross[1].Contains(FVector(200, 140, 0)));
	FBSBourdonTuning B = FBSBourdonTuning::FromData(FGet{"bourdon"});
	const int32 Hits = B.Hits;
	BSEliteRules::Tune(B, T.ModsOf(TEXT("bourdon")), Worn, T);
	BS_EQ("la grosse cloche encaisse plus", B.Hits, Hits + 2);
	BS_NEAR("un Élite pris dans le coup d'un allié en prend le quart", BSBestiaryRules::FoeDamage(1000.f, 0.4f, true, 0.25f), 100.f, 0.01f);
	BS_PASS;
}

BS_TEST(FBSBestiaryMirror, "BestSlayer.Bestiary.GuestShowsTheSameZone")
{
	auto Host = Arpenteur();
	Host.Run(2.f);
	Host.Brain.NoteDash(Host.At, FVector(600, -200, 0), FVector(600, 250, 0));
	Host.RunUntilStrike(1.2f);
	FBSArpenteurBrain Guest;
	Guest.T = Host.Brain.T;
	Guest.Mirror(EBSBestiaryAttack::Trace, Guest.T.Trace, Host.StruckAt);
	const TArray<FBSAttackZone> Shown = Guest.Zones(FVector(0, 0, 0), FVector(0, 1, 0));
	BS_EQ("même nombre", Shown.Num(), Host.StruckAt.Num());
	BS_NEAR("même départ", Shown[0].Origin.Y, Host.StruckAt[0].Origin.Y, 0.01);
	Guest.Drop();
	BS_EQ("coupé : plus rien", Guest.Zones(FVector(0, 0, 0), FVector(0, 1, 0)).Num(), 0);
	BS_PASS;
}

// ---------------------------------------------------------------- Vagues

BS_TEST(FBSBestiaryArrival, "BestSlayer.Bestiary.OneNewTypeAtATime")
{
	std::map<std::string, int> Orders;
	for (uint64 Seed = 1; Seed <= 600; ++Seed)
	{
		FBSWaveTables T;
		BS_TRUE("tables", Tables(Seed, T));
		std::set<int32> Waves;
		std::string Order;
		for (const TCHAR* Id : NewIds)
		{
			Waves.insert(UnlockOf(T, Id));
			Order += std::to_string(UnlockOf(T, Id)) + " ";
		}
		BS_TRUE("vagues 3, 10 et 15", Waves == std::set<int32>({3, 10, 15}));
		++Orders[Order];
	}
	BS_EQ("les six ordres sortent", static_cast<int32>(Orders.size()), 6);
	for (const auto& O : Orders) { BS_TRUE("à peu près autant", O.second > 60 && O.second < 145); }
	FBSWaveTables Again, Same, Plain;
	Tables(77, Again);
	Tables(77, Same);
	Tables(0, Plain);
	for (const TCHAR* Id : NewIds) { BS_EQ("partie reprise : même ordre", UnlockOf(Again, Id), UnlockOf(Same, Id)); }
	BS_EQ("sans graine : ordre du fichier", UnlockOf(Plain, TEXT("glaneur")), 3);
	// Une vague, une leçon : aucun type d'avant n'arrive à ces vagues-là
	for (const FBSWaveValue& V : Again.TypeUnlock)
	{
		const bool bNew = Again.Newcomers.Contains(V.Id);
		const int32 W = static_cast<int32>(V.Value);
		BS_TRUE("vague libre", bNew || (W != 3 && W != 10 && W != 15));
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryShort, "BestSlayer.Bestiary.ShortModeMeetsTwoOfThem")
{
	std::set<std::string> Pairs;
	for (uint64 Seed = 1; Seed <= 200; ++Seed)
	{
		FBSWaveTables T;
		BS_TRUE("partie courte", Tables(Seed, T, true, TEXT("normal"), TEXT("tranche")));
		int32 At3 = 0, At6 = 0, Never = 0;
		std::string Pair;
		for (const TCHAR* Id : NewIds)
		{
			const int32 W = UnlockOf(T, Id);
			At3 += W == 3 ? 1 : 0;
			At6 += W == 6 ? 1 : 0;
			Never += W > 8 ? 1 : 0;
			Pair += W <= 8 ? *FString(Id) : "";
		}
		BS_TRUE("un à la vague 3, un à la vague 6, un absent", At3 == 1 && At6 == 1 && Never == 1);
		Pairs.insert(Pair);
	}
	BS_EQ("les trois couples sortent", static_cast<int32>(Pairs.size()), 3);
	BS_PASS;
}

BS_TEST(FBSBestiaryGuaranteed, "BestSlayer.Bestiary.NewTypeIsSeenOnItsWave")
{
	int32 Late = 0;
	for (uint64 Seed = 1; Seed <= 120; ++Seed)
	{
		FBSWaveTables T;
		Tables(Seed, T);
		FBSRngStreams Rng;
		Rng.BeginMatch(Seed);
		for (int32 W = 1; W <= 20; ++W)
		{
			for (const TCHAR* Special : {TEXT(""), TEXT("horde")})
			{
				double Spent = 0.0;
				std::set<std::string> Seen;
				for (const FBSWaveEntry& E : BSWaveCompose::Compose(W, Special, 1, T, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns"))))
				{
					Seen.insert(std::string(*E.TypeId));
					Spent += E.bElite ? 0.0 : FBSWaveTables::ValueOf(T.TypeCosts, E.TypeId, 0.0);
				}
				for (const TCHAR* Id : NewIds)
				{
					const int32 Opens = UnlockOf(T, Id);
					if (W == Opens) { BS_TRUE("là le jour de sa leçon", Seen.count(Id) == 1); }
					if (W < Opens) { BS_TRUE("jamais avant", Seen.count(Id) == 0); }
					if (W > Opens && Seen.count(Id)) { ++Late; }
				}
				const double Mult = std::string(Special).empty() ? 1.0 : 1.3;
				BS_TRUE("le budget tient", Spent <= BSWaveCompose::Budget(W, T) * Mult + 0.01);
			}
		}
	}
	BS_TRUE("ils reviennent ensuite", Late > 1000);
	BS_PASS;
}

BS_TEST(FBSBestiaryPromise, "BestSlayer.Bestiary.AnnouncedTypeComes")
{
	// La pause annonce tout type qui s'ouvre à la vague suivante : jamais là avant, et le plus souvent là tout de suite
	int32 Told = 0;
	int32 Kept = 0;
	for (uint64 Seed = 1; Seed <= 200; ++Seed)
	{
		FBSWaveTables T;
		Tables(Seed, T);
		FBSRngStreams Rng;
		Rng.BeginMatch(Seed);
		for (int32 W = 2; W <= 20; ++W)
		{
			std::set<std::string> Seen;
			for (const FBSWaveEntry& E : BSWaveCompose::Compose(W, TEXT(""), 1, T, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns")))) { Seen.insert(std::string(*E.TypeId)); }
			for (const FBSWaveValue& V : T.TypeUnlock)
			{
				if (static_cast<int32>(V.Value) > W) { BS_TRUE("jamais avant l'annonce", Seen.count(std::string(*V.Id)) == 0); }
				if (static_cast<int32>(V.Value) != W) { continue; }
				++Told;
				Kept += Seen.count(std::string(*V.Id)) ? 1 : 0;
			}
		}
	}
	std::printf("  annoncés %d, venus %d\n", Told, Kept);
	BS_TRUE("annonce tenue", Told > 1000 && Kept >= Told * 85 / 100);
	BS_PASS;
}

BS_TEST(FBSBestiaryLessons, "BestSlayer.Bestiary.EveryKillerHasALesson")
{
	for (const TCHAR* Id : {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant"), TEXT("arpenteur"), TEXT("bourdon"),
		TEXT("glaneur"), TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")})
	{
		const BSBestiaryLines::FLesson* L = BSBestiaryLines::Lesson(Id);
		BS_TRUE("leçon courte", L != nullptr && FString(L->Rule).Len() > 20 && FString(L->Rule).Len() <= 68);
		BS_TRUE("le K.O. dit qui et comment", BSBestiaryLines::Fell(Id).Contains(TEXT(" t'a eu. ")));
	}
	BS_TRUE("inconnu : rien", BSBestiaryLines::Fell(TEXT("")).IsEmpty() && BSBestiaryLines::Fell(TEXT("duel")).IsEmpty());
	FString Rule;
	BS_TRUE("un nouveau", BSBestiaryLines::Coming(TEXT("tireur"), TEXT("faucheur"), Rule) == FString(TEXT("À partir d'ici : Tireur")) && Rule.IsEmpty());
	BS_TRUE("deux nouveaux, et celui qui t'a battu garde sa leçon", BSBestiaryLines::Coming(TEXT("tireur,petard"), TEXT("petard"), Rule) == FString(TEXT("À partir d'ici : Tireur, Pétard")) && Rule.StartsWith(TEXT("Un Pétard t'a eu la dernière fois.")));
	BS_TRUE("rien de neuf : rien", BSBestiaryLines::Coming(TEXT(""), TEXT("petard"), Rule).IsEmpty() && Rule.IsEmpty());
	BS_FALSE("les Élites aussi", BSBestiaryLines::Coming(BSBestiaryLines::EliteId(), TEXT(""), Rule).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSBestiaryWeight, "BestSlayer.Bestiary.WavesKeepTheirWeight")
{
	std::printf("  vague : PV de la vague et XP, avant → après (moyenne de 400 parties)\n");
	for (const int32 W : {3, 6, 10, 15, 20})
	{
		double Hp[2] = {0, 0}, Xp[2] = {0, 0}, Kinds[2] = {0, 0};
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (uint64 Seed = 1; Seed <= 400; ++Seed)
			{
				FBSWaveTables T;
				Tables(Seed, T, Side == 1);
				// On pèse les nouveaux types, à budget égal. L'arène pleine (Q-130) ajoute des ennemis plus légers : ses tests sont WavesFull.CrowdShare et les durées d'Équilibre.
				if (Side == 1)
				{
					T.BudgetBase = T.Rhythm.PlainBase;
					T.BudgetGrowth = T.Rhythm.PlainGrowth;
					T.BudgetGrowthLate = T.Rhythm.PlainGrowthLate;
				}
				FBSRngStreams Rng;
				Rng.BeginMatch(Seed);
				std::set<std::string> Seen;
				for (const FBSWaveEntry& E : BSWaveCompose::Compose(W, TEXT(""), 1, T, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns"))))
				{
					const FString Root = FString(TEXT("types.")) + E.TypeId;
					Seen.insert(std::string(*E.TypeId));
					Hp[Side] += Foes(Side == 1).NumberOr(*(Root + TEXT(".health")), 0.f) * (E.bElite ? 5.0 : 1.0);
					Xp[Side] += Foes(Side == 1).NumberOr(*(Root + TEXT(".xp")), 0.f) * (E.bElite ? 8.0 : 1.0);
				}
				Kinds[Side] += static_cast<double>(Seen.size());
			}
		}
		std::printf("  %2d : %.0f → %.0f PV, %.1f → %.1f XP, %.1f → %.1f types\n", W, Hp[0] / 400, Hp[1] / 400, Xp[0] / 400, Xp[1] / 400, Kinds[0] / 400, Kinds[1] / 400);
		BS_NEAR("PV", Hp[1] / Hp[0], 1.0, 0.12);
		BS_NEAR("XP", Xp[1] / Xp[0], 1.0, 0.12);
		BS_TRUE("plus de types à la fois", Kinds[1] > Kinds[0]);
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryOff, "BestSlayer.Bestiary.NothingWithoutTheKeys")
{
	FBSWaveTables T;
	Tables(42, T, false);
	BS_EQ("aucun nouveau", T.Newcomers.Num(), 0);
	for (const TCHAR* Id : NewIds) { BS_FALSE("inconnu", FBSWaveTables::HasValue(T.TypeCosts, Id)); }
	FBSWaveTables S;
	Tables(1234, S, false);
	for (int32 i = 0; i < T.TypeUnlock.Num(); ++i) { BS_NEAR("la graine ne change rien", T.TypeUnlock[i].Value, S.TypeUnlock[i].Value, 0.0); }
	BS_PASS;
}

#endif
