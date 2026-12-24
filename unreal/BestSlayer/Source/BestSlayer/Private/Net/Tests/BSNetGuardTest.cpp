// Garde parfaite de Brèche en ligne : le vrai kit et la vraie attente des coups, sur les vraies données.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.NetGuard; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh net_garde

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../Tests/BSHeroTestData.h"
#include "BSNetTestKit.h"
#include "Hero/Breche/BSBrecheConfig.h"
#include "Hero/Breche/BSBrecheKit.h"
#include "Net/BSNetFairPlay.h"
#include "Net/BSNetTime.h"

namespace BSNetGuardTestImpl
{
	/** Un seul ennemi, étourdi par une garde parfaite. */
	class FYard : public IBSBrecheWorld
	{
	public:
		static constexpr uint64 Foe = 1;
		float StunS = 0.f;

		virtual FVector ClipPath(const FVector&, const FVector& To) const override { return To; }
		virtual bool HasClearLineTo(const FVector&, const FVector&, uint64) const override { return true; }
		virtual FVector FloorPoint(const FVector& P) const override { return FVector(P.X, P.Y, 0.0); }
		virtual void QueryDisc(const FVector&, float, TArray<uint64>&) const override {}
		virtual void QuerySweep(const FVector&, const FVector&, float, TArray<uint64>&) const override {}
		virtual void QueryWedge(const FVector&, const FVector&, float, float, TArray<uint64>&) const override {}
		virtual void QueryBox(const FVector&, const FVector&, float, float, TArray<uint64>&) const override {}
		virtual bool TargetFeet(uint64, FVector& Out) const override { Out = FVector(3.0, 0.0, 0.0); return true; }
		virtual bool TargetCenter(uint64, FVector& Out) const override { Out = FVector(3.0, 0.0, 0.9); return true; }
		virtual bool IsAlive(uint64) const override { return true; }
		virtual bool IsWindingUp(uint64) const override { return false; }
		virtual bool InterruptWindup(uint64) override { return false; }
		virtual FBSKitHitResult ApplyHit(uint64, const FBSKitHit&) override { return FBSKitHitResult(); }
		virtual void Stun(uint64, float Seconds) override { StunS = Seconds; }
		virtual void PullToward(uint64, const FVector&, float) override {}
		virtual void QueryProjectiles(const FVector&, const FVector&, float, TArray<uint64>&) const override {}
		virtual bool ReflectProjectile(uint64, const FVector&) override { return false; }
		virtual int32 BlockProjectilesInBox(const FVector&, const FVector&, float, float) override { return 0; }
		virtual FVector MoveHero(const FVector& Delta) override { return Delta; }
		virtual float RandomUnit() override { return 0.5f; }
	};

	struct FOutcome
	{
		bool bHurt = false;
		bool bPerfect = false;
	};

	/**
	 * Brèche jouée par un invité, chez l'hôte, dans l'ordre de FBSNetHostWorld (SubmitInput puis coups retenus). BeforeMs : temps
	 * entre sa garde et l'impact, tels qu'il les voit ; l'impact tombe chez l'hôte au tick Strike.
	 */
	inline FOutcome Play(double RttMs, double BeforeMs, bool bSlow = false)
	{
		constexpr int32 Strike = 60;
		const FBSNetConfig& C = BSNetTestKit::Config();
		const int32 SendHz = bSlow ? C.SnapshotHzFallback : C.SnapshotHz;
		FBSFlatJson Hero, Controller, Feedback, Stats, Loot;
		TArray<FString> Errors;
		FBSBrecheConfig Tuning;
		FYard Yard;
		FBSBrecheKit Kit;
		BSHeroTestData::Load(TEXT("heroes/breche.json"), Hero);
		BSHeroTestData::Load(TEXT("hero_controller.json"), Controller);
		BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
		BSHeroTestData::Load(TEXT("stats.json"), Stats);
		BSHeroTestData::Load(TEXT("loot_items.json"), Loot);
		FBSBrecheConfig::Parse(Hero, Controller, Feedback, Loot, Tuning, Errors);
		Kit.Configure(Tuning, Stats, &Yard);
		const FBSNetHold Hold = RttMs > 0.0 ? BSNetFairPlay::HoldFor(RttMs, SendHz, C, true) : FBSNetHold();
		const double LagMs = RttMs > 0.0 ? static_cast<double>(BSNetFairPlay::LagSeconds(RttMs, SendHz, C)) * 1000.0 : 0.0;
		const int32 GuardAt = Strike + FMath::CeilToInt(static_cast<float>((LagMs - BeforeMs) / FBSNetClock::TickMs - 0.001));
		TBSNetForgiveness<FBSHeroIncomingHit> Grace;
		FOutcome Out;
		FBSBrecheTickInput In;
		int32 Tick = 0;
		const auto Now = [&Kit]()
		{
			FBSNetHeroNow N;
			N.bEvading = Kit.IsGuarding();
			return N;
		};
		const auto Receive = [&](const FBSHeroIncomingHit& Hit)
		{
			Kit.SetGuardLead(BSNetFairPlay::GuardLead(Hold, Grace.GetWaited()));
			if (Grace.Take(Hit, Now(), 0.0, 0.0, Hold.Ticks, Tick / 60.0)) { return; }
			Out.bHurt = !Kit.ReceiveHit(Hit).bAbsorbed;
			Out.bPerfect = Yard.StunS > 0.f;
		};
		for (; Tick < Strike + 60; ++Tick)
		{
			In.bSkillPressed = Tick == GuardAt;
			Kit.Tick(In);
			Grace.Step(Now(), false, Receive);
			if (Tick != Strike) { continue; }
			FBSHeroIncomingHit Blow;
			Blow.Damage = 40.f;
			Blow.From = FVector(1.0, 0.0, 0.0);
			Blow.bInterrupts = true;
			Blow.SourceId = FYard::Foe;
			Receive(Blow);
		}
		return Out;
	}
}

BS_TEST(FBSNetGuardWindowTest, "BestSlayer.NetGuard.SameWindowAsSolo")
{
	using namespace BSNetGuardTestImpl;
	// Fenêtre de base : 0,15 s (heroes/breche.json). Un tick de jeu au plus sépare le solo de la ligne, d'où des temps francs
	for (const double Rtt : { 0.0, 30.0, 80.0, 120.0, 150.0, 180.0 })
	{
		for (const double Before : { 20.0, 60.0, 120.0 })
		{
			const FOutcome Got = Play(Rtt, Before);
			BS_TRUE("levée dans la fenêtre : parfaite", !Got.bHurt && Got.bPerfect);
		}
		for (const double Before : { 190.0, 300.0 })
		{
			const FOutcome Got = Play(Rtt, Before);
			BS_TRUE("levée trop tôt : elle bloque, sans plus", !Got.bHurt && !Got.bPerfect);
		}
		BS_TRUE("levée après l'impact vu : blessé", Play(Rtt, -40.0).bHurt);
	}
	BS_TRUE("envois ralentis : même fenêtre", Play(180.0, 20.0, true).bPerfect && Play(180.0, 120.0, true).bPerfect && !Play(180.0, 190.0, true).bPerfect);
	// Au-delà de guard_hold_max_ms, le coup n'attend plus tout le trajet : il faut anticiper, mais la garde parfaite reste possible
	for (const double Rtt : { 240.0, 300.0, 400.0 })
	{
		int32 Perfect = 0;
		for (double Before = 0.0; Before <= 500.0; Before += 10.0) { Perfect += Play(Rtt, Before).bPerfect ? 1 : 0; }
		BS_TRUE("fenêtre entière", Perfect >= 13 && Perfect <= 17);
	}
	BS_PASS;
}

#endif
