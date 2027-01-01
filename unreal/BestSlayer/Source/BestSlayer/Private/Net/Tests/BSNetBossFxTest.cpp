#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
#include "Bosses/BSBossExecution.h"
#include "Net/BSNetBossFx.h"
#include "Net/BSNetForeseen.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetBossFxTests
{
	FBSNetZone MakeZone(int32 Id, float Progress)
	{
		FBSNetZone Z;
		Z.Boss = 7;
		Z.Id = Id;
		Z.Shape = 1;
		Z.Seed = 42;
		Z.Center = FVector(3.0, 0.0, -4.0);
		Z.Dir = FVector(1.0, 0.0, 0.0);
		Z.SizeA = 12.f;
		Z.SizeB = 1.5f;
		Z.Attack = FString(TEXT("charge"));
		Z.Progress = Progress;
		return Z;
	}

	/** Passe par les octets du réseau, comme un vrai lot. */
	bool Travel(const TArray<FBSNetEvent>& Events, TArray<FBSNetEvent>& Out)
	{
		const FVector Lo(-64.0, -16.0, -64.0);
		const FVector Hi(64.0, 48.0, 64.0);
		FBSNetBatch Batch;
		Batch.Events = Events;
		FBSNetBatch Read;
		int32 Rejected = 0;
		const bool bOk = BSNetEvents::DecodeBatch(BSNetEvents::EncodeBatch(Batch, Lo, Hi), Lo, Hi, Read, Rejected);
		Out = Read.Events;
		return bOk && Rejected == 0;
	}
}

BS_TEST(FBSNetZoneFeedTest, "BestSlayer.Net.BossZones")
{
	using namespace BSNetBossFxTests;
	FBSNetZoneFeed Feed;
	FBSNetZoneBoard Board;
	int32 Sent = 0;
	float Worst = 0.f;
	// Une charge préparée en 1 s : l'invité suit le remplissage sans qu'on lui envoie chaque tick
	for (int32 Tick = 0; Tick <= 60; ++Tick)
	{
		TArray<FBSNetZone> Present;
		Present.Add(MakeZone(1, static_cast<float>(Tick) / 60.f));
		TArray<FBSNetEvent> Out;
		Feed.Scan(100 + Tick, Present, Out);
		Sent += Out.Num();
		TArray<FBSNetEvent> Got;
		BS_TRUE("lot lisible", Travel(Out, Got));
		if (Tick > 0) { Board.Advance(1.f / 60.f); }
		for (const FBSNetEvent& E : Got)
		{
			BS_TRUE("zone reconnue", Board.Apply(E));
		}
		BS_EQ("une zone montrée", Board.All().Num(), 1);
		Worst = FMath::Max(Worst, FMath::Abs(Board.All()[0].Progress - static_cast<float>(Tick) / 60.f));
	}
	BS_EQ("deux envois : apparition, puis vitesse", Sent, 2);
	BS_TRUE("remplissage fidèle", Worst < 0.12f);
	BS_NEAR("longueur du couloir", Board.All()[0].SizeA, 12.f, 1.e-4f);
	BS_EQ("graine du bord", Board.All()[0].Seed, 42);

	// Elle suit le héros : envoyée, mais pas à chaque tick
	Sent = 0;
	for (int32 Tick = 0; Tick < 30; ++Tick)
	{
		FBSNetZone Z = MakeZone(1, 1.f);
		Z.Center.X += 0.2 * Tick;
		TArray<FBSNetZone> Present;
		Present.Add(Z);
		TArray<FBSNetEvent> Out;
		Feed.Scan(200 + Tick, Present, Out);
		Sent += Out.Num();
		for (const FBSNetEvent& E : Out) { Board.Apply(E); }
	}
	BS_TRUE("mouvement envoyé", Sent >= 8);
	BS_TRUE("mouvement bridé", Sent <= 11);
	BS_TRUE("place suivie", FMath::Abs(Board.All()[0].Center.X - (3.0 + 0.2 * 29)) <= 0.61);

	TArray<FBSNetEvent> Out;
	Feed.Scan(300, TArray<FBSNetZone>(), Out);
	BS_EQ("retrait envoyé", Out.Num(), 1);
	BS_TRUE("retrait appliqué", Board.Apply(Out[0]));
	BS_EQ("plus de zone", Board.All().Num(), 0);
	BS_EQ("plus rien de connu", Feed.Num(), 0);

	Board.Apply(MakeZone(4, 0.f).ToEvent());
	Board.Forget(6);
	BS_EQ("autre boss : gardée", Board.All().Num(), 1);
	Board.Forget(7);
	BS_EQ("boss parti : zones parties", Board.All().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSNetBossFxRealTest, "BestSlayer.Net.BossFxRealIds")
{
	using namespace BSNetBossFxTests;
	// Les vraies valeurs de l'hôte : familles d'identifiants au-delà du million, graine tirée d'un hachage, longue partie
	for (const int32 Id : { 1, 1000001, 3000042, 5000007, 9000000, 2147483647 })
	{
		FBSNetZone Z = MakeZone(Id, 0.25f);
		Z.Boss = 65535;
		Z.Seed = -1893021457;
		TArray<FBSNetEvent> Sent;
		Sent.Add(Z.ToEvent());
		TArray<FBSNetEvent> Got;
		BS_TRUE("zone lisible", Travel(Sent, Got));
		BS_EQ("zone arrivée", Got.Num(), 1);
		FBSNetZone Back;
		BS_TRUE("zone reconnue", FBSNetZone::FromEvent(Got[0], Back));
		BS_TRUE("identifiants entiers", Back.Boss == 65535 && Back.Id == Id && Back.Seed == Z.Seed);
	}
	FBSNetShock Wave;
	Wave.Id = 4000012;
	Wave.R1 = 14.f;
	Wave.DurationS = 1.f;
	FBSNetFissure Crack;
	Crack.Foe = 1001;
	Crack.Seed = 1777216001;
	Crack.Dir = FVector(0.0, 0.0, 1.0);
	Crack.Length = 9.f;
	Crack.Width = 1.4f;
	Crack.WarnS = 0.8f;
	TArray<FBSNetEvent> Others;
	Others.Add(Wave.ToEvent());
	Others.Add(Crack.ToEvent());
	TArray<FBSNetEvent> Read;
	BS_TRUE("onde et fissure lisibles", Travel(Others, Read));
	BS_EQ("arrivées", Read.Num(), 2);
	FBSNetShock WaveBack;
	FBSNetFissure CrackBack;
	BS_TRUE("onde", FBSNetShock::FromEvent(Read[0], WaveBack) && WaveBack.Id == Wave.Id);
	BS_TRUE("fissure", FBSNetFissure::FromEvent(Read[1], CrackBack) && CrackBack.Foe == 1001 && CrackBack.Seed == Crack.Seed);

	FBSNetZone Wrong = MakeZone(1, 0.f);
	FBSNetZone Refused;
	Wrong.Boss = 0;
	BS_FALSE("sans boss", FBSNetZone::FromEvent(Wrong.ToEvent(), Refused));
	Wrong.Boss = 65536;
	BS_FALSE("boss hors du réseau", FBSNetZone::FromEvent(Wrong.ToEvent(), Refused));

	// Un événement mal formé ne part pas, mais il se voit
	FBSNetReplicator Sender(BSNetTestKit::Config());
	Sender.Push(MakeZone(1000001, 0.f).ToEvent());
	BS_EQ("rien d'écarté", Sender.DroppedEvents, 0);
	FBSNetZone Endless = MakeZone(1, 0.f);
	Endless.Rate = 1.e9f;
	Sender.Push(Endless.ToEvent());
	BS_EQ("compté", Sender.DroppedEvents, 1);
	BS_TRUE("nommé", Sender.DroppedName == FString(TEXT("disc")));
	BS_PASS;
}

BS_TEST(FBSNetBossFxGuardTest, "BestSlayer.Net.BossFxGuards")
{
	using namespace BSNetBossFxTests;
	FBSNetZone Z = MakeZone(1, 0.f);
	FBSNetZone Read;
	Z.Shape = 9;
	BS_FALSE("forme inconnue", FBSNetZone::FromEvent(Z.ToEvent(), Read));
	Z = MakeZone(1, 0.f);
	Z.SizeA = 5000.f;
	BS_FALSE("taille folle", FBSNetZone::FromEvent(Z.ToEvent(), Read));
	BS_FALSE("autre effet", FBSNetZone::FromEvent(FBSNetEvent(EBSNetEvent::Fx).Text(TEXT("ring")), Read));

	FBSNetShock Wave;
	Wave.Id = 3;
	Wave.Center = FVector(1.0, 0.0, 2.0);
	Wave.R0 = 1.f;
	Wave.R1 = 14.f;
	Wave.Width = 1.2f;
	Wave.Crest = 0.6f;
	Wave.DurationS = 1.1f;
	Wave.AgeS = 0.05f;
	TArray<FBSNetEvent> Events;
	Events.Add(Wave.ToEvent());
	TArray<FBSNetEvent> Got;
	BS_TRUE("onde lisible", Travel(Events, Got));
	FBSNetShock Back;
	BS_EQ("une onde", Got.Num(), 1);
	BS_TRUE("onde reconnue", FBSNetShock::FromEvent(Got[0], Back));
	BS_NEAR("portée", Back.R1, 14.f, 1.e-4f);
	BS_NEAR("durée", Back.DurationS, 1.1f, 1.e-4f);
	BS_FALSE("en cours", Back.bEnd);
	Wave.DurationS = 600.f;
	BS_FALSE("durée folle", FBSNetShock::FromEvent(Wave.ToEvent(), Back));
	FBSNetZoneBoard Board;
	for (int32 I = 0; I < 200; ++I)
	{
		Board.Apply(MakeZone(I, 0.f).ToEvent());
	}
	BS_EQ("nombre borné", Board.All().Num(), FBSNetZoneBoard::Max);
	BS_PASS;
}

BS_TEST(FBSNetFissureTest, "BestSlayer.Net.Fissure")
{
	using namespace BSNetBossFxTests;
	FBSNetFissure Crack;
	Crack.Foe = 12;
	Crack.Seed = 61;
	Crack.Origin = FVector(4.0, 0.0, -9.0);
	Crack.Dir = FVector(0.6, 0.0, 0.8);
	Crack.Length = 4.f;
	Crack.Width = 1.6f;
	Crack.WarnS = 0.75f;
	TArray<FBSNetEvent> Events;
	Events.Add(Crack.ToEvent());
	TArray<FBSNetEvent> Got;
	BS_TRUE("fissure lisible", Travel(Events, Got));
	FBSNetFissure Back;
	BS_EQ("une fissure", Got.Num(), 1);
	BS_TRUE("fissure reconnue", FBSNetFissure::FromEvent(Got[0], Back));
	BS_EQ("bon Fissureur", Back.Foe, 12);
	BS_EQ("même forme", Back.Seed, 61);
	BS_NEAR("même départ", (Back.Origin - Crack.Origin).Size(), 0.0, 1.e-4);
	BS_NEAR("même axe", (Back.Dir - Crack.Dir).Size(), 0.0, 1.e-4);
	BS_NEAR("même longueur", Back.Length, 4.f, 1.e-4f);
	BS_NEAR("même annonce", Back.WarnS, 0.75f, 1.e-4f);
	Crack.Length = 500.f;
	BS_FALSE("longueur folle", FBSNetFissure::FromEvent(Crack.ToEvent(), Back));
	Crack.Length = 4.f;
	Crack.Dir = FVector(0.0, 0.0, 0.0);
	BS_FALSE("sans axe", FBSNetFissure::FromEvent(Crack.ToEvent(), Back));
	BS_PASS;
}

/** Une lune en orbite ne part qu'une fois : l'invité la fait tourner seul et reste d'accord avec l'hôte. */
BS_TEST(FBSNetSpinTest, "BestSlayer.Net.BossSpin")
{
	using namespace BSNetBossFxTests;
	FBSNetZoneFeed Feed;
	FBSNetZoneBoard Board;
	FBSNetZone Moon = MakeZone(7, 0.f);
	Moon.Dir = FVector(0.0, 0.0, -1.0);
	Moon.Spin = 1.2f;
	const FVector Start = Moon.Dir;
	int32 Sent = 0;
	for (int64 Tick = 1; Tick <= 300; ++Tick)
	{
		FBSNetZone Now = Moon;
		Now.Dir = Start;
		Now.Dir = Now.DirAfter(static_cast<double>(Tick - 1) / 60.0);
		TArray<FBSNetZone> Present;
		Present.Add(Now);
		TArray<FBSNetEvent> Events;
		Feed.Scan(Tick, Present, Events);
		TArray<FBSNetEvent> Got;
		BS_TRUE("lune lisible", Travel(Events, Got));
		if (Tick > 1) { Board.Advance(1.f / 60.f); }
		for (const FBSNetEvent& E : Got) { Board.Apply(E); }
		Sent += Got.Num();
		BS_NEAR("même place", (Board.All()[0].Dir - Now.Dir).Size(), 0.0, 0.05);
	}
	BS_EQ("un seul envoi", Sent, 1);
	BS_PASS;
}

/** Impacts et jauge du boss : mêmes valeurs à l'arrivée, valeurs folles refusées. */
BS_TEST(FBSNetStrikeTest, "BestSlayer.Net.BossStrike")
{
	using namespace BSNetBossFxTests;
	TArray<FBSNetEvent> Sent;
	for (int32 Kind = 0; Kind < static_cast<int32>(EBSNetStrike::Count); ++Kind)
	{
		FBSNetStrike S;
		S.Boss = 1204;
		S.Kind = static_cast<EBSNetStrike>(Kind);
		S.Feel = Kind == 0 ? FString(TEXT("marteau")) : FString();
		S.At = FVector(4.5, 0.25, -7.5);
		S.SizeA = 3.25f;
		S.SizeB = 22.f;
		S.SizeC = 1.5f;
		S.Seconds = 1.25f;
		for (int32 D = 0; D < Kind; ++D) { S.Dirs.Add(FVector(0.0, 0.0, D % 2 == 0 ? 1.0 : -1.0)); }
		Sent.Add(S.ToEvent());
	}
	FBSNetStagger Gauge;
	Gauge.Boss = 1204;
	Gauge.Share = 0.625f;
	Sent.Add(Gauge.ToEvent());
	TArray<FBSNetEvent> Got;
	BS_TRUE("lot lisible", Travel(Sent, Got));
	BS_EQ("tout est arrivé", Got.Num(), Sent.Num());
	FBSNetStrike Back;
	for (int32 Kind = 0; Kind < static_cast<int32>(EBSNetStrike::Count); ++Kind)
	{
		BS_TRUE("coup reconnu", FBSNetStrike::FromEvent(Got[Kind], Back));
		BS_TRUE("même coup", Back.Boss == 1204 && static_cast<int32>(Back.Kind) == Kind && Back.Dirs.Num() == Kind);
		BS_TRUE("même taille", FMath::Abs(Back.SizeA - 3.25f) < 0.01f && FMath::Abs(Back.SizeB - 22.f) < 0.01f && FMath::Abs(Back.SizeC - 1.5f) < 0.01f);
		BS_TRUE("même place", (Back.At - FVector(4.5, 0.25, -7.5)).Size() < 0.05);
	}
	BS_TRUE("ressenti", FBSNetStrike::FromEvent(Got[0], Back) && Back.Feel == FString(TEXT("marteau")));
	FBSNetStagger GaugeBack;
	BS_TRUE("jauge", FBSNetStagger::FromEvent(Got.Last(), GaugeBack) && FMath::Abs(GaugeBack.Share - 0.625f) < 0.001f);
	BS_FALSE("une jauge n'est pas un coup", FBSNetStrike::FromEvent(Got.Last(), Back));
	// Toutes les directions permises : le coup part entier, il n'est pas écarté du lot
	FBSNetStrike Wide;
	Wide.Boss = 1204;
	Wide.Kind = EBSNetStrike::Furnace;
	for (int32 D = 0; D < FBSNetStrike::MaxDirs; ++D) { Wide.Dirs.Add(FVector(1.0, 0.0, 0.0)); }
	TArray<FBSNetEvent> WideSent;
	WideSent.Add(Wide.ToEvent());
	TArray<FBSNetEvent> WideGot;
	BS_TRUE("lot large lisible", Travel(WideSent, WideGot));
	BS_TRUE("coup large entier", WideGot.Num() == 1 && FBSNetStrike::FromEvent(WideGot[0], Back) && Back.Dirs.Num() == FBSNetStrike::MaxDirs);
	FBSNetStrike Mad;
	Mad.Boss = 1;
	Mad.SizeA = 5000.f;
	BS_FALSE("rayon fou", FBSNetStrike::FromEvent(Mad.ToEvent(), Back));

	// Une jauge qui monte à chaque tick part dix fois par seconde ; pleine ou vide, tout de suite
	FBSNetGaugeFeed Feed;
	int32 Told = 0;
	for (int32 Tick = 0; Tick < 60; ++Tick) { Told += Feed.Due(0.012f * static_cast<float>(Tick + 1), 100 + Tick) ? 1 : 0; }
	BS_TRUE("dix par seconde", Told >= 9 && Told <= 11);
	BS_TRUE("pleine", Feed.Due(1.f, 160));
	BS_FALSE("déjà dite", Feed.Due(1.f, 200));
	BS_TRUE("vidée", Feed.Due(0.f, 201));
	BS_PASS;
}

/** Un coup montré tout de suite n'est pas rejoué quand l'hôte le confirme. */
BS_TEST(FBSNetForeseenTest, "BestSlayer.Net.Foreseen")
{
	FBSNetForeseen Book;
	const FString Combo(TEXT("combo"));
	BS_FALSE("hors du pas prédit, rien n'est deviné", FBSNetForeseen::IsGuessing());
	{
		const FBSNetForeseen::FScope Guess(Book, 10.0);
		BS_TRUE("pendant le pas", FBSNetForeseen::IsGuessing() && FBSNetForeseen::Current() == &Book);
		Book.Note(7, Combo);
		Book.Note(7, Combo);
		Book.Note(8, FString(TEXT("finisher")));
	}
	BS_FALSE("refermé", FBSNetForeseen::IsGuessing());
	BS_FALSE("autre cible", Book.Confirm(9, Combo, 10.1));
	BS_FALSE("autre geste", Book.Confirm(8, Combo, 10.1));
	BS_TRUE("premier coup", Book.Confirm(7, Combo, 10.1));
	BS_TRUE("second coup", Book.Confirm(7, Combo, 10.2));
	BS_FALSE("pas de troisième", Book.Confirm(7, Combo, 10.2));
	BS_FALSE("trop tard : l'hôte ne l'avait pas compté", Book.Confirm(8, FString(TEXT("finisher")), 11.5));
	BS_EQ("oublié", Book.Num(), 0);
	{
		const FBSNetForeseen::FScope Guess(Book, 20.0);
		for (int32 I = 0; I < 200; ++I) { Book.Note(1, Combo); }
	}
	BS_EQ("borné", Book.Num(), FBSNetForeseen::Max);
	for (const TCHAR* Tag : { TEXT("dash_attack"), TEXT("eventail"), TEXT("retour_marque") }) { BS_TRUE("geste", FBSNetForeseen::IsGesture(FString(Tag))); }
	BS_FALSE("écho", FBSNetForeseen::IsGesture(FString(TEXT("echo"))));
	// Chaque geste deviné garde un nom que le réseau sait redire
	for (const TCHAR* Tag : { TEXT("breche_belier"), TEXT("faille_ligne"), TEXT("remparts_charges"), TEXT("couronne"), TEXT("poussee"), TEXT("elan") })
	{
		BS_TRUE("geste nommé", BSNetEvents::HitTags()[BSNetEvents::HitTagOf(FString(Tag), false)] != FString(TEXT("skill")));
	}
	// L'écho d'un allié garde son éclat ; seize noms au plus, quatre bits
	for (const TCHAR* Tag : { TEXT("elan_echo"), TEXT("elan_inverse"), TEXT("paradoxe") })
	{
		BS_TRUE("écho nommé", BSNetEvents::HitTags()[BSNetEvents::HitTagOf(FString(Tag), false)] == FString(TEXT("elan_echo")));
	}
	BS_TRUE("tient sur quatre bits", BSNetEvents::HitTags().Num() <= 16);
	BS_PASS;
}

BS_TEST(FBSNetFoeStateTest, "BestSlayer.Net.FoeState")
{
	for (int32 Phase = 0; Phase <= 6; ++Phase)
	{
		BS_EQ("un état d'avant se relit tel quel", FBSNetFoeState::Unpack(Phase).Phase, Phase);
		BS_FALSE("sans deuxième attaque", FBSNetFoeState::Unpack(Phase).bLate);
		BS_FALSE("ni sursaut", FBSNetFoeState::Unpack(Phase).bFlinch);
		for (int32 Lost = 0; Lost <= 4; ++Lost)
		{
			FBSNetFoeState S;
			S.Phase = Phase;
			S.bLate = Lost % 2 == 1;
			S.LostPlates = Lost;
			S.bFlinch = (Phase + Lost) % 2 == 0;
			const FBSNetFoeState Back = FBSNetFoeState::Unpack(S.Pack());
			BS_TRUE("tient dans un octet", S.Pack() >= 0 && S.Pack() <= 255);
			BS_TRUE("aller et retour", Back.Phase == Phase && Back.bLate == S.bLate && Back.LostPlates == Lost && Back.bFlinch == S.bFlinch);
		}
	}
	BS_PASS;
}

BS_TEST(FBSNetFoeMarkTest, "BestSlayer.Net.FoeMark")
{
	using namespace BSNetBossFxTests;
	FBSNetFoeMark M;
	M.What = FBSNetFoeMark::Echo; // l'Élite est mort : son entaille arrive quand même
	M.Origin = FVector(3.0, 0.0, -4.0);
	M.Span = FVector(5.0, 0.0, 0.0);
	M.Width = 1.4f;
	M.WarnS = 0.9f;
	TArray<FBSNetEvent> Sent, Got;
	Sent.Add(M.ToEvent());
	M.What = FBSNetFoeMark::Wire;
	Sent.Add(M.ToEvent()); // fil sans allié : refusé
	M.Foe = 12;
	M.Other = 31;
	Sent.Add(M.ToEvent());
	BS_TRUE("voyage", Travel(Sent, Got) && Got.Num() == 3);
	FBSNetFoeMark Out;
	BS_TRUE("entaille lue", FBSNetFoeMark::FromEvent(Got[0], Out) && Out.What == FBSNetFoeMark::Echo);
	BS_NEAR("à sa place", Out.Origin.Z, -4.0, 0.02);
	BS_NEAR("à sa longueur", Out.Span.X, 5.0, 0.02);
	BS_NEAR("à sa largeur", Out.Width, 1.4, 1e-3);
	BS_FALSE("fil sans allié refusé", FBSNetFoeMark::FromEvent(Got[1], Out));
	BS_TRUE("fil lu", FBSNetFoeMark::FromEvent(Got[2], Out) && Out.Foe == 12 && Out.Other == 31);
	M.What = FBSNetFoeMark::Gauge;
	M.Other = 0;
	BS_TRUE("jauge vidée lue", FBSNetFoeMark::FromEvent(M.ToEvent(), Out) && Out.Other == 0);
	M.What = FBSNetFoeMark::Strike;
	BS_FALSE("coup sans nom refusé", FBSNetFoeMark::FromEvent(M.ToEvent(), Out));
	M.Other = 4;
	BS_TRUE("coup du bestiaire lu", FBSNetFoeMark::FromEvent(M.ToEvent(), Out) && Out.Other == 4 && Out.Foe == 12);
	FBSNetStrike Strike;
	BS_FALSE("un autre effet n'est pas pris pour lui", FBSNetFoeMark::FromEvent(Strike.ToEvent(), Out));
	BS_PASS;
}

BS_TEST(FBSNetExecutionTest, "BestSlayer.Net.Execution")
{
	using namespace BSNetBossFxTests;
	// Arrange : la suite d'une exécution, telle que l'hôte la dit
	const EBSExecutionStep Steps[] = {EBSExecutionStep::Open, EBSExecutionStep::Rush, EBSExecutionStep::Struck, EBSExecutionStep::Done};
	TArray<FBSNetEvent> Sent;
	for (const EBSExecutionStep Each : Steps) { Sent.Add(FBSNetExecution{1204, static_cast<int32>(Each), Each == EBSExecutionStep::Open ? -1 : 3}.ToEvent()); }
	// Act
	TArray<FBSNetEvent> Got;
	BS_TRUE("lot lisible", Travel(Sent, Got));
	BS_EQ("tout est arrivé", Got.Num(), Sent.Num());
	// Assert : même suite, même joueur, dans l'ordre ; la copie de l'invité finit libre
	FBSBossExecution Copy;
	for (int32 I = 0; I < Got.Num(); ++I)
	{
		FBSNetExecution Back;
		BS_TRUE("reconnue", FBSNetExecution::FromEvent(Got[I], Back));
		BS_TRUE("même pas, même joueur", Back.Boss == 1204 && Back.Step == static_cast<int32>(Steps[I]) && Back.Slot == (I == 0 ? -1 : 3));
		Copy.Follow(static_cast<EBSExecutionStep>(Back.Step));
		BS_TRUE("un geste ne se joue que de l'élan au coup", Copy.IsPlaying() == (I == 1 || I == 2));
		BS_TRUE("l'invité ne décide rien seul", Copy.Tick() != EBSExecutionBeat::Opened);
		Copy.Follow(static_cast<EBSExecutionStep>(Back.Step));
		FBSNetStagger Other;
		BS_FALSE("ce n'est pas une jauge", FBSNetStagger::FromEvent(Got[I], Other));
	}
	BS_FALSE("libre à la fin", Copy.IsPlaying() || Copy.IsOffered());
	// Un hôte malveillant : pas inconnu, boss nul, geste sans joueur
	FBSNetExecution Bad;
	BS_FALSE("pas inconnu", FBSNetExecution::FromEvent(FBSNetExecution{1204, static_cast<int32>(EBSExecutionStep::Count), 1}.ToEvent(), Bad));
	BS_FALSE("boss nul", FBSNetExecution::FromEvent(FBSNetExecution{0, 1, 1}.ToEvent(), Bad));
	BS_FALSE("élan sans joueur", FBSNetExecution::FromEvent(FBSNetExecution{1204, static_cast<int32>(EBSExecutionStep::Rush), -1}.ToEvent(), Bad));
	BS_PASS;
}

#endif
