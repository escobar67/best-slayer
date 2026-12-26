// Ce qu'un invité voit et entend de la partie de l'hôte : lieux à rejoindre, sons d'équipe, boss annoncé, délai
// d'affichage ; et ce que l'hôte lui pardonne à cause du trajet.

#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
#include "Hero/Common/BSHeroBody.h"
#include "Net/BSNetFairPlay.h"
#include "Net/BSNetPlaces.h"
#include "Net/BSNetFixedZone.h"
#include "Net/BSNetGuestScreens.h"
#include "Net/BSNetPlates.h"
#include "Net/BSNetProps.h"
#include "Net/BSNetReplica.h"
#include "Net/BSNetReplicator.h"
#include "Enemies/BSSurvivorExit.h"
#include "Net/BSNetSounds.h"
#include "Net/BSNetWire.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetGuestViewImpl
{
	/** Invité qui ne garde que les lieux et les sons. */
	struct FEyes : BSNetTestKit::FGuestGame
	{
		TArray<FBSNetPlace> Places;
		TArray<FBSNetSound> Sounds;
		int32 Lists = 0;
		virtual void MatchEvent(const FBSNetEvent& Event, bool bLive) override
		{
			Lists += BSNetPlaces::FromEvent(Event, Places) ? 1 : 0;
			FBSNetSound S;
			if (bLive && FBSNetSound::FromEvent(Event, S)) { Sounds.Add(S); }
		}
	};

	FBSNetPlace Place(const TCHAR* Title, double X, float Seconds)
	{
		FBSNetPlace P;
		P.Title = FString(Title);
		P.At = FVector(X, 1.4, -6.0);
		P.Color = FLinearColor(0.7f, 0.2f, 0.9f, 1.f);
		P.Seconds = Seconds;
		return P;
	}

	TArray<uint8> Bytes(const FBSNetBatch& Batch)
	{
		return BSNetEvents::EncodeBatch(Batch, BSNetTestKit::Config().BoundsMin, BSNetTestKit::Config().BoundsMax);
	}

	/** Instantané d'un héros qui avance de 0,1 m par tick. */
	TArray<uint8> Walk(int64 Tick)
	{
		FBSNetSnapshot Snap;
		Snap.Tick = static_cast<uint32>(Tick);
		FBSNetHeroState H;
		H.Slot = 1;
		H.Hp = H.HpMax = 100.f;
		H.Pos = FVector(static_cast<double>(Tick % 200) * 0.05, 0.0, 0.0);
		Snap.Heroes.Add(H);
		return BSNetSnapshotCodec::Encode(Snap, BSNetTestKit::Config().BoundsMin, BSNetTestKit::Config().BoundsMax);
	}
}

BS_TEST(FBSNetPlacesTest, "BestSlayer.Net.PlacesCountdown")
{
	using namespace BSNetGuestViewImpl;
	FBSNetReplicator Host(BSNetTestKit::Config());
	FEyes Eyes;
	FBSNetReplica Guest(BSNetTestKit::Config(), Eyes, false);
	const TArray<FBSNetHeroState> NoHero;
	const TArray<FBSNetEntityState> NoFoe;

	// Autel de 30 s, montré vingt secondes : le décompte de l'invité reste à moins d'une seconde de celui de l'hôte
	int32 Sent = 0;
	float Worst = 0.f;
	for (int64 Tick = 1; Tick <= 1200; ++Tick)
	{
		const float Real = 30.f - static_cast<float>(Tick) / 60.f;
		TArray<FBSNetPlace> Now;
		Now.Add(Place(TEXT("Autel de sang"), 12.0, Real));
		Host.SetPlaces(static_cast<uint32>(Tick), Now);
		BSNetPlaces::Elapse(Eyes.Places, 1.f / 60.f);
		if (Tick % 3 == 0)
		{
			const FBSNetFrameOut Out = Host.Build(static_cast<uint32>(Tick), NoHero, NoFoe);
			Sent += Out.HasBatch() ? 1 : 0;
			Guest.OnBatch(Bytes(Out.Batch));
		}
		if (Tick > 3) { Worst = FMath::Max(Worst, FMath::Abs(Eyes.Places[0].Seconds - Real)); }
	}
	BS_EQ("un seul envoi, l'invité décompte seul", Sent, 1);
	BS_TRUE("même décompte", Worst < 0.5f);
	BS_TRUE("nom et place", Eyes.Places[0].Title == FString(TEXT("Autel de sang")) && Eyes.Places[0].bSpot && FMath::Abs(Eyes.Places[0].At.X - 12.0) < 0.01);

	// Le décompte se fige (partie en pause) : la liste repart
	TArray<FBSNetPlace> Frozen;
	Frozen.Add(Place(TEXT("Autel de sang"), 12.0, 10.f));
	int32 Again = 0;
	for (int64 Tick = 1201; Tick <= 1320; ++Tick)
	{
		Host.SetPlaces(static_cast<uint32>(Tick), Frozen);
		Again += Host.Build(static_cast<uint32>(Tick), NoHero, NoFoe).HasBatch() ? 1 : 0;
	}
	BS_TRUE("recalée sans inonder", Again >= 3 && Again <= 6);

	// Un second lieu, un événement sans endroit, puis plus rien
	TArray<FBSNetPlace> Two = Frozen;
	Two.Add(Place(TEXT("Faille ouverte"), -4.0, -1.f));
	Two.Add(Place(TEXT("Pluie d'or"), 0.0, 14.f));
	Two[2].bSpot = false;
	Host.SetPlaces(1321, Two);
	Guest.OnBatch(Bytes(Host.Build(1321, NoHero, NoFoe).Batch));
	BS_EQ("trois lignes", Eyes.Places.Num(), 3);
	BS_TRUE("sans limite de temps", Eyes.Places[1].Seconds < 0.f && !Eyes.Places[2].bSpot);
	BSNetPlaces::Elapse(Eyes.Places, 60.f);
	BS_TRUE("jamais sous zéro, sans limite inchangé", Eyes.Places[2].Seconds == 0.f && Eyes.Places[1].Seconds == -1.f);
	Host.SetPlaces(1322, TArray<FBSNetPlace>());
	Guest.OnBatch(Bytes(Host.Build(1322, NoHero, NoFoe).Batch));
	BS_EQ("lieux fermés", Eyes.Places.Num(), 0);

	// Un joueur qui revient apprend aussi qu'il n'y a plus rien
	Eyes.Places = Two;
	Guest.OnBatch(Bytes(Host.FullImage(1323)));
	BS_EQ("image de reprise", Eyes.Places.Num(), 0);
	BS_EQ("aucun événement écarté", Host.DroppedEvents + Guest.Counters.BadEvents, 0);

	TArray<FBSNetPlace> Kept = Two;
	FBSNetEvent Mad = BSNetPlaces::ToEvent(Two);
	Mad.Fields[4] = FBSNetValue::Num(-7.0);
	BS_FALSE("décompte fou refusé", BSNetPlaces::FromEvent(Mad, Kept));
	BS_EQ("et la liste gardée", Kept.Num(), 3);
	BS_PASS;
}

BS_TEST(FBSNetSoundsTest, "BestSlayer.Net.TeamSounds")
{
	using namespace BSNetGuestViewImpl;
	FBSNetSound S;
	S.Name = FString(TEXT("contremaitre.leap_whistle"));
	S.Who = FString(TEXT("contremaitre"));
	S.Flags = FBSNetSound::Placed | FBSNetSound::Boss;
	S.At = FVector(3.0, 6.0, -2.0);
	S.Shake = 0.4f;
	FBSNetReplicator Host(BSNetTestKit::Config());
	Host.Push(S.ToEvent());
	const FBSNetFrameOut Out = Host.Build(3, TArray<FBSNetHeroState>(), TArray<FBSNetEntityState>());
	FEyes Eyes;
	FBSNetReplica Guest(BSNetTestKit::Config(), Eyes, false);
	Guest.OnBatch(Bytes(Out.Batch));
	BS_EQ("entendu une fois", Eyes.Sounds.Num(), 1);
	const FBSNetSound& G = Eyes.Sounds[0];
	BS_TRUE("tel quel", G.Name == S.Name && G.Who == S.Who && G.Flags == S.Flags && FMath::Abs(G.At.Y - 6.0) < 0.01 && FMath::Abs(G.Shake - 0.4f) < 0.001f);

	FBSNetSound Bad = S;
	Bad.Name = FString(TEXT("/Game/Secret"));
	BS_FALSE("un chemin n'est pas un nom", BSNetEvents::Valid(Bad.ToEvent()));
	Bad = S;
	Bad.Name = FString();
	BS_FALSE("nom vide", BSNetEvents::Valid(Bad.ToEvent()));
	Bad = S;
	Bad.Shake = 9.f;
	BS_FALSE("secousse folle", BSNetEvents::Valid(Bad.ToEvent()));

	BS_TRUE("alertes d'attaque", BSNetSounds::IsBossAlert(FString(TEXT("contremaitre.ram_start"))) && BSNetSounds::IsBossAlert(FString(TEXT("mere_crachat.jet_lock")))
		&& BSNetSounds::IsBossAlert(FString(TEXT("bos_astrarique_windup_dial")))
		&& BSNetSounds::IsBossAlert(FString(TEXT("boss_impact_astrarique"))));
	for (const EBSExitStyle Style : {EBSExitStyle::Flee, EBSExitStyle::Blast, EBSExitStyle::Magnet, EBSExitStyle::Rift})
	{
		BS_TRUE("la vague qui cède l'arène s'entend chez l'invité", BSNetSounds::IsBossAlert(BSExitCue::Of(Style)) && BSNetSounds::SafeName(BSExitCue::Of(Style), false));
	}
	BS_FALSE("déjà jouée par l'invité", BSNetSounds::IsBossAlert(FString(TEXT("boss.windup"))));
	BS_FALSE("mort jouée par la copie", BSNetSounds::IsBossAlert(FString(TEXT("bos_astrarique_death"))));
	BS_TRUE("chaque chute du mortier (audit du 2026-12-25, I5)", BSNetSounds::IsBossAlert(FString(TEXT("mere_crachat.mortar_land"))) && BSNetSounds::IsBossAlert(FString(TEXT("mere_crachat.mortar_land_quiet"))));
	BS_PASS;
}

BS_TEST(FBSNetArenaShiftTest, "BestSlayer.Net.ArenaShiftTrip")
{
	using namespace BSNetGuestViewImpl;
	struct FTraps : BSNetTestKit::FGuestGame
	{
		TArray<FBSNetEvent> Seen;
		virtual void MatchEvent(const FBSNetEvent& Event, bool) override { if (Event.TextAt(0) == FString(TEXT("mue"))) { Seen.Add(Event); } }
	};
	const auto Told = [](double Clock)
	{
		return FBSNetEvent(EBSNetEvent::Match).Text(TEXT("mue")).Text(TEXT("1:28:105,-3,31;-104,2,7")).Flag(true).Num(Clock).Vec(FVector(1.0, 0.5, -2.0));
	};
	FBSNetReplicator Host(BSNetTestKit::Config());
	Host.Push(Told(42.5));
	const FBSNetFrameOut Out = Host.Build(3, TArray<FBSNetHeroState>(), TArray<FBSNetEntityState>());
	FTraps Eyes;
	FBSNetReplica Guest(BSNetTestKit::Config(), Eyes, false);
	Guest.OnBatch(Bytes(Out.Batch));
	BS_EQ("reçu une fois", Eyes.Seen.Num(), 1);
	const FBSNetEvent& Got = Eyes.Seen[0];
	BS_TRUE("mêmes pièges, éveillés", Got.TextAt(1) == FString(TEXT("1:28:105,-3,31;-104,2,7")) && Got.FlagAt(2));
	BS_NEAR("même horloge", Got.NumAt(3), 42.5f, 0.01f);
	BS_TRUE("même centre", (Got.VecAt(4) - FVector(1.0, 0.5, -2.0)).Size() < 0.02);
	BS_FALSE("horloge folle", BSNetEvents::Valid(Told(-5.0)));
	BS_FALSE("champs manquants", BSNetEvents::Valid(FBSNetEvent(EBSNetEvent::Match).Text(TEXT("mue")).Text(FString())));
	BS_PASS;
}

BS_TEST(FBSNetBossNextTest, "BestSlayer.Net.BossNextTrip")
{
	for (int32 Bits = 0; Bits < 4; ++Bits)
	{
		FBSNetStatus S;
		S.bFinalBoss = (Bits & 1) != 0;
		S.bBossNext = (Bits & 2) != 0;
		FBSNetEvent E(EBSNetEvent::Status);
		E.Int(9);
		for (const int32 V : S.Values()) { E.Int(V); }
		E.Text(S.Special);
		FBSNetStatus Out;
		BS_TRUE("lu", FBSNetStatus::FromEvent(E, Out));
		BS_TRUE("sans horloge ni convoi", Out.WaveLeft == -1 && Out.Escort == -1 && !Out.bEscorted);
		BS_TRUE("chacun son bit", Out.bFinalBoss == S.bFinalBoss && Out.bBossNext == S.bBossNext);
	}
	BS_PASS;
}

BS_TEST(FBSNetDelayTest, "BestSlayer.Net.DelayFollowsRate")
{
	using namespace BSNetGuestViewImpl;
	FEyes Eyes;
	FBSNetReplica Guest(BSNetTestKit::Config(), Eyes, false);
	TArray<int32> Slots;
	Slots.Add(1);
	Guest.SetHeroes(Slots, -1);
	BS_NEAR("départ : 100 ms", Guest.DelayTicks(), 6.0, 1.e-6);
	double Last = Guest.DelayTicks();
	double Jump = 0.0;
	int32 Stalls = 0;
	const auto Play = [&](int64 From, int64 To, int64 Every, int64 Lost)
	{
		for (int64 Tick = From; Tick <= To; ++Tick)
		{
			const int64 Now = 1000 + FMath::RoundToInt(static_cast<float>(Tick - 100) * 1000.f / 60.f);
			if (Tick % Every == 0 && (Lost == 0 || (Tick / Every) % Lost != 0)) { Guest.OnSnapshot(Walk(Tick), Now); }
			Guest.Advance(1.f / 60.f, Now);
			Jump = FMath::Max(Jump, FMath::Abs(Guest.DelayTicks() - Last));
			Last = Guest.DelayTicks();
		}
	};
	Play(100, 400, 3, 0);
	BS_NEAR("20 par seconde : 100 ms", Guest.DelayTicks(), 6.0, 1.e-6);
	Stalls = Guest.Counters.StallTicks;
	Play(401, 1000, 4, 0);
	BS_NEAR("15 par seconde : 133 ms", Guest.DelayTicks(), 8.0, 1.e-6);
	Play(1001, 1400, 4, 5);
	BS_NEAR("une perte n'allonge pas le délai", Guest.DelayTicks(), 8.0, 1.e-6);
	BS_EQ("une perte sur cinq ne fige personne", Guest.Counters.StallTicks - Stalls, 0);
	Play(1401, 2000, 3, 0);
	BS_NEAR("retour à 100 ms", Guest.DelayTicks(), 6.0, 1.e-6);
	BS_TRUE("jamais d'à-coup", Jump <= 0.11);
	BS_PASS;
}

BS_TEST(FBSNetLateDodgeTest, "BestSlayer.Net.LateDodge")
{
	const FBSNetConfig& C = BSNetTestKit::Config();
	// À 150 ms de ping : il voit l'impact 75 + 100 ms après l'hôte, dashe late_dodge_ms avant, et son dash arrive 75 ms + le tampon après
	const double Arrives = 75.0 + 100.0 - static_cast<double>(C.LateDodgeMs) + 75.0 + static_cast<double>(C.BufferTarget) * FBSNetClock::TickMs;
	const int32 Wait = BSNetFairPlay::HoldTicks(150.0, C.SnapshotHz, C);
	BS_TRUE("réglages lus", C.LateDodgeMs > 0.f && C.ReturnShelterEveryS > 0.f);
	BS_TRUE("envois ralentis : il voit plus tard, le coup attend plus", BSNetFairPlay::HoldTicks(60.0, C.SnapshotHzFallback, C) > BSNetFairPlay::HoldTicks(60.0, C.SnapshotHz, C));
	BS_TRUE("le coup attend le dash", static_cast<double>(Wait) * FBSNetClock::TickMs >= Arrives - 0.1);
	TBSNetHeldHits<int32> Held;
	Held.Hold(34, Wait);
	int32 Dodged = 0;
	int32 Taken = 0;
	for (int32 Tick = 1; Tick <= 30; ++Tick)
	{
		const bool bDash = static_cast<double>(Tick) * FBSNetClock::TickMs >= Arrives;
		for (const int32 Hit : Held.Step(bDash)) { (bDash ? Dodged : Taken) += Hit; }
	}
	BS_TRUE("esquivé", Dodged == 34 && Taken == 0);

	// Sans esquive, le coup tombe une fois, à la fin de l'attente
	Held.Hold(34, Wait);
	int32 FellAt = 0;
	for (int32 Tick = 1; Tick <= 30; ++Tick)
	{
		for (const int32 Hit : Held.Step(false)) { Taken += Hit; FellAt = Tick; }
	}
	BS_TRUE("pris une fois", Taken == 34 && FellAt == Wait && Held.Num() == 0);

	// Il se débranche pendant l'attente : le coup reste porté
	Held.Hold(34, Wait);
	BS_TRUE("couper n'efface rien", Held.TakeAll().Num() == 1 && Held.Num() == 0);

	BS_EQ("plafond", BSNetFairPlay::HoldTicks(5000.0, C.SnapshotHz, C), FMath::CeilToInt(static_cast<float>(C.RewindMaxMs) / 1000.f * 60.f));
	BS_TRUE("réseau local : pas plus que le retard d'affichage", static_cast<double>(BSNetFairPlay::HoldTicks(2.0, C.SnapshotHz, C)) * FBSNetClock::TickMs <= static_cast<double>(C.InterpDelayMs));
	BS_TRUE("un coup d'ennemi attend", BSNetFairPlay::MayHold(FString(TEXT("pilon")), false, false));
	BS_FALSE("brûlure continue", BSNetFairPlay::MayHold(FString(TEXT("furnace")), true, false));
	BS_FALSE("harpon", BSNetFairPlay::MayHold(FString(TEXT("hook")), false, false));
	BS_FALSE("duel", BSNetFairPlay::MayHold(FString(TEXT("combo")), false, true));
	BS_PASS;
}

BS_TEST(FBSNetShelterTest, "BestSlayer.Net.OneShelterPerReturn")
{
	const double Every = BSNetTestKit::Config().ReturnShelterEveryS;
	FBSNetShelterRule Rule;
	int32 Shelters = 0;
	for (const double Cut : { 100.0, 104.0, 110.0 }) { Shelters += Rule.Grant(Cut, Every) ? 1 : 0; }
	BS_EQ("trois coupures en dix secondes : un abri", Shelters, 1);
	BS_FALSE("un refus ne repousse pas l'échéance, mais elle court", Rule.Grant(100.0 + Every - 0.1, Every));
	BS_TRUE("une période après le premier", Rule.Grant(100.0 + Every + 0.1, Every));
	FBSNetShelterRule Early;
	BS_TRUE("dès le début de la partie", Early.Grant(0.0, Every));
	BS_PASS;
}

namespace BSNetGuestViewImpl
{
	/** Héros d'un invité chez l'hôte : vrai corps, vraie règle de pardon, comme FBSNetHostWorld (HoldHit, LandHeldHits, SetAbsent). */
	struct FFarHero
	{
		FBSHeroBody Body;
		TBSNetForgiveness<FBSHeroIncomingHit> Grace;
		double FeetZ = 0.0;
		int32 Tick = 0;
		int32 Hurts = 0;
		int32 Wait = 0;

		explicit FFarHero(double RttMs)
		{
			const FBSNetConfig& C = BSNetTestKit::Config();
			FBSHeroBodyConfig Kit;
			Kit.MaxHealth = 1000.f;
			Body.Configure(Kit);
			Wait = RttMs > 0.0 ? BSNetFairPlay::HoldTicks(RttMs, C.SnapshotHz, C) : 0;
		}
		double NowS() const { return static_cast<double>(Tick) / 60.0; }
		FBSNetHeroNow Now() const
		{
			FBSHeroDuelState State;
			Body.DescribeDuel(State);
			FBSNetHeroNow N;
			N.bEvading = State.bDodging;
			N.FeetZ = FeetZ;
			return N;
		}
		void Receive(const FBSHeroIncomingHit& Hit)
		{
			// Comme le héros du jeu : le coup repasse par la retenue, même quand il en sort
			if (Grace.Take(Hit, Now(), 0.0, 0.0, Wait, NowS())) { return; }
			const float Before = Body.GetHealth();
			Body.ReceiveHit(Hit, FBSHeroHitContext());
			Hurts += Body.GetHealth() < Before ? 1 : 0;
		}
		void Wave(const FBSHeroIncomingHit& Hit) { if (!Grace.Take(Hit, Now(), 0.0, 60.0, Wait, NowS())) { Receive(Hit); } }
		/** Coup d'une zone fixe : bInZone dit, à chaque instant, si l'hôte le voit encore dedans. */
		void Blast(const FBSHeroIncomingHit& Hit) { if (!Grace.Take(Hit, Now(), 0.0, 0.0, Wait, NowS(), [this]() { return bInZone; })) { Receive(Hit); } }
		bool bInZone = true;
		void Land(bool bAll) { Grace.Step(Now(), bAll, [this](const FBSHeroIncomingHit& Hit) { Receive(Hit); }); }
		void Run(int32 Ticks)
		{
			for (int32 I = 0; I < Ticks; ++I, ++Tick)
			{
				bool bZ = false;
				Body.BeginTick(FVector(0.0, 0.0, 0.0), true, bZ);
				if (Body.IsDashing()) { Body.TickDash(false); }
				Land(false);
			}
		}
	};

	inline FBSHeroIncomingHit Punch()
	{
		FBSHeroIncomingHit Blow;
		Blow.Damage = 20.f;
		Blow.From = FVector(-1.0, 0.0, 0.0);
		return Blow;
	}
}

BS_TEST(FBSNetHeldBlowsTest, "BestSlayer.Net.HeldBlowsStayFair")
{
	using namespace BSNetGuestViewImpl;
	// Deux coups espacés de 40 ticks blessent deux fois, à 0 comme à 150 ms : le ping n'allonge pas la protection d'après-coup
	for (const double Rtt : { 0.0, 150.0 })
	{
		FFarHero H(Rtt);
		H.Receive(Punch());
		BS_EQ("retenu si le joueur est loin", H.Hurts, Rtt > 0.0 ? 0 : 1);
		H.Run(40);
		BS_EQ("premier coup porté", H.Hurts, 1);
		H.Receive(Punch());
		H.Run(40);
		BS_EQ("second coup porté", H.Hurts, 2);
	}

	// Le dash arrive pendant l'attente : esquivé, et le coup ne revient pas
	FFarHero Dasher(150.0);
	Dasher.Receive(Punch());
	Dasher.Run(Dasher.Wait - 3);
	BS_TRUE("le dash part", Dasher.Body.TryDash(FVector(1.0, 0.0, 0.0), true));
	Dasher.Run(60);
	BS_EQ("esquive tardive comptée", Dasher.Hurts, 0);

	// L'onde sautée à temps passe dessous ; restée au sol, elle blesse
	FFarHero Jumper(150.0);
	Jumper.Wave(Punch());
	Jumper.Run(3);
	Jumper.FeetZ = 70.0;
	Jumper.Run(3);
	Jumper.FeetZ = 0.0;
	Jumper.Run(60);
	BS_EQ("onde sautée", Jumper.Hurts, 0);
	Jumper.Wave(Punch());
	Jumper.Run(60);
	BS_EQ("onde reçue au sol", Jumper.Hurts, 1);
	BS_TRUE("ondes, scies, chaîne", BSNetFairPlay::CanJumpOver(FString(TEXT("shockwave"))) && BSNetFairPlay::CanJumpOver(FString(TEXT("saw")))
		&& BSNetFairPlay::CanJumpOver(FString(TEXT("chain"))) && !BSNetFairPlay::CanJumpOver(FString(TEXT("pilon"))));

	// Se couper n'efface pas un coup déjà porté
	FFarHero Quitter(150.0);
	Quitter.Receive(Punch());
	Quitter.Land(true);
	BS_EQ("coupure : porté quand même", Quitter.Hurts, 1);
	BS_PASS;
}

BS_TEST(FBSNetZoneExitTest, "BestSlayer.Net.LeavingABlastInTimeCostsNothing")
{
	using namespace BSNetGuestViewImpl;
	const FBSNetConfig& C = BSNetTestKit::Config();
	for (const double Rtt : { 80.0, 150.0 })
	{
		const double LagMs = static_cast<double>(BSNetFairPlay::LagSeconds(Rtt, C.SnapshotHz, C)) * 1000.0;
		// BeforeMs : avant l'explosion telle qu'il la voit, il sort ; l'hôte l'apprend un trajet et un tampon plus tard
		const auto Hurts = [Rtt, LagMs](double BeforeMs)
		{
			FFarHero H(Rtt);
			H.Blast(Punch());
			const int32 Known = FMath::CeilToInt(static_cast<float>((LagMs - BeforeMs) / FBSNetClock::TickMs));
			H.Run(Known - 1); // sa trame du tick Known est jouée avant les coups retenus (SubmitInput)
			H.bInZone = false;
			H.Run(60);
			return H.Hurts;
		};
		BS_EQ("sorti 80 ms avant l'explosion vue", Hurts(80.0), 0);
		BS_EQ("sorti 60 ms avant l'explosion vue", Hurts(60.0), 0);
		BS_EQ("sorti après l'explosion vue", Hurts(-30.0), 1);
		FFarHero Stays(Rtt);
		Stays.Blast(Punch());
		Stays.Run(60);
		BS_EQ("resté dedans : blessé une fois", Stays.Hurts, 1);
		FFarHero Quits(Rtt);
		Quits.Blast(Punch());
		Quits.bInZone = false;
		Quits.Land(true);
		BS_EQ("se débrancher n'est pas sortir", Quits.Hurts, 1);
	}
	BS_TRUE("rayon : l'allumage couvre la plus longue attente", FBSNetFixedZone::LightingS * 1000.f >= FMath::Max(C.GuardHoldMaxMs, static_cast<float>(C.RewindMaxMs)));
	// Sans retard, rien n'attend : la règle du solo
	FFarHero Near(0.0);
	Near.Blast(Punch());
	BS_EQ("joué tout de suite", Near.Hurts, 1);
	BS_PASS;
}

BS_TEST(FBSNetReturnTest, "BestSlayer.Net.ReturnFromCutIsSheltered")
{
	using namespace BSNetGuestViewImpl;
	FBSFlatJson Waves;
	BS_TRUE("arena_waves.json", BSNetTestKit::LoadJson(TEXT("arena_waves.json"), Waves));
	const float ForS = Waves.NumberOr(TEXT("respawn_invulnerability"), 0.f);
	const double Every = BSNetTestKit::Config().ReturnShelterEveryS;
	const auto Back = [ForS, Every](FFarHero& H)
	{
		if (!H.Grace.Return(H.NowS(), Every, ForS)) { return false; }
		H.Body.GrantIframes(BSNetFairPlay::ShelterTicks(ForS));
		return true;
	};
	FFarHero H(150.0);
	BS_TRUE("premier retour : abri", Back(H));
	H.Run(60);
	H.Receive(Punch());
	// Juste avant la fin : jugé contre l'abri, pas retenu jusqu'après
	H.Run(BSNetFairPlay::ShelterTicks(ForS) - 60 - 2);
	H.Receive(Punch());
	H.Run(40);
	BS_EQ("rien pendant l'abri", H.Hurts, 0);
	BS_FALSE("second retour trop tôt", Back(H));
	H.Receive(Punch());
	H.Run(40);
	BS_EQ("3 s après, il se blesse", H.Hurts, 1);
	BS_PASS;
}

BS_TEST(FBSNetPlatesTest, "BestSlayer.Net.AllyNamesNeverOverlap")
{
	const auto Box = [](float X, float Y) { FBSNetPlateBox B; B.X = X; B.Y = Y; B.W = 100.f; B.H = 30.f; return B; };
	TArray<FBSNetPlateBox> Three = { Box(500.f, 400.f), Box(520.f, 405.f), Box(540.f, 395.f) };
	BSNetPlates::Stack(Three, 14.f);
	for (int32 A = 0; A < 3; ++A)
	{
		for (int32 B = A + 1; B < 3; ++B)
		{
			BS_TRUE("trois noms serrés, aucun ne se touche", FMath::Abs((Three[A].Y - Three[A].Lift) - (Three[B].Y - Three[B].Lift)) >= 29.99f);
		}
	}
	BS_NEAR("le plus bas ne bouge pas", Three[1].Lift, 0.0, 1.e-3);

	TArray<FBSNetPlateBox> Far = { Box(500.f, 400.f), Box(700.f, 400.f) };
	BSNetPlates::Stack(Far, 14.f);
	BS_TRUE("éloignés : chacun chez soi", Far[0].Lift == 0.f && Far[1].Lift == 0.f);

	// Même hauteur à un pixel près, tour à tour : le nom monté le reste
	TArray<FBSNetPlateBox> Pair = { Box(500.f, 400.f), Box(510.f, 401.f) };
	for (int32 Frame = 0; Frame < 20; ++Frame)
	{
		Pair[0].Y = Frame % 2 == 0 ? 400.f : 402.f;
		BSNetPlates::Stack(Pair, 14.f);
		BS_TRUE("pas d'échange", Pair[0].Lift > 0.f && Pair[1].Lift == 0.f);
	}
	BS_PASS;
}

BS_TEST(FBSNetEdgeMarksTest, "BestSlayer.Net.FallenAlliesKeepTheirOwnArrow")
{
	const auto At = [](double Deg) { return FVector2D(FMath::Cos(FMath::DegreesToRadians(Deg)), FMath::Sin(FMath::DegreesToRadians(Deg))); };
	const auto Apart = [](const FVector2D& A, const FVector2D& B) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.X * B.X + A.Y * B.Y, -1.0, 1.0))); };
	for (const double Second : { 0.0, 3.0, -5.0, 14.0 })
	{
		TArray<FVector2D> Ways = { At(0.0), At(Second), At(4.0) };
		BSNetPlates::Fan(Ways, 9.f);
		BS_NEAR("le premier ne bouge pas", Ways[0].X, 1.0, 1.e-9);
		for (int32 A = 0; A < 3; ++A)
		{
			BS_NEAR("reste une direction", Ways[A].X * Ways[A].X + Ways[A].Y * Ways[A].Y, 1.0, 1.e-6);
			for (int32 B = A + 1; B < 3; ++B) { BS_TRUE("trois flèches distinctes", Apart(Ways[A], Ways[B]) >= 8.9); }
		}
	}
	// Un lieu fléché au même endroit garde sa place, et sa distance reste lisible
	TArray<FVector2D> Busy = { At(90.0), At(92.0), At(90.0) };
	BSNetPlates::Fan(Busy, 11.f, 2);
	BS_TRUE("les lieux ne bougent pas", Apart(Busy[1], At(92.0)) < 1.e-3 && Apart(Busy[2], Busy[0]) >= 10.9 && Apart(Busy[2], Busy[1]) >= 10.9);

	// Trois alliés à terre derrière le joueur, ou en haut de l'image : trois noms lisibles
	BSNetPlates::FEdgeFrame Frame;
	Frame.Wide = 0.37;
	Frame.High = 0.26;
	Frame.Inset = 26.0;
	for (const double Side : { 90.0, -90.0, 0.0, 180.0, 40.0 })
	{
		TArray<FVector2D> Ways = { At(Side), At(Side + 1.0), At(Side - 2.0) };
		BSNetPlates::Fan(Ways, 11.f);
		TArray<FBSNetPlateBox> Labels;
		for (int32 I = 0; I < 3; ++I)
		{
			FBSNetPlateBox Box;
			Box.W = 240.f;
			Box.H = 24.f;
			Labels.Add(Box);
		}
		// La mêlée est autour des tombés : une pointe de danger sur chaque nom
		BSNetPlates::FEdgeFrame Near = Frame;
		Near.Wide = 0.32;
		Near.High = 0.22;
		const TArray<FVector2D> Dangers = { BSNetPlates::EdgeSpot(Ways[0], Near), BSNetPlates::EdgeSpot(Ways[2], Near) };
		BSNetPlates::EdgeLabels(Labels, Ways, Frame, 14.f, Dangers, 28.f);
		for (int32 A = 0; A < 3; ++A)
		{
			const double Top = BSNetPlates::LabelTop(Labels[A], Ways[A]);
			for (const FVector2D& D : Dangers)
			{
				BS_TRUE("aucun danger couvert", FMath::Abs(static_cast<double>(Labels[A].X) - D.X) >= 147.9 || Top >= D.Y + 27.9 || Top + 24.0 <= D.Y - 27.9);
			}
			BS_TRUE("dans l'image", Top > 0.0 && Top + 24.0 < 1080.0 && Labels[A].X > 120.f && Labels[A].X < 1800.f);
			for (int32 B = A + 1; B < 3; ++B)
			{
				BS_TRUE("aucun nom sur un autre", FMath::Abs(Labels[A].X - Labels[B].X) >= 239.9f || FMath::Abs(Top - BSNetPlates::LabelTop(Labels[B], Ways[B])) >= 23.9);
			}
		}
	}
	TArray<FVector2D> Far = { At(0.0), At(90.0) };
	BSNetPlates::Fan(Far, 9.f);
	BS_NEAR("éloignées : inchangées", Far[1].Y, 1.0, 1.e-9);
	BS_PASS;
}

BS_TEST(FBSNetMarkLightTest, "BestSlayer.Net.GateLightTrip")
{
	for (int32 Bits = 0; Bits < 4; ++Bits)
	{
		const bool bOpen = (Bits & 1) != 0;
		const bool bRift = (Bits & 2) != 0;
		bool bReadOpen = !bOpen;
		bool bReadRift = !bRift;
		// L'opacité voyage sur un octet
		const float Sent = FMath::RoundToInt(BSNetProps::MarkAlpha(bOpen, bRift) * 255.f) / 255.f;
		BS_TRUE("état connu", BSNetProps::ReadMark(Sent, bReadOpen, bReadRift));
		BS_TRUE("porte et lumière", bReadOpen == bOpen && bReadRift == bRift);
	}
	bool bAny = false;
	BS_FALSE("sans état", BSNetProps::ReadMark(-1.f, bAny, bAny));
	BS_PASS;
}

BS_TEST(FBSNetOfferOrderTest, "BestSlayer.Net.BossOfferFirst")
{
	const auto Put = [](TArray<FBSNetOffer>& To, int32 Id, bool bBoss, int32 Asked, int32 Pinned)
	{
		FBSNetOffer O;
		O.Id = Id;
		O.bBoss = bBoss;
		BSNetGuestScreens::PutOffer(To, O, Asked, Pinned);
	};
	const auto Is = [](const TArray<FBSNetOffer>& Got, const TArray<int32>& Want)
	{
		bool bSame = Got.Num() == Want.Num();
		for (int32 I = 0; bSame && I < Got.Num(); ++I) { bSame = Got[I].Id == Want[I]; }
		return bSame;
	};
	TArray<FBSNetOffer> Free;
	Put(Free, 1, false, 0, 0);
	Put(Free, 2, false, 0, 0);
	Put(Free, 3, true, 0, 0);
	Put(Free, 4, true, 0, 0);
	Put(Free, 5, false, 0, 0);
	BS_TRUE("les boss d'abord, chacun dans son ordre", Is(Free, { 3, 4, 1, 2, 5 }));
	BS_EQ("la suivante, une fois la première choisie", BSNetGuestScreens::NextOffer(Free, 3), 4);
	TArray<FBSNetOffer> Seen;
	Put(Seen, 1, false, 0, 0);
	Put(Seen, 2, false, 0, 0);
	Put(Seen, 3, false, 0, 0);
	Put(Seen, 4, true, 0, 1);
	BS_TRUE("celle à l'écran ne bouge pas", Is(Seen, { 1, 4, 2, 3 }));
	TArray<FBSNetOffer> Asked;
	Put(Asked, 1, false, 0, 0);
	Put(Asked, 2, false, 0, 0);
	Put(Asked, 3, false, 0, 0);
	Put(Asked, 4, true, 1, 2);
	BS_TRUE("ni la choisie, ni celle qui va la suivre", Is(Asked, { 1, 2, 4, 3 }));
	TArray<FBSNetOffer> Back;
	Put(Back, 4, true, 0, 1);
	Put(Back, 1, false, 0, 1);
	Put(Back, 2, false, 0, 1);
	BS_TRUE("au retour d'une coupure, celle qu'on lisait reste devant le boss", Is(Back, { 1, 4, 2 }));
	BS_PASS;
}

BS_TEST(FBSNetHeavyHitTest, "BestSlayer.Net.HeavyHitTrip")
{
	const FVector Lo(-50.0, -5.0, -50.0);
	const FVector Hi(50.0, 20.0, 50.0);
	const int32 Types = BSNetEvents::DamageTypes().Num();
	BS_TRUE("les types laissent un bit libre", Types <= 8);
	for (int32 Type = 0; Type < Types; ++Type)
	{
		for (const int32 Flags : { 0, static_cast<int32>(FBSNetHit::Heavy), FBSNetHit::Heavy | FBSNetHit::Empowered | FBSNetHit::HeroTeam })
		{
			FBSNetHit Hit;
			Hit.Target = 12;
			Hit.Amount = 34;
			Hit.DamageType = Type;
			Hit.Tag = BSNetEvents::HitTags().Num() - 1;
			Hit.Attacker = 2;
			Hit.Flags = Flags;
			FBSNetWriter W;
			BSNetEvents::WriteHit(W, Hit, Lo, Hi);
			FBSNetReader R(W.Bytes);
			const FBSNetHit Got = BSNetEvents::ReadHit(R, Lo, Hi);
			BS_TRUE("coup lourd, renforcé, type et geste", Got.Flags == Flags && Got.DamageType == Type && Got.Tag == Hit.Tag && Got.Attacker == 2);
		}
	}
	BS_PASS;
}

#endif
