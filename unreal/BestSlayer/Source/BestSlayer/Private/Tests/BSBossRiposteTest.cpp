// Ripostes de boss (BSBossRiposte) : ce que vit le joueur collé, avant (données du jeu) et après (réglages Unreal).
// Le duel est un modèle : tirage, recharges, patience et coups au sol sont le vrai code et les vraies données ; la durée
// active de chaque attaque et le jeu du héros sont simplifiés (table Moves). Cloud seulement : les réglages y sont lus.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSBossJsonFixture.h"
#include "BSBossRiposteFixture.h"
#include "BSBossTunedFixture.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSBossRiposte.h"

#include <string>
#include <vector>

namespace BSBossRiposteTest
{
	constexpr float Step = 1.f / 60.f;
	constexpr float Hero = 38.f;
	const FName BossIds[] = {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};

	/** Demi-largeur du corps au sol (m) : presentation.json > models > <boss> > body. */
	float Body(const FName& Id) { return Id == BossIds[0] ? 2.55f : Id == BossIds[1] ? 2.2f : Id == BossIds[2] ? 2.6f : 2.2f; }

	float Num(const std::string& Key, float Default = 0.f)
	{
		for (const BSBossRiposteFixture::FNum& N : BSBossRiposteFixture::Nums) { if (Key == N.Key) { return N.Value; } }
		return Default;
	}
	std::string Of(const FName& Id) { std::string Out; const FString S = Id.ToString(); for (int32 i = 0; i < S.Len(); ++i) { Out += static_cast<char>((*S)[i]); } return Out; }
	FName Text(const FName& Boss, const FName& Attack, const char* Key)
	{
		for (const BSBossRiposteFixture::FText& T : BSBossRiposteFixture::Texts)
		{
			if (Of(Boss) == T.Boss && Of(Attack) == T.Attack && std::string(Key) == T.Key) { return FName(T.Value); }
		}
		return NAME_None;
	}

	/**
	 * Attaques d'origine vues par un héros collé : durée active (s), touche-t-elle devant, dans le dos, temps (s) que le
	 * joueur moyen perd à l'esquiver, fenêtre et multiplicateur de dégâts à la fin. Couloirs et disques de bosses.json.
	 */
	struct FMove { const char* Id; float Active; bool bFront; bool bBack; float Lost; float OpenS; float OpenMult; };
	const FMove Moves[] = {
		{"hook", 1.6f, false, false, 0.f, 0.f, 1.f}, {"pilon", 1.1f, true, false, 0.8f, 0.f, 1.f}, {"chain", 1.8f, false, false, 0.f, 0.f, 1.f},
		{"furnace", 2.f, true, true, 1.f, 1.5f, 1.5f}, {"ram", 1.1f, false, false, 1.5f, 1.4f, 1.f}, {"leap", 1.f, false, false, 1.5f, 0.f, 1.f},
		{"mortar", 0.f, true, true, 0.6f, 0.f, 1.f}, {"jet", 2.f, true, true, 1.f, 0.f, 1.f}, {"brood", 0.f, false, false, 0.f, 0.f, 1.f},
		{"gulp", 2.f, false, false, 0.f, 0.f, 1.f}, {"pounce", 0.5f, true, true, 1.f, 0.f, 1.f},
		{"claws", 1.05f, true, false, 1.f, 0.f, 1.f}, {"press", 0.f, true, false, 0.8f, 0.f, 1.f}, {"cubes", 0.f, true, true, 0.5f, 0.f, 1.f},
		{"saws", 0.f, false, false, 0.5f, 0.f, 1.f}, {"magnet", 0.f, false, false, 0.8f, 0.f, 1.f}, {"meltdown", 2.f, false, false, 1.2f, 2.5f, 1.5f},
		{"orbits", 5.f, false, false, 0.f, 0.f, 1.f}, {"pendulum", 1.7f, true, true, 0.8f, 0.f, 1.f}, {"alignment", 0.6f, true, true, 0.6f, 0.f, 1.f},
		{"dial", 0.8f, true, true, 0.8f, 0.f, 1.f},
	};
	const FMove& MoveOf(const FName& Id)
	{
		for (const FMove& M : Moves) { if (Of(Id) == M.Id) { return M; } }
		static const FMove Riposte{"", 0.f, false, false, 0.f, 0.f, 1.f};
		return Riposte;
	}

	struct FSetup
	{
		FBSBossCommonData Common;
		FBSBossData Boss;
		TMap<FName, float> Contact;
		float PatienceMult = 1.f;
		bool bChains = false;
		float RecoverMult = 1.f;
		bool bTuned = false;
	};
	FSetup Make(const FName& Id, bool bTuned, const char* Difficulty = "normal")
	{
		FSetup S;
		S.bTuned = bTuned;
		S.Common = bTuned ? BSBossTunedFixture::Common() : BSBossJsonFixture::Common();
		if (bTuned) { BSBossTunedFixture::Boss(Id, S.Boss); } else { BSBossJsonFixture::Boss(Id, S.Boss); }
		if (bTuned)
		{
			for (const char* K : {"gap", "patience", "rear_deg", "rear_reach"}) { S.Contact.Add(FName(K), Num(std::string("contact.") + K)); }
			const std::string D = std::string("difficulties.") + Difficulty;
			S.PatienceMult = Num(D + ".boss_patience_mult", 1.f);
			S.bChains = Num(D + ".boss_chains") > 0.f;
			BSBossRiposteRules::ScaleCooldowns(S.Boss.Attacks, Num(D + ".boss_riposte_cooldown_mult", 1.f));
			S.RecoverMult = Num(D + ".boss_recover_mult", 1.f);
			BSBossRiposteRules::ScaleRecovery(S.Boss.Attacks, Num(D + ".boss_recover_mult", 1.f));
		}
		return S;
	}

	struct FDuel
	{
		/** Plus longue et moyenne des durées sans un seul coup sur un héros qui ne bouge pas de la jambe (s). */
		float LongestFree = 0.f;
		float MeanFree = 0.f;
		int32 Ripostes = 0;
		int32 Chains = 0;
		int32 Threats = 0;
		/** Part du temps × dégâts reçus par le boss (1 = un héros qui frappe sans arrêt un boss sans garde). */
		float Efficiency = 0.f;
		float KillS = 0.f;
	};

	/**
	 * bGlued : le héros ne quitte jamais la jambe (devant, ou dans le dos), on compte les coups. Sinon le joueur moyen :
	 * il sort des zones et revient, on compte les dégâts qu'il place jusqu'à EffectiveHp (s de frappe pleine).
	 */
	FDuel Run(const FSetup& S, bool bGlued, bool bBack, float Seconds, float EffectiveHp, int32 Seed, float BackDeg = 180.f)
	{
		FDuel Out;
		const FName Id = S.Boss.Id;
		FRandomStream Rng(Seed);
		FBSBossAttackSelector Selector(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FBSBossPatience Patience;
		Patience.Load(S.Contact, S.PatienceMult);
		const float Reach = (Body(Id) + 1.f) * 100.f;
		const FVector Forward = FVector(1.f, 0.f, 0.f);
		const FVector At = BSBossRiposteRules::Turned(Forward, bBack ? BackDeg : 0.f) * Reach;
		const bool bAstra = Id == BossIds[3];
		const bool bMother = Id == BossIds[1];
		float Left = bGlued ? 1.f : EffectiveHp;
		float Gauge = 0.f;
		float Free = 0.f;
		float FreeSum = 0.f;
		int32 FreeCount = 0;
		float Clock = 0.f;
		FName Queued;
		const auto Hit = [&] { ++Out.Threats; Out.LongestFree = FMath::Max(Out.LongestFree, Free); FreeSum += Free; ++FreeCount; Free = 0.f; };
		while (Clock < Seconds && Left > 0.f)
		{
			const float Share = !bGlued ? Left / EffectiveHp : 1.f - Clock / Seconds;
			int32 Phase = 1;
			for (const float T : S.Boss.PhaseThresholds) { Phase += Share <= T ? 1 : 0; }
			FName Pick = Queued;
			Queued = NAME_None;
			if (Pick.IsNone())
			{
				Pick = BSBossRiposteRules::Pick(Selector, Rng, Phase, Body(Id) + 1.f, S.Boss.Attacks, Patience.IsOut(), [](FName) { return true; },
					[bBack](EBSBossRiposte K) { return K == EBSBossRiposte::Contact || (K == EBSBossRiposte::Rear && bBack); }, [](FName) { return 1.f; });
			}
			else
			{
				Selector.Record(Pick);
				++Out.Chains;
			}
			const auto Pass = [&](float Time, float Hitting, float Mult)
			{
				// Le héros frappe Hitting s sur Time, le boss encaisse × Mult ; la jauge de déséquilibre suit (GDD : ≈ 12/s)
				for (float T = 0.f; T < Time - 1e-4f; T += Step)
				{
					Selector.Tick();
					Patience.Tick(true, Step);
					Clock += Step;
					Free += Step;
					const float Dps = T < Hitting ? Step : 0.f;
					Left -= bGlued ? 0.f : Dps * Mult;
					Gauge += bGlued ? 0.f : Dps * 12.f;
				}
			};
			if (Pick.IsNone()) { Pass(S.Common.RepositionTime, bGlued ? 0.f : S.Common.RepositionTime, bAstra ? 0.1f : 1.f); continue; }
			const FBSBossAttackData& A = S.Boss.Attacks.FindChecked(Pick);
			const FMove& M = MoveOf(Pick);
			const float Windup = FMath::Max(A.Windup, S.Common.MinTelegraph);
			const float Shut = bAstra ? 0.1f : 1.f;
			float Rec = A.Recover * (Phase >= 2 ? S.Common.PhaseRecoverMult : 1.f);
			float Open = 1.f;
			const TArray<FBSBossStrike> Strikes = BSBossRiposteRules::Read(A, FVector::ZeroVector, Pick.IsNone() || BSBossRiposteRules::KindOf(A) == EBSBossRiposte::Rear ? Forward : At.GetSafeNormal());
			if (Strikes.Num() > 0)
			{
				++Out.Ripostes;
				Patience.Reset();
				FBSBossBarrage B(Pick, Strikes, Windup, S.Common.MinTelegraph, true);
				float Last = 0.f;
				bool bTouched = false;
				while (!B.IsDone())
				{
					TArray<int32> Shown;
					TArray<int32> Landed;
					B.Advance(Step, Shown, Landed);
					Pass(Step, 0.f, Shut);
					Last += Step;
					for (const int32 i : Landed) { if (B.Strikes[i].Hits(At, Hero)) { bTouched = true; if (bGlued) { Hit(); } } }
				}
				// Averti dès le début, il frappe encore la moitié de la préparation, sort, et revient au dernier coup
				Left -= bGlued ? 0.f : Windup * 0.5f * Shut;
				Gauge += bGlued ? 0.f : Windup * 0.5f * 12.f;
				(void)Last;
				(void)bTouched;
				if (A.GetNumber(TEXT("exhausted")) > 0.f) { Rec = A.GetNumber(TEXT("exhausted")); Open = 1.5f; }
				if (A.GetNumber(TEXT("exposed")) > 0.f) { Rec = A.GetNumber(TEXT("exposed")); Open = 1.5f; }
			}
			else
			{
				const float Busy = Windup + M.Active;
				Pass(Busy, FMath::Max(Busy - M.Lost, 0.f), Shut * (Pick == TEXT("gulp") ? 1.5f : 1.f));
				if (bGlued && (bBack ? M.bBack : M.bFront)) { Hit(); }
				if (M.OpenS > 0.f) { Rec = M.OpenS * S.RecoverMult; Open = M.OpenMult; }
				const float Echo = Phase >= 2 ? A.GetNumber(TEXT("echo_recover"), 0.f) : 0.f;
				if (Echo > 0.f && S.bTuned) { Rec = Echo; }
			}
			Queued = S.bChains ? Text(Id, Pick, "chain_to") : NAME_None;
			// La vraie règle : dorsale si un héros est derrière, sinon contact. Le joueur moyen de l'essai de durée est à son poste
			if (!Queued.IsNone()) { Queued = BSBossRiposteRules::ChainTo(S.Boss.Attacks, Queued, [bBack](EBSBossRiposte K) { return K == EBSBossRiposte::Contact || (K == EBSBossRiposte::Rear && bBack); }); }
			if (!Queued.IsNone()) { continue; }
			// Phase 2 de la Mère : elle bondit au loin, il faut la rejoindre (sauf ses pustules vidées)
			const float Away = bMother && Phase >= 2 && !(Pick == TEXT("pustules")) ? 1.f : 0.f;
			const bool bEcho = bAstra && Phase >= 2 && S.bTuned && A.GetNumber(TEXT("echo_recover"), 0.f) > 0.f;
			Pass(Rec, FMath::Max(Rec - Away - (bEcho ? 0.7f : 0.f), 0.f), Open);
			if (Gauge >= 100.f)
			{
				Gauge = 0.f;
				Pass(3.f, 3.f, 1.25f);
			}
		}
		Out.LongestFree = FMath::Max(Out.LongestFree, Free);
		Out.MeanFree = FreeCount > 0 ? FreeSum / static_cast<float>(FreeCount) : Seconds;
		Out.KillS = Clock;
		Out.Efficiency = Clock > 0.f ? (EffectiveHp - FMath::Max(Left, 0.f)) / Clock : 0.f;
		return Out;
	}

	FDuel Average(const FSetup& S, bool bGlued, bool bBack, float Seconds, float Hp, float BackDeg = 180.f)
	{
		constexpr int32 Games = 40;
		FDuel Sum;
		for (int32 i = 0; i < Games; ++i)
		{
			const FDuel D = Run(S, bGlued, bBack, Seconds, Hp, 1000 + i * 77, BackDeg);
			Sum.LongestFree += D.LongestFree / Games;
			Sum.MeanFree += D.MeanFree / Games;
			Sum.KillS += D.KillS / Games;
			Sum.Efficiency += D.Efficiency / Games;
			Sum.Ripostes += D.Ripostes;
			Sum.Chains += D.Chains;
			Sum.Threats += D.Threats;
		}
		return Sum;
	}
}

BS_TEST(FBSBossRiposteEveryBossTest, "BestSlayer.BossRiposte.ContactEtDosPourChaqueBoss")
{
	using namespace BSBossRiposteTest;
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		for (const bool bBack : {false, true})
		{
			const FVector At = FVector(1.f, 0.f, 0.f) * ((bBack ? -1.f : 1.f) * (Body(Id) + 1.f) * 100.f);
			int32 Answers = 0;
			for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
			{
				const EBSBossRiposte Kind = BSBossRiposteRules::KindOf(Pair.Value);
				if (Kind != (bBack ? EBSBossRiposte::Rear : EBSBossRiposte::Contact)) { continue; }
				bool bTouches = false;
				for (const FBSBossStrike& Strike : BSBossRiposteRules::Read(Pair.Value, FVector::ZeroVector, FVector(1.f, 0.f, 0.f))) { bTouches |= Strike.Hits(At, Hero); }
				Answers += bTouches ? 1 : 0;
			}
			BS_TRUE(bBack ? "une menace dans le dos" : "une menace au contact", Answers >= 1);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteFairTest, "BestSlayer.BossRiposte.AnnonceeEtEsquivable")
{
	using namespace BSBossRiposteTest;
	float Shortest = 100.f;
	float QuickestContact[4] = {100.f, 100.f, 100.f, 100.f};
	int32 Which = -1;
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		++Which;
		for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
		{
			const FBSBossAttackData& A = Pair.Value;
			const TArray<FBSBossStrike> Strikes = BSBossRiposteRules::Read(A, FVector::ZeroVector, FVector(1.f, 0.f, 0.f));
			if (Strikes.Num() == 0) { continue; }
			const float Windup = FMath::Max(A.Windup, S.Common.MinTelegraph);
			const FBSBossBarrage B(Pair.Key, Strikes, Windup, S.Common.MinTelegraph, true);
			for (int32 i = 0; i < Strikes.Num(); ++i) { Shortest = FMath::Min(Shortest, B.WarnedFor(i)); }
			if (BSBossRiposteRules::KindOf(A) == EBSBossRiposte::Contact) { QuickestContact[Which] = FMath::Min(QuickestContact[Which], Windup); }
			// Un héros collé, 0,25 s de réaction puis 6 m/s, trouve toujours un chemin sans rien prendre (grille au sol),
			// d'où qu'il parte : de face, ou n'importe où dans l'arc arrière
			constexpr float Cell = 10.f;
			constexpr int32 Half = 100;
			constexpr int32 Side = Half * 2 + 1;
			TArray<FVector> Starts;
			if (BSBossRiposteRules::KindOf(A) == EBSBossRiposte::Rear)
			{
				for (const float Deg : {112.f, 135.f, 160.f, 180.f})
				{
					for (const float Gap : {0.5f, 1.2f, 2.4f}) { Starts.Add(BSBossRiposteRules::Turned(FVector(1.f, 0.f, 0.f), Deg) * ((Body(Id) + Gap) * 100.f)); }
				}
			}
			else
			{
				for (const float Gap : {0.5f, 1.f, 1.6f}) { Starts.Add(FVector(1.f, 0.f, 0.f) * ((Body(Id) + Gap) * 100.f)); }
			}
			for (const FVector& From : Starts)
			{
			const auto Place = [](int32 X, int32 Y) { return FVector((X - Half) * Cell, (Y - Half) * Cell, 0.f); };
			std::vector<uint8> Can(static_cast<size_t>(Side * Side), 0);
			std::vector<int32> Edge; // cases d'où l'on peut encore gagner du terrain
			Edge.push_back((FMath::RoundToInt(static_cast<float>(From.X) / Cell) + Half) * Side + FMath::RoundToInt(static_cast<float>(From.Y) / Cell) + Half);
			Can[Edge[0]] = 1;
			FBSBossBarrage Live = B;
			float Clock = 0.f;
			float Walk = 0.f;
			while (!Live.IsDone())
			{
				TArray<int32> Shown;
				TArray<int32> Landed;
				Live.Advance(Step, Shown, Landed);
				Clock += Step;
				Walk += Clock > 0.25f ? 600.f * Step : 0.f;
				while (Walk >= Cell)
				{
					Walk -= Cell;
					std::vector<int32> Next;
					for (const int32 At : Edge)
					{
						for (const int32 To : {At - Side, At + Side, At - 1, At + 1})
						{
							const int32 X = To / Side;
							const int32 Y = To % Side;
							if (X < 1 || Y < 1 || X >= Side - 1 || Y >= Side - 1 || Can[To] || Place(X, Y).Size() <= (Body(Id) + 0.38f) * 100.f) { continue; }
							Can[To] = 1;
							Next.push_back(To);
						}
					}
					Edge = Next;
				}
				if (Landed.Num() == 0) { continue; }
				Edge.clear();
				for (int32 At = 0; At < Side * Side; ++At)
				{
					if (!Can[At]) { continue; }
					for (const int32 i : Landed) { if (Strikes[i].Hits(Place(At / Side, At % Side), Hero)) { Can[At] = 0; } }
					if (Can[At]) { Edge.push_back(At); }
				}
			}
			bool bWay = false;
			for (const uint8 One : Can) { bWay |= One != 0; }
			if (!bWay) { std::printf("  %s > %s : aucune issue\n", Of(Id).c_str(), Of(Pair.Key).c_str()); }
			BS_TRUE("toujours une issue", bWay);
			}
		}
	}
	std::printf("  annonce la plus courte d'un coup de riposte : %.2f s\n", Shortest);
	BS_TRUE("0,45 s d'annonce au moins", Shortest >= 0.45f);
	for (const float Quick : QuickestContact) { BS_TRUE("une réponse de 0,5 à 0,6 s au contact", Quick >= 0.5f && Quick <= 0.605f); }
	BS_PASS;
}

BS_TEST(FBSBossRiposteHugTest, "BestSlayer.BossRiposte.PlusPersonneNeResteColle")
{
	using namespace BSBossRiposteTest;
	std::printf("  Héros collé sans bouger, 3 min : plus long moment sans rien prendre (moyenne de 40 combats), avant → Normal, Difficile, Cauchemar\n");
	for (const FName& Id : BossIds)
	{
		// Chaque place compte seule : de face, de côté-arrière, plein dos
		for (const float Deg : {0.f, 125.f, 180.f})
		{
			const bool bBack = Deg > 0.f;
			const FDuel Before = Average(Make(Id, false), true, bBack, 180.f, 0.f, Deg);
			const FDuel After = Average(Make(Id, true), true, bBack, 180.f, 0.f, Deg);
			const FDuel Hard = Average(Make(Id, true, "difficile"), true, bBack, 180.f, 0.f, Deg);
			const FDuel Worst = Average(Make(Id, true, "cauchemar"), true, bBack, 180.f, 0.f, Deg);
			std::printf("  %-16s %3.0f° %6.1f s → %4.1f, %4.1f, %4.1f s ; coups par minute %4.1f → %4.1f, %4.1f, %4.1f\n", Of(Id).c_str(), Deg,
				Before.LongestFree, After.LongestFree, Hard.LongestFree, Worst.LongestFree, Before.Threats / 120.f, After.Threats / 120.f, Hard.Threats / 120.f, Worst.Threats / 120.f);
			BS_EQ("aucune riposte avant", Before.Ripostes, 0);
			BS_TRUE("répit nettement plus court à cette place", After.LongestFree < Before.LongestFree * 0.75f);
			BS_TRUE("jamais plus de 9 s en moyenne", After.LongestFree < 9.f);
			BS_TRUE("un quart de coups en plus à cette place", After.Threats > Before.Threats * 5 / 4);
			BS_TRUE("moins de répit en Difficile", Hard.LongestFree < After.LongestFree * 0.95f);
			BS_TRUE("encore moins en Cauchemar", Worst.LongestFree < Hard.LongestFree * 0.95f);
			BS_TRUE("plus de coups à chaque difficulté", Hard.Threats > After.Threats && Worst.Threats > Hard.Threats);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteChainPlaceTest, "BestSlayer.BossRiposte.LaSuiteVaOuEstLeHeros")
{
	using namespace BSBossRiposteTest;
	const auto Only = [](EBSBossRiposte Taken) { return [Taken](EBSBossRiposte K) { return K == Taken; }; };
	const auto Nobody = [](EBSBossRiposte) { return false; };
	const auto Next = [](int32 Boss, const char* Attack) { return Text(BossIds[Boss], FName(Attack), "chain_to"); };
	const FSetup Ctm = Make(BossIds[0], true, "cauchemar");
	const FName Exhaust(TEXT("exhaust")), Purge(TEXT("purge")), Perigee(TEXT("perigee"));
	BS_TRUE("pilon, héros derrière : Échappement", BSBossRiposteRules::ChainTo(Ctm.Boss.Attacks, Next(0, "pilon"), Only(EBSBossRiposte::Rear)) == Exhaust);
	BS_TRUE("pilon, héros de face : Purge", BSBossRiposteRules::ChainTo(Ctm.Boss.Attacks, Next(0, "pilon"), Only(EBSBossRiposte::Contact)) == Purge);
	BS_TRUE("pilon, personne près : rien", BSBossRiposteRules::ChainTo(Ctm.Boss.Attacks, Next(0, "pilon"), Nobody).IsNone());
	const FSetup Rec = Make(BossIds[2], true, "cauchemar");
	BS_TRUE("griffes, héros de face : Ferraille", BSBossRiposteRules::ChainTo(Rec.Boss.Attacks, Next(2, "claws"), Only(EBSBossRiposte::Contact)) == FName(TEXT("scrap")));
	const FSetup Star = Make(BossIds[3], true, "cauchemar");
	for (const char* Attack : {"alignment", "dial"})
	{
		BS_TRUE("collée : Périgée", BSBossRiposteRules::ChainTo(Star.Boss.Attacks, Next(3, Attack), Only(EBSBossRiposte::Contact)) == Perigee);
		BS_TRUE("à distance : la place reste à l'Écho", BSBossRiposteRules::ChainTo(Star.Boss.Attacks, Next(3, Attack), Nobody).IsNone());
	}
	const FSetup Mere = Make(BossIds[1], true, "cauchemar");
	BS_TRUE("le bond ne dépend de personne", BSBossRiposteRules::ChainTo(Mere.Boss.Attacks, Next(1, "mortar"), Nobody) == FName(TEXT("pounce")));

	// À plusieurs : la riposte vise celui qui colle le boss, pas sa cible lointaine
	TArray<FVector> Heroes;
	TArray<float> Radii;
	for (const float X : {900.f, -300.f, 350.f}) { Heroes.Add(FVector(X, 0.f, 0.f)); Radii.Add(Hero); }
	BS_EQ("le plus proche au contact", BSBossRiposteRules::NearestWithin(Heroes, Radii, FVector::ZeroVector, 400.f), 1);
	BS_EQ("personne au contact", BSBossRiposteRules::NearestWithin(Heroes, Radii, FVector::ZeroVector, 200.f), -1);
	BS_PASS;
}

BS_TEST(FBSBossRiposteOpeningsTest, "BestSlayer.BossRiposte.OuverturesSelonLaDifficulte")
{
	using namespace BSBossRiposteTest;
	struct FOpening { int32 Boss; const char* Attack; const char* Key; };
	const FOpening All[] = {{0, "furnace", "exhausted"}, {0, "purge", "exhausted"}, {0, "ram", "stuck"}, {2, "meltdown", "exposed"}, {2, "scrap", "exposed"},
		{3, "pendulum", "echo_recover"}, {3, "alignment", "echo_recover"}, {3, "dial", "echo_recover"}};
	for (const FOpening& O : All)
	{
		const auto Open = [&O](const char* Diff) { return Make(BossIds[O.Boss], true, Diff).Boss.Attacks.FindChecked(FName(O.Attack)).GetNumber(FName(O.Key)); };
		const float Easy = Open("normal");
		BS_TRUE("ouverture donnée", Easy > 0.f);
		BS_NEAR("Difficile", Open("difficile"), Easy * Num("difficulties.difficile.boss_recover_mult"), 0.001f);
		BS_NEAR("Cauchemar", Open("cauchemar"), Easy * Num("difficulties.cauchemar.boss_recover_mult"), 0.001f);
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteRearArcTest, "BestSlayer.BossRiposte.ToutLArcArriereEstCouvert")
{
	using namespace BSBossRiposteTest;
	// Partout où la riposte dorsale peut se déclencher (110 à 180° des deux côtés, 0,4 à 2,5 m du corps), elle frappe
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		const float Reach = Num("contact.rear_reach") * 100.f;
		BS_TRUE("le déclencheur ne va pas plus loin que le balayage", Reach <= (Body(Id) + 3.f) * 100.f);
		for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
		{
			if (BSBossRiposteRules::KindOf(Pair.Value) != EBSBossRiposte::Rear) { continue; }
			const TArray<FBSBossStrike> Strikes = BSBossRiposteRules::Read(Pair.Value, FVector::ZeroVector, FVector(1.f, 0.f, 0.f));
			int32 Places = 0;
			int32 Holes = 0;
			for (int32 Deg = 110; Deg <= 250; Deg += 2)
			{
				for (int32 Gap = 4; Gap <= 25; ++Gap)
				{
					const FVector At = BSBossRiposteRules::Turned(FVector(1.f, 0.f, 0.f), static_cast<float>(Deg)) * (Body(Id) * 100.f + static_cast<float>(Gap) * 10.f);
					bool bStruck = false;
					for (const FBSBossStrike& Strike : Strikes) { bStruck |= Strike.Hits(At, Hero); }
					++Places;
					Holes += bStruck ? 0 : 1;
				}
			}
			std::printf("  %s > %s : %d places dans le dos, %d sans aucun coup\n", Of(Id).c_str(), Of(Pair.Key).c_str(), Places, Holes);
			BS_EQ("aucune place sûre sans bouger", Holes, 0);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteHitCapTest, "BestSlayer.BossRiposte.JamaisMortEnUnCoup")
{
	using namespace BSBossRiposteTest;
	const char* Diffs[] = {"normal", "difficile", "cauchemar"};
	for (const char* Diff : Diffs)
	{
		const float Cap = Num(std::string("difficulties.") + Diff + ".boss_hit_cap");
		BS_TRUE("un plafond donné, sous les trois quarts des PV", Cap > 0.3f && Cap <= 0.75f);
		float Worst = 0.f;
		float WorstCapped = 0.f;
		std::string Where;
		for (const FName& Id : BossIds)
		{
			const FSetup S = Make(Id, true, Diff);
			const float Slots[] = {BSBossRiposteFixture::MidDamage[0], BSBossRiposteFixture::MidDamage[1], Num("complete.final_boss_damage_mult." + Of(Id), 1.f)};
			for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
			{
				for (const TPair<FName, float>& N : Pair.Value.Numbers)
				{
					const std::string Key = Of(N.Key);
					if (Key != "damage" && Key != "ring_damage" && Key != "crash_ring_damage" && Key != "orb_damage") { continue; }
					for (const float Slot : Slots)
					{
						const float Raw = BSBossRules::ScaledDamage(N.Value, S.Boss.DamageMult, Slot * Num(std::string("difficulties.") + Diff + ".boss_damage_mult", 1.f), 1.f);
						for (const BSBossRiposteFixture::FHeroPace& H : BSBossRiposteFixture::Heroes)
						{
							const float Taken = BSBossRiposteRules::Capped(Raw, H.MaxHealth, Cap) / H.MaxHealth;
							BS_TRUE("il reste au moins un quart des PV après le pire coup", Taken <= 0.75f);
							if (Raw / H.MaxHealth > Worst) { Worst = Raw / H.MaxHealth; WorstCapped = Taken; Where = Of(Id) + " > " + Of(Pair.Key) + " sur " + H.Id; }
						}
					}
				}
			}
		}
		std::printf("  %-10s pire coup %3.0f %% des PV de départ (%s), plafonné à %3.0f %%\n", Diff, Worst * 100.f, Where.c_str(), WorstCapped * 100.f);
	}
	BS_NEAR("sans plafond, rien ne change", BSBossRiposteRules::Capped(300.f, 100.f, 0.f), 300.f, 0.001f);
	BS_NEAR("un petit coup garde sa valeur", BSBossRiposteRules::Capped(12.f, 100.f, 0.6f), 12.f, 0.001f);
	BS_PASS;
}

namespace BSBossRiposteTest
{
	/** Coups (s, dégâts, finisher ?) d'un héros qui enchaîne son combo, repris au temps Phase (en pas) de son cycle. */
	struct FBlow { float At; float Damage; bool bHeavy; };
	std::vector<FBlow> Blows(const BSBossRiposteFixture::FHeroPace& H, int32 Phase, float Seconds)
	{
		std::vector<FBlow> Out;
		const int32 Cycle = H.Step[0] + H.Step[1] + H.Step[2];
		for (int32 Turn = 0; Turn * Cycle < static_cast<int32>(Seconds * 60.f) + Cycle * 2; ++Turn)
		{
			int32 Start = Turn * Cycle;
			for (int32 i = 0; i < 3; ++i)
			{
				const int32 T = Start + H.Hit[i] - Phase;
				if (T >= 0 && T <= static_cast<int32>(Seconds * 60.f)) { Out.push_back({T / 60.f, H.Damage[i], i == 2}); }
				Start += H.Step[i];
			}
		}
		return Out;
	}
}

BS_TEST(FBSBossRiposteCoopPaceTest, "BestSlayer.BossRiposte.BonusAPlusieursAuRythmeReel")
{
	using namespace BSBossRiposteTest;
	// Le treuil : l'allié réagit en 0,6 s, le héros tiré de 5 m (le plus court des grappins) ; chaque instant de son combo
	const FSetup Boss = Make(BossIds[0], true);
	const FBSBossAttackData& Hook = Boss.Boss.Attacks.FindChecked(FName(TEXT("hook")));
	const float Pull = (Hook.GetNumber(TEXT("min_range")) - Hook.GetNumber(TEXT("pull_to"))) / Hook.GetNumber(TEXT("pull_speed"));
	const auto Share = [&](const BSBossRiposteFixture::FHeroPace& H, float Window, int32 Needed, float Heavy)
	{
		const int32 Cycle = H.Step[0] + H.Step[1] + H.Step[2];
		int32 Cut = 0;
		for (int32 Phase = 0; Phase < Cycle; ++Phase)
		{
			int32 Count = 0;
			for (const FBlow& B : Blows(H, Phase, Window)) { Count += BSBossRiposteRules::CutWorth(B.bHeavy ? 8.f : 1.f, Heavy, Needed); }
			Cut += Count >= Needed ? 1 : 0;
		}
		return static_cast<float>(Cut) / static_cast<float>(Cycle);
	};
	const float React = 0.6f;
	const float Before = Pull + 0.5f - React;
	const float After = Pull + Hook.GetNumber(TEXT("coop_slam_windup")) - React;
	for (const BSBossRiposteFixture::FHeroPace& H : BSBossRiposteFixture::Heroes)
	{
		const float Was = Share(H, Before, 3, 0.f);
		const float Now = Share(H, After, FMath::RoundToInt(Hook.GetNumber(TEXT("cut_hits"))), Hook.GetNumber(TEXT("cut_heavy_gain")));
		std::printf("  treuil, %-10s : %3.0f %% → %3.0f %% des instants du combo le font lâcher à temps\n", H.Id, Was * 100.f, Now * 100.f);
		BS_TRUE("à portée des quatre héros", Now >= 0.9f);
	}

	// Les tenailles : deux héros qui frappent chacun de leur côté, au pire décalage, se croisent dans la fenêtre
	for (const int32 Star : {2, 3})
	{
		const FSetup S = Make(BossIds[Star], true);
		float Slowest = 0.f;
		for (const BSBossRiposteFixture::FHeroPace& A : BSBossRiposteFixture::Heroes)
		{
			for (const BSBossRiposteFixture::FHeroPace& B : BSBossRiposteFixture::Heroes)
			{
				for (int32 Phase = 0; Phase < 80; Phase += 5)
				{
					FBSBossPincer Two;
					Two.WindowS = S.Boss.GetNumber(TEXT("pincer.window"));
					Two.CooldownS = S.Boss.GetNumber(TEXT("pincer.cooldown"));
					const std::vector<FBlow> Left = Blows(A, 0, 4.f);
					const std::vector<FBlow> Right = Blows(B, Phase, 4.f);
					size_t L = 0;
					size_t R = 0;
					float Clock = 0.f;
					float Caught = 99.f;
					while (Caught > 90.f && (L < Left.size() || R < Right.size()))
					{
						const bool bLeft = R >= Right.size() || (L < Left.size() && Left[L].At <= Right[R].At);
						const float At = bLeft ? Left[L++].At : Right[R++].At;
						Two.Tick(At - Clock);
						Clock = At;
						if (Two.Hit(bLeft ? 1 : 2, FVector::ZeroVector, FVector(bLeft ? 300.f : -300.f, 0, 0))) { Caught = At; }
					}
					Slowest = FMath::Max(Slowest, Caught);
				}
			}
		}
		std::printf("  tenaille, %-16s : au pire %.2f s à deux\n", Of(BossIds[Star]).c_str(), Slowest);
		BS_TRUE("la tenaille se referme en 1,2 s au pire", Slowest <= 1.2f);
	}

	// Les œufs : chacun le sien, l'un part 0,8 s après l'autre. Force d'un héros au premier boss : 4 fois son combo nu.
	const FBSBossAttackData Brood = Make(BossIds[1], true).Boss.Attacks.FindChecked(FName(TEXT("brood")));
	const auto Break = [&](const BSBossRiposteFixture::FHeroPace& H)
	{
		float Left = Brood.GetNumber(TEXT("egg_health"));
		for (const FBlow& B : Blows(H, 0, 10.f)) { if ((Left -= B.Damage * 4.f) <= 0.f) { return B.At; } }
		return 99.f;
	};
	float Apart = 0.f;
	float Latest = 0.f;
	for (const BSBossRiposteFixture::FHeroPace& A : BSBossRiposteFixture::Heroes)
	{
		for (const BSBossRiposteFixture::FHeroPace& B : BSBossRiposteFixture::Heroes)
		{
			Apart = FMath::Max(Apart, FMath::Abs(Break(A) + 0.8f - Break(B)));
			Latest = FMath::Max(Latest, Break(A) + 0.8f);
		}
	}
	std::printf("  œufs : brisés à %.2f s l'un de l'autre au pire, fenêtre %.1f s ; le dernier à %.2f s, éclosion à %.1f s\n", Apart, Brood.GetNumber(TEXT("pair_window")), Latest, Brood.GetNumber(TEXT("hatch_time")));
	BS_TRUE("dans la fenêtre", Apart <= Brood.GetNumber(TEXT("pair_window")));
	BS_TRUE("avant l'éclosion", Latest < Brood.GetNumber(TEXT("hatch_time")));
	BS_PASS;
}

BS_TEST(FBSBossRiposteUnchangedTest, "BestSlayer.BossRiposte.SansReglageRienNeChange")
{
	using namespace BSBossRiposteTest;
	FBSBossPatience Off;
	Off.Load(TMap<FName, float>(), 1.f);
	Off.Tick(true, 100.f);
	BS_FALSE("patience éteinte", Off.IsOn() || Off.IsOut());
	FBSBossPincer Alone;
	BS_FALSE("tenaille éteinte", Alone.Hit(1, FVector::ZeroVector, FVector(100, 0, 0)) || Alone.Hit(2, FVector::ZeroVector, FVector(-100, 0, 0)));
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, false);
		FBSBossAttackSelector A(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FBSBossAttackSelector B(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FRandomStream Ra(41);
		FRandomStream Rb(41);
		int32 Same = 0;
		for (int32 i = 0; i < 400; ++i)
		{
			const float Dist = static_cast<float>(i * 37 % 200) / 10.f;
			const int32 Phase = 1 + i / 200;
			const FName Pa = A.Choose(Ra, Phase, Dist);
			const FName Pb = BSBossRiposteRules::Pick(B, Rb, Phase, Dist, S.Boss.Attacks, false, [](FName) { return true; }, [](EBSBossRiposte) { return true; }, [](FName) { return 1.f; });
			Same += Pa == Pb ? 1 : 0;
			for (int32 T = 0; T < 90; ++T) { A.Tick(); B.Tick(); }
		}
		BS_EQ("même suite d'attaques", Same, 400);
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteRulesTest, "BestSlayer.BossRiposte.PatienceEtTenaille")
{
	using namespace BSBossRiposteTest;
	FBSBossPatience P;
	P.Load(Make(BossIds[0], true).Contact, 1.f);
	float Held = 0.f;
	while (!P.IsOut() && Held < 60.f) { P.Tick(true, Step); Held += Step; }
	BS_NEAR("à bout au temps des données", Held, Num("contact.patience"), 0.05f);
	P.Tick(false, 2.f);
	BS_FALSE("s'écarter lui rend sa patience", P.IsOut());
	P.Load(Make(BossIds[0], true).Contact, Num("difficulties.cauchemar.boss_patience_mult"));
	Held = 0.f;
	while (!P.IsOut() && Held < 60.f) { P.Tick(true, Step); Held += Step; }
	BS_NEAR("plus vite en Cauchemar", Held, Num("contact.patience") * Num("difficulties.cauchemar.boss_patience_mult"), 0.05f);

	BS_TRUE("dans le dos", BSBossRiposteRules::IsBehind(FVector(-400, 0, 0), FVector::ZeroVector, FVector(1.f, 0.f, 0.f), 110.f, 700.f));
	BS_FALSE("de côté", BSBossRiposteRules::IsBehind(FVector(0, 400, 0), FVector::ZeroVector, FVector(1.f, 0.f, 0.f), 110.f, 700.f));
	BS_FALSE("trop loin", BSBossRiposteRules::IsBehind(FVector(-800, 0, 0), FVector::ZeroVector, FVector(1.f, 0.f, 0.f), 110.f, 700.f));

	const FSetup Star = Make(BossIds[3], true);
	FBSBossPincer Two;
	Two.WindowS = Star.Boss.GetNumber(TEXT("pincer.window"));
	Two.CooldownS = Star.Boss.GetNumber(TEXT("pincer.cooldown"));
	BS_FALSE("un seul héros des deux côtés : rien", Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0)) || Two.Hit(1, FVector::ZeroVector, FVector(-300, 0, 0)));
	BS_FALSE("deux héros du même côté : rien", Two.Hit(2, FVector::ZeroVector, FVector(-300, 50, 0)));
	BS_TRUE("deux héros face à face", Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0)));
	BS_FALSE("pas deux fois de suite", Two.Hit(2, FVector::ZeroVector, FVector(-300, 0, 0)) || Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0)));
	Two.Tick(Two.CooldownS + 1.f);
	Two.Hit(1, FVector::ZeroVector, FVector(300, 0, 0));
	Two.Tick(Two.WindowS + 0.1f);
	BS_FALSE("trop tard", Two.Hit(2, FVector::ZeroVector, FVector(-300, 0, 0)));
	BS_PASS;
}

BS_TEST(FBSBossRiposteChainTest, "BestSlayer.BossRiposte.EnchainementsDuCauchemar")
{
	using namespace BSBossRiposteTest;
	for (const FName& Id : BossIds)
	{
		const FSetup S = Make(Id, true);
		int32 Links = 0;
		for (const TPair<FName, FBSBossAttackData>& Pair : S.Boss.Attacks)
		{
			// Chaque enchaînement mène à une attaque qui existe, et finit : jamais une boucle sans récupération
			FName At = Pair.Key;
			int32 Length = 0;
			while (!At.IsNone() && Length < 10)
			{
				BS_TRUE("attaque connue", S.Boss.Attacks.Contains(At));
				At = Text(Id, At, "chain_to");
				++Length;
			}
			BS_TRUE("trois maillons au plus", Length <= 3);
			Links += Length > 1 ? 1 : 0;
		}
		BS_TRUE("un enchaînement à lui", Links >= 1);
		BS_EQ("aucun en Normal", Average(Make(Id, true), true, false, 60.f, 0.f).Chains, 0);
		BS_EQ("aucun en Difficile", Average(Make(Id, true, "difficile"), true, false, 60.f, 0.f).Chains, 0);
		BS_TRUE("en Cauchemar, oui", Average(Make(Id, true, "cauchemar"), true, false, 60.f, 0.f).Chains > 60);
	}
	BS_PASS;
}

BS_TEST(FBSBossRiposteBalanceTest, "BestSlayer.BossRiposte.DureeDesCombats")
{
	using namespace BSBossRiposteTest;
	// Durées voulues : un choix de design, écrit avec sa raison dans reglages/arena_waves.json > modes.complete.targets.
	// Le joueur moyen est celui qui abat les quatre boss finals en final_boss_s en moyenne ; Equilibre.Rapport vérifie, sur les
	// vrais kits et les mêmes PV, que chaque joueur type tient la même fourchette.
	const float Goal = Num("complete.targets.final_boss_s", 0.f), GoalMin = Num("complete.targets.final_boss_min_s", 0.f), GoalMax = Num("complete.targets.final_boss_max_s", 0.f);
	BS_TRUE("durées voulues écrites", Goal > 0.f && GoalMin < Goal && Goal < GoalMax);
	const auto MeanOf = [](float Rate)
	{
		float Sum = 0.f;
		for (const FName& Id : BossIds) { Sum += Average(Make(Id, true), false, false, 3000.f, Num("complete.final_boss_health." + Of(Id), 0.f) / Rate).KillS * 0.25f; }
		return Sum;
	};
	float Lo = 100.f;
	float Hi = 3000.f;
	for (int32 i = 0; i < 14; ++i)
	{
		const float Mid = (Lo + Hi) * 0.5f;
		(MeanOf(Mid) > Goal ? Lo : Hi) = Mid;
	}
	const float Dps = (Lo + Hi) * 0.5f;
	std::printf("  Boss final, joueur moyen (%.0f dégâts/s de frappe pleine) : Normal, Difficile, Cauchemar, puis à deux (PV et dégâts des deux)\n", Dps);
	float Fast = 1.0e6f;
	float Slow = 0.f;
	float SlowHard = 0.f;
	float SlowWorst = 0.f;
	for (const FName& Id : BossIds)
	{
		const float Hp = Num("complete.final_boss_health." + Of(Id), 0.f);
		BS_TRUE("PV du créneau final donnés", Hp > 0.f);
		float Time[3] = {};
		const char* Diffs[] = {"normal", "difficile", "cauchemar"};
		for (int32 d = 0; d < 3; ++d)
		{
			Time[d] = Average(Make(Id, true, Diffs[d]), false, false, 3000.f, Hp * Num(std::string("difficulties.") + Diffs[d] + ".boss_health_mult", 1.f) / Dps).KillS;
		}
		const float PerHero = BSBossTunedFixture::Common().CoopHealthPerHero;
		const float Duo = Average(Make(Id, true), false, false, 3000.f, Hp * BSBossRules::CoopHealthMult(2, PerHero) / (Dps * 2.f)).KillS;
		std::printf("  après : %-16s %4.0f s, %4.0f s, %4.0f s ; à deux %4.0f s\n", Of(Id).c_str(), Time[0], Time[1], Time[2], Duo);
		Fast = FMath::Min(Fast, Time[0]);
		Slow = FMath::Max(Slow, Time[0]);
		SlowHard = FMath::Max(SlowHard, Time[1]);
		SlowWorst = FMath::Max(SlowWorst, Time[2]);
		BS_TRUE("plus long à chaque difficulté", Time[1] > Time[0] * 1.1f && Time[2] > Time[1] * 1.1f);
		BS_TRUE("à deux, plus court que seul", Duo < Time[0]);
	}
	BS_TRUE("quatre finals de même poids (20 % d'écart au plus)", Slow <= Fast * 1.2f);
	BS_TRUE("chaque boss final tient la durée voulue", Fast >= GoalMin && Slow <= GoalMax);
	BS_TRUE("Difficile : la durée voulue aussi", SlowHard <= GoalMax);
	BS_TRUE("Cauchemar : 220 s au plus", SlowWorst <= 220.f);

	// Boss de mi-parcours : l'Astrarique a sa part de PV pour durer comme les deux autres
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		const float Hp = Slot == 0 ? 11500.f : 30500.f;
		const float SlotDps = Slot == 0 ? Dps * 0.45f : Dps * 0.8f;
		float Times[3] = {};
		const int32 Who[] = {0, 1, 3};
		for (int32 i = 0; i < 3; ++i)
		{
			const FName Id = BossIds[Who[i]];
			Times[i] = Average(Make(Id, true), false, false, 3000.f, Hp * Num("complete.mid_boss_health_share." + Of(Id), 1.f) / SlotDps).KillS;
		}
		std::printf("  créneau %d : contremaitre %.0f s, mere_crachat %.0f s, astrarique %.0f s\n", Slot + 1, Times[0], Times[1], Times[2]);
		BS_TRUE("l'Astrarique dure comme les autres", Times[2] >= FMath::Min(Times[0], Times[1]) * 0.75f && Times[2] <= FMath::Max(Times[0], Times[1]) * 1.25f);
	}
	BS_PASS;
}

#endif
