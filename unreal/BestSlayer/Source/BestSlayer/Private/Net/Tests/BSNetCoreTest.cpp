// Codecs et règles comparés aux scripts Godot (BSNetGodotGolden.h), puis cas limites de chaque brique.

#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
// Table générée très longue : MSVC renonce à l'optimiser et le signale (C4883), sans effet sur les valeurs
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4883)
#endif
#include "BSNetGodotGolden.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#include "Hero/Common/BSHeroReflex.h"
#include "Net/BSNetHeroPredictor.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetWire.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetCoreTestTools
{
	struct FCursor
	{
		const TArray<double>& In;
		int32 At = 0;
		explicit FCursor(const TArray<double>& InList) : In(InList) {}
		double N() { return In[At++]; }
		int32 I() { return static_cast<int32>(N()); }
		uint32 U() { return static_cast<uint32>(N()); }
		FVector V()
		{
			const double X = N();
			const double Y = N();
			const double Z = N();
			return FVector(X, Y, Z);
		}
	};

	/** Nombre d'octets différents (−1 : tailles différentes). */
	int32 Diff(const TArray<uint8>& Mine, const TArray<double>& Theirs)
	{
		if (Mine.Num() != Theirs.Num())
		{
			return -1;
		}
		int32 Bad = 0;
		for (int32 I = 0; I < Mine.Num(); ++I)
		{
			Bad += static_cast<int32>(Mine[I]) != static_cast<int32>(Theirs[I]) ? 1 : 0;
		}
		return Bad;
	}

	int32 Snapshot(const BSNetGodotGolden::FCase& C)
	{
		FCursor R(C.In);
		const FBSNetConfig& Cfg = BSNetTestKit::Config();
		FBSNetSnapshot S;
		S.Tick = R.U();
		const int32 Heroes = R.I();
		const int32 Entities = R.I();
		for (int32 I = 0; I < Heroes; ++I)
		{
			FBSNetHeroState H;
			H.Slot = R.I();
			H.Pos = R.V();
			H.Yaw = R.N();
			H.Hp = static_cast<float>(R.N());
			H.HpMax = static_cast<float>(R.N());
			H.Flags = R.I();
			H.Ult = static_cast<float>(R.N());
			H.DashCd = static_cast<float>(R.N());
			H.SkillCd = static_cast<float>(R.N());
			S.Heroes.Add(H);
		}
		for (int32 I = 0; I < Entities; ++I)
		{
			FBSNetEntityState E;
			E.Id = R.I();
			E.Pos = R.V();
			E.Yaw = R.N();
			const double Ratio = R.N();
			E.HpRatio = static_cast<float>(Ratio);
			E.HpQ = BSNetSnapshotCodec::HpQ(Ratio);
			E.State = R.I();
			S.Entities.Add(E);
		}
		S.bHasHash = true;
		S.Hash = BSNetSnapshotCodec::HashOf(S.Entities);
		return Diff(BSNetSnapshotCodec::Encode(S, Cfg.BoundsMin, Cfg.BoundsMax), C.Out);
	}

	int32 Input(const BSNetGodotGolden::FCase& C)
	{
		FCursor R(C.In);
		TArray<FBSNetInputFrame> Frames;
		for (int32 Left = R.I(); Left > 0; --Left)
		{
			FBSNetInputFrame F;
			F.Tick = R.U();
			F.Move.X = R.N();
			F.Move.Y = R.N();
			F.Yaw = R.N();
			F.Buttons = R.I();
			F.Held = R.I();
			F.AimYaw = R.N();
			F.AimPitch = R.N();
			F.bHasAim = true;
			Frames.Add(F);
		}
		return Diff(BSNetInputCodec::Encode(Frames), C.Out);
	}

	int32 Ack(const BSNetGodotGolden::FCase& C)
	{
		FCursor R(C.In);
		FBSNetAck A;
		A.Tick = R.U();
		A.Pos = R.V();
		A.Vel = R.V();
		A.Stagger = R.I();
		A.Flags = R.I();
		A.Depth = R.N();
		A.Starved = R.I();
		A.Combo = R.I();
		A.DashCd = R.I();
		A.SkillCd = R.I();
		A.Lock = R.I();
		A.UltWindup = R.I();
		return Diff(A.Encode(), C.Out);
	}

	/** Valeurs hors tolérance (Godot calcule les vecteurs en 32 bits, ici en 64). */
	int32 Reconcile(const BSNetGodotGolden::FCase& C)
	{
		const FBSNetConfig& Cfg = BSNetTestKit::Config();
		FCursor R(C.In);
		FCursor Want(C.Out);
		FBSNetPrediction P;
		P.DeadzoneM = Cfg.DeadzoneM;
		P.SmoothMaxM = Cfg.SmoothMaxM;
		P.KnockbackSmoothMaxM = Cfg.KnockbackSmoothMaxM;
		P.Gravity = 24.0;
		P.LockDecelFloor = 60.0;
		P.LockDecelAir = 18.0;
		FVector Pos = FVector::ZeroVector;
		for (int32 T = 1; T <= 40; ++T)
		{
			FBSNetPredictedStep S;
			S.Tick = static_cast<uint32>(T);
			S.VelIn = R.V();
			S.VelOut = S.VelIn;
			S.Pre = R.V();
			S.Pos = R.V();
			S.Lock = R.I();
			Pos = S.Pos;
			P.Record(S);
		}
		int32 Bad = 0;
		for (int32 K = 0; K < 12; ++K)
		{
			FBSNetAck A;
			A.Tick = R.U();
			A.Pos = R.V();
			A.Vel = R.V();
			A.Stagger = R.I();
			A.Flags = R.I();
			A.Lock = R.I();
			const FBSNetCorrection Got = P.Reconcile(A, Pos);
			const bool bApply = Want.I() != 0;
			const FVector WantPos = Want.V();
			const FVector WantVel = Want.V();
			const int32 Stagger = Want.I();
			const bool bSnap = Want.I() != 0;
			const bool bCarried = Want.I() != 0;
			if (Got.bApply)
			{
				Pos = Got.Pos;
			}
			Bad += Got.bApply != bApply || (Pos - WantPos).Size() > 0.002 ? 1 : 0;
			Bad += bApply && ((Got.Vel - WantVel).Size() > 0.002 || Got.Stagger != Stagger || Got.bSnap != bSnap || Got.bCarried != bCarried) ? 1 : 0;
		}
		return Bad;
	}

	int32 Numbers(const BSNetGodotGolden::FCase& C, const TArray<double>& Mine)
	{
		int32 Bad = Mine.Num() == C.Out.Num() ? 0 : -1;
		for (int32 I = 0; Bad >= 0 && I < Mine.Num(); ++I)
		{
			Bad += FMath::Abs(Mine[I] - C.Out[I]) > 0.0001 ? 1 : 0;
		}
		return Bad;
	}

	int32 Interp(const BSNetGodotGolden::FCase& C)
	{
		FCursor R(C.In);
		FBSNetInterpolation B;
		for (int32 I = 0; I < 5; ++I)
		{
			const int64 Tick = static_cast<int64>(R.N());
			const FVector P = R.V();
			B.Push(Tick, P, R.N());
		}
		TArray<double> Mine;
		while (R.At < C.In.Num())
		{
			FVector P = FVector::ZeroVector;
			double Yaw = 0.0;
			B.Sample(R.N(), P, Yaw);
			for (const double V : { static_cast<double>(P.X), static_cast<double>(P.Y), static_cast<double>(P.Z),
				static_cast<double>(FMath::Cos(static_cast<float>(Yaw))), static_cast<double>(FMath::Sin(static_cast<float>(Yaw))) })
			{
				Mine.Add(V);
			}
		}
		return Numbers(C, Mine);
	}

	int32 Rate(const BSNetGodotGolden::FCase& C)
	{
		FCursor R(C.In);
		FBSNetSendRate S;
		S.Hz = BSNetTestKit::Config().SnapshotHz;
		TArray<double> Mine;
		while (R.At < C.In.Num())
		{
			const double Loss = R.N();
			S.OnSecond(Loss, R.I(), BSNetTestKit::Config());
			Mine.Add(S.Hz);
		}
		return Numbers(C, Mine);
	}

	int32 Compare(const BSNetGodotGolden::FCase& C)
	{
		const FBSNetConfig& Cfg = BSNetTestKit::Config();
		const FString Kind(C.Kind);
		if (Kind == FString(TEXT("Snapshot"))) { return Snapshot(C); }
		if (Kind == FString(TEXT("Input"))) { return Input(C); }
		if (Kind == FString(TEXT("Ack"))) { return Ack(C); }
		if (Kind == FString(TEXT("Reconcile"))) { return Reconcile(C); }
		if (Kind == FString(TEXT("Interp"))) { return Interp(C); }
		if (Kind == FString(TEXT("Rate"))) { return Rate(C); }
		TArray<double> Mine;
		if (Kind == FString(TEXT("Rewind")))
		{
			const int32 Hz = static_cast<int32>(C.In[1]);
			Mine.Add(FBSNetPvpRewind::InterpMs(Cfg, Hz));
			Mine.Add(FBSNetPvpRewind::RewindMs(C.In[0], Cfg, Hz));
			Mine.Add(FBSNetPvpRewind::TicksFor(C.In[0], Cfg, Hz));
		}
		else if (Kind == FString(TEXT("Lead")))
		{
			Mine.Add(FBSNetClock::LeadTicks(C.In[0], C.In[1]));
		}
		else if (Kind == FString(TEXT("Dilation")))
		{
			Mine.Add(FBSNetClock::DilationFor(C.In[0], C.In[1]));
		}
		return Numbers(C, Mine);
	}

	/** Héros sur un sol plat : 6 m/s, dash de 8 ticks avec recharge, combo de trois coups de 12 ticks, étourdissement. */
	struct FHero : IBSNetPredictedHero
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		int32 DashCd = 0;
		int32 DashLeft = 0;
		int32 Swing = 0;
		int32 Step = -1;
		int32 Stagger = 0;
		int32 Begun = 0;
		FBSNetInputFrame Hands;

		void Play(const FBSNetInputFrame& F)
		{
			DashCd = FMath::Max(DashCd - 1, 0);
			DashLeft = FMath::Max(DashLeft - 1, 0);
			Swing = FMath::Max(Swing - 1, 0);
			if (Stagger > 0)
			{
				--Stagger;
				const double Speed = Vel.Size();
				Vel = Speed > 0.5 ? Vel * ((Speed - 0.5) / Speed) : FVector::ZeroVector;
			}
			else
			{
				if ((F.Buttons & FBSNetInputFrame::Dash) != 0 && DashCd == 0)
				{
					DashCd = 45;
					DashLeft = 8;
				}
				if ((F.Buttons & FBSNetInputFrame::Attack) != 0 && Swing == 0)
				{
					Swing = 12;
					Step = (Step + 1) % 3;
				}
				const double Speed = DashLeft > 0 ? 18.0 : 6.0;
				Vel = FVector(F.Move.X * Speed, 0.0, F.Move.Y * Speed);
			}
			Pos += Vel * (1.0 / 60.0);
		}
		virtual FBSNetInputFrame ReadInput(uint32 Tick) override
		{
			const FBSNetInputFrame Out = Hands;
			Hands.Buttons = 0;
			return Out;
		}
		virtual void StepOnce(const FBSNetInputFrame& Frame, FBSNetPredictedStep& Out) override
		{
			Play(Frame);
			Out.Pos = Pos;
			Out.VelIn = Vel;
			Out.VelOut = Vel;
			Out.DashCd = DashCd;
		}
		virtual FVector Position() const override { return Pos; }
		virtual void SetPosition(const FVector& P) override { Pos = P; }
		virtual void SetVelocity(const FVector& V) override { Vel = V; }
		virtual void ReadMotion(double& Gravity, double& DecelFloor, double& DecelAir) const override
		{
			Gravity = 0.0;
			DecelFloor = 60.0;
			DecelAir = 20.0;
		}
		virtual bool IsDead() const override { return false; }
		virtual void SetStagger(int32 Ticks) override { Stagger = Ticks; Swing = 0; }
		virtual void StopDive() override {}
		virtual int32 ComboCount() const override { return 3; }
		virtual int32 Combo() const override { return Step; }
		virtual void SetCombo(int32 InStep) override { Step = InStep; }
		virtual bool IsAttacking() const override { return Swing > 0; }
		virtual void ShiftDash(int32 Ticks) override { DashCd = FMath::Max(DashCd + Ticks, 0); }
		virtual void ShiftSkill(int32 Ticks) override {}
		virtual void ShiftLock(int32 Ticks) override {}
		virtual void SetStrikeConnected(bool bConnected) override {}
		virtual int32 UltWindup() const override { return -1; }
		virtual void BeginUlt(int32 TicksLeft) override { ++Begun; }
		virtual void CancelUlt() override {}
	};

	FBSNetAck AckOf(const FHero& H, uint32 Tick, int32 Depth)
	{
		FBSNetAck A;
		A.Tick = Tick;
		A.Pos = H.Pos;
		A.Vel = H.Vel;
		A.Stagger = H.Stagger;
		A.Flags = FBSNetAck::Floor;
		A.Combo = H.Step;
		A.DashCd = H.DashCd;
		A.Depth = Depth;
		return A;
	}

	/** Le même héros, avec la vraie chaleur de la Frappe au rebond. */
	struct FWarmHero : FHero
	{
		FBSHeroReflex Reflex;
		FWarmHero()
		{
			Reflex.Config.ReboundTo = 9;
			Reflex.Config.HeatMax = 3;
			Reflex.Config.HeatTicks = 90;
			Reflex.Config.ReadDodgeHeat = 1;
		}
		void PlayWarm(const FBSNetInputFrame& F)
		{
			Reflex.BeginTick(false, true);
			Play(F);
		}
		virtual void StepOnce(const FBSNetInputFrame& Frame, FBSNetPredictedStep& Out) override
		{
			Reflex.BeginTick(false, true);
			FHero::StepOnce(Frame, Out);
			Out.Heat = Reflex.GetHeat();
			Out.HeatSpills = Reflex.HeatSpills();
		}
		virtual void ShiftHeat(int32 Steps) override { Reflex.ShiftHeat(Steps); }
		virtual int32 HeatMax() const override { return Reflex.Config.HeatMax; }
		virtual int32 HeatSpills() const override { return Reflex.HeatSpills(); }
	};

	/** Une liaison nue de chaque côté, pour compter ce qui arrive. */
	struct FEar : IBSNetTransportEvents
	{
		int32 Up = 0;
		int32 Down = 0;
		int32 Failed = 0;
		int32 LastPeer = 0;
		TArray<int32> Order;
		int32 Bytes = 0;
		bool bIntact = true;
		int32 Loose = 0;
		virtual void OnPeerConnected(int32 Peer) override { ++Up; LastPeer = Peer; }
		virtual void OnPeerDisconnected(int32 Peer, EBSNetBye Why) override { ++Down; }
		virtual void OnPeerMessage(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Message) override
		{
			if (Channel != EBSNetChannel::Reliable)
			{
				++Loose;
				return;
			}
			FBSNetReader R(Message);
			Order.Add(R.I32());
			Bytes += Message.Num();
			for (int32 I = 4; I < Message.Num(); ++I)
			{
				bIntact = bIntact && Message[I] == static_cast<uint8>((I * 7 + Order.Last()) & 0xFF);
			}
		}
		virtual void OnConnectFailed() override { ++Failed; }
	};
	TArray<uint8> Numbered(int32 N, int32 Size)
	{
		FBSNetWriter W;
		W.I32(N);
		for (int32 I = 4; I < Size; ++I)
		{
			W.U8((I * 7 + N) & 0xFF);
		}
		return W.Bytes;
	}
}

BS_TEST(FBSNetGodotGoldenTest, "BestSlayer.Net.GodotGolden")
{
	int32 Bad = 0;
	for (const BSNetGodotGolden::FCase& C : BSNetGodotGolden::Cases())
	{
		const int32 Wrong = BSNetCoreTestTools::Compare(C);
		if (Wrong != 0)
		{
			++Bad;
#ifdef BS_CLOUD_TESTS
			std::printf("  %s : %d écarts\n", C.Kind, Wrong);
#endif
		}
	}
	BS_TRUE("références présentes", BSNetGodotGolden::Cases().Num() >= 80);
	BS_EQ("cas différents de Godot", Bad, 0);
	BS_PASS;
}

BS_TEST(FBSNetLinkTest, "BestSlayer.Net.UdpLink")
{
	using namespace BSNetCoreTestTools;
	BSNetTestKit::FNet Net;
	Net.LossPct = 20;
	Net.DelayMs = 60;
	Net.JitterMs = 40;
	Net.DupPct = 10;
	BSNetTestKit::FPort HostPort(Net, TEXT("h:1"));
	BSNetTestKit::FPort GuestPort(Net, TEXT("g:1"));
	BSNetTestKit::FRandom HostDice(5);
	BSNetTestKit::FRandom GuestDice(6);
	FBSNetUdpLink Host(HostPort, HostDice, BSNetTestKit::Config());
	FBSNetUdpLink Guest(GuestPort, GuestDice, BSNetTestKit::Config());
	FEar HostEar;
	FEar GuestEar;
	Host.Events = &HostEar;
	Guest.Events = &GuestEar;
	Host.Listen();
	Guest.Connect(FString(TEXT("h:1")));
	const auto Run = [&](int32 Images)
	{
		for (int32 N = 0; N < Images; ++N)
		{
			Net.Now += 16;
			for (int32 I = 0; I < Net.Air.Num();)
			{
				if (Net.Air[I].AtMs <= Net.Now)
				{
					const BSNetTestKit::FNet::FFlight F = Net.Air[I];
					Net.Air.RemoveAt(I);
					(F.To == HostPort.Address ? Host : Guest).Receive(F.From, F.Bytes, Net.Now);
				}
				else
				{
					++I;
				}
			}
			Host.Tick(Net.Now);
			Guest.Tick(Net.Now);
		}
	};
	Run(300);
	BS_EQ("connecté chez l'hôte", HostEar.Up, 1);
	BS_EQ("connecté chez l'invité", GuestEar.Up, 1);
	for (int32 I = 0; I < 150; ++I)
	{
		Host.Send(HostEar.LastPeer, EBSNetChannel::Reliable, Numbered(I, I % 30 == 0 ? 9000 : 40 + I * 5));
		Host.Send(HostEar.LastPeer, EBSNetChannel::World, Numbered(I, 200));
		Guest.Send(1, EBSNetChannel::Reliable, Numbered(I, 30));
		Run(2);
	}
	Run(900);
	bool bOrdered = GuestEar.Order.Num() == 150 && HostEar.Order.Num() == 150;
	for (int32 I = 0; bOrdered && I < 150; ++I)
	{
		bOrdered = GuestEar.Order[I] == I && HostEar.Order[I] == I;
	}
	BS_TRUE("150 messages de chaque côté, dans l'ordre, malgré 20 % de pertes", bOrdered);
	BS_TRUE("contenu intact", GuestEar.bIntact && HostEar.bIntact);
	BS_TRUE("non fiables : jamais en double, jamais renvoyés", GuestEar.Loose <= 150 && GuestEar.Loose > 100);
	BS_EQ("file vidée", Host.Backlog(HostEar.LastPeer), 0);
	double Loss = 0.0;
	double Rtt = 0.0;
	BS_TRUE("qualité mesurée", Host.Quality(HostEar.LastPeer, Loss, Rtt));
	BS_NEAR("aller-retour", Rtt, 170.0, 60.0);
	Host.Send(HostEar.LastPeer, EBSNetChannel::Reliable, Numbered(0, 300000));
	Run(1500);
	BS_EQ("une image complète de 300 Ko passe", GuestEar.Order.Num(), 151);
	BS_TRUE("intacte", GuestEar.bIntact);
	Net.LossPct = 100;
	Run(1200);
	BS_EQ("silence : coupure chez l'hôte", HostEar.Down, 1);
	BS_EQ("et chez l'invité", GuestEar.Down, 1);
	Net.LossPct = 0;
	Guest.Connect(FString(TEXT("h:1")));
	Run(60);
	BS_EQ("on se reconnecte", HostEar.Up, 2);
	Guest.Disconnect(1, EBSNetBye::Left);
	Run(60);
	BS_EQ("départ annoncé tout de suite", HostEar.Down, 2);
	BS_PASS;
}

BS_TEST(FBSNetHeroPredictorTest, "BestSlayer.Net.HeroPredictor")
{
	using namespace BSNetCoreTestTools;
	const FBSNetConfig& Cfg = BSNetTestKit::Config();
	FHero Mine;     // prédit chez l'invité
	FHero Theirs;   // le même, simulé par l'hôte Delay ticks plus tard
	FBSNetHeroPredictor Predictor(Mine, Cfg);
	TArray<FBSNetInputFrame> Wire;
	TArray<FBSNetAck> Back;
	const int32 Delay = 5;
	double Worst = 0.0;
	int32 Sent = 0;
	for (int32 T = 0; T < 900; ++T)
	{
		Mine.Hands.Move = FVector2D(FMath::Cos(static_cast<float>(T) * 0.02f), FMath::Sin(static_cast<float>(T) * 0.02f));
		Mine.Hands.Buttons |= T % 70 == 3 ? static_cast<int32>(FBSNetInputFrame::Dash) : 0;
		Mine.Hands.Buttons |= T % 25 == 5 ? static_cast<int32>(FBSNetInputFrame::Attack) : 0;
		if (Back.Num() > Delay)
		{
			Predictor.QueueAck(Back[0]);
			Back.RemoveAt(0);
		}
		for (const FBSNetInputFrame& F : Predictor.Tick())
		{
			Wire.Add(F);
			++Sent;
		}
		if (Wire.Num() > Delay)
		{
			Theirs.Play(Wire[0]);
			Back.Add(AckOf(Theirs, Wire[0].Tick, 2));
			Wire.RemoveAt(0);
		}
		if (T == 400)
		{
			Theirs.Stagger = 15;   // coup reçu, vu de l'hôte seul
			Theirs.Vel = FVector(9.0, 0.0, 0.0);
		}
		if (T == 380)
		{
			BS_TRUE("sans surprise, la prédiction est exacte", Predictor.Core().MeanError() < 0.0005);
			BS_EQ("aucun rejeu", Predictor.Core().Counters.Replays, 0);
		}
		if (T > 480)
		{
			Worst = FMath::Max(Worst, Predictor.Core().Counters.ErrorMax);
		}
	}
	BS_NEAR("un pas par tick quand le tampon est juste", Sent, 900, 3);
	BS_TRUE("le recul de l'hôte est repris", Predictor.Core().Counters.Knockbacks + Predictor.Core().Counters.Smooth > 0);
	BS_TRUE("et n'éclate jamais", Worst < 3.0);
	const int32 Before = Predictor.Core().Counters.Replays;
	for (int32 T = 0; T < 120; ++T)
	{
		Mine.Hands.Move = FVector2D(1.0, 0.0);
		if (Back.Num() > Delay)
		{
			Predictor.QueueAck(Back[0]);
			Back.RemoveAt(0);
		}
		for (const FBSNetInputFrame& F : Predictor.Tick())
		{
			Wire.Add(F);
		}
		if (Wire.Num() > Delay)
		{
			Theirs.Play(Wire[0]);
			Back.Add(AckOf(Theirs, Wire[0].Tick, 2));
			Wire.RemoveAt(0);
		}
	}
	BS_EQ("de nouveau d'accord", Predictor.Core().Counters.Replays, Before);
	BS_TRUE("écart à l'image gommé", Predictor.Offset().Size() < 0.001);
	BS_EQ("combo de l'hôte", (Mine.Step + 3) % 3, (Theirs.Step + 3) % 3);

	// L'hôte manque de trames : l'invité avance un peu plus vite ; trop de trames : un peu moins
	FHero Fast;
	FBSNetHeroPredictor Quick(Fast, Cfg);
	int32 Steps = 0;
	for (int32 T = 0; T < 600; ++T)
	{
		Quick.QueueAck(AckOf(Fast, Quick.LastTick(), 0));
		Steps += Quick.Tick().Num();
	}
	BS_TRUE("rattrape sans changer la vitesse du jeu", Steps > 610 && Steps <= 632);

	const FVector Origin = FVector::ZeroVector;
	BS_TRUE("contact prédit", FBSNetHeroPredictor::Contact(Origin, FVector(4.0, 0.0, 0.0), 0.8, FVector(3.0, -0.9, 0.5), Origin, Cfg));
	BS_FALSE("trop loin", FBSNetHeroPredictor::Contact(Origin, FVector(4.0, 0.0, 0.0), 0.8, FVector(3.0, -0.9, 3.0), Origin, Cfg));
	BS_TRUE("ennemi qui arrive", FBSNetHeroPredictor::Contact(Origin, FVector(4.0, 0.0, 0.0), 0.8, FVector(3.0, -0.9, 2.0), FVector(0.0, 0.0, -6.0), Cfg));
	BS_PASS;
}

BS_TEST(FBSNetHeatTest, "BestSlayer.Net.ChaleurDansLAccuse")
{
	using namespace BSNetCoreTestTools;
	const FBSNetConfig& Cfg = BSNetTestKit::Config();
	FWarmHero Mine;     // l'invité ne sait pas que son esquive a évité un coup
	FWarmHero Theirs;   // l'hôte, lui, voit l'esquive lue
	FBSNetHeroPredictor Predictor(Mine, Cfg);
	TArray<FBSNetInputFrame> Wire;
	TArray<TArray<uint8>> Back;
	constexpr int32 Delay = 6;
	int32 AgreedAt = -1;
	int32 Highest = 0;
	int32 Apart = 0;
	int32 Gains = 0;
	for (int32 T = 0; T < 260; ++T)
	{
		if (Back.Num() > Delay)
		{
			FBSNetAck Read;
			BS_TRUE("Accusé lisible", Read.Decode(Back[0]));
			Predictor.QueueAck(Read);
			Back.RemoveAt(0);
		}
		for (const FBSNetInputFrame& F : Predictor.Tick()) { Wire.Add(F); }
		if (Wire.Num() > Delay)
		{
			Theirs.PlayWarm(Wire[0]);
			if (T == 60) { Theirs.Reflex.ReadDodged(); }
			FBSNetAck A = AckOf(Theirs, Wire[0].Tick, 2);
			A.Heat = Theirs.Reflex.GetHeat();
			Back.Add(A.Encode());
			Wire.RemoveAt(0);
		}
		for (const FBSHeroReflexEvent& E : Mine.Reflex.TakeEvents()) { Gains += E.Kind == EBSHeroReflexKind::PressReplayed ? 0 : 1; }
		Highest = FMath::Max(Highest, Mine.Reflex.GetHeat());
		if (T >= 60 && AgreedAt < 0 && Mine.Reflex.GetHeat() == 1) { AgreedAt = T; }
		Apart += Mine.Reflex.GetHeat() != Theirs.Reflex.GetHeat() ? 1 : 0;
	}
	std::printf("  Esquive lue chez l'hôte : l'invité a son cran %d ticks plus tard (jamais avant), postes en désaccord %d ticks sur 260\n", AgreedAt - 60, Apart);
	BS_TRUE("L'invité reçoit son cran", AgreedAt >= 60 && AgreedAt - 60 <= Delay + 2);
	BS_EQ("Une seule fois, pas à chaque accusé", Highest, 1);
	BS_EQ("Sans annonce : seule la lueur change", Gains, 0);
	BS_EQ("Puis l'arme refroidit des deux côtés", Mine.Reflex.GetHeat() + Theirs.Reflex.GetHeat(), 0);
	FBSNetAck Cold;
	BS_EQ("Arme froide : l'accusé garde sa taille", Cold.Encode().Num(), FBSNetAck::Bytes);
	Cold.Heat = 2;
	TArray<uint8> Warm = Cold.Encode();
	BS_EQ("Arme chaude : un octet", Warm.Num(), FBSNetAck::Bytes + 1);
	Warm.Add(0);
	BS_FALSE("Taille inconnue : refusé", Cold.Decode(Warm));
	BS_PASS;
}

BS_TEST(FBSNetStepRoomTest, "BestSlayer.Net.PlaceDuPas")
{
	TArray<FBSNetInputFrame> Frames;
	for (int32 I = 0; I < 5; ++I)
	{
		FBSNetInputFrame F;
		F.Tick = static_cast<uint32>(40 + I);
		F.Held = 255;
		F.StepRoomM = I == 1 ? 1.237 : I == 3 ? 0.0 : I == 4 ? 99.0 : -1.0;
		Frames.Add(F);
	}
	TArray<uint8> Packet = BSNetInputCodec::Encode(Frames);
	BS_EQ("Un octet par trame qui porte un pas", Packet.Num(), BSNetInputCodec::HeaderBytes + 5 * BSNetInputCodec::FrameBytes + 3);
	TArray<FBSNetInputFrame> Got;
	BS_TRUE("Lisible", BSNetInputCodec::Decode(Packet, Got));
	BS_NEAR("Arrondie vers le bas : jamais plus loin que mesuré", Got[1].StepRoomM, 1.22, 1e-9);
	BS_TRUE("Sans cible reste sans cible", Got[0].StepRoomM < 0.0 && Got[2].StepRoomM < 0.0);
	BS_NEAR("Collé à la cible : zéro, pas « aucune »", Got[3].StepRoomM, 0.0, 1e-9);
	BS_TRUE("Bornée", Got[4].StepRoomM <= 5.1 + 1e-9);
	BS_EQ("Le bit ne touche pas les boutons tenus", Got[1].Held, static_cast<int32>(FBSNetInputFrame::AllButtons));
	Packet.Add(7);
	BS_FALSE("Un octet de trop : refusé", BSNetInputCodec::Decode(Packet, Got));
	Packet.RemoveAt(Packet.Num() - 1);
	Packet.RemoveAt(Packet.Num() - 1);
	BS_FALSE("Un octet de moins : refusé", BSNetInputCodec::Decode(Packet, Got));
	BS_PASS;
}

BS_TEST(FBSNetInputRulesTest, "BestSlayer.Net.InputRules")
{
	FBSNetInputSender Tx;
	FBSNetInputReceiver Rx;
	Rx.BufferTicks = 3;
	Tx.FramesPerPacket = 9;
	int32 Jumps = 0;
	int32 Played = 0;
	FBSNetLossModel Loss(0.2, true, 3, 8, 77);
	for (int32 T = 1; T <= 1200; ++T)
	{
		FBSNetInputFrame F;
		F.Tick = static_cast<uint32>(T);
		F.Buttons = T % 40 == 0 && T < 1180 ? static_cast<int32>(FBSNetInputFrame::Jump) : 0;
		const TArray<uint8> Packet = Tx.Push(F);
		if (!Loss.NextLost())
		{
			Rx.Receive(Packet, T);
		}
		FBSNetInputFrame Got;
		if (Rx.Pop(Got))
		{
			++Played;
			Jumps += (Got.Buttons & FBSNetInputFrame::Jump) != 0 ? 1 : 0;
		}
	}
	BS_EQ("aucun saut perdu en rafales de 3 à 8 pertes", Jumps, 29);
	BS_TRUE("presque toutes les trames jouées ou fusionnées", Played + Rx.Merged >= 1190);
	TArray<uint8> Bad;
	Bad.Add(200);
	BS_EQ("paquet illisible", Rx.Receive(Bad, 1200), 0);
	BS_EQ("compté", Rx.Malformed, 1);
	FBSNetInputFrame Wild;
	Wild.Tick = 5;
	Wild.Move = FVector2D(1.0, 1.0);
	Wild.Buttons = 255;
	const FBSNetInputFrame Tame = BSNetInputCodec::AsReceived(Wild);
	BS_TRUE("direction bornée à 1", Tame.Move.X * Tame.Move.X + Tame.Move.Y * Tame.Move.Y <= 1.0001);
	BS_EQ("boutons inconnus effacés", Tame.Buttons, static_cast<int32>(FBSNetInputFrame::AllButtons));
	// Charge lâchée derrière un menu : l'appui « lâcher » fait le trajet comme les autres
	Wild.Buttons = FBSNetInputFrame::Drop | FBSNetInputFrame::Skill;
	BS_EQ("charge lâchée", BSNetInputCodec::AsReceived(Wild).Buttons, static_cast<int32>(FBSNetInputFrame::Drop | FBSNetInputFrame::Skill));
	BS_PASS;
}

BS_TEST(FBSNetAddressTest, "BestSlayer.Net.Addresses")
{
	const auto Key = [](const TCHAR* Text) { return BSNetAddress::Parse(FString(Text), 24680).Key(); };
	BS_TRUE("port ajouté", Key(TEXT(" 192.168.1.20 ")) == FString(TEXT("192.168.1.20:24680")));
	BS_TRUE("nom et port", Key(TEXT("Ami.Example:3000")) == FString(TEXT("ami.example:3000")));
	BS_TRUE("IPv6", Key(TEXT("[::1]:24680")) == FString(TEXT("[::1]:24680")));
	BS_FALSE("port trop grand", BSNetAddress::Parse(FString(TEXT("1.2.3.4:70000")), 24680).IsOk());
	BS_TRUE("Tailscale", BSNetAddress::KindOf(FString(TEXT("100.101.2.3"))) == BSNetAddress::EKind::Tunnel);
	BS_TRUE("réseau local", BSNetAddress::KindOf(FString(TEXT("172.20.0.4"))) == BSNetAddress::EKind::Private);
	FBSNetTicket T;
	T.Target = FString(TEXT("ami.example:3000"));
	T.Slot = 3;
	for (int32 I = 0; I < FBSNetSlots::SecretBytes; ++I)
	{
		T.Secret.Add(static_cast<uint8>(I * 13));
	}
	T.AliveUnix = 1700000000;
	T.DataVersion = 3;
	FBSNetTicket Back;
	BS_TRUE("billet relu", Back.FromText(T.ToText()) && Back.Slot == 3 && Back.Secret.Num() == 16 && Back.Secret[15] == 195);
	const double Window = FBSNetTicket::WindowS(BSNetTestKit::Config());
	BS_TRUE("billet valable", Back.Usable(T.Target, 1700000030, Window, 3));
	BS_FALSE("périmé", Back.Usable(T.Target, 1700000000 + 500, Window, 3));
	BS_FALSE("autre hôte", Back.Usable(FString(TEXT("autre:3000")), 1700000030, Window, 3));
	BS_FALSE("texte abîmé", Back.FromText(FString(TEXT("BSNET1|a|9|zz|0|3"))));
	BS_PASS;
}

BS_TEST(FBSNetWorldTest, "BestSlayer.Net.Resync")
{
	// L'invité rate une mort (paquet inventé) : les empreintes divergent, il redemande une image et se remet d'accord
	const FBSNetConfig& Cfg = BSNetTestKit::Config();
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(1));
	for (int32 I = 0; I < 5; ++I)
	{
		T.Spawn();
	}
	T.Run(1.0);
	FBSNetBatch Lie;
	Lie.Tick = static_cast<uint32>(T.Tick);
	FBSNetEvent Gone(EBSNetEvent::Gone);
	Gone.Int(T.Host.Game.Enemies[2]).Flag(false);
	Lie.Events.Add(Gone);
	T.A.World.OnBatch(BSNetEvents::EncodeBatch(Lie, Cfg.BoundsMin, Cfg.BoundsMax));
	BS_EQ("une entité de moins", T.A.World.Count(), 4);
	T.Run(8.0);
	BS_TRUE("divergence vue", T.A.World.Counters.HashDiff >= Cfg.HashResyncAfter);
	BS_EQ("une seule image", T.Host.Session.Counters.ImagesSent, 1);
	BS_EQ("monde réparé", T.A.World.Count(), 5);
	BS_EQ("sans rejouer les apparitions", T.A.Game.LiveSpawns, 5);
	BS_PASS;
}

BS_TEST(FBSNetTwiceLostTest, "BestSlayer.Net.ResyncTwice")
{
	// Deux désaccords rapprochés : la seconde demande est refusée par l'hôte (trop tôt), l'invité la refait et se répare
	const FBSNetConfig& Cfg = BSNetTestKit::Config();
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(1));
	for (int32 I = 0; I < 5; ++I) { T.Spawn(); }
	T.Run(1.0);
	const auto Lose = [&T, &Cfg](int32 Which)
	{
		FBSNetBatch Lie;
		Lie.Tick = static_cast<uint32>(T.Tick);
		FBSNetEvent Gone(EBSNetEvent::Gone);
		Gone.Int(T.Host.Game.Enemies[Which]).Flag(false);
		Lie.Events.Add(Gone);
		T.A.World.OnBatch(BSNetEvents::EncodeBatch(Lie, Cfg.BoundsMin, Cfg.BoundsMax));
	};
	Lose(2);
	for (int32 I = 0; I < 2000 && T.Host.Session.Counters.ImagesSent == 0; ++I) { T.Step(); }
	T.Run(0.3);
	BS_EQ("réparé une première fois", T.A.World.Count(), 5);
	Lose(3);
	T.Run(static_cast<double>(Cfg.ImageRequestCooldownS) * 3.0 + 8.0);
	BS_TRUE("une demande refusée", T.Host.Session.Counters.ImagesRefused >= 1);
	BS_EQ("deux images envoyées", T.Host.Session.Counters.ImagesSent, 2);
	BS_EQ("réparé une seconde fois", T.A.World.Count(), 5);
	BS_PASS;
}

BS_TEST(FBSNetSpaceTest, "BestSlayer.Net.Space")
{
	const FVector P(1.5, 2.25, -4.0);   // 1,5 m à droite, 2,25 m de haut, 4 m devant
	const FVector Placed = BSNetSpace::ToCm(P);
	BS_NEAR("devant", Placed.X, 400.0, 1e-9);
	BS_NEAR("à droite", Placed.Y, 150.0, 1e-9);
	BS_NEAR("en haut", Placed.Z, 225.0, 1e-9);
	const FVector Back = BSNetSpace::ToNet(Placed);
	BS_NEAR("aller-retour x", Back.X, P.X, 1e-9);
	BS_NEAR("aller-retour y", Back.Y, P.Y, 1e-9);
	BS_NEAR("aller-retour z", Back.Z, P.Z, 1e-9);
	const FVector Dir = BSNetSpace::DirToNet(BSNetSpace::DirToUnreal(P));
	BS_NEAR("direction aller-retour", (Dir - P).Size(), 0.0, 1e-9);
	for (int32 Step = -6; Step <= 6; ++Step)
	{
		// Le joueur avance (haut du stick) puis va à droite : même sens que Basis(UP, yaw) * (x, 0, y) dans Godot
		const double Yaw = Step * 0.5;
		BS_NEAR("lacet aller-retour", BSNetSpace::YawToRad(BSNetSpace::YawToDeg(Yaw)), Yaw, 1e-9);
		const FVector GodotFwd(-FMath::Sin(Yaw), 0.0, -FMath::Cos(Yaw));
		const FVector GodotRight(FMath::Cos(Yaw), 0.0, -FMath::Sin(Yaw));
		const FVector Fwd = BSNetSpace::MoveToUnreal(FVector2D(0.0, -1.0), Yaw);
		const FVector Right = BSNetSpace::MoveToUnreal(FVector2D(1.0, 0.0), Yaw);
		BS_NEAR("avancer", (Fwd - BSNetSpace::DirToUnreal(GodotFwd)).Size(), 0.0, 1e-9);
		BS_NEAR("aller à droite", (Right - BSNetSpace::DirToUnreal(GodotRight)).Size(), 0.0, 1e-9);
		// Les gestes de l'hôte reviennent dans la même trame que ceux d'un invité
		const FVector2D Stick(0.6, -0.35);
		const FVector2D Again = BSNetSpace::MoveToNet(BSNetSpace::MoveToUnreal(Stick, Yaw), Yaw);
		BS_NEAR("manche aller-retour x", Again.X, Stick.X, 1e-6);
		BS_NEAR("manche aller-retour y", Again.Y, Stick.Y, 1e-6);
	}
	BS_PASS;
}

#endif
