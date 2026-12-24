// Alliés vus par un invité : leur ultime part une seule fois, leurs coups portent avec leur geste. Les quatre vrais kits,
// le vrai envoi de l'hôte et la vraie copie, sur les vraies données, à 30, 80 et 150 ms d'aller-retour.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.NetAlly; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh net_allies

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../Tests/BSCombatTestUtil.h"
#include "../../Tests/BSFakeHeroWorld.h"
#include "../../Tests/BSHeroTestData.h"
#include "BSNetGuardYard.h"
#include "BSNetTestKit.h"
#include "Combat/BSFantassinKit.h"
#include "Hero/Demain9/BSDemain9Kit.h"
#include "Hero/Severe/BSSevereKit.h"
#include "Net/BSNetPuppetGauge.h"
#include "Net/BSNetReplica.h"
#include "Net/BSNetReplicator.h"
#include "Net/BSNetTime.h"

#include <memory>

namespace BSNetAllyImpl
{
	constexpr int32 Ally = 2;
	constexpr int32 Me = 1;

	struct FTables
	{
		FBSFlatJson Hero, Controller, Feedback, Stats, Loot;
		explicit FTables(const TCHAR* File)
		{
			BSHeroTestData::Load(File, Hero);
			BSHeroTestData::Load(TEXT("hero_controller.json"), Controller);
			BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
			BSHeroTestData::Load(TEXT("stats.json"), Stats);
			BSHeroTestData::Load(TEXT("loot_items.json"), Loot);
		}
	};

	/** Un héros immobile, chez l'hôte ou chez l'invité. */
	struct FFighter
	{
		virtual ~FFighter() = default;
		virtual void Tick(bool bUltimate) = 0;
		virtual FBSUltimateGauge& Gauge() = 0;
	};

	struct FSevereFighter : FFighter
	{
		FBSSevereKit Kit;
		FBSFakeHeroWorld World;
		FSevereFighter()
		{
			const FTables T(TEXT("heroes/severe.json"));
			FBSSevereConfig C;
			FBSHeroStats S;
			TArray<FString> Errors;
			S.LoadCatalog(T.Stats);
			FBSSevereConfig::Load(T.Hero, T.Controller, T.Feedback, T.Stats, T.Loot, C, Errors);
			Kit.Configure(C, S);
		}
		virtual void Tick(bool bUltimate) override
		{
			FBSSevereTickInput In;
			In.bGrounded = true;
			In.bUltimatePressed = bUltimate;
			Kit.Tick(In, World);
			Kit.ClearEvents();
		}
		virtual FBSUltimateGauge& Gauge() override { return Kit.GetGauge(); }
	};

	struct FDemain9Fighter : FFighter
	{
		FBSDemain9Kit Kit;
		FBSFakeHeroWorld World;
		FDemain9Fighter()
		{
			const FTables T(TEXT("heroes/demain_9.json"));
			FBSDemain9Config C;
			TArray<FString> Errors;
			Kit.Stats.LoadCatalog(T.Stats);
			FBSDemain9Config::Load(T.Hero, T.Controller, T.Feedback, T.Loot, C, Errors);
			Kit.Configure(C);
		}
		virtual void Tick(bool bUltimate) override
		{
			FBSDemain9Input In;
			In.bGrounded = true;
			In.bUltimatePressed = bUltimate;
			Kit.Tick(In, World);
		}
		virtual FBSUltimateGauge& Gauge() override { return Kit.GetGauge(); }
	};

	struct FBrecheFighter : FFighter
	{
		FBSBrecheKit Kit;
		BSNetGuardYard::FYard World;
		FBrecheFighter()
		{
			const FTables T(TEXT("heroes/breche.json"));
			FBSBrecheConfig C;
			TArray<FString> Errors;
			FBSBrecheConfig::Parse(T.Hero, T.Controller, T.Feedback, T.Loot, C, Errors);
			Kit.Configure(C, T.Stats, &World);
		}
		virtual void Tick(bool bUltimate) override
		{
			FBSBrecheTickInput In;
			In.bUltimatePressed = bUltimate;
			Kit.Tick(In);
		}
		virtual FBSUltimateGauge& Gauge() override { return Kit.GetGauge(); }
	};

	struct FFantassinFighter : FFighter
	{
		FBSHeroCombat Combat;
		FBSFantassinKit Kit;
		FBSFakeHeroWorld World;
		FFantassinFighter()
		{
			const FTables T(TEXT("heroes/fantassin.json"));
			FBSFantassinConfig C;
			TArray<FString> Errors;
			Combat.Configure(BSCombatTestUtil::FantassinConfig());
			FBSFantassinConfig::Load(T.Hero, T.Feedback, T.Loot, C, Errors);
			Kit.Configure(C);
		}
		virtual void Tick(bool bUltimate) override
		{
			const FVector Pos = FVector::ZeroVector;
			FBSCombatTickInput In;
			In.bGrounded = true;
			Kit.PreTick(Pos, Combat, World);
			Combat.BeginTick(In);
			Kit.Act(In, false, bUltimate, Combat, World);
			Combat.EndTick(In);
			Kit.TickBlades(Pos, Combat, World);
			Kit.ClearEvents();
		}
		virtual FBSUltimateGauge& Gauge() override { return Kit.GetGauge(); }
	};

	std::unique_ptr<FFighter> Make(int32 Hero)
	{
		switch (Hero)
		{
		case 0: return std::unique_ptr<FFighter>(new FFantassinFighter());
		case 1: return std::unique_ptr<FFighter>(new FSevereFighter());
		case 2: return std::unique_ptr<FFighter>(new FDemain9Fighter());
		default: return std::unique_ptr<FFighter>(new FBrecheFighter());
		}
	}

	/** Un tick ; vrai si l'ultime vient de partir (le kit a payé la jauge). */
	bool Step(FFighter& F, bool bUltimate)
	{
		const float Before = F.Gauge().Ratio();
		F.Tick(bUltimate);
		return Before >= 1.f && F.Gauge().Ratio() < 0.5f;
	}

	/** L'invité : ses alliés comme FBSNetHeroDriver les joue, et la date de ce qu'il voit. */
	struct FScreen : BSNetTestKit::FGuestGame
	{
		std::unique_ptr<FFighter> Puppet;
		FBSNetPuppetGauge Follow;
		int32 Tick = 0;
		int32 Launches = 0;
		int32 PressSeen = -1;
		TArray<int32> HitsSeen;
		int32 KillSeen = -1;
		int32 KillerSeen = 0;
		int32 BreathSeen = -1;
		int32 GoneSeen = -1;
		float LastHp = -1.f;

		virtual void UpdateHero(const FBSNetHeroState& State) override
		{
			LastHp = State.Slot == Ally ? State.Hp : LastHp;
			if (Puppet && State.Slot == Ally) { Follow.Follow(Puppet->Gauge(), State.Ult); }
		}
		virtual void PuppetFrame(int32 HeroSlot, const FBSNetInputFrame& Frame) override
		{
			const bool bUlt = (Frame.Buttons & FBSNetInputFrame::Ultimate) != 0;
			if ((Frame.Buttons & (FBSNetInputFrame::Ultimate | FBSNetInputFrame::Attack)) != 0) { PressSeen = Tick; }
			if (!Puppet) { return; }
			if (bUlt) { Follow.Press(Puppet->Gauge()); }
			Launches += Step(*Puppet, bUlt) ? 1 : 0;
			Follow.Step();
		}
		virtual void ShowHit(const FBSNetHit& Hit) override { HitsSeen.Add(Tick); }
		virtual void KillReplica(int32 Id, int32 Killer, EBSNetKill How) override { KillSeen = Tick; KillerSeen = Killer; }
		virtual void HeroAct(int32 HeroSlot, EBSNetHeroAct Act, const FBSNetValue& Arg) override { if (Act == EBSNetHeroAct::Breath) { BreathSeen = Tick; } }
		virtual void RemoveReplica(int32 Id, bool bDying) override { GoneSeen = Tick; }
	};

	/** Liaison : chaque envoi de l'hôte arrive un demi aller-retour plus tard ; les instantanés peuvent se perdre, pas les lots. */
	struct FLine
	{
		struct FMail
		{
			int32 At = 0;
			int32 Sent = 0;
			TArray<uint8> Snapshot;
			TArray<uint8> Batch;
		};
		FBSNetReplicator Host;
		FScreen Eyes;
		FBSNetReplica Guest;
		TArray<FMail> Road;
		int32 Trip = 0;
		/** Ticks de retard des seuls lots (renvoi après une perte). */
		int32 BatchLate = 0;

		explicit FLine(double RttMs) : Host(BSNetTestKit::Config()), Guest(BSNetTestKit::Config(), Eyes, false)
		{
			Trip = FMath::CeilToInt(static_cast<float>(RttMs * 0.5 / FBSNetClock::TickMs));
			TArray<int32> Slots;
			Slots.Add(Me);
			Slots.Add(Ally);
			Guest.SetHeroes(Slots, Me);
		}
		static int64 Ms(int32 Tick) { return 1000 + FMath::RoundToInt(static_cast<float>(Tick) * 1000.f / 60.f); }
		void Send(int32 Tick, float Ult, bool bLose, const TArray<FBSNetEntityState>& Foes)
		{
			TArray<FBSNetHeroState> Heroes;
			for (const int32 Slot : { Me, Ally })
			{
				FBSNetHeroState H;
				H.Slot = Slot;
				H.Hp = H.HpMax = 100.f;
				H.Ult = Slot == Ally ? Ult : 0.f;
				Heroes.Add(H);
			}
			const FBSNetFrameOut Out = Host.Build(static_cast<uint32>(Tick), Heroes, Foes);
			FMail M;
			M.At = Tick + Trip;
			M.Sent = Tick;
			if (!bLose) { M.Snapshot = Out.Snapshot; }
			if (Out.HasBatch()) { M.Batch = BSNetEvents::EncodeBatch(Out.Batch, BSNetTestKit::Config().BoundsMin, BSNetTestKit::Config().BoundsMax); }
			Road.Add(M);
		}
		void Receive(int32 Tick)
		{
			Eyes.Tick = Tick;
			for (const FMail& M : Road)
			{
				if (M.At == Tick && M.Snapshot.Num() > 0) { Guest.OnSnapshot(M.Snapshot, Ms(Tick)); }
			}
			for (const FMail& M : Road)
			{
				if (M.At + BatchLate == Tick && M.Batch.Num() > 0) { Guest.OnBatch(M.Batch); }
			}
			Guest.Advance(1.f / 60.f, Ms(Tick));
		}
	};

	/** Ultime demandé au tick 120 + Phase ; renvoie le nombre d'ultimes vus chez l'invité, −1 si l'hôte n'en a pas lancé un seul. */
	int32 PlayUltimate(int32 Hero, double RttMs, int32 Phase, int32 FullFor, int32 Lost, int32 BatchLate)
	{
		FLine Line(RttMs);
		Line.BatchLate = BatchLate;
		Line.Eyes.Puppet = Make(Hero);
		std::unique_ptr<FFighter> Real = Make(Hero);
		const int32 Press = 120 + Phase;
		int32 Truth = 0;
		int32 Send = 0;
		for (int32 Tick = 1; Tick <= 420; ++Tick)
		{
			if (Tick == Press - FullFor) { Real->Gauge().Add(Real->Gauge().MaxCharge); }
			else if (Tick == 60 && FullFor < 60) { Real->Gauge().SetCharge(0.9f * Real->Gauge().MaxCharge); }
			FBSNetInputFrame Frame;
			// Il insiste : un deuxième appui, jauge vide, ne doit rien relancer
			const bool bUlt = Tick == Press || Tick == Press + 6;
			Frame.Buttons = bUlt ? FBSNetInputFrame::Ultimate : 0;
			Truth += Step(*Real, bUlt) ? 1 : 0;
			Line.Host.NoteFrame(Ally, Frame);
			if (Tick % 3 == 0) { Line.Send(Tick, Real->Gauge().Ratio(), Lost > 0 && (++Send % Lost) == 0, TArray<FBSNetEntityState>()); }
			Line.Receive(Tick);
		}
		return Truth == 1 ? Line.Eyes.Launches : -1;
	}
}

BS_TEST(FBSNetAllyUltimateTest, "BestSlayer.NetAlly.UltimateOnce")
{
	using namespace BSNetAllyImpl;
	for (int32 Hero = 0; Hero < 4; ++Hero)
	{
		for (const double Rtt : { 30.0, 80.0, 150.0 })
		{
			for (int32 Phase = 0; Phase < 3; ++Phase)
			{
				BS_EQ("jauge pleine depuis longtemps", PlayUltimate(Hero, Rtt, Phase, 100, 0, 0), 1);
				BS_EQ("pleine un tick avant l'appui : aucun instantané ne l'a montrée", PlayUltimate(Hero, Rtt, Phase, 1, 0, 0), 1);
				BS_EQ("un instantané sur quatre perdu", PlayUltimate(Hero, Rtt, Phase, 100, 4, 0), 1);
				BS_EQ("appui renvoyé, arrivé après la jauge vide", PlayUltimate(Hero, Rtt, Phase, 100, 0, 14), 1);
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSNetAllyImpactTest, "BestSlayer.NetAlly.ImpactWithGesture")
{
	using namespace BSNetAllyImpl;
	constexpr int32 PressAt = 120;
	constexpr int32 HitAfter = 7;
	for (const double Rtt : { 30.0, 80.0, 150.0 })
	{
		for (int32 Phase = 0; Phase < 3; ++Phase)
		{
			for (const bool bMine : { false, true })
			{
				FLine Line(Rtt);
				FBSNetEvent Birth(EBSNetEvent::Enemy);
				Birth.Int(0).Int(1).Vec(FVector(3.0, 0.0, 0.0)).Num(50.0).Flag(false).Text(TEXT("a")).Text(TEXT("b")).Num(1.0).Int(7);
				const int32 Foe = Line.Host.Announce(Birth);
				BS_TRUE("monstre annoncé", Foe > 0);
				const int32 Pressed = PressAt + Phase;
				const int32 Strike = Pressed + HitAfter;
				for (int32 Tick = 1; Tick <= 260; ++Tick)
				{
					FBSNetInputFrame Frame;
					Frame.Buttons = Tick == Pressed ? FBSNetInputFrame::Attack : 0;
					Line.Host.NoteFrame(Ally, Frame);
					if (Tick == Strike)
					{
						FBSNetHit Hit;
						Hit.Target = Foe;
						Hit.Attacker = bMine ? Me : Ally;
						Hit.Amount = 50;
						Line.Host.AddHit(Hit);
						if (!bMine) { Line.Host.Push(FBSNetEvent(EBSNetEvent::Hero).Int(Ally).Int(static_cast<int32>(EBSNetHeroAct::Breath)).Int(0)); }
						Line.Host.Kill(Foe, bMine ? -Me : -Ally, EBSNetKill::Hit);
					}
					if (Tick == Strike + 3) { Line.Host.Remove(Foe); }
					TArray<FBSNetEntityState> Foes;
					if (Tick < Strike)
					{
						FBSNetEntityState E;
						E.Id = Foe;
						E.HpRatio = 1.f;
						E.Pos = FVector(3.0, 0.0, 0.0);
						Foes.Add(E);
					}
					if (Tick % 3 == 0) { Line.Send(Tick, 0.f, false, Foes); }
					Line.Receive(Tick);
				}
				const FScreen& Eyes = Line.Eyes;
				BS_EQ("un seul coup vu", Eyes.HitsSeen.Num(), 1);
				BS_TRUE("mort puis retrait", Eyes.KillSeen >= Eyes.HitsSeen[0] && Eyes.GoneSeen >= Eyes.KillSeen);
				BS_EQ("le tueur est nommé par sa place", Eyes.KillerSeen, bMine ? Me : Ally);
				if (!bMine) { BS_EQ("sa cape le sauve à la même image que le coup", Eyes.BreathSeen, Eyes.HitsSeen[0]); }
				if (bMine)
				{
					BS_TRUE("mes coups n'attendent que le trajet", Eyes.HitsSeen[0] <= Strike + Line.Trip + 3);
				}
				else
				{
					const int32 Gap = Eyes.HitsSeen[0] - Eyes.PressSeen;
					BS_TRUE("même écart que chez l'hôte, à 50 ms près", Eyes.PressSeen > 0 && FMath::Abs(Gap - HitAfter) <= 3);
				}
				BS_EQ("mêmes monstres que l'hôte", Line.Guest.Counters.HashDiff, 0);
				BS_EQ("rien d'écarté", Line.Guest.Counters.BadEvents + Line.Host.DroppedEvents, 0);
			}
		}
	}
	BS_PASS;
}

#endif
