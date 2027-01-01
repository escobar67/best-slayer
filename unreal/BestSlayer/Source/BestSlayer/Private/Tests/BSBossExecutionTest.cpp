// Étourdissement rare et exécution des boss (BSBossLogic, BSBossExecution) : règles, puis mesure avant / après par héros et par
// boss, avec les vrais kits (BSKitBench) et le duel des ripostes (BSBossDuel). Cloud seulement : les réglages y sont lus.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSBossDuel.h"
#include "BSExecutionClipsFixture.h"
#include "BSKitBench.h"
#include "Presentation/BSBossFraming.h"

namespace BSBossExecutionTest
{
	const char* const Heroes[] = {"fantassin", "severe", "demain_9", "breche"};
	/** Torse des boss étourdis, peau comprise, du centre du boss vers le héros (m) : os relevés par body-motion/etourdi.sh, plus up_m et pad_m. */
	struct FChest { const char* Boss; float AheadM; float HeightM; };
	const FChest Chests[] = {{"contremaitre", 0.99f + 1.2f, 4.39f}, {"mere_crachat", 0.83f + 1.f, 1.54f}, {"grand_recycleur", -0.22f + 1.3f, 2.12f + 0.9f}, {"astrarique", 0.17f + 1.2f, 1.88f}};

	/** Ce que le vrai kit doit à la jauge, et ses dégâts, par seconde de frappe pleine. */
	struct FKit { double Gauge = 0.0, Dps = 0.0; };
	const FKit& KitOf(int32 Which, float AttackSpeed)
	{
		static std::map<std::string, FKit> Known;
		const std::string Key = std::to_string(Which) + "@" + std::to_string(FMath::RoundToInt(AttackSpeed * 100.f));
		const auto It = Known.find(Key);
		if (It != Known.end()) { return It->second; }
		FBSHeroStats Stats = BSKitBench::Neutral(true, nullptr);
		Stats.Find(TEXT("attack_speed_mult"))->Def.Base = AttackSpeed;
		const FBSBossStagger Gains(BSBossTunedFixture::Common(), 1, 1.f);
		FKit Out;
		for (uint32 Hand = 0; Hand < 3; ++Hand)
		{
			const BSKitBench::FRate One = BSKitBench::Fight(Which, true, Stats, {}, BSKitBench::FFight(), 11u + 977u * Hand);
			Out.Dps += One.Sum() / 3.0;
			for (const auto& Tag : One.Hits) { Out.Gauge += Tag.second * Gains.GainFor(FName(Tag.first.c_str()), false) / 3.0; }
		}
		return Known[Key] = Out;
	}
}

BS_TEST(FBSBossExecutionThresholdTest, "BestSlayer.BossExecution.SeuilCroissant")
{
	// Arrange : les réglages d'Unreal, puis ceux de Godot
	const FBSBossCommonData Common = BSBossTunedFixture::Common();
	const auto Rare = [&Common](const TCHAR* Key) { return Common.Stagger.FindRef(FName(Key)); };
	const auto FallOnce = [](FBSBossStagger& S)
	{
		while (!S.AddAmount(1.f)) {}
		// À genoux : ni coup ni gain direct ne remplit la suite
		S.AddHit(TEXT("finisher"));
		S.AddAmount(500.f);
		while (!S.Tick(true)) {}
	};
	// Act / Assert : chaque étourdissement relève le suivant, jusqu'au plafond
	FBSBossStagger S(Common, 1, Common.CoopStaggerPerHero);
	S.MakeRare(Common);
	const float First = Rare(TEXT("rare_threshold"));
	BS_TRUE("le premier se mérite plus qu'avant", First > Rare(TEXT("threshold")));
	for (int32 N = 0; N < 6; ++N)
	{
		BS_NEAR("seuil", S.GetThreshold(), First * FMath::Min(1.f + Rare(TEXT("rare_growth")) * static_cast<float>(N), Rare(TEXT("rare_cap"))), 1e-2);
		FallOnce(S);
		BS_EQ("compté", S.GetStuns(), N + 1);
		BS_NEAR("la jauge repart de zéro, rien n'est monté pendant l'étourdissement", S.GetValue(), 0.0, 1e-4);
	}
	BS_NEAR("plafond tenu", S.GetThreshold(), First * Rare(TEXT("rare_cap")), 1e-2);

	// À plusieurs, le seuil monte avec l'équipe ; un joueur qui part le rend, à la même part de jauge
	FBSBossStagger Team(Common, 2, Common.CoopStaggerPerHero);
	Team.MakeRare(Common);
	const float Two = Team.GetThreshold();
	BS_NEAR("deux joueurs", Two, First * FBSBossStagger::ThresholdFor(1.f, Common.CoopStaggerPerHero, 2), 1e-2);
	FallOnce(Team);
	Team.AddAmount(50.f);
	const float Part = Team.GetValue() / Team.GetThreshold();
	const float Before = Team.GetThreshold();
	Team.Rescale(First / Two);
	BS_NEAR("même part de jauge", Team.GetValue() / Team.GetThreshold(), Part, 1e-4);
	BS_NEAR("seuil rendu", Team.GetThreshold(), Before * First / Two, 1e-2);

	// L'Astrarique en Cauchemar, gardée presque sans pause : le seuil monte encore, mais moins haut
	const float Worst = BSBossDuel::Num("difficulties.cauchemar.boss_stagger_cap.astrarique", 0.f);
	FBSBossStagger Hard(Common, 1, 1.f);
	Hard.MakeRare(Common, Worst);
	for (int32 N = 0; N < 6; ++N) { FallOnce(Hard); }
	BS_NEAR("plafond du Cauchemar", Hard.GetThreshold(), First * Worst, 1e-2);
	BS_TRUE("entre le premier seuil et le plafond commun", Worst > 1.f && Worst < Rare(TEXT("rare_cap")));

	// Débordement et données de Godot : rien ne change
	FBSBossStagger Plain(Common, 1, 1.f);
	FallOnce(Plain);
	BS_NEAR("sans l'appel (Débordement), le seuil ne bouge pas", Plain.GetThreshold(), Rare(TEXT("threshold")), 1e-3);
	const FBSBossCommonData Godot = BSBossJsonFixture::Common();
	FBSBossStagger Old(Godot, 1, 1.f);
	Old.MakeRare(Godot);
	FallOnce(Old);
	BS_NEAR("données de Godot : même seuil", Old.GetThreshold(), Godot.Stagger.FindRef(TEXT("threshold")), 1e-3);
	BS_PASS;
}

BS_TEST(FBSBossExecutionOnceTest, "BestSlayer.BossExecution.UneSeuleFois")
{
	// Arrange
	const FBSBossExecutionConfig C = BSBossDuel::Execution();
	BS_TRUE("réglages lus", C.IsOn() && C.Heroes.Num() == 4);
	const FName Combo(TEXT("combo"));
	const FName Severe(TEXT("severe"));
	const FName Fantassin(TEXT("fantassin"));
	FBSBossExecution E;
	BS_FALSE("debout, rien n'est offert", E.Accepts(C, Fantassin, Combo, 0.f));
	E.StunBegan(C);
	BS_FALSE("il tombe : le coup qui l'a mis à genoux ne l'exécute pas", E.Accepts(C, Fantassin, Combo, 0.f));
	int32 Ticks = 0;
	while (!E.IsOffered() && Ticks < 600) { E.Tick(); ++Ticks; }
	BS_NEAR("offerte après arm_s", Ticks / 60.f, C.ArmS, 0.02);
	// Assert : la touche d'attaque et la portée, pas autre chose
	for (const TCHAR* Id : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		const float Reach = C.Of(FName(Id))->ReachM;
		BS_TRUE("coup de la touche d'attaque, à portée", E.Accepts(C, FName(Id), Combo, Reach - 0.1f));
		BS_FALSE("trop loin", E.Accepts(C, FName(Id), Combo, Reach + 0.1f));
		for (const TCHAR* Tag : {TEXT("blade"), TEXT("chain_lightning"), TEXT("couronne"), TEXT("citadelle"), TEXT("execution")})
		{
			BS_FALSE("compétence, ultime et objets ne la prennent pas", E.Accepts(C, FName(Id), FName(Tag), 0.f));
		}
	}
	BS_TRUE("Sévère l'atteint de plus loin que tous", C.Of(Severe)->ReachM > 1.8f * C.Of(Fantassin)->ReachM);
	BS_TRUE("et frappe sans se coller", C.Of(Severe)->StandM > 2.f * C.Of(Fantassin)->StandM);
	// Act : deux joueurs la veulent au même instant
	BS_TRUE("le premier la prend", E.Begin(C, Severe));
	BS_FALSE("le second ne la prend pas", E.Accepts(C, Fantassin, Combo, 0.f) || E.Begin(C, Fantassin));
	int32 Blows = 0;
	int32 Overs = 0;
	for (int32 I = 0; I < 600; ++I)
	{
		const EBSExecutionBeat Beat = E.Tick();
		Blows += Beat == EBSExecutionBeat::Blow ? 1 : 0;
		Overs += Beat == EBSExecutionBeat::Over ? 1 : 0;
		BS_FALSE("plus rien à prendre sur cet étourdissement", E.Accepts(C, Fantassin, Combo, 0.f));
	}
	BS_TRUE("un seul coup, une seule fin", Blows == 1 && Overs == 1);
	E.StunEnded();
	E.StunBegan(C);
	while (!E.IsOffered()) { E.Tick(); }
	BS_TRUE("l'étourdissement suivant en rouvre une", E.Accepts(C, Fantassin, Combo, 0.f));
	E.StunEnded();
	BS_FALSE("non prise, elle se perd avec lui", E.Accepts(C, Fantassin, Combo, 0.f));
	// Sans la section (données de Godot) : jamais offerte
	TArray<FString> Errors;
	FBSBossExecutionConfig None;
	None.Load(FBSFlatJson(), Errors);
	FBSBossExecution Off;
	Off.StunBegan(None);
	for (int32 I = 0; I < 200; ++I) { Off.Tick(); }
	BS_TRUE("éteinte, sans erreur", !None.IsOn() && Errors.Num() == 0 && !Off.IsOffered());
	BS_PASS;
}

BS_TEST(FBSBossExecutionCancelTest, "BestSlayer.BossExecution.Annulation")
{
	const FBSBossExecutionConfig C = BSBossDuel::Execution();
	const FName Id(TEXT("breche"));
	const auto Offered = [&C]() { FBSBossExecution E; E.StunBegan(C); while (!E.IsOffered()) { E.Tick(); } return E; };
	// Boss mort ou phase changée avant le coup : aucun coup ne tombera, et le héros est libre
	FBSBossExecution Early = Offered();
	Early.Begin(C, Id);
	for (int32 I = 0; I < 5; ++I) { Early.Tick(); }
	BS_TRUE("un geste était en cours", Early.Cancel());
	BS_TRUE("coupée", Early.GetStep() == EBSExecutionStep::Cancelled && !Early.IsPlaying());
	for (int32 I = 0; I < 300; ++I) { BS_TRUE("plus aucun coup", Early.Tick() == EBSExecutionBeat::None); }
	// Après : le coup reste acquis, le geste est rendu
	FBSBossExecution Late = Offered();
	Late.Begin(C, Id);
	while (Late.Tick() != EBSExecutionBeat::Blow) {}
	BS_TRUE("le coup est porté, le héros est libre", Late.Cancel() && Late.GetStep() == EBSExecutionStep::Done && !Late.IsPlaying());
	// Offerte mais pas prise : l'offre s'en va sans bruit
	FBSBossExecution Shown = Offered();
	BS_FALSE("aucun geste à couper", Shown.Cancel());
	BS_FALSE("le signe disparaît", Shown.IsOffered());
	// Coupée pendant l'attente : elle ne s'ouvre plus
	FBSBossExecution Waiting;
	Waiting.StunBegan(C);
	Waiting.Cancel();
	for (int32 I = 0; I < 300; ++I) { Waiting.Tick(); }
	BS_FALSE("jamais offerte", Waiting.IsOffered());
	BS_PASS;
}

BS_TEST(FBSBossExecutionGestureTest, "BestSlayer.BossExecution.GesteEtDuree")
{
	// Arrange
	const FBSBossExecutionConfig C = BSBossDuel::Execution();
	const FBSBossCommonData Common = BSBossTunedFixture::Common();
	const auto Find = [](const char* Hero, const FString& Clip) -> const BSExecutionClipsFixture::FClip*
	{
		for (const BSExecutionClipsFixture::FClip& One : BSExecutionClipsFixture::Clips)
		{
			if (std::string(One.Hero) == Hero && FString(One.Clip) == Clip) { return &One; }
		}
		return nullptr;
	};
	for (const char* Hero : BSBossExecutionTest::Heroes)
	{
		const FBSExecutionGesture& G = *C.Of(FName(Hero));
		// Le geste a son nom ; tant que le modèle ne l'a pas, un clip qu'il a vraiment le remplace
		BS_TRUE("le geste a son nom à lui", G.Clip == FString(TEXT("kit__execution")));
		const BSExecutionClipsFixture::FClip* Fallback = Find(Hero, G.Fallback);
		BS_TRUE("le repli est exigé à l'import du modèle", Fallback != nullptr);
		if (!Fallback) { continue; }
		BS_TRUE("il porte un vrai coup", Fallback->Impact > 0.05f && Fallback->Length > Fallback->Impact);
		BS_TRUE("sans le geste : le repli", C.ClipFor(FName(Hero), [&](const FString& Clip) { return Find(Hero, Clip) != nullptr && Clip != G.Clip; }) == G.Fallback);
		BS_TRUE("avec lui : le geste, sans rien régler", C.ClipFor(FName(Hero), [](const FString&) { return true; }) == G.Clip);
		// Joué pour que son impact tombe sur le coup, le repli remplit le geste sans le bâcler ni le figer
		const float Rate = Fallback->Impact / G.BlowS;
		BS_TRUE("allure lisible", Rate > 0.35f && Rate < 1.3f);
		BS_TRUE("ni pose vide en fin de geste", Fallback->Length / Rate > 0.85f * G.EndS);
		// Durées : 1 à 1,5 s ressenties, seul (ralenti compris) comme en ligne
		for (const bool bSlowed : {false, true}) { BS_TRUE("1 à 1,5 s", C.RealSeconds(FName(Hero), bSlowed) >= 1.f && C.RealSeconds(FName(Hero), bSlowed) <= 1.5f); }
		BS_TRUE("élan, coup, fin", G.RushS > 0.1f && G.RushS < G.BlowS && G.BlowS < G.EndS);
		BS_TRUE("elle tient dans l'étourdissement", C.ArmS + 1.f < Common.Stagger.FindRef(TEXT("stun_time")));
		// Caméra : large au départ, serrée au coup, rendue à la fin, sans saut
		BS_NEAR("au départ", C.CloseUp(0.f, G.BlowS, G.EndS), 0.0, 1e-4);
		BS_TRUE("serrée au coup", C.CloseUp(G.BlowS, G.BlowS, G.EndS) > 0.9f);
		BS_NEAR("rendue à la fin", C.CloseUp(G.EndS, G.BlowS, G.EndS), 0.0, 1e-4);
		for (float T = 0.f; T < G.EndS; T += 1.f / 60.f) { BS_TRUE("sans saut", FMath::Abs(C.CloseUp(T + 1.f / 60.f, G.BlowS, G.EndS) - C.CloseUp(T, G.BlowS, G.EndS)) < 0.2f); }
	}
	BS_TRUE("gros dégâts, sans finir le boss à elle seule", C.HealthShare >= 0.04f && C.HealthShare <= 0.08f);
	BS_TRUE("ralenti court", C.SlowS > 0.1f && C.SlowS < 0.5f && C.SlowPace < 0.5f);
	BS_TRUE("elle recule", C.RecoilM > 1.f);
	BS_PASS;
}

BS_TEST(FBSBossExecutionCameraTest, "BestSlayer.BossExecution.HerosDansLImage")
{
	// Au coup, pour chaque torse relevé sur les poses étourdies (etourdi.sh) : le héros, son bond et le point frappé tiennent dans
	// l'image, et lui en prend au moins le quart, quels que soient le regard du joueur et le relevé du boss
	const FBSBossExecutionConfig C = BSBossDuel::Execution();
	for (const auto& Chest : BSBossExecutionTest::Chests)
	{
		for (const char* Hero : BSBossExecutionTest::Heroes)
		{
			const FBSExecutionGesture& G = *C.Of(FName(Hero));
			const float Gap = BSBossDuel::Body(FName(Chest.Boss)) + 0.38f + G.StandM - Chest.AheadM;
			const FVector2D Leap = C.Leap(FName(Hero), Gap, Chest.HeightM);
			// Ce que son arme ne couvre pas du chemin jusqu'au torse
			BS_TRUE("sa lame atteint le torse", static_cast<double>(Gap - G.BladeM) - Leap.X < 0.15);
			if (G.LeapM > 2.f) { BS_TRUE("à sa hauteur, pas au tibia", static_cast<double>(Chest.HeightM - G.HandM) - Leap.Y < 0.5); }
			for (const float Arm : {2.5f, 3.6f})
			{
				for (const float Pitch : {-20.f, -10.f, 0.f, 8.f})
				{
					FBSBossFraming::FScene Scene;
					Scene.PitchDeg = Pitch;
					Scene.VerticalFovDeg = 76.f - C.CloseFovDeg;
					Scene.ArmM = FMath::Min(Arm, C.CloseArmM);
					FBSBossFraming::FShot Shot;
					const float Rise = static_cast<float>(Leap.Y);
					Shot.DropM = -Rise * C.CloseRiseShare;
					FBSBossFraming::FPoint Point, Feet, Head;
					Point.HeightM = Chest.HeightM;
					Point.AheadM = Gap;
					Feet.HeightM = Rise;
					Head.HeightM = Rise + 1.8f;
					Feet.AheadM = Head.AheadM = static_cast<float>(Leap.X);
					Shot.TiltDeg = FBSBossFraming::BetweenDeg(Scene, Shot, Rise, Point);
					FVector2D P, F, H;
					BS_TRUE("devant la caméra", FBSBossFraming::Project(Scene, Shot, Point, P) && FBSBossFraming::Project(Scene, Shot, Feet, F) && FBSBossFraming::Project(Scene, Shot, Head, H));
					BS_TRUE("le point frappé est dans l'image", FMath::Abs(P.Y) < 0.95);
					BS_TRUE("le héros est entier", F.Y > -1.0 && H.Y < 1.0);
					BS_TRUE("il tient un quart de l'image", (H.Y - F.Y) * 0.5 >= 0.25);
				}
			}
		}
	}
	// Avant le bond, le torse est très haut et le héros encore au sol : le boss cède le haut de l'image, jamais le héros ses pieds
	for (const float Pitch : {-20.f, -10.f, 0.f, 8.f})
	{
		FBSBossFraming::FScene Scene;
		Scene.PitchDeg = Pitch;
		Scene.VerticalFovDeg = 76.f - C.CloseFovDeg;
		Scene.ArmM = C.CloseArmM;
		FBSBossFraming::FShot Shot;
		FBSBossFraming::FPoint Point;
		Point.HeightM = 5.2f;
		Point.AheadM = 1.5f;
		Shot.TiltDeg = FBSBossFraming::BetweenDeg(Scene, Shot, 0.f, Point);
		FVector2D F;
		BS_TRUE("devant la caméra", FBSBossFraming::Project(Scene, Shot, FBSBossFraming::FPoint(), F));
		BS_TRUE("ses pieds restent dans l'image", F.Y > -0.92);
	}
	// Le bond : plein au coup, au sol au départ et avant la fin
	for (const char* Hero : BSBossExecutionTest::Heroes)
	{
		const FBSExecutionGesture& G = *C.Of(FName(Hero));
		BS_NEAR("au sol au départ", FBSBossExecutionConfig::LeapAt(G, 0.f), 0.0, 1e-4);
		BS_NEAR("plein au coup", FBSBossExecutionConfig::LeapAt(G, G.BlowS), 1.0, 1e-3);
		BS_NEAR("au sol avant la fin", FBSBossExecutionConfig::LeapAt(G, G.EndS - 0.02f), 0.0, 1e-4);
		for (float T = 0.f; T < G.EndS; T += 1.f / 60.f) { BS_TRUE("sans saut", FMath::Abs(FBSBossExecutionConfig::LeapAt(G, T + 1.f / 60.f) - FBSBossExecutionConfig::LeapAt(G, T)) < 0.15f); }
	}
	BS_TRUE("arrêt sur image de 3 à 5 images, puis près d'une demi-seconde de ralenti", C.StopMs >= 50.f && C.StopMs <= 84.f && C.SlowS >= 0.45f && C.SlowS <= 0.5f);
	BS_TRUE("une part d'ultime, pas un ultime", C.UltShare >= 0.1f && C.UltShare <= 0.2f);
	BS_PASS;
}

BS_TEST(FBSBossExecutionReplayTest, "BestSlayer.BossExecution.Rejouable")
{
	// La même suite de coups donne les mêmes instants, au pas près ; l'étourdissement tenu finit après le geste, jamais avant
	const FBSBossExecutionConfig C = BSBossDuel::Execution();
	const FBSBossCommonData Common = BSBossTunedFixture::Common();
	const auto Play = [&](int32 Seed)
	{
		std::vector<int32> Log;
		FRandomStream Rng(Seed);
		FBSBossStagger S(Common, 1, 1.f);
		S.MakeRare(Common);
		FBSBossExecution E;
		for (int32 T = 0; T < 60 * 90; ++T)
		{
			const bool bOver = S.Tick(true);
			if (bOver)
			{
				BS_FALSE("il ne se relève pas pendant le geste", E.IsPlaying());
				E.StunEnded();
				Log.push_back(-T);
			}
			if (E.Tick() != EBSExecutionBeat::None) { Log.push_back(T * 10 + static_cast<int32>(E.GetStep())); }
			if (Rng.RandRange(0, 9) != 0) { continue; }
			if (E.Accepts(C, TEXT("demain_9"), TEXT("combo"), 1.f) && E.Begin(C, TEXT("demain_9"))) { S.HoldStun(E.TicksLeft() + BSBossRules::ToTicks(C.AfterS)); }
			if (S.AddHit(Rng.RandRange(0, 3) == 0 ? TEXT("finisher") : TEXT("combo"))) { E.StunBegan(C); }
		}
		return Log;
	};
	const std::vector<int32> One = Play(4242);
	BS_TRUE("il s'est passé quelque chose", One.size() > 6);
	BS_TRUE("même graine, mêmes instants", One == Play(4242));
	BS_FALSE("autre graine, autres instants", One == Play(77));
	BS_PASS;
}

BS_TEST(FBSBossExecutionBenchTest, "BestSlayer.BossExecution.AvantApres")
{
	using namespace BSBossDuel;
	using namespace BSBossExecutionTest;
	// Partie rapide : niveau 12, cadence un peu montée ; partie complète : build fini. Mean : durée moyenne d'aujourd'hui, celle
	// mesurée sur le PC pour les trois boss à vie posée (Q-105), et celle voulue en partie complète.
	struct FMode { const char* Label; const char* Health; float Speed; float Mean; float Low; float High; float FewStuns; float ManyStuns; float MeanLow; float MeanHigh; };
	// PV d'avant ce réglage, pour comparer. Le Contremaître rapide tient 74 à 99 s sur le PC, trois fois ce que le duel lui
	// donne (armure, portes, élans) : le duel lui prête cette endurance-là.
	static const std::map<std::string, float> Before = {{"tranche.final_boss_health.contremaitre", 6000.f}, {"tranche.final_boss_health.mere_crachat", 17000.f},
		{"tranche.final_boss_health.grand_recycleur", 13000.f}, {"tranche.final_boss_health.astrarique", 15000.f}, {"complete.final_boss_health.contremaitre", 149000.f},
		{"complete.final_boss_health.mere_crachat", 119000.f}, {"complete.final_boss_health.grand_recycleur", 138000.f}, {"complete.final_boss_health.astrarique", 95000.f}};
	constexpr float QuickForeman = 3.4f;
	for (const FMode& M : {FMode{"rapide", "tranche.final_boss_health.", 1.2f, 78.f, 55.f, 100.f, 1.8f, 3.6f, 60.f, 90.f}, FMode{"complète", "complete.final_boss_health.", 1.6f, 150.f, 110.f, 210.f, 3.f, 6.f, 138.f, 162.f}})
	{
		const bool bQuick = M.Speed < 1.5f;
		double KitMean = 0.0;
		for (int32 H = 0; H < 4; ++H) { KitMean += KitOf(H, M.Speed).Dps / 4.0; }
		const auto Duel = [&](int32 H, const FName& Boss, bool bAfter, float Dps, float Health, int32 Games)
		{
			FSetup S = Make(Boss, true);
			S.bArmor = true;
			S.Hand.Id = FName(Heroes[H]);
			S.Hand.GaugePerS = static_cast<float>(KitOf(H, M.Speed).Gauge);
			S.Hand.bRare = S.Hand.bExecutes = bAfter;
			const float Tough = bQuick && Boss == BossIds[0] ? QuickForeman : 1.f;
			return Average(S, false, false, 3000.f, Tough * Health / (Dps * static_cast<float>(KitOf(H, M.Speed).Dps / KitMean)), 180.f, Games);
		};
		const auto Old = [&](const FName& Boss) { return Before.at(M.Health + Of(Boss)); };
		// Le joueur moyen : celui qui abat les boss dans ce temps-là, avant ce réglage
		float Dps = bQuick ? 270.f : 1017.f;
		for (int32 I = 0; I < 3; ++I)
		{
			float Mean = 0.f;
			for (int32 B = bQuick ? 1 : 0; B < 4; ++B) { for (int32 H = 0; H < 4; ++H) { Mean += Duel(H, BossIds[B], false, Dps, Old(BossIds[B]), 6).KillS / (bQuick ? 12.f : 16.f); } }
			Dps *= Mean / M.Mean;
		}
		std::printf("  Partie %s, %.0f dégâts/s de frappe pleine ; avant : étourdissements, part du temps à genoux, durée → après (exécutions, part des PV)\n", M.Label, Dps);
		for (const FName& Boss : BossIds)
		{
			const float Health = Num(M.Health + Of(Boss));
			float Was = 0.f, Is = 0.f;
			for (int32 H = 0; H < 4; ++H)
			{
				const FDuel A = Duel(H, Boss, false, Dps, Old(Boss), 12);
				const FDuel B = Duel(H, Boss, true, Dps, Health, 12);
				Was += A.KillS / 4.f;
				Is += B.KillS / 4.f;
				std::printf("  %-16s %-10s jauge %4.1f/s : %4.1f, %4.1f %%, %4.0f s → %4.1f, %4.1f %%, %4.0f s (%.1f, %.0f %%)\n", Of(Boss).c_str(), Heroes[H], KitOf(H, M.Speed).Gauge,
					A.Stuns, 100.f * A.StunS / A.KillS, A.KillS, B.Stuns, 100.f * B.StunS / B.KillS, B.KillS, B.Executions, 100.f * B.ExecutionShare);
				BS_TRUE("l'étourdissement est rare", B.Stuns >= M.FewStuns && B.Stuns <= M.ManyStuns && B.Stuns < 0.7f * A.Stuns);
				BS_TRUE("moins d'un dixième du temps à genoux", B.StunS < 0.1f * B.KillS);
				BS_TRUE("le combat garde sa durée", B.KillS >= M.Low && B.KillS <= M.High);
			}
			std::printf("  %-16s en moyenne %.0f s → %.0f s, %.0f PV → %.0f PV\n", Of(Boss).c_str(), Was, Is, Old(Boss), Health);
			BS_TRUE("les quatre héros en moyenne : la durée voulue", Is >= M.MeanLow && Is <= M.MeanHigh);
		}
	}
	BS_PASS;
}

#endif
