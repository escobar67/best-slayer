// Les boss d'une partie complète avec les réglages Unreal (BestSlayer.BossPartie.*) : boss final tiré de la graine, jamais
// montré avant la fin, difficulté, reprise d'une partie suspendue. Vraies vagues, vraie partie ; ennemis et boss meurent
// au bout d'un temps fixe. Cloud seulement : les réglages y sont lus.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSMatchTunedFixture.h"
#include "Core/BSRunSave.h"
#include "Match/BSMatchRun.h"

#include <cmath>
#include <set>
#include <string>

namespace BSBossPartieTest
{
	bool Load(const TCHAR* File, FBSFlatJson& Out)
	{
		const FString Wanted(File);
		bool bFound = false;
		for (const BSMatchTunedFixture::FEntry& E : BSMatchTunedFixture::Entries)
		{
			if (FString(E.File) == Wanted)
			{
				bFound = true;
				if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
			}
		}
		return bFound;
	}

	class FGround : public IBSWaveGround
	{
	public:
		virtual bool IsFree(const FVector2D& P) const override { return std::fabs(P.X) < 29.0 && std::fabs(P.Y) < 29.0; }
	};

	/** Économie muette : seuls les boss comptent ici. */
	class FHost : public IBSMatchHost
	{
	public:
		virtual void Grant(int32, const TArray<FBSResourceAmount>&) override {}
		virtual FString SpendRefusal(int32, const TArray<FBSResourceAmount>&) const override { return FString(TEXT("non")); }
		virtual bool Spend(int32, const TArray<FBSResourceAmount>&) override { return false; }
		virtual bool MaxHealthOf(int32, float& OutCurrent, float& OutBase) const override { OutCurrent = OutBase = 100.f; return true; }
		virtual bool AddModifier(int32, const FString&, const FString&, float, const FString&) override { return true; }
		virtual void RemoveModifiers(int32, const FString&) override {}
		virtual void OpenRewardOffer(int32, const FString&) override {}
		virtual TArray<FBSItemDef> DrawMerchantItems(int32, const FString&, int32, FBSGameRng&) override { return TArray<FBSItemDef>(); }
		virtual bool GiveItem(int32, const FBSItemDef&) override { return false; }
		virtual TArray<FBSResourceAmount> RollChest(int32, int32) override { return TArray<FBSResourceAmount>(); }
		virtual void RewardWave(int32) override {}
		virtual void RewardMidBoss(int32) override {}
		virtual void CollectLoot() override {}
	};

	struct FGame
	{
		FBSMatchRun Run;
		FHost Host;
		FGround Ground;
		TArray<FBSMatchBossOrder> Orders;
		TArray<int32> Holds;
		TArray<int32> Ticks;
		int32 BossLeft = -1;

		bool Begin(uint64 Seed, const TCHAR* Difficulty, const FString& Final = FString(), const TCHAR* Mode = TEXT("complete"))
		{
			FBSMatchFiles F;
			Load(TEXT("arena_waves.json"), F.ArenaWaves);
			Load(TEXT("arena_maps.json"), F.ArenaMaps);
			Load(TEXT("enemies.json"), F.Enemies);
			Load(TEXT("events.json"), F.Events);
			Load(TEXT("bosses.json"), F.Bosses);
			FBSMatchChoice C;
			C.Seed = Seed;
			C.Mode = Mode;
			C.Map = TEXT("fonderie");
			C.Difficulty = Difficulty;
			C.FinalBoss = Final;
			C.EnemyTypes = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard")};
			TArray<FString> Errors;
			return Run.Begin(F, C, Host, Errors) && Errors.IsEmpty();
		}

		void Step()
		{
			FBSMatchWorldInput W;
			W.Ground = &Ground;
			FBSMatchHero H;
			H.Slot = 1;
			H.bAlive = true;
			const double T = Run.GetState().Clock();
			H.Pos = FVector2D(9.0 * std::cos(T * 0.35), 9.0 * std::sin(T * 0.35));
			W.Heroes.Add(H);
			W.Facings.Add(FVector2D(0.0, -1.0));
			W.AliveTotal = Ticks.Num() + (BossLeft > 0 ? 1 : 0);
			const int32 Wave = Run.GetFlow().GetWave();
			for (const int32 Hold : Holds) { W.AliveInWave += Hold == Wave && Wave > 0 ? 1 : 0; }
			Run.Tick(W);
			for (const FBSWaveEvent& E : Run.TakeWaveEvents())
			{
				if (E.Type != EBSWaveEventType::GroupArrived) { continue; }
				for (const FBSWaveOrder& O : E.Orders) { Holds.Add(O.HoldsWave); Ticks.Add(20); }
			}
			for (const FBSMatchBossOrder& B : Run.TakeBossOrders()) { Orders.Add(B); BossLeft = 60; }
			Run.TakeNotices();
			Run.TakeMatchEvents();
			for (int32 i = Ticks.Num() - 1; i >= 0; --i)
			{
				if (--Ticks[i] <= 0) { Ticks.RemoveAt(i); Holds.RemoveAt(i); Run.NoteEnemyKilled(1); }
			}
			if (BossLeft > 0 && --BossLeft == 0) { BossLeft = -1; Run.NoteBossKilled(1); }
		}

		void Play() { for (int32 i = 0; i < 60 * 3600 && !Run.GetState().IsOver(); ++i) { Step(); } }
	};

	std::string Raw(const FString& S) { std::string Out; for (int32 i = 0; i < S.Len(); ++i) { Out += static_cast<char>((*S)[i]); } return Out; }
}

BS_TEST(FBSBossPartieLineUpTest, "BestSlayer.BossPartie.DouzeAffiches")
{
	using namespace BSBossPartieTest;
	std::set<std::string> LineUps;
	std::set<std::string> Finals;
	for (uint64 Seed = 1; Seed <= 90; ++Seed)
	{
		FGame G;
		BS_TRUE("la partie démarre", G.Begin(Seed * 7919ULL, TEXT("normal")));
		G.Play();
		BS_TRUE("victoire", G.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
		BS_EQ("trois boss", G.Orders.Num(), 3);
		if (G.Orders.Num() != 3) { continue; }
		const FString& Final = G.Orders[2].Id;
		BS_TRUE("trois boss différents", !(G.Orders[0].Id == G.Orders[1].Id) && !(G.Orders[0].Id == Final) && !(G.Orders[1].Id == Final));
		BS_TRUE("le Grand Recycleur attend la fin", !(G.Orders[0].Id == TEXT("grand_recycleur")) && !(G.Orders[1].Id == TEXT("grand_recycleur")));
		BS_TRUE("le final est celui de la partie, avec ses PV du créneau", G.Orders[2].bFinal && Final == G.Run.GetFinalBoss() && G.Orders[2].Health > 60000.f);
		BS_TRUE("des dégâts de fin de partie", G.Orders[2].DamageMult * (Final == TEXT("grand_recycleur") ? 1.6f : 1.f) > 1.5f);
		LineUps.insert(Raw(G.Orders[0].Id) + ", " + Raw(G.Orders[1].Id) + ", " + Raw(Final));
		Finals.insert(Raw(Final));
	}
	std::printf("  affiches de boss différentes : 2 avant, %d après (sur 90 graines) ; boss finaux : 1 avant, %d après\n", static_cast<int>(LineUps.size()), static_cast<int>(Finals.size()));
	BS_EQ("les quatre finals sortent", static_cast<int32>(Finals.size()), 4);
	BS_EQ("les douze affiches sortent", static_cast<int32>(LineUps.size()), 12);
	BS_PASS;
}

BS_TEST(FBSBossPartieSeedTest, "BestSlayer.BossPartie.GraineEtReprise")
{
	using namespace BSBossPartieTest;
	for (uint64 Seed = 11; Seed <= 20; ++Seed)
	{
		FGame A;
		FGame B;
		A.Begin(Seed, TEXT("normal"));
		B.Begin(Seed, TEXT("normal"));
		A.Play();
		B.Play();
		bool bSame = A.Orders.Num() == B.Orders.Num();
		for (int32 i = 0; bSame && i < A.Orders.Num(); ++i) { bSame = A.Orders[i].Id == B.Orders[i].Id && A.Orders[i].AISeed == B.Orders[i].AISeed; }
		BS_TRUE("même graine, mêmes boss", bSame);

		// Suspendue après le premier boss, reprise : même suite
		FGame C;
		C.Begin(Seed, TEXT("normal"));
		int32 Guard = 0;
		while (++Guard < 60 * 3600 && !(C.Orders.Num() == 1 && C.BossLeft < 0 && C.Run.CanSuspend())) { C.Step(); }
		FBSRunSave Out;
		C.Run.FillSave(Out);
		Out.Hero = "severe"; // la part du fil Progression, muette ici
		Out.LootRng = Out.Rng;
		Out.Player.Level = 1;
		FBSRunSave In;
		BS_TRUE("relue", BSRunSave::Decode(BSRunSave::Encode(Out), In));
		FGame D;
		BS_TRUE("relancée", D.Begin(static_cast<uint64>(In.Seed), TEXT("normal"), FString(In.FinalBoss.c_str())));
		D.Run.Resume(In);
		D.Play();
		BS_TRUE("la suite est la même", D.Orders.Num() == 2 && A.Orders.Num() == 3 && D.Orders[0].Id == A.Orders[1].Id && D.Orders[1].Id == A.Orders[2].Id);
	}
	BS_PASS;
}

BS_TEST(FBSBossPartieDifficultyTest, "BestSlayer.BossPartie.LaDifficulteToucheLesBoss")
{
	using namespace BSBossPartieTest;
	FGame N;
	FGame H;
	FGame C;
	N.Begin(5, TEXT("normal"));
	H.Begin(5, TEXT("difficile"));
	C.Begin(5, TEXT("cauchemar"));
	N.Play();
	H.Play();
	C.Play();
	BS_TRUE("trois boss chacun", N.Orders.Num() == 3 && H.Orders.Num() == 3 && C.Orders.Num() == 3);
	for (int32 i = 0; i < 3 && N.Orders.Num() == 3 && H.Orders.Num() == 3 && C.Orders.Num() == 3; ++i)
	{
		const FBSMatchBossOrder& Easy = N.Orders[i];
		const FBSMatchBossOrder& Hard = H.Orders[i];
		const FBSMatchBossOrder& Worst = C.Orders[i];
		BS_NEAR("Normal inchangé", Easy.HealthMult, 1.f, 0.001f);
		BS_TRUE("PV", Hard.HealthMult > Easy.HealthMult && Worst.HealthMult > Hard.HealthMult);
		BS_TRUE("dégâts", Hard.DamageMult > Easy.DamageMult && Worst.DamageMult > Hard.DamageMult);
		BS_TRUE("Astrarique en Cauchemar : seuil d'étourdissement moins haut, elle seule", (Worst.StaggerCap > 1.f) == (Worst.Id == FString(TEXT("astrarique"))) && Easy.StaggerCap == 0.f && Hard.StaggerCap == 0.f);
		BS_TRUE("patience", Hard.PatienceMult < Easy.PatienceMult && Worst.PatienceMult < Hard.PatienceMult);
		BS_TRUE("recharge des ripostes", Hard.RiposteCooldownMult < Easy.RiposteCooldownMult && Worst.RiposteCooldownMult < Hard.RiposteCooldownMult);
		BS_TRUE("récupération", Hard.RecoverMult < Easy.RecoverMult && Worst.RecoverMult < Hard.RecoverMult);
		BS_TRUE("plafond d'un coup", Easy.HitCapShare > 0.f && Worst.HitCapShare < 0.75f);
		BS_TRUE("il n'enchaîne qu'en Cauchemar", !Easy.bChains && !Hard.bChains && Worst.bChains);
	}
	std::printf("  PV, dégâts des boss : ×1, ×1 partout avant ; Difficile ×%.1f, ×%.1f, Cauchemar ×%.1f, ×%.1f après\n",
		H.Orders[0].HealthMult, H.Orders[0].DamageMult / N.Orders[0].DamageMult, C.Orders[0].HealthMult, C.Orders[0].DamageMult / N.Orders[0].DamageMult);

	// Partie courte : son tirage à elle ne change pas
	for (uint64 Seed = 1; Seed <= 12; ++Seed)
	{
		FGame Short;
		Short.Begin(Seed, TEXT("normal"), FString(), TEXT("tranche"));
		BS_TRUE("partie courte : Contremaître ou Mère-Crachat", Short.Run.GetFinalBoss() == TEXT("contremaitre") || Short.Run.GetFinalBoss() == TEXT("mere_crachat"));
		// Un boss choisi au menu, même hors du tirage, a la vie de la partie rapide : ni 13 s, ni 7 minutes (Q-105)
		const auto& Life = Short.Run.GetState().GetConfig().Mode.FinalBossHealth;
		for (const TCHAR* Id : {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")})
		{
			const float* Hp = Life.Find(FString(Id));
			BS_TRUE("vie du boss final en partie rapide", Hp && *Hp >= 5000.f && *Hp <= 30000.f);
		}
	}
	BS_PASS;
}

#endif
