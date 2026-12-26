// « Le héros répond toujours, et le coup fort se sent » : les quatre héros avec les réglages d'Unreal (Data/reglages),
// comparés aux données du jeu Godot. Cloud seulement : sur le PC, les tests tournent sans ces réglages.
// Cloud : bash unreal/tools/cloud-tests/run.sh heros_reponse

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSHeroReflexRig.h"
#include "Combat/BSFrameMotion.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetHeroPredictor.h"

using namespace BSReflexRig;

namespace BSReflexTestUtil
{
	using FAct = void (*)(FHero&);
	using FSeen = bool (*)(const FHero&);

	struct FGesture
	{
		const char* Name;
		FAct Press;
		FSeen Done;
	};

	inline const FGesture* Gestures()
	{
		static const FGesture All[5] = {
			{"clic", [](FHero& H) { H.Keys.bAttack = true; }, [](const FHero& H) { return H.IsAttacking(); }},
			{"compétence", [](FHero& H) { H.Keys.bSkill = true; }, [](const FHero& H) { return H.SkillSpent(); }},
			{"ultime", [](FHero& H) { H.Keys.bUlt = true; }, [](const FHero& H) { return H.UltStarted(); }},
			{"dash", [](FHero& H) { H.Keys.bDash = true; }, [](const FHero& H) { return H.IsDashing(); }},
			{"saut", [](FHero& H) { H.Keys.bJump = true; }, [](const FHero& H) { return H.Vel.Z > 1.0; }},
		};
		return All;
	}

	/** Le vrai kit, tenu par le prédicteur de l'invité. */
	struct FPredicted : IBSNetPredictedHero
	{
		explicit FPredicted(FHero& In) : H(In) {}
		FHero& H;
		int32 Hands = 0;
		static void Play(FHero& On, int32 Buttons)
		{
			On.Keys.bAttack = (Buttons & FBSNetInputFrame::Attack) != 0;
			On.Step();
			On.Pos = FVector(0, 0, On.Pos.Z);
		}
		virtual FBSNetInputFrame ReadInput(uint32) override { FBSNetInputFrame F; F.Buttons = Hands; Hands = 0; return F; }
		virtual void StepOnce(const FBSNetInputFrame& Frame, FBSNetPredictedStep& Out) override
		{
			Play(H, Frame.Buttons);
			Out.Heat = H.Reflex().GetHeat();
			Out.HeatSpills = H.Reflex().HeatSpills();
		}
		virtual FVector Position() const override { return FVector::ZeroVector; }
		virtual void SetPosition(const FVector&) override {}
		virtual void SetVelocity(const FVector&) override {}
		virtual void ReadMotion(double&, double&, double&) const override {}
		virtual bool IsDead() const override { return false; }
		virtual void SetStagger(int32) override {}
		virtual void StopDive() override {}
		virtual int32 ComboCount() const override { return 0; }
		virtual int32 Combo() const override { return -1; }
		virtual void SetCombo(int32) override {}
		virtual bool IsAttacking() const override { return H.IsAttacking(); }
		virtual void ShiftDash(int32) override {}
		virtual void ShiftSkill(int32) override {}
		virtual void ShiftLock(int32) override {}
		virtual void ShiftHeat(int32 Steps) override { H.Reflex().ShiftHeat(Steps); }
		virtual int32 HeatMax() const override { return H.Reflex().Config.HeatMax; }
		virtual int32 HeatSpills() const override { return H.Reflex().HeatSpills(); }
		virtual void SetStrikeConnected(bool) override {}
		virtual int32 UltWindup() const override { return -1; }
		virtual void BeginUlt(int32) override {}
		virtual void CancelUlt() override {}
	};

	/** Distance de combat : Sévère se bat au bout de ses croissants, les autres au contact. */
	inline double RangeOf(int32 Which) { return Which == 1 ? 6.0 : 2.4; }

	/** Étourdit le héros, attend qu'il reste Left ticks, appuie : le geste sort-il dès la fin ? */
	inline bool AnswersAfterStagger(int32 Which, bool bTuned, int32 Gesture, int32 Left)
	{
		// Durée exacte de l'étourdissement, mesurée sur un héros témoin
		int32 Length = 0;
		{
			const auto Probe = Make(Which, bTuned);
			Probe->Run(5);
			Probe->Hurt(20.f);
			while (Probe->IsStaggered() && Length < 60) { Probe->Step(); ++Length; }
		}
		const auto H = Make(Which, bTuned);
		H->FillUlt();
		H->Run(5);
		H->Hurt(20.f);
		H->Run(Length - Left);
		const FGesture& G = Gestures()[Gesture];
		G.Press(*H);
		for (int32 I = 0; I < Left + 3; ++I)
		{
			H->Step();
			if (G.Done(*H)) { return true; }
		}
		return false;
	}

	/** Hasard fixe : mêmes appuis à chaque exécution. */
	struct FDice
	{
		uint32 State;
		int32 Next(int32 Low, int32 High)
		{
			State = State * 1664525u + 1013904223u;
			return Low + static_cast<int32>((State >> 16) % static_cast<uint32>(High - Low + 1));
		}
	};

	enum class EPlay { Mash, Rhythm, Lazy };

	/** Dégâts par seconde contre une grosse cible immobile. bSkills : compétence dès qu'elle revient. */
	inline double Dps(int32 Which, bool bTuned, EPlay Play, bool bSkills, uint32 Seed)
	{
		const auto H = Make(Which, bTuned);
		H->AddTarget(FVector(RangeOf(Which), 0, 0), 0.9f);
		FDice Dice{Seed};
		int32 NextMash = 0;
		int32 Due = 0;
		int32 LastStrike = -1;
		constexpr int32 Ticks = 60 * 90;
		for (int32 T = 0; T < Ticks; ++T)
		{
			if (Play == EPlay::Mash)
			{
				if (T >= NextMash) { H->Keys.bAttack = true; NextMash = T + Dice.Next(6, 9); }
			}
			else
			{
				const int32 Since = H->Reflex().TicksSinceStrike();
				// Humain : vise le milieu de la fenêtre, à ± 4 ticks près (67 ms), plus souvent proche que loin
				if (Since == 0 && LastStrike != 0) { Due = T + (Play == EPlay::Rhythm ? 5 : 11) + (Dice.Next(-4, 4) + Dice.Next(-4, 4)) / 2; }
				LastStrike = Since;
				if (T == Due || (!H->IsAttacking() && T > Due + 20)) { H->Keys.bAttack = true; Due = FMath::Max(Due, T); }
			}
			if (bSkills && T % 30 == 0) { H->Keys.bSkill = true; }
			H->Step();
			H->Pos = FVector(0, 0, H->Pos.Z); // la cible recule d'autant : portée égale pour tous
		}
		return H->Dealt() * 60.0 / Ticks;
	}
	inline double MeanDps(int32 Which, bool bTuned, EPlay Play, bool bSkills = false)
	{
		return (Dps(Which, bTuned, Play, bSkills, 11) + Dps(Which, bTuned, Play, bSkills, 227) + Dps(Which, bTuned, Play, bSkills, 9001)) / 3.0;
	}
	inline const char* NameOf(int32 Which) { static const char* N[4] = {"Fantassin", "Sévère", "Demain-9", "Brèche"}; return N[Which]; }
}

using namespace BSReflexTestUtil;

BS_TEST(FBSReflexStaggerTest, "BestSlayer.Reponse.AppuiPendantEtourdi")
{
	int32 Before = 0;
	int32 After = 0;
	for (int32 H = 0; H < HeroCount; ++H)
	{
		for (int32 G = 0; G < 5; ++G)
		{
			for (const int32 Left : {2, 6, 10})
			{
				Before += AnswersAfterStagger(H, false, G, Left) ? 1 : 0;
				const bool bNow = AnswersAfterStagger(H, true, G, Left);
				After += bNow ? 1 : 0;
				if (!bNow) { std::printf("  sans réponse : %s, %s, %d ticks avant la fin\n", NameOf(H), Gestures()[G].Name, Left); }
			}
		}
	}
	std::printf("  Appuis pendant l'étourdissement qui répondent : %d / 60 avant, %d / 60 après\n", Before, After);
	BS_EQ("Quatre héros, cinq gestes : tout répond", After, 60);
	BS_TRUE("Le jeu de base en perdait", Before < 40);
	BS_PASS;
}

BS_TEST(FBSReflexLastWinsTest, "BestSlayer.Reponse.DernierAppuiGagne")
{
	for (int32 W = 0; W < HeroCount; ++W)
	{
		const auto H = Make(W, true);
		H->Run(5);
		H->Hurt(20.f);
		H->Run(8);
		H->Keys.bAttack = true;
		H->Step();
		H->Keys.bJump = true;
		H->Step();
		bool bAttacked = false;
		bool bJumped = false;
		for (int32 I = 0; I < 14; ++I) { H->Step(); bAttacked |= H->IsAttacking(); bJumped |= H->Vel.Z > 1.0; }
		BS_TRUE("Le saut, dernier appui, sort", bJumped);
		BS_FALSE("Le clic d'avant est oublié", bAttacked);
	}
	BS_PASS;
}

BS_TEST(FBSReflexCooldownTest, "BestSlayer.Reponse.DashEnFinDeRecharge")
{
	for (int32 W = 0; W < HeroCount; ++W)
	{
		for (const bool bEarly : {false, true})
		{
			const auto H = Make(W, true);
			H->Keys.bDash = true;
			H->Step();
			BS_TRUE("Premier dash", H->IsDashing());
			while (H->IsDashing() || H->DashCooldown() > (bEarly ? 25 : 9)) { H->Step(); }
			H->Keys.bDash = true;
			H->Step();
			int32 Wait = 0;
			while (!H->IsDashing() && Wait < 40) { H->Step(); ++Wait; }
			if (bEarly) { BS_EQ("Appui bien trop tôt : pas de dash surprise", Wait, 40); }
			else { BS_TRUE("Appui 9 ticks trop tôt : le dash part dès la recharge", Wait <= 10); }
		}
	}
	BS_PASS;
}

BS_TEST(FBSReflexFinisherFreezeTest, "BestSlayer.Reponse.LeFinisherFigeToujours")
{
	for (int32 W = 0; W < HeroCount; ++W)
	{
		double Worst[2] = {1e9, 1e9};
		double LightOverHeavy[2] = {0, 0};
		for (const bool bTuned : {false, true})
		{
			const auto H = Make(W, bTuned);
			H->AddTarget(FVector(RangeOf(W), 0, 0), 0.9f);
			FBSHitstopModel Stop(H->Feedback.IntOr("hitstop_budget_ms_per_s", 160));
			FBSImpactTuning Impact;
			Impact.Read([&](const TCHAR* Path, float D) { return H->Feedback.NumberOr(Path, D); });
			Stop.Tiers = Impact.Tiers;
			const int32 Full = H->Feedback.IntOr("hitstop_ms.finisher", 0);
			double Light = 0.0;
			int32 Finishers = 0;
			int32 Seen = 0;
			for (int32 T = 0; T < 60 * 8; ++T)
			{
				if (T % 7 == 0) { H->Keys.bAttack = true; }
				H->Step();
				H->Pos = FVector(0, 0, 0);
				const int64 Now = static_cast<int64>(T) * 1000 / 60;
				const int32 Tagged = H->HitsTagged("finisher");
				for (const int32 Ms : H->Freezes)
				{
					const int32 Got = Stop.Request(Now, Ms);
					if (Tagged > Seen) { Worst[bTuned] = FMath::Min(Worst[bTuned], static_cast<double>(Stop.EndMs - Now)); ++Finishers; }
					else { Light = FMath::Max(Light, static_cast<double>(Got)); }
				}
				Seen = Tagged;
			}
			LightOverHeavy[bTuned] = Light / Full;
			BS_TRUE("Le combo boucle", Finishers >= 4);
		}
		std::printf("  %s : pire gel de finisher %.0f ms avant, %.0f ms après ; coup léger = %.0f %% du finisher avant, %.0f %% après\n",
			NameOf(W), Worst[0], Worst[1], LightOverHeavy[0] * 100, LightOverHeavy[1] * 100);
		BS_TRUE("Après : jamais raboté", Worst[1] >= 99.0);
		BS_TRUE("Après : plus long que le pire d'avant", Worst[1] > Worst[0]);
		BS_TRUE("Après : le coup léger pèse moins du tiers", LightOverHeavy[1] < 0.34);
	}
	BS_PASS;
}

BS_TEST(FBSReflexBudgetTest, "BestSlayer.Reponse.BudgetDuGel")
{
	const FBSFlatJson F = File("feedback.json", true);
	FBSImpactTuning Impact;
	Impact.Read([&](const TCHAR* Path, float D) { return F.NumberOr(Path, D); });
	FBSHitstopModel Stop(160);
	Stop.Tiers = Impact.Tiers;
	// Nuée : un coup léger tous les 50 ms pendant 1 s, puis un ultime
	int32 Light = 0;
	for (int64 T = 0; T < 1000; T += 50) { Light += Stop.Request(T, F.IntOr("hitstop_ms.hit", 0)); }
	BS_TRUE("Coups légers plafonnés", Light <= Impact.Tiers.LightPerSMs);
	BS_EQ("L'ultime passe en entier derrière une nuée de coups", Stop.Request(1000, F.IntOr("hitstop_ms.ultimate", 0)), F.IntOr("hitstop_ms.ultimate", 0));
	// Pire cas : coups forts à la chaîne, jamais plus que le total par seconde
	FBSHitstopModel Worst(160);
	Worst.Tiers = Impact.Tiers;
	int32 Sum = 0;
	for (int64 T = 0; T < 1000; T += 150) { Sum += Worst.Request(T, F.IntOr("hitstop_ms.finisher", 0)); }
	BS_TRUE("Anti-saccade : le total par seconde tient", Sum <= Impact.Tiers.TotalPerSMs);
	std::printf("  Gel par seconde : nuée légère %d ms, coups forts à la chaîne %d ms\n", Light, Sum);
	BS_PASS;
}

BS_TEST(FBSReflexShockShapeTest, "BestSlayer.Reponse.FormeDuChoc")
{
	const FBSFlatJson F = File("feedback.json", true);
	FBSImpactTuning Impact;
	Impact.Read([&](const TCHAR* Path, float D) { return F.NumberOr(Path, D); });
	const float M = F.NumberOr("hitstop_freeze.shake_m", 0.f);
	const float Hz = F.NumberOr("hitstop_freeze.shake_hz", 0.f);
	const double First = BSHitstopReturn::Recoil(3.0, 0.0, Impact.PunchM, M, Hz);
	BS_NEAR("La cible part tout de suite, à fond, loin de la lame", First, Impact.PunchM, 1e-6);
	double Late = 0.0;
	for (double T = 0.1; T < 0.13; T += 0.002) { Late = FMath::Max(Late, FMath::Abs(BSHitstopReturn::Recoil(3.0, T, Impact.PunchM, M, Hz))); }
	BS_TRUE("Puis elle se calme avant la reprise", Late < First * 0.15);
	BS_NEAR("Sans réglage : le tremblement d'avant", BSHitstopReturn::Recoil(0.01, 5.0, 0.f, M, Hz), FMath::Sin(0.01 * 2.0 * 3.14159265358979 * Hz) * M, 1e-6);
	double Along = 0.0, Across = 0.0, AlongOld = 0.0, AcrossOld = 0.0;
	FBSShakeModel S;
	S.Axis = FVector2D(1, 0);
	for (int32 I = 0; I < 200; ++I)
	{
		const float T = 0.013f * static_cast<float>(I);
		S.Trauma = 0.6f;
		S.Along = Impact.Along;
		const FVector New = S.Offset(T, 1.f);
		S.Along = 0.f;
		const FVector Old = S.Offset(T, 1.f);
		Along += FMath::Abs(New.X); Across += FMath::Abs(New.Y);
		AlongOld += FMath::Abs(Old.X); AcrossOld += FMath::Abs(Old.Y);
	}
	std::printf("  Secousse dans l'axe / en travers : %.1f avant, %.1f après\n", AlongOld / AcrossOld, Along / Across);
	BS_TRUE("La secousse suit le coup", Along / Across > 2.5);
	BS_NEAR("Sans gagner en force dans l'axe", Along, AlongOld, AlongOld * 0.02);
	BS_PASS;
}

BS_TEST(FBSReflexStepTest, "BestSlayer.Reponse.PasVersLaCible")
{
	for (const int32 W : {0, 2, 3})
	{
		const auto Swing = [W](bool bTuned, double TargetX, double Wall, double Hole)
		{
			const auto H = Make(W, bTuned);
			if (TargetX > 0) { H->AddTarget(FVector(TargetX, 0, 0), 0.4f); }
			H->WallX = Wall;
			H->HoleX = Hole;
			H->Keys.bAttack = true;
			H->Step();
			int32 Guard = 0;
			while (H->IsAttacking() && ++Guard < 80) { H->Step(); }
			const double At = H->Pos.X;
			H->Run(20);
			BS_TRUE("Le pas s'arrête net, sans glisse", H->Pos.X - At < 0.05);
			return H->Pos.X;
		};
		constexpr double Far = 1e9;
		const double Before = Swing(false, 3.0, Far, Far);
		const double After = Swing(true, 3.0, Far, Far);
		std::printf("  %s : coup léger vers une cible à 3 m, avance %.2f m avant, %.2f m après\n", NameOf(W), Before, After);
		BS_TRUE("Le coup porte le corps vers la cible", After > Before + 0.2);
		BS_NEAR("Sans cible : neutre", Swing(true, 0.0, Far, Far), Swing(false, 0.0, Far, Far), 1e-3);
		BS_TRUE("Contre la cible, 0,8 m restent entre elle et lui", Swing(true, 1.4, Far, Far) <= 0.2);
		BS_TRUE("S'arrête au mur", Swing(true, 3.0, 0.5, Far) <= 0.151);
		BS_TRUE("Pas dans le vide", Swing(true, 3.0, Far, 0.3) <= Before + 1e-3);
	}
	BS_PASS;
}

BS_TEST(FBSReflexStepHazardTest, "BestSlayer.Reponse.PasHorsDesZones")
{
	const FVector Front(1, 0, 0);
	const auto Zone = [](double X, double Y, double Radius) { FBSStepHazard Z; Z.Center = FVector(X, Y, 0); Z.Radius = Radius; return Z; };
	const FVector Zero(0, 0, 0);
	BS_NEAR("De face : le corps s'arrête au bord", BSHeroStepRule::BeforeHazard(Zero, Front, 3.0, 0.35, Zone(2.0, 0.0, 1.0)), 0.6, 1e-6);
	BS_NEAR("Elle passe à côté : rien ne change", BSHeroStepRule::BeforeHazard(Zero, Front, 3.0, 0.35, Zone(2.0, 1.5, 1.0)), 3.0, 1e-6);
	BS_NEAR("Dedans, coup vers le cœur : aucun pas", BSHeroStepRule::BeforeHazard(Zero, Front, 3.0, 0.35, Zone(0.5, 0.0, 1.0)), 0.0, 1e-6);
	BS_NEAR("Dedans, coup vers la sortie : le pas l'aide", BSHeroStepRule::BeforeHazard(Zero, Front, 3.0, 0.35, Zone(-0.5, 0.0, 1.0)), 3.0, 1e-6);
	for (const int32 W : {0, 2, 3})
	{
		// Un combo entier vers une cible à 3 m, une flaque de 1 m de rayon entre les deux
		const auto Combo = [W, &Zone](bool bPuddle)
		{
			const auto H = Make(W, true);
			H->AddTarget(FVector(3.0, 0, 0), 0.4f);
			if (bPuddle) { H->Hazards.Add(Zone(1.6, 0.0, 1.0)); }
			for (int32 T = 0; T < 150; ++T) { H->Keys.bAttack = T % 9 == 0; H->Step(); }
			return H->Pos.X;
		};
		const double Free = Combo(false);
		const double Kept = Combo(true);
		std::printf("  %s : trois coups, flaque dont le bord est à 0,60 m : avance %.2f m sans elle, %.2f m avec (corps au bord : 0,25 m)\n", NameOf(W), Free, Kept);
		BS_TRUE("Sans zone, le combo irait dedans", Free > 0.6);
		BS_TRUE("Le corps ne mord jamais sur la flaque", Kept <= 0.25 + 1e-4);
	}
	BS_PASS;
}

BS_TEST(FBSReflexStepCoopTest, "BestSlayer.Reponse.PasEgalChezLHote")
{
	// La cible approche à 3,5 m/s ; l'invité la voit 200 ms en arrière, l'hôte la voit au présent
	constexpr int32 Late = 12;
	for (const int32 W : {0, 2, 3})
	{
		double Worst[2] = {0.0, 0.0};
		for (const bool bFrame : {false, true})
		{
			for (double Start = 1.8; Start < 5.0; Start += 0.1)
			{
				const auto Guest = Make(W, true);
				const auto Host = Make(W, true);
				Guest->bSends = Host->bGiven = bFrame;
				const uint64 Seen = Guest->AddTarget(FVector(Start, 0, 0), 0.4f);
				const uint64 Real = Host->AddTarget(FVector(Start, 0, 0), 0.4f);
				for (int32 T = 0; T < 80; ++T)
				{
					Guest->MoveTarget(Seen, FMath::Max(Start - 3.5 * FMath::Max(T - Late, 0) / 60.0, 1.0));
					Host->MoveTarget(Real, FMath::Max(Start - 3.5 * T / 60.0, 1.0));
					Guest->Keys.bAttack = Host->Keys.bAttack = T % 9 == 0;
					Guest->Step();
					Host->Given = Guest->Given;
					Host->Step();
					Worst[bFrame] = FMath::Max(Worst[bFrame], FMath::Abs(Guest->Pos.X - Host->Pos.X));
				}
			}
		}
		std::printf("  %s : écart invité / hôte pendant un combo : %.2f m avant, %.4f m après\n", NameOf(W), Worst[0], Worst[1]);
		BS_TRUE("Avant, les deux postes ne faisaient pas le même pas", Worst[0] > 0.1);
		BS_NEAR("La place voyage dans la trame : même pas", Worst[1], 0.0, 1e-6);
	}
	// L'hôte garde la main : une place gonflée ne traverse ni mur, ni zone, et ne fait pas un pas plus long
	const auto Lie = [](double Wall, bool bPuddle)
	{
		const auto H = Make(0, true);
		H->WallX = Wall;
		if (bPuddle) { FBSStepHazard Z; Z.Center = FVector(1.6, 0, 0); Z.Radius = 1.0; H->Hazards.Add(Z); }
		H->bGiven = true;
		H->Given = 5.f;
		H->Keys.bAttack = true;
		H->Run(40);
		return H->Pos.X;
	};
	BS_TRUE("Place inventée : le pas garde sa longueur", Lie(1e9, false) <= 0.6);
	BS_TRUE("Place inventée : le mur arrête", Lie(0.5, false) <= 0.151);
	BS_TRUE("Place inventée : la flaque arrête", Lie(1e9, true) <= 0.25);
	BS_PASS;
}

BS_TEST(FBSReflexEarlyReleaseTest, "BestSlayer.Reponse.ClicTropLong")
{
	// Un clic tenu 17 ticks (280 ms), relâché avant le seuil de la charge : le coup sort quand même
	for (int32 W = 0; W < HeroCount; ++W)
	{
		int32 Best[2] = {0, 0};
		for (const bool bTuned : {false, true})
		{
			for (int32 Hold = 10; Hold < 34; ++Hold)
			{
				const auto H = Make(W, bTuned);
				H->AddTarget(FVector(1.8, 0, 0), 0.5f);
				H->Keys.bAttack = true;
				H->bHeld = true;
				H->Run(Hold);
				H->bHeld = false;
				const int32 Hits = H->HitsTagged("combo") + H->HitsTagged("finisher");
				const bool bWas = H->IsAttacking();
				H->Run(3);
				Best[bTuned] += !bWas && H->IsAttacking() && !H->IsLunging() && Hits > 0 ? 1 : 0;
			}
		}
		std::printf("  %s : durées de clic trop long qui donnent le coup suivant : %d avant, %d après\n", NameOf(W), Best[0], Best[1]);
		BS_EQ("Avant : rien ne sortait", Best[0], 0);
		BS_TRUE("Après : le combo continue", Best[1] >= 1);
	}
	BS_PASS;
}

BS_TEST(FBSReflexDashStrikeTest, "BestSlayer.Reponse.PerceeEngagee")
{
	for (const int32 W : {0, 1, 2})
	{
		int32 Safe[3] = {0, 0, 0};
		int32 Long[3] = {0, 0, 0};
		for (int32 Case = 0; Case < 3; ++Case) // 0 avant, 1 après, 2 après avec esquive lue
		{
			const auto H = Make(W, Case > 0);
			H->Keys.bDash = true;
			H->Step();
			H->Run(3);
			if (Case == 2) { H->Hurt(10.f); }
			H->Keys.bAttack = true;
			H->Step();
			for (int32 I = 0; I < 30; ++I)
			{
				if (H->IsLunging()) { ++Long[Case]; Safe[Case] += H->IsInvulnerable() ? 1 : 0; }
				H->Step();
			}
		}
		std::printf("  %s : percée protégée %d / %d ticks avant, %d / %d après, %d / %d après une esquive lue\n", NameOf(W),
			Safe[0], Long[0], Safe[1], Long[1], Safe[2], Long[2]);
		BS_EQ("Avant : intouchable tout du long", Safe[0], Long[0]);
		BS_TRUE("Après : le départ reste sûr, la fin s'expose", Safe[1] == 4 && Safe[1] <= Long[1] / 2);
		BS_EQ("L'esquive lue garde la percée entière", Safe[2], Long[2]);
	}
	BS_PASS;
}

BS_TEST(FBSReflexRushTiredTest, "BestSlayer.Reponse.PerceeEssoufflee")
{
	// Les quatre héros : une deuxième attaque de dash dans les trois secondes s'essouffle et refroidit l'arme ;
	// un vrai temps mort la rend entière, et esquiver sans attaquer ne coûte rien
	struct FRusher
	{
		std::unique_ptr<FHero> H;
		uint64 Foe = 0;
		FRusher(int32 W, bool bNew) : H(Make(W, bNew)) { Foe = H->AddTarget(FVector(3.0, 0, 0), 0.9f); }
		double Rush(bool bAttack, double At = 3.0)
		{
			while (H->DashCooldown() > 0) { H->Step(); }
			const double Before = H->Dealt();
			H->Pos = FVector(0, 0, 0);
			H->MoveTarget(Foe, At);
			H->Keys.bDash = true;
			H->Step();
			H->Keys.bAttack = bAttack;
			H->Step();
			H->Run(24);
			return H->Dealt() - Before;
		}
	};
	for (int32 W = 0; W < HeroCount; ++W)
	{
		struct FTold { double Ratio = 0.0; int32 Heat = 0; };
		const int32 Tire = Make(W, true)->Reflex().Config.RushTireTicks;
		const auto Hit = [W, Tire](bool bNew, int32 Rest, bool bFirstHits)
		{
			FRusher D(W, bNew);
			const double First = D.Rush(true);
			D.H->Run(Tire + 60);
			D.Rush(bFirstHits);
			D.H->Run(Rest);
			D.H->Reflex().ShiftHeat(3);
			FTold Out;
			Out.Ratio = First > 0.0 ? D.Rush(true) / First : 0.0;
			Out.Heat = D.H->Reflex().GetHeat();
			return Out;
		};
		const double Kept = Make(W, true)->Reflex().Config.RushTireMult;
		const FTold Hammered = Hit(true, 0, true), Rested = Hit(true, Tire, true), Dodged = Hit(true, 0, false);
		std::printf("  héros %d : %.2f martelée, %.2f reposée, %.2f après une esquive\n", W, Hammered.Ratio, Rested.Ratio, Dodged.Ratio);
		BS_TRUE("la règle vaut pour ce héros", Kept > 0.0 && Kept <= 0.5);
		BS_NEAR("martelée : sa part, rien de plus", Hammered.Ratio, Kept, 0.05);
		BS_EQ("et l'arme refroidit", Hammered.Heat, 0);
		BS_NEAR("reposée : entière", Rested.Ratio, 1.0, 0.02);
		BS_NEAR("esquiver ne fatigue pas", Dodged.Ratio, 1.0, 0.02);
		BS_NEAR("sans réglage : comme Godot", Hit(false, 0, true).Ratio, 1.0, 0.02);

		// Chaque attaque essoufflée se signale, arme chaude ou froide, et le retour aussi ; aucune annonce de chaleur en double
		for (const int32 Heat : {0, 3})
		{
			FRusher D(W, true);
			const double First = D.Rush(true);
			int32 Weak = 0, Rushes = 1, Twice = 0;
			// Martelée huit secondes : elle redevient entière au bout du délai, on n'y reste jamais enfermé
			int32 Whole = 0;
			while (D.H->Tick < 480)
			{
				while (D.H->DashCooldown() > 0) { D.H->Step(); }
				D.H->Reflex().ShiftHeat(Heat);
				const int32 Told = D.H->CountSaid(EBSHeroReflexKind::RushTired);
				const int32 Spilt = D.H->CountSaid(EBSHeroReflexKind::HeatLost);
				const bool bWeak = D.Rush(true) < 0.6 * First;
				Twice += bWeak ? D.H->CountSaid(EBSHeroReflexKind::HeatLost) - Spilt : 0;
				++Rushes;
				Weak += bWeak ? 1 : 0;
				Whole += bWeak ? 0 : 1;
				BS_EQ("chaque attaque essoufflée se signale", D.H->CountSaid(EBSHeroReflexKind::RushTired) - Told, bWeak ? 1 : 0);
			}
			const int32 Back = D.H->CountSaid(EBSHeroReflexKind::RushReady);
			std::printf("  héros %d, chaleur %d : %d attaques, %d essoufflées, %d retours\n", W, Heat, Rushes, Weak, Back);
			BS_TRUE("martelée sans fin, elle redevient entière toutes les trois secondes", Weak >= 3 && Whole >= 480 / Tire - 1);
			BS_TRUE("le retour se dit une fois par essoufflement, jamais plus", Back >= Whole && Back <= Whole + 1);
			BS_EQ("la chaleur perdue ne se dit pas en plus", Twice, 0);
			D.H->Run(Tire + 1);
			const int32 Rested2 = D.H->CountSaid(EBSHeroReflexKind::RushReady);
			D.H->Run(Tire * 2);
			BS_EQ("au repos : plus rien à dire", D.H->CountSaid(EBSHeroReflexKind::RushReady), Rested2);
		}
		{
			FRusher D(W, true);
			D.Rush(true);
			D.H->Run(Tire + 60);
			BS_EQ("une seule attaque entière : aucun signal", D.H->CountSaid(EBSHeroReflexKind::RushTired) + D.H->CountSaid(EBSHeroReflexKind::RushReady), 0);
			D.Rush(true);
			for (int32 I = 0; I < 3; ++I) { D.Rush(false, 30.0); } // loin de tout : le bélier de Brèche, lui, frappe ce qu'il traverse
			BS_EQ("esquiver, même fatigué : aucun signal", D.H->CountSaid(EBSHeroReflexKind::RushTired), 0);
		}
	}
	BS_PASS;
}

BS_TEST(FBSReflexRipeEchoTest, "BestSlayer.Reponse.EchoMur")
{
	// Demain-9 : l'écho mûrit pendant l'ancre. Rappeler trop tôt, au bon moment, ou l'oublier : le bon moment paie nettement
	const auto Echo = [](int32 Wait, int32& OutTold)
	{
		const auto H = Make(2, true);
		FBSDemain9Kit& Kit = static_cast<FDemain9&>(*H).Kit;
		H->bWalks = true;
		H->Keys.bSkill = true;
		H->Step();
		// Au point d'arrivée, hors du chemin du retour : seul l'écho du départ le touche
		H->AddTarget(H->Pos + FVector(0, 1.9, 0), 0.4f);
		const double Before = H->Dealt();
		OutTold = 0;
		for (int32 T = 0; T < 120; ++T)
		{
			H->Keys.bSkill = Wait >= 0 && T == Wait && Kit.HasRecast();
			const bool bWas = Kit.IsEchoRipe();
			H->Step();
			OutTold += !bWas && Kit.IsEchoRipe() ? 1 : 0;
		}
		return H->Dealt() - Before;
	};
	int32 Told[3] = {};
	const double Early = Echo(15, Told[0]), Ripe = Echo(62, Told[1]), Lost = Echo(-1, Told[2]);
	std::printf("  écho : %.0f trop tôt, %.0f mûr, %.0f oublié\n", Early, Ripe, Lost);
	BS_TRUE("tôt ou oublié : l'écho frappe quand même", Early > 0.0 && Lost > 0.0);
	BS_TRUE("mûr : bien plus que tôt, nettement plus qu'oublié", Ripe >= 1.5 * Early && Ripe >= 1.3 * Lost);
	const double Plain = static_cast<FDemain9&>(*Make(2, true)).Kit.GetConfig().DepartureEcho;
	BS_TRUE("oubliée : un peu plus que l'écho simple, pour le joueur lent", Lost > 1.1 * Plain && Lost < 1.5 * Plain);
	BS_EQ("rappelée trop tôt : jamais mûr", Told[0], 0);
	BS_EQ("mûr : annoncé une fois", Told[1] + Told[2], 2);
	BS_PASS;
}

BS_TEST(FBSReflexReboundRulesTest, "BestSlayer.Reponse.FrappeAuRebond")
{
	for (int32 W = 0; W < HeroCount; ++W)
	{
		const auto H = Make(W, true);
		H->AddTarget(FVector(RangeOf(W), 0, 0), 0.9f);
		const auto ClickAt = [&H](int32 After)
		{
			int32 Guard = 0;
			while (H->Reflex().TicksSinceStrike() != After && ++Guard < 90) { H->Step(); H->Pos.X = 0.0; }
			H->Keys.bAttack = true;
			H->Step();
		};
		const int32 Max = H->Reflex().Config.HeatMax;
		H->Keys.bAttack = true;
		H->Step();
		int32 Guard = 0;
		// Un clic juste par coup : la chaleur monte, puis le finisher à chaleur pleine est une Trempe
		while (H->CountSaid(EBSHeroReflexKind::Temper) == 0 && ++Guard < 12) { ClickAt(4); }
		BS_EQ("Trois clics justes d'affilée donnent la Trempe", H->CountSaid(EBSHeroReflexKind::Temper), 1);
		BS_TRUE("Elle arrive vite", H->CountSaid(EBSHeroReflexKind::Rebound) <= Max + 3);
		BS_EQ("Et ne coûte aucune chaleur en route", H->CountSaid(EBSHeroReflexKind::HeatLost), 0);
		// Marteler la perd
		ClickAt(4);
		ClickAt(4);
		BS_TRUE("De nouveau chaud", H->Reflex().GetHeat() > 0);
		H->Keys.bAttack = true;
		H->Step();
		H->Keys.bAttack = true;
		H->Step();
		BS_EQ("Marteler le clic refroidit l'arme", H->Reflex().GetHeat(), 0);
		// Se faire toucher aussi
		H->Run(120);
		H->Keys.bAttack = true;
		H->Step();
		ClickAt(4);
		BS_EQ("Le clic juste ne paie pas tout de suite", H->Reflex().GetHeat(), 0);
		for (int32 I = 0; I < 40 && H->Reflex().GetHeat() == 0; ++I) { H->Step(); H->Pos.X = 0.0; }
		BS_EQ("Il paie quand le coup suivant part", H->Reflex().GetHeat(), 1);
		H->Hurt(20.f);
		BS_EQ("Un coup reçu la fait perdre", H->Reflex().GetHeat(), 0);
	}
	const auto Old = Make(0, false);
	Old->AddTarget(FVector(2.4, 0, 0), 0.9f);
	for (int32 I = 0; I < 200; ++I) { Old->Keys.bAttack = I % 9 == 0; Old->Step(); }
	BS_EQ("Sans réglage : aucune annonce", Old->Said.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSReflexEmptyAirTest, "BestSlayer.Reponse.LeVideNeChauffePas")
{
	for (int32 W = 0; W < HeroCount; ++W)
	{
		int32 Hot[2] = {0, 0};
		int32 Spoiled = 0;
		for (int32 Case = 0; Case < 3; ++Case) // 0 dans le vide, 1 sur une cible, 2 sur une cible avec un clic de trop par coup
		{
			const auto H = Make(W, true);
			if (Case > 0) { H->AddTarget(FVector(RangeOf(W), 0, 0), 0.9f); }
			for (int32 T = 0; T < 400; ++T)
			{
				const int32 Since = H->Reflex().TicksSinceStrike();
				H->Keys.bAttack = Since == 4 || (Case == 2 && Since == 7) || (!H->IsAttacking() && T % 30 == 0);
				H->Step();
				H->Pos.X = 0.0;
			}
			const int32 Gained = H->CountSaid(EBSHeroReflexKind::Rebound);
			if (Case < 2) { Hot[Case] = Gained; } else { Spoiled = Gained; }
		}
		std::printf("  %s : crans gagnés en 400 ticks au rythme : %d dans le vide, %d sur une cible, %d avec un clic de trop\n", NameOf(W), Hot[0], Hot[1], Spoiled);
		BS_EQ("Frapper dans le vide ne chauffe pas l'arme", Hot[0], 0);
		BS_TRUE("Toucher, si", Hot[1] >= 4);
		BS_EQ("Un clic de trop dans le même coup l'annule", Spoiled, 0);
	}
	// Chaque cran a sa note, la perte a la sienne
	FBSHeroReflexEvent Told;
	Told.Kind = EBSHeroReflexKind::Rebound;
	Told.HeatMax = 3;
	TSet<FString> Notes;
	for (int32 Heat = 1; Heat <= 3; ++Heat) { Told.Heat = Heat; Notes.Add(BSHeroReflexCue(Told)); }
	Told.Kind = EBSHeroReflexKind::HeatLost;
	Notes.Add(BSHeroReflexCue(Told));
	Told.Kind = EBSHeroReflexKind::Temper;
	Notes.Add(BSHeroReflexCue(Told));
	BS_EQ("Cinq annonces, cinq sons", Notes.Num(), 5);
	// Coup vu par l'invité seul ou par l'hôte seul : les crans se décalent, sans sortir de 0 à HeatMax
	FBSHeroReflex R;
	R.Config.ReboundTo = 9;
	R.Config.HeatMax = 3;
	R.Config.HeatTicks = 90;
	R.ShiftHeat(5);
	BS_EQ("Plafond", R.GetHeat(), 3);
	BS_TRUE("Arme pleine", R.IsHot());
	R.ShiftHeat(-9);
	BS_EQ("Plancher", R.GetHeat(), 0);
	BS_PASS;
}

BS_TEST(FBSReflexGuestHeatTest, "BestSlayer.Reponse.ChaleurDeLInvite")
{
	// 30 s au rythme parfait ; l'invité voit la cible 0,4 m plus près, ses coups touchent donc avant ceux de l'hôte
	constexpr int32 Delay = 6;
	for (int32 W = 0; W < HeroCount; ++W)
	{
		const auto Guest = Make(W, true);
		const auto Host = Make(W, true);
		Host->AddTarget(FVector(RangeOf(W), 0, 0), 0.4f);
		Guest->AddTarget(FVector(RangeOf(W) - 0.4, 0, 0), 0.4f);
		FBSNetConfig Net;
		Net.DeadzoneM = 1.f;
		Net.BufferTarget = 2;
		FPredicted Body(*Guest);
		FBSNetHeroPredictor Predictor(Body, Net);
		TArray<FBSNetInputFrame> Wire;
		TArray<FBSNetAck> Back;
		int32 Apart = 0;
		int32 Empty = 0;
		for (int32 T = 0; T < 1800; ++T)
		{
			if (Back.Num() > Delay) { Predictor.QueueAck(Back[0]); Back.RemoveAt(0); }
			const int32 Since = Guest->Reflex().TicksSinceStrike();
			if (Since == 4 || (!Guest->IsAttacking() && ++Empty % 20 == 1)) { Body.Hands = FBSNetInputFrame::Attack; }
			for (const FBSNetInputFrame& F : Predictor.Tick()) { Wire.Add(F); }
			if (Wire.Num() <= Delay) { continue; }
			FPredicted::Play(*Host, Wire[0].Buttons);
			FBSNetAck A;
			A.Tick = Wire[0].Tick;
			A.Depth = 2;
			A.Flags = FBSNetAck::Floor;
			A.Combo = -1;
			A.Heat = Host->Reflex().GetHeat();
			if (const FBSNetPredictedStep* Then = Predictor.Core().StepAt(A.Tick)) { Apart += Then->Heat != A.Heat ? 1 : 0; }
			Back.Add(A);
			Wire.RemoveAt(0);
		}
		std::printf("  %s : Trempes %d chez l'invité, %d chez l'hôte ; pertes annoncées %d et %d ; ticks en écart %d sur 1800\n", NameOf(W),
			Guest->CountSaid(EBSHeroReflexKind::Temper), Host->CountSaid(EBSHeroReflexKind::Temper),
			Guest->CountSaid(EBSHeroReflexKind::HeatLost), Host->CountSaid(EBSHeroReflexKind::HeatLost), Apart);
		BS_EQ("Rythme parfait : aucune perte annoncée chez l'invité", Guest->CountSaid(EBSHeroReflexKind::HeatLost), 0);
		BS_EQ("Ni chez l'hôte", Host->CountSaid(EBSHeroReflexKind::HeatLost), 0);
		BS_TRUE("Les Trempes suivent celles de l'hôte", Host->CountSaid(EBSHeroReflexKind::Temper) >= 5
			&& FMath::Abs(Guest->CountSaid(EBSHeroReflexKind::Temper) - Host->CountSaid(EBSHeroReflexKind::Temper)) <= 1);
	}
	// Marteler : un cran pris par hasard se perd sans un mot
	FBSHeroReflex R;
	R.Config.ReboundTo = 9;
	R.Config.HeatMax = 3;
	R.Config.HeatTicks = 90;
	for (const int32 Steps : {1, 2})
	{
		R.ShiftHeat(Steps);
		R.Interrupted(true);
		BS_EQ("Annoncée à partir de deux crans", R.TakeEvents().Num(), Steps - 1);
	}
	BS_PASS;
}

BS_TEST(FBSReflexTemperWeightTest, "BestSlayer.Reponse.LaTrempePeseLePlus")
{
	for (int32 W = 0; W < HeroCount; ++W)
	{
		const auto H = Make(W, true);
		H->AddTarget(FVector(RangeOf(W), 0, 0), 0.9f);
		int32 Plain = 0;
		int32 Hot = 0;
		bool bHotSwing = false;
		int32 Tagged = 0;
		// D'abord marteler (finishers ordinaires), puis jouer au rythme (Trempes)
		for (int32 T = 0; T < 900; ++T)
		{
			const int32 Since = H->Reflex().TicksSinceStrike();
			H->Keys.bAttack = T < 400 ? T % 7 == 0 : Since == 4 || (!H->IsAttacking() && T % 30 == 0);
			H->Step();
			H->Pos.X = 0.0;
			if (H->CountSaid(EBSHeroReflexKind::Temper) > Tagged) { ++Tagged; bHotSwing = true; }
			for (const int32 Ms : H->Freezes)
			{
				if (bHotSwing) { Hot = FMath::Max(Hot, Ms); } else { Plain = FMath::Max(Plain, Ms); }
			}
			if (!H->IsAttacking()) { bHotSwing = false; }
		}
		const float Shake = H->Feedback.NumberOr("shake.temper", 0.f);
		std::printf("  %s : arrêt demandé, finisher %d ms, Trempe %d ms ; secousse de la Trempe %.2f\n", NameOf(W), Plain, Hot, Shake);
		BS_TRUE("La Trempe est sortie", Tagged >= 2);
		BS_TRUE("Elle fige plus longtemps que tout le reste du combo", Hot >= Plain + 20);
		BS_TRUE("Et secoue plus fort qu'un finisher", Shake > H->Feedback.NumberOr("shake.finisher", H->Feedback.NumberOr("shake.heavy", 1.f)));
	}
	// Elle doit aussi passer le plafond des arrêts, entière
	const FBSFlatJson F = File("feedback.json", true);
	FBSImpactTuning Impact;
	Impact.Read([&](const TCHAR* Path, float D) { return F.NumberOr(Path, D); });
	FBSHitstopModel Stop(160);
	Stop.Tiers = Impact.Tiers;
	for (int64 T = 0; T < 600; T += 100) { Stop.Request(T, F.IntOr("hitstop_ms.hit", 0)); }
	BS_EQ("La Trempe passe en entier derrière trois coups légers", Stop.Request(700, F.IntOr("hitstop_ms.temper", 0)), F.IntOr("hitstop_ms.temper", 0));
	BS_PASS;
}

BS_TEST(FBSReflexMasteryTest, "BestSlayer.Reponse.MaitrisePayee")
{
	double Base[4], Mash[4], Expert[4], Lazy[4], SkillOld[4], SkillNew[4];
	for (int32 W = 0; W < HeroCount; ++W)
	{
		Base[W] = MeanDps(W, false, EPlay::Mash);
		Mash[W] = MeanDps(W, true, EPlay::Mash);
		Lazy[W] = MeanDps(W, true, EPlay::Lazy);
		Expert[W] = MeanDps(W, true, EPlay::Rhythm);
		SkillOld[W] = MeanDps(W, false, EPlay::Mash, true);
		SkillNew[W] = MeanDps(W, true, EPlay::Mash, true);
		std::printf("  %-10s martelé %.1f avant → %.1f ; sans rythme %.1f ; au rythme %.1f (+%.0f %%) ; avec compétence %.1f → %.1f\n", NameOf(W),
			Base[W], Mash[W], Lazy[W], Expert[W], (Expert[W] / Mash[W] - 1.0) * 100, SkillOld[W], SkillNew[W]);
	}
	std::printf("  Demain-9 / Brèche : +%.0f %% avant, +%.0f %% après (combo) ; +%.0f %% → +%.0f %% (avec compétence)\n", (Base[2] / Base[3] - 1) * 100,
		(Mash[2] / Mash[3] - 1) * 100, (SkillOld[2] / SkillOld[3] - 1) * 100, (SkillNew[2] / SkillNew[3] - 1) * 100);
	for (int32 W = 0; W < HeroCount; ++W)
	{
		const double Gain = Expert[W] / Mash[W] - 1.0;
		BS_TRUE("Le rythme paie de 25 à 40 %", Gain >= 0.25 && Gain <= 0.40);
		BS_TRUE("Ne pas jouer au rythme ne punit pas", Lazy[W] >= Mash[W] * 0.85);
	}
	BS_TRUE("L'écart Demain-9 / Brèche passe sous 30 %", Mash[2] / Mash[3] < 1.30);
	BS_PASS;
}

BS_TEST(FBSReflexBlowNumberTest, "BestSlayer.Reponse.UneFrappeUnNumero")
{
	// Les effets d'objets comptent ces numéros : une lame, un croissant ou un rempart en vol n'en a qu'un, quel que soit le
	// nombre d'ennemis et le moment où il les touche
	for (int32 W = 0; W < 4; ++W)
	{
		const auto Hero = Make(W, true);
		FHero& H = *Hero;
		for (int32 I = 0; I < 6; ++I) { H.AddTarget(FVector(1.3 + 0.45 * I, I % 2 == 0 ? 0.35 : -0.35, 0), 0.4f); }
		// Au bout de la course des croissants, là où ils s'écartent
		H.AddTarget(FVector(6.4, 2.0, 0), 0.6f);
		H.AddTarget(FVector(6.4, -2.0, 0), 0.6f);
		for (int32 T = 0; T < 600; ++T)
		{
			H.Keys.bAttack = T % 6 == 0;
			H.Step();
		}
		H.Run(60);
		TArray<int32> Numbers;
		int32 Late = 0;
		const TArray<FHero::FBlowHit> Hits = H.Blows();
		for (int32 I = 0; I < Hits.Num(); ++I)
		{
			BS_TRUE("coup du combo : numéro positif", Hits[I].Blow > 0);
			if (!Numbers.Contains(Hits[I].Blow)) { Numbers.Add(Hits[I].Blow); } else { ++Late; }
			for (int32 K = 0; K < I; ++K) { BS_FALSE("une cible, une fois par numéro", Hits[K].Blow == Hits[I].Blow && Hits[K].Target == Hits[I].Target); }
		}
		BS_TRUE("plusieurs ennemis par frappe", Late > Numbers.Num() / 2);
		BS_EQ("autant de numéros que de coups lancés", Numbers.Num(), H.Reflex().CurrentSwing());
		// La ruée a le sien, négatif, le même pour tous ceux qu'elle traverse
		H.Keys.bDash = true;
		for (int32 T = 0; T < 40; ++T)
		{
			H.MoveTarget(1, H.Pos.X + 1.5);
			H.MoveTarget(2, H.Pos.X + 2.0);
			H.Keys.bAttack = T == 3;
			H.Step();
		}
		int32 Rush = 0;
		for (const FHero::FBlowHit& Hit : H.Blows())
		{
			if (Hit.Blow < 0) { ++Rush; BS_EQ("une ruée, un numéro", Hit.Blow, -1); }
		}
		BS_TRUE("la ruée touche", Rush > 0);
	}
	BS_PASS;
}

BS_TEST(FBSReflexFrameMotionTest, "BestSlayer.Reponse.MemeDistanceA30A60A144")
{
	// Percée du Fantassin suivie d'un coup, déplacée comme par le moteur : une fois par image
	const auto Travel = [](double Fps, bool bMean)
	{
		FFantassin H(true);
		FBSFrameMotion Motion;
		double X = 0.0;
		double Bank = 0.0;
		FVector Engine(0, 0, 0);
		H.MoveDir = FVector(1, 0, 0);
		int32 Ticks = 0;
		for (int32 Frame = 0; Frame < static_cast<int32>(Fps * 1.2); ++Frame)
		{
			Bank += 1.0 / Fps;
			Motion.BeginFrame();
			while (Bank >= 1.0 / 60.0 - 1e-9)
			{
				H.Vel = bMean ? Motion.Resume(Engine, 0.01) : Engine;
				if (Ticks == 6) { H.Keys.bDash = true; }
				if (Ticks == 11) { H.Keys.bAttack = true; }
				if (Ticks == 34) { H.Keys.bAttack = true; }
				H.Step();
				++Ticks;
				Engine = H.Vel;
				Motion.AddTick(Engine);
				Bank -= 1.0 / 60.0;
			}
			if (bMean) { Engine = Motion.EndFrame(Engine); }
			X += Engine.X / Fps;
		}
		return X;
	};
	const double At60 = Travel(60, true);
	const double At30 = Travel(30, true);
	const double At144 = Travel(144, true);
	const double Old30 = Travel(30, false);
	std::printf("  Distance : 60 images/s %.2f m ; 30 images/s %.2f m avant, %.2f m après ; 144 images/s %.2f m\n", At60, Old30, At30, At144);
	BS_TRUE("30 images/s : comme à 60, à 2 % près", FMath::Abs(At30 - At60) < At60 * 0.02);
	BS_TRUE("144 images/s : comme à 60, à 2 % près", FMath::Abs(At144 - At60) < At60 * 0.02);
	BS_TRUE("Avant, 30 images/s s'écartait davantage", FMath::Abs(Old30 - At60) > FMath::Abs(At30 - At60));
	FBSFrameMotion Wall;
	Wall.BeginFrame();
	Wall.AddTick(FVector(10, 0, 0));
	Wall.AddTick(FVector(20, 0, 0));
	BS_NEAR("Moyenne de l'image", Wall.EndFrame(FVector(20, 0, 3)).X, 15.0, 1e-9);
	BS_NEAR("Un mur a freiné le héros : le combat repart de là", Wall.Resume(FVector(0, 0, 3), 1.0).X, 0.0, 1e-9);
	BS_PASS;
}

#endif
