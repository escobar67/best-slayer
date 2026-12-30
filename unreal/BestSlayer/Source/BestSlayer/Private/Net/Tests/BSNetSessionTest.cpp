// Un hôte et ses invités de bout en bout : vraie liaison UDP, vrais messages, réseau simulé.

#include "../../Tests/BSTestMacros.h"
#include "Net/BSNetWire.h"
#include "Net/BSNetGuestScreens.h"
#include "BSNetTestKit.h"
#include "Enemies/BSSurvivorExit.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

BS_TEST(FBSNetDataTest, "BestSlayer.Net.Data")
{
	bool bConfig = false;
	bool bCatalog = false;
	const FBSNetConfig C = BSNetTestKit::LoadConfig(bConfig);
	const FBSNetCatalog K = BSNetTestKit::LoadCatalog(bCatalog);
	BS_TRUE("net.json lu en entier", bConfig);
	BS_TRUE("catalogue lu", bCatalog);
	BS_EQ("port", C.Port, 24680);
	BS_EQ("quatre héros", K.Heroes.Num(), 4);
	BS_TRUE("arène par défaut proposée", K.Maps.Contains(K.DefaultMap));
	FBSNetOptions O;
	O.Map = K.DefaultMap;
	BS_TRUE("réglages par défaut acceptés", O.Valid(K));
	O.Map = FString(TEXT("nulle_part"));
	BS_FALSE("arène inconnue refusée", O.Valid(K));
	BS_PASS;
}

BS_TEST(FBSNetLobbyFlowTest, "BestSlayer.Net.Lobby")
{
	BSNetTestKit::FTable T;
	BS_TRUE("trois invités entrent", T.Gather(3));
	BS_EQ("quatre joueurs chez l'hôte", T.Host.Session.GetLobby().Players.Num(), 4);
	BS_EQ("quatre joueurs chez C", T.C.Session.GetLobby().Players.Num(), 4);
	BS_EQ("emplacement de C", T.C.Session.GetSlot(), 4);
	BS_FALSE("héros inconnu refusé sur place", T.A.Session.ChooseHero(FString(TEXT("inconnu"))));
	T.A.Session.ChooseHero(FString(TEXT("breche")));
	T.A.Session.SeenBosses = []() { return 5; };
	T.A.Session.Promise = []() { return 1; };
	T.A.Session.SetReady(true);
	T.Run(0.5);
	const FBSNetPlayer* Told = T.Host.Session.GetLobby().Find(2);
	BS_TRUE("l'hôte sait ce que le Foyer de A lui doit, et à personne d'autre", Told != nullptr && Told->Promise == 1 && Told->SeenBosses == 5 && T.Host.Session.GetLobby().Find(3)->Promise == 0);
	const FBSNetPlayer* A = T.B.Session.GetLobby().Find(2);
	BS_TRUE("B voit le choix de A", A != nullptr && A->HeroId == FString(TEXT("breche")) && A->bReady);
	FBSNetOptions O = T.Host.Session.GetLobby().Options;
	O.Mode = FBSNetCatalog::Pvp();
	BS_TRUE("mode Débordement", T.Host.Session.SetOptions(O));
	BS_TRUE("sa carte est imposée", T.Host.Session.GetLobby().Options.Map == FBSNetCatalog::Pvp());
	O = T.Host.Session.GetLobby().Options;
	O.Mode = FString(TEXT("tranche"));
	T.Host.Session.SetOptions(O);
	BS_TRUE("retour en coop : carte par défaut", T.Host.Session.GetLobby().Options.Map == BSNetTestKit::Catalog().DefaultMap);
	T.Run(0.5);
	BS_TRUE("réglages reçus", T.C.Session.GetLobby().Options.Map == BSNetTestKit::Catalog().DefaultMap);
	T.B.Session.Leave();
	T.Run(0.5);
	BS_EQ("départ vu par l'hôte", T.Host.Session.GetLobby().Players.Num(), 3);
	BS_EQ("départ vu par C", T.C.Session.GetLobby().Players.Num(), 3);
	BS_TRUE("place reprise", T.B.Session.Join(FString(TEXT("10.0.0.1:24680")), FString(TEXT("severe")), nullptr, T.Net.Now, 0).IsEmpty());
	T.Run(1.0);
	BS_EQ("plus petit emplacement libre", T.B.Session.GetSlot(), 3);
	T.Host.Session.Close();
	T.Run(1.0);
	BS_TRUE("fermeture reçue", T.C.Session.GetState() == EBSNetState::Offline);
	BS_TRUE("motif reçu", BSNetTestKit::HasNotice(T.C.Session.TakeNotices(), FBSNetNotice::EKind::Closed, TEXT("host_left")));
	BS_PASS;
}

BS_TEST(FBSNetBenchTest, "BestSlayer.Net.BancDEpreuveAuSalon")
{
	BSNetTestKit::FTable T;
	BS_TRUE("deux invités entrent", T.Gather(2));
	BS_TRUE("les épreuves sont connues des deux postes", BSNetTestKit::Catalog().Trials.Num() >= 8);
	FBSNetOptions O = T.Host.Session.GetLobby().Options;
	O.SetTrialText(TEXT("t_face_cachee,t_garde,rien,t_garde,double_boss"));
	BS_EQ("avant : aucune épreuve chez l'invité", T.A.Session.GetLobby().Options.Trials.Num(), 0);
	BS_TRUE("l'hôte choisit", T.Host.Session.SetOptions(O));
	T.Run(0.5);
	for (const FBSNetLobby* Seen : {&T.Host.Session.GetLobby(), &T.A.Session.GetLobby(), &T.B.Session.GetLobby()})
	{
		BS_TRUE("chacun voit les mêmes, sans doublon, ni inconnue, ni mutateur ordinaire", Seen->Options.TrialText() == FString(TEXT("t_garde,t_face_cachee")));
	}
	FBSNetWriter W;
	FBSNetSetup Go;
	Go.Seed = 5;
	Go.Options = T.Host.Session.GetLobby().Options;
	Go.Players = T.Host.Session.GetLobby().Players;
	Go.Write(W, 2);
	FBSNetReader R(W.Bytes);
	FBSNetSetup Got;
	BS_TRUE("le départ les porte", Got.Read(R, BSNetTestKit::Catalog(), 2, 4) && Got.Options.TrialText() == FString(TEXT("t_garde,t_face_cachee")));
	O = T.Host.Session.GetLobby().Options;
	O.Mode = FBSNetCatalog::Pvp();
	T.Host.Session.SetOptions(O);
	T.Run(0.5);
	BS_EQ("le Débordement n'a pas d'épreuves", T.B.Session.GetLobby().Options.Trials.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSNetNamesTest, "BestSlayer.Net.NamesAndRemoval")
{
	BS_TRUE("blancs réduits", BSNetName::Clean(FString(TEXT("  Juan \t  D  "))) == FString(TEXT("Juan D")));
	BS_TRUE("contrôles retirés", BSNetName::Clean(FString(TEXT("A\nB\x01"))) == FString(TEXT("AB")));
	BS_EQ("coupé", BSNetName::Clean(FString(TEXT("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"))).Len(), BSNetName::MaxLen);
	BS_TRUE("jamais un blanc au bout", BSNetName::Clean(FString(TEXT("aaaaaaaaaaaaaaaaaaaaaaa bbb"))).Len() == 23);
	BS_TRUE("sans nom : J2", BSNetName::Shown(FString(), 2) == FString(TEXT("J2")));

	BSNetTestKit::FTable T;
	T.A.Session.SetName(FString(TEXT(" Lame\nVive ")));
	BS_TRUE("trois invités entrent", T.Gather(3));
	T.Host.Session.SetName(FString(TEXT("Forgeron")));
	T.Run(0.5);
	const FBSNetPlayer* A = T.C.Session.GetLobby().Find(2);
	const FBSNetPlayer* H = T.C.Session.GetLobby().Find(1);
	BS_TRUE("C lit le nom de A, nettoyé", A != nullptr && A->Name == FString(TEXT("LameVive")));
	BS_TRUE("C lit le nom de l'hôte", H != nullptr && H->Name == FString(TEXT("Forgeron")));

	// Un absent bloque le salon : l'hôte le retire et la partie peut partir
	T.A.Session.SetReady(true);
	T.C.Session.SetReady(true);
	T.Run(0.5);
	BS_FALSE("B n'est pas prêt", T.Host.Session.GetLobby().AllReady());
	BS_FALSE("l'hôte ne se retire pas", T.Host.Session.RemoveGuest(1));
	BS_FALSE("place vide", T.Host.Session.RemoveGuest(9));
	BS_TRUE("B retiré", T.Host.Session.RemoveGuest(3));
	T.Run(1.0);
	BS_TRUE("tous prêts", T.Host.Session.GetLobby().AllReady());
	BS_TRUE("B est hors ligne", T.B.Session.GetState() == EBSNetState::Offline);
	BS_TRUE("B sait pourquoi", BSNetTestKit::HasNotice(T.B.Session.TakeNotices(), FBSNetNotice::EKind::Closed, TEXT("kicked")));
	BS_EQ("départ vu par C", T.C.Session.GetLobby().Players.Num(), 3);
	BS_TRUE("la partie part", T.Host.Session.Start(7));
	BS_FALSE("en partie, personne n'est retiré ainsi", T.Host.Session.RemoveGuest(2));
	BS_PASS;
}

BS_TEST(FBSNetRefusalTest, "BestSlayer.Net.Refusals")
{
	BSNetTestKit::FTable T;
	BS_TRUE("table pleine", T.Gather(3));
	BSNetTestKit::FGuestPost Fifth(T.Net, TEXT("10.0.0.9:5009"), 99);
	Fifth.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), nullptr, T.Net.Now, 0);
	const auto Pump = [&T, &Fifth](double Seconds)
	{
		for (int32 I = 0; I < static_cast<int32>(Seconds * 60.0); ++I)
		{
			for (int32 K = 0; K < T.Net.Air.Num(); ++K)
			{
				if (T.Net.Air[K].To == Fifth.Port.Address && T.Net.Air[K].AtMs <= T.Net.Now)
				{
					const BSNetTestKit::FNet::FFlight F = T.Net.Air[K];
					Fifth.Link.Receive(F.From, F.Bytes, T.Net.Now);
				}
			}
			T.Step();
			Fifth.Step(T.Net.Now);
		}
	};
	Pump(2.0);
	TArray<FBSNetNotice> Notes = Fifth.Session.TakeNotices();
	BS_TRUE("cinquième refusé", BSNetTestKit::HasNotice(Notes, FBSNetNotice::EKind::Refused, TEXT("full")));
	BS_TRUE("nombre de places donné", Notes.Num() > 0 && Notes[0].Host == FString(TEXT("4")));
	BS_TRUE("retour au menu", Fifth.Session.GetState() == EBSNetState::Offline);

	BSNetTestKit::FTable U;
	U.Host.Session.Open(FString(TEXT("severe")), U.Net.Now);
	FBSNetBuild Other = BSNetTestKit::Build();
	Other.ContentHash = FString(TEXT("def"));
	BSNetTestKit::FGuestPost Old(U.Net, TEXT("10.0.0.8:5008"), 88, Other);
	Old.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), nullptr, U.Net.Now, 0);
	for (int32 I = 0; I < 120; ++I)
	{
		for (int32 K = 0; K < U.Net.Air.Num(); ++K)
		{
			if (U.Net.Air[K].To == Old.Port.Address && U.Net.Air[K].AtMs <= U.Net.Now)
			{
				const BSNetTestKit::FNet::FFlight F = U.Net.Air[K];
				Old.Link.Receive(F.From, F.Bytes, U.Net.Now);
			}
		}
		U.Step();
		Old.Step(U.Net.Now);
	}
	BS_TRUE("données différentes refusées", BSNetTestKit::HasNotice(Old.Session.TakeNotices(), FBSNetNotice::EKind::Refused, TEXT("content_hash")));
	BS_EQ("l'hôte reste seul", U.Host.Session.GetLobby().Players.Num(), 1);
	BS_TRUE("personne au bout du fil", U.A.Session.Join(FString(TEXT("10.9.9.9")), FString(TEXT("severe")), nullptr, U.Net.Now, 0).IsEmpty());
	U.Run(9.0);
	BS_TRUE("échec annoncé", BSNetTestKit::HasNotice(U.A.Session.TakeNotices(), FBSNetNotice::EKind::Closed, TEXT("connect_failed")));
	BS_FALSE("adresse vide", U.B.Session.Join(FString(), FString(), nullptr, 0, 0).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSNetSmoothAllyTest, "BestSlayer.Net.SmoothAlly")
{
	// Un seul tirage ne dit rien : quelques trames perdues de suite, et le pire saut double. Douze tirages, et leur moyenne
	constexpr int32 Draws = 12;
	double Sum = 0.0;
	double Worst = 0.0;
	for (int32 I = 0; I < Draws; ++I)
	{
		BSNetTestKit::FTable T;
		T.Net.Dice = BSNetTestKit::FRandom(97531u + 7919u * static_cast<uint32>(I));
		T.Net.LossPct = 5;
		T.Net.DelayMs = 25;
		T.Net.JitterMs = 20;
		T.Net.DupPct = 3;
		BS_TRUE("en partie", T.Play(3));
		T.A.Hands.Move = FVector2D(1.0, 0.0);
		for (int32 N = 0; N < 40; ++N) { T.Spawn(); }
		T.Run(6.0);
		Sum += T.B.Game.WorstStep;
		Worst = FMath::Max(Worst, T.B.Game.WorstStep);
	}
	BS_TRUE("d'ordinaire sans à-coup", Sum / Draws < 0.4);
	BS_TRUE("jamais de téléportation", Worst < 0.9);
	BS_PASS;
}

BS_TEST(FBSNetMatchTest, "BestSlayer.Net.Match")
{
	BSNetTestKit::FTable T;
	T.Net.LossPct = 5;
	T.Net.DelayMs = 25;
	T.Net.JitterMs = 20;
	T.Net.DupPct = 3;
	BS_TRUE("quatre joueurs en partie malgré 5 % de pertes", T.Play(3));
	BS_EQ("une seule arène chargée", T.A.Game.Loads, 1);
	BS_EQ("héros annoncés", T.A.Game.LastGo.Slots.Num(), 4);
	T.A.Hands.Move = FVector2D(1.0, 0.0);
	for (int32 I = 0; I < 40; ++I)
	{
		T.Spawn();
	}
	T.Run(6.0);
	BS_EQ("entités chez A", T.A.World.Count(), 40);
	BS_EQ("entités chez B", T.B.World.Count(), 40);
	BS_EQ("annoncées en direct", T.C.Game.LiveSpawns, 40);
	BS_EQ("même teinte et même carrure que chez l'hôte", T.C.Game.LookSeen, BSNetTestKit::FTable::LookSent);
	const BSNetTestKit::FHostGame::FHeroNow* Hero = T.Host.Game.Hero(2);
	BS_TRUE("le héros de A avance chez l'hôte", Hero != nullptr && Hero->Pos.X > 25.0);
	BS_NEAR("B le voit au même endroit, un peu en retard", T.B.Game.HeroPos[2].X, Hero->Pos.X, 2.5);
	BS_TRUE("gestes rejoués chez B", T.B.Game.PuppetFrames > 250);
	BS_TRUE("accusés reçus", T.A.Game.Acks > 60);
	BS_TRUE("empreintes comparées", T.A.World.Counters.HashOk > 2);
	BS_EQ("jamais divergent", T.A.World.Counters.HashDiff, 0);
	BS_EQ("aucune image demandée", T.Host.Session.Counters.ImagesSent, 0);
	BS_TRUE("datagrammes sous la limite", T.Net.Largest <= 1240);
	BS_EQ("aucun message mal formé chez l'hôte", T.Host.Session.Counters.Malformed, 0);
	BS_EQ("ni chez A", T.A.Session.Counters.Malformed, 0);
	const int32 Victim = T.Host.Game.Enemies[0];
	T.Host.Game.Enemies.RemoveAt(0);
	T.Host.Session.World()->Kill(Victim, -2, EBSNetKill::Hit);
	T.Host.Session.World()->Remove(Victim);
	T.Run(1.0);
	BS_EQ("une mort montrée une fois", T.B.Game.Kills, 1);
	BS_EQ("et retirée", T.B.World.Count(), 39);
	BS_TRUE("avec son auteur", T.B.Game.HowSeen == EBSNetKill::Hit && T.B.Game.KillerSeen == 2);
	// Un survivant chassé par le boss : l'invité sait qu'il part, comment, et que personne ne l'a tué
	for (int32 Style = 1; Style <= static_cast<int32>(EBSExitStyle::Rift); ++Style)
	{
		const EBSExitStyle Out = static_cast<EBSExitStyle>(Style);
		const int32 Leaver = T.Host.Game.Enemies[0];
		T.Host.Game.Enemies.RemoveAt(0);
		T.Host.Session.World()->Kill(Leaver, 0, BSNetExit::ToNet(Out));
		T.Host.Session.World()->Remove(Leaver);
		T.Run(0.5);
		BS_TRUE("départ et non mort, chez A comme chez B", BSNetExit::FromNet(T.A.Game.HowSeen) == Out && BSNetExit::FromNet(T.B.Game.HowSeen) == Out);
		BS_EQ("sans auteur", T.B.Game.KillerSeen, 0);
	}
	BS_TRUE("les vraies morts n'en sont pas", BSNetExit::FromNet(EBSNetKill::Hit) == EBSExitStyle::None && BSNetExit::FromNet(EBSNetKill::Fuse) == EBSExitStyle::None && BSNetExit::FromNet(EBSNetKill::Fall) == EBSExitStyle::None);
	FBSNetEnded End;
	End.Result = FBSNetEnded::EResult::Won;
	End.Boss = 13;
	End.BossLeft = 12;
	for (int32 Slot = 1; Slot <= 4; ++Slot)
	{
		FBSTeamMate M;
		M.Slot = Slot;
		M.HeroId = TEXT("fantassin");
		M.Kills = 40 * Slot;
		M.Damage = 9000 * Slot;
		M.Revives = Slot - 1;
		M.Falls = 4 - Slot;
		End.Team.Add(M);
	}
	T.Host.Session.MatchEnded(End);
	T.Run(1.0);
	BS_EQ("fin reçue", T.B.Game.Ends, 1);
	BS_TRUE("le bilan d'équipe arrive entier chez chacun", T.B.Game.Ended.Team.Num() == 4 && T.C.Game.Ended.Team.Num() == 4 && T.B.Game.Ended.Boss == 13 && T.B.Game.Ended.BossLeft == 12);
	for (int32 I = 0; I < 4; ++I) { BS_TRUE("chaque ligne du bilan", T.B.Game.Ended.Team[I] == End.Team[I]); }
	BS_EQ("chacun ses mesures", T.B.Game.Ended.Run.Kills, 30);
	BS_TRUE("retour au salon", T.B.Session.GetState() == EBSNetState::Lobby && T.Host.Session.GetState() == EBSNetState::Hosting);
	BS_FALSE("billet effacé", T.B.Game.bTicket);
	BS_TRUE("deuxième partie", T.Host.Session.Start(5) && T.Until([&T]() { return T.C.Session.GetState() == EBSNetState::Running; }, 10.0));
	BS_PASS;
}

BS_TEST(FBSNetRequestsTest, "BestSlayer.Net.Requests")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	BSNetTestKit::FHostGame::FHeroNow* Hero = T.Host.Game.Hero(2);
	Hero->Offer = BSNetTestKit::FHostGame::MakeOffer(7, TEXT("alpha"));
	Hero->bOffer = true;
	T.Host.Session.OfferChanged(2, 7);
	T.Run(0.3);
	BS_EQ("offre de A", T.A.Game.Offers, 1);
	BS_EQ("rien chez B", T.B.Game.Offers, 0);
	FBSNetRequest R;
	R.Id = 7;
	R.Index = 0;
	R.Text = FString(TEXT("alpha"));
	T.B.Session.Request(R);
	T.Run(0.3);
	BS_TRUE("B ne prend pas l'offre de A", T.B.Game.Answers.Num() == 1 && T.B.Game.Answers[0].Reason == FString(TEXT("unknown_offer")));
	BS_EQ("et n'en voit pas les cartes", T.B.Game.Offers, 0);
	R.Text = FString(TEXT("autre"));
	T.A.Session.Request(R);
	T.Run(0.3);
	BS_TRUE("carte périmée refusée", T.A.Game.Answers.Num() == 1 && T.A.Game.Answers[0].Reason == FString(TEXT("stale")));
	BS_EQ("offre renvoyée", T.A.Game.Offers, 2);
	R.Index = 2;
	R.Text = FString(TEXT("gamma"));
	T.A.Session.Request(R);
	T.Run(0.3);
	BS_TRUE("carte au maximum remplacée", T.A.Game.Offer.Cards.Num() == 3 && T.A.Game.Offer.Cards[2].Id == FString(TEXT("epsilon")));
	R.Kind = FBSNetRequest::EKind::Reroll;
	T.A.Session.Request(R);
	T.Run(0.3);
	BS_TRUE("relance", T.A.Game.Offer.Cards[0].Id == FString(TEXT("delta")) && T.A.Game.Answers.Last().IsOk());
	BS_EQ("refus restants connus avant les nouvelles cartes", T.A.Game.RerollsAtOffer, T.Host.Game.Rerolls);
	R.Kind = FBSNetRequest::EKind::OfferChoice;
	R.Index = 0;
	R.Text = FString(TEXT("delta"));
	T.A.Session.Request(R);
	T.Run(0.3);
	BS_TRUE("choix accepté", T.A.Game.Answers.Last().IsOk() && !Hero->bOffer);
	FBSNetRequest Buy;
	Buy.Kind = FBSNetRequest::EKind::ForgeBuy;
	Buy.Text = FString(TEXT("weapon"));
	Hero->Gold = 30;
	T.A.Session.Request(Buy);
	T.Run(0.6);
	BS_TRUE("bourse à jour", T.A.Game.Slot.Purse.Num() == 1 && T.A.Game.Slot.Purse[0].Count == 20);
	FBSNetRequest S;
	S.Kind = FBSNetRequest::EKind::Signal;
	S.Sig.Slot = 4;   // mensonge : l'hôte écrit l'emplacement lui-même
	S.Sig.Pos = FVector(3.0, 0.0, 1.0);
	T.A.Session.Request(S);
	T.A.Session.Request(S);
	T.Run(0.3);
	BS_EQ("un signal par délai", T.Host.Game.Signals.Num(), 1);
	BS_EQ("signé par l'hôte", T.B.Game.Signals.Num() == 1 ? T.B.Game.Signals[0].Slot : 0, 2);
	BS_EQ("pas d'écho", T.A.Game.Signals.Num(), 0);
	FBSNetRequest P;
	P.Kind = FBSNetRequest::EKind::PvpSend;
	P.Text = FString(TEXT("petards"));
	T.A.Session.Request(P);
	T.Run(0.3);
	BS_TRUE("pas d'envoi en coop", T.Host.Game.LastSend.IsEmpty() && T.A.Game.Answers.Last().Reason == FString(TEXT("unknown")));
	FBSNetRequest I;
	I.Kind = FBSNetRequest::EKind::Interact;
	for (int32 K = 0; K < 400; ++K)
	{
		T.A.Session.Request(I);
	}
	T.Run(0.9);
	BS_TRUE("débit des demandes borné", Hero->Interacts <= BSNetTestKit::Config().ReliablePerSMax * 2 && T.Host.Session.Counters.RateLimited > 0);
	BS_PASS;
}

BS_TEST(FBSNetHotResumeTest, "BestSlayer.Net.HotResume")
{
	BSNetTestKit::FTable T;
	T.Net.DelayMs = 20;
	BS_TRUE("partie", T.Play(2));
	T.Spawn();
	T.Run(1.0);
	T.A.Session.SimulateCut();
	BS_TRUE("coupé : la partie reste affichée", T.A.Session.GetState() == EBSNetState::Running && T.A.Session.IsReconnecting());
	T.Run(0.1);
	T.Spawn();
	BS_TRUE("reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 30.0));
	BS_EQ("même emplacement", T.A.Session.GetSlot(), 2);
	BS_EQ("monde complet", T.A.World.Count(), 2);
	BS_EQ("prédiction relancée", T.A.Game.Restarts, 1);
	BS_FALSE("héros de nouveau joué", T.Host.Game.Hero(2)->bAbsent);
	const int32 Frames = T.Host.Game.Hero(2)->Frames;
	T.Run(1.0);
	BS_TRUE("ses gestes repartent", T.Host.Game.Hero(2)->Frames >= Frames + 50);

	// Câble débranché : l'hôte voit la coupure à son délai, héros invulnérable, puis retour
	T.Net.Unplugged = T.A.Port.Address;
	T.Run(18.0);
	BS_TRUE("absent chez l'hôte", T.Host.Game.Hero(2)->bAbsent && T.Host.Session.GetSlots().IsAbsent(2));
	BS_TRUE("l'invité rappelle", T.A.Session.IsReconnecting() && T.A.Session.SecondsLeft() > 30.0);
	T.Net.Unplugged = FString();
	BS_TRUE("deuxième reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 20.0));
	BS_FALSE("présent", T.Host.Game.Hero(2)->bAbsent);

	// Trop long : la place est rendue des deux côtés
	T.Net.Unplugged = T.A.Port.Address;
	T.Run(85.0);
	BS_EQ("héros retiré", T.Host.Game.Left, 1);
	BS_TRUE("invité au menu, gains gardés", T.A.Session.GetState() == EBSNetState::Offline && T.A.Game.Settled == 1);
	BS_TRUE("B joue toujours", T.B.Session.GetState() == EBSNetState::Running && !T.B.Session.IsReconnecting());
	BS_PASS;
}

BS_TEST(FBSNetScreenResumeTest, "BestSlayer.Net.ResumeWithOpenScreen")
{
	// La pause entre deux vagues attend celui qui choisit ou forge : une coupure ne doit pas le faire oublier
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	FBSNetRequest Cards;
	Cards.Kind = FBSNetRequest::EKind::OfferShown;
	Cards.Id = 7;
	Cards.bOn = true;
	T.A.Session.Request(Cards);
	FBSNetRequest Forge;
	Forge.Kind = FBSNetRequest::EKind::ForgeShown;
	Forge.bOn = true;
	T.A.Session.Request(Forge);
	T.Run(0.3);
	BS_TRUE("l'hôte l'attend", T.Host.Game.Hero(2)->bScreen && T.Host.Game.Hero(2)->bForge);

	T.Net.Unplugged = T.A.Port.Address;
	T.Run(18.0);
	BS_TRUE("absent : il ne retient personne", !T.Host.Game.Hero(2)->bScreen && !T.Host.Game.Hero(2)->bForge);
	Forge.bOn = false;
	T.A.Session.Request(Forge);   // la coupure ferme sa forge, pas ses cartes
	T.Net.Unplugged = FString();
	BS_TRUE("reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 20.0));
	T.Run(0.3);
	BS_TRUE("ses cartes retiennent de nouveau la vague", T.Host.Game.Hero(2)->bScreen);
	BS_FALSE("sa forge est fermée", T.Host.Game.Hero(2)->bForge);
	BS_PASS;
}

/** Carte choisie, écran fermé, puis une offre en réserve : au retour d'une coupure, l'équipe n'attend pas cet invité. */
BS_TEST(FBSNetReserveResumeTest, "BestSlayer.Net.ResumeWithReservedOffer")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	FBSNetShownOffer Shown;
	const auto Tell = [&T](bool bOn, int32 Id)
	{
		FBSNetRequest R;
		R.Kind = FBSNetRequest::EKind::OfferShown;
		R.Id = Id;
		R.bOn = bOn;
		T.A.Session.Request(R);
	};
	BS_FALSE("rien d'ouvert, rien à dire", Shown.Close());
	if (Shown.Show(7)) { Tell(true, 7); }
	BS_FALSE("relance : déjà dit", Shown.Show(7));
	T.Run(0.3);
	BS_TRUE("l'hôte l'attend", T.Host.Game.Hero(2)->bScreen);
	Shown.Clear();   // carte prise
	const bool bTell = Shown.Close();
	BS_TRUE("la fermeture se dit même après un choix", bTell);
	if (bTell) { Tell(false, 0); }
	T.Run(0.3);
	BS_FALSE("l'hôte ne l'attend plus", T.Host.Game.Hero(2)->bScreen);
	BS_TRUE("forge accessible", BSNetGuestScreens::ForgeReachable(T.A.Session));

	T.Net.Unplugged = T.A.Port.Address;
	T.Run(18.0);
	BS_TRUE("coupure vue", T.A.Session.IsReconnecting());
	BS_FALSE("forge fermée pendant la coupure", BSNetGuestScreens::ForgeReachable(T.A.Session));
	T.Net.Unplugged = FString();
	BS_TRUE("reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 20.0));
	T.Run(0.3);
	BS_FALSE("personne n'attend un écran fermé", T.Host.Game.Hero(2)->bScreen);
	BS_TRUE("forge de nouveau accessible", BSNetGuestScreens::ForgeReachable(T.A.Session));
	BS_PASS;
}

BS_TEST(FBSNetColdResumeTest, "BestSlayer.Net.ColdResume")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	T.Spawn();
	T.Run(7.0);
	BS_TRUE("billet écrit", T.A.Game.bTicket);
	const FBSNetTicket Ticket = T.A.Game.Ticket;
	T.A.bOn = false;   // le jeu de A plante
	T.Run(17.0);
	BS_TRUE("absent", T.Host.Session.GetSlots().IsAbsent(2));
	// Un autre poste sans le secret ne prend pas la place
	FBSNetTicket Fake = Ticket;
	Fake.Secret[0] = static_cast<uint8>(Fake.Secret[0] ^ 1);
	const int64 Unix = 1700000000 + T.Net.Now / 1000;
	T.C.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), &Fake, T.Net.Now, Unix);
	T.Run(1.0);
	BS_TRUE("faux secret refusé", BSNetTestKit::HasNotice(T.C.Session.TakeNotices(), FBSNetNotice::EKind::Refused, TEXT("bad_rejoin")));
	// A relance son jeu : même machine, nouvelle session, billet du disque
	T.C.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), &Ticket, T.Net.Now, Unix);
	BS_TRUE("retour en partie", T.Until([&T]() { return T.C.Session.GetState() == EBSNetState::Running && !T.C.Session.IsReconnecting(); }, 20.0));
	BS_EQ("sa place", T.C.Session.GetSlot(), 2);
	BS_TRUE("son héros", T.C.Game.LastGo.bResume && T.C.Game.LastGo.Hero.Health > 63.f);
	BS_NEAR("l'horloge de l'équipe", T.C.Game.LastGo.Hero.PlayedS, 721.f, 0.01f);
	BS_EQ("le monde, sans rejouer les apparitions", T.C.Game.QuietSpawns, 1);
	BS_EQ("arrivé après l'ennemi : même teinte", T.C.Game.LookSeen, BSNetTestKit::FTable::LookSent);
	BS_FALSE("présent chez l'hôte", T.Host.Game.Hero(2)->bAbsent);
	BS_PASS;
}

BS_TEST(FBSNetLoadingTest, "BestSlayer.Net.Loading")
{
	BSNetTestKit::FTable T;
	BS_TRUE("salon", T.Gather(2));
	T.B.bLoads = false;   // vivant mais ne finit jamais
	T.Host.Session.Start(9);
	T.Run(60.0);
	BS_TRUE("les signes de vie prolongent l'attente", T.Host.Session.GetState() == EBSNetState::Loading);
	BS_TRUE("pas au-delà de deux délais", T.Until([&T]() { return T.A.Session.GetState() == EBSNetState::Running; }, 40.0));
	BS_TRUE("B renvoyé avec son motif", BSNetTestKit::HasNotice(T.B.Session.TakeNotices(), FBSNetNotice::EKind::Closed, TEXT("ready_timeout")));
	BS_EQ("deux héros", T.Host.Game.Heroes.Num(), 2);
	BSNetTestKit::FGuestPost& Late = T.C;
	Late.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), nullptr, T.Net.Now, 0);
	T.Run(1.0);
	BS_TRUE("pas d'entrée en cours de partie", BSNetTestKit::HasNotice(Late.Session.TakeNotices(), FBSNetNotice::EKind::Refused, TEXT("in_progress")));
	BS_PASS;
}

/** Invité lent, hôte rapide : la partie ne part pas sans lui, et jamais plus tard que la limite de l'hôte. */
BS_TEST(FBSNetSlowGuestTest, "BestSlayer.Net.SlowGuest")
{
	for (const bool bPvp : {false, true})
	{
		BSNetTestKit::FTable T;
		BS_TRUE("salon", T.Gather(2));
		if (bPvp)
		{
			FBSNetOptions O = T.Host.Session.GetLobby().Options;
			O.Mode = FBSNetCatalog::Pvp();
			T.Host.Session.SetOptions(O);
		}
		T.A.VeilTicks = 50 * 60;
		T.Host.Session.Start(9);
		T.Run(48.0);
		BS_TRUE("A charge encore : personne ne joue", T.Host.Session.GetState() == EBSNetState::Loading && T.Host.Game.Loads == 0 && T.B.Session.GetState() == EBSNetState::Loading);
		BS_TRUE("A prêt : la partie part", T.Until([&T]() { return T.A.Session.GetState() == EBSNetState::Running && T.B.Session.GetState() == EBSNetState::Running; }, 5.0));
		BS_FALSE("voile levé avant le départ", T.A.bVeiledStart);
	}

	BSNetTestKit::FTable Stuck;
	BS_TRUE("salon", Stuck.Gather(1));
	Stuck.A.VeilTicks = 300 * 60;
	Stuck.Host.Session.Start(9);
	const int64 From = Stuck.Net.Now;
	BS_TRUE("disque très lent : il joue quand même, sans être renvoyé", Stuck.Until([&Stuck]() { return Stuck.A.Session.GetState() == EBSNetState::Running; }, 89.0));
	BS_TRUE("avant la limite dure", Stuck.A.bVeiledStart && Stuck.Net.Now - From < static_cast<int64>(2000.f * BSNetTestKit::Config().ReadyTimeoutS));
	BS_PASS;
}

/** Le seul invité s'en va pendant le chargement : le salon rouvre, l'hôte ne part pas seul. */
BS_TEST(FBSNetLaunchDroppedTest, "BestSlayer.Net.LaunchDropped")
{
	BSNetTestKit::FTable T;
	BS_TRUE("salon", T.Gather(1));
	T.A.bLoads = false;
	T.Host.Session.Start(9);
	T.Run(1.0);
	BS_TRUE("en attente", T.Host.Session.GetState() == EBSNetState::Loading && T.Host.Game.Loads == 0);
	T.Host.Session.TakeNotices();
	T.A.Session.Leave();
	BS_TRUE("salon rouvert", T.Until([&T]() { return T.Host.Session.GetState() == EBSNetState::Hosting; }, 5.0));
	BS_EQ("arène jamais chargée", T.Host.Game.Loads, 0);
	BS_EQ("salon montré", T.Host.Game.Lobbies, 1);
	BS_TRUE("dit à l'hôte", BSNetTestKit::HasNotice(T.Host.Session.TakeNotices(), FBSNetNotice::EKind::LaunchDropped, TEXT("")));
	BS_EQ("seul dans la liste", T.Host.Session.GetLobby().Players.Num(), 1);
	BS_PASS;
}

/** Le dernier invité, prêt, s'en va pendant que l'hôte charge son arène : pas de partie seul. */
BS_TEST(FBSNetLaunchDroppedLateTest, "BestSlayer.Net.LaunchDroppedLate")
{
	BSNetTestKit::FTable T;
	BS_TRUE("salon", T.Gather(1));
	T.bHostLoads = false;
	T.Host.Session.Start(9);
	BS_TRUE("arène de l'hôte en route", T.Until([&T]() { return T.Host.Game.Loads == 1; }, 5.0));
	T.Host.Session.TakeNotices();
	T.A.Session.Leave();
	T.Run(1.0);
	BS_TRUE("l'hôte charge encore", T.Host.Session.GetState() == EBSNetState::Loading);
	T.Host.Session.ArenaReady(0);
	BS_TRUE("salon rouvert", T.Host.Session.GetState() == EBSNetState::Hosting);
	BS_TRUE("dit à l'hôte", BSNetTestKit::HasNotice(T.Host.Session.TakeNotices(), FBSNetNotice::EKind::LaunchDropped, TEXT("")));
	BS_PASS;
}

BS_TEST(FBSNetPvpSessionTest, "BestSlayer.Net.PvpSession")
{
	BSNetTestKit::FTable T;
	T.Net.DelayMs = 40;
	BS_TRUE("salon", T.Gather(1));
	FBSNetOptions O = T.Host.Session.GetLobby().Options;
	O.Mode = FBSNetCatalog::Pvp();
	T.Host.Session.SetOptions(O);
	T.Host.Session.Start(3);
	BS_TRUE("partie", T.Until([&T]() { return T.A.Session.GetState() == EBSNetState::Running; }, 10.0));
	BS_EQ("quatre héros, bots compris", T.Host.Game.Heroes.Num(), 4);
	T.Run(4.0);
	BS_NEAR("aller-retour mesuré par l'hôte", T.Host.Session.RttOf(2), 100.0, 25.0);
	BS_TRUE("recul accordé", T.Host.Session.Rewind() != nullptr && T.Host.Session.Rewind()->TicksOf(2) > 3);
	BS_TRUE("avance connue de l'invité", T.A.Game.Slot.LeadTicks != FBSNetSlotState::NoLead);
	// Un point montré ne sort pas de l'équipe : l'hôte est Rouge, l'invité (2) Bleu
	FBSNetRequest S;
	S.Kind = FBSNetRequest::EKind::Signal;
	S.Sig.Pos = FVector(3.0, 0.0, 1.0);
	T.A.Session.Request(S);
	S.Sig.Slot = FBSNetSlots::HostSlot;
	T.Host.Session.SendSignal(S.Sig);
	T.Run(0.3);
	BS_EQ("l'hôte ne voit pas le signal adverse", T.Host.Game.Signals.Num(), 0);
	BS_EQ("l'invité non plus", T.A.Game.Signals.Num(), 0);
	T.A.bOn = false;
	T.Run(20.0);
	BS_TRUE("la partie sait qu'un bot doit tenir la place", T.Host.Game.Hero(2)->bAbsent);
	BS_EQ("place gardée", T.Host.Game.Heroes.Num(), 4);
	BS_EQ("ses coups au présent", T.Host.Session.Rewind()->TicksOf(2), 0);
	BS_PASS;
}

/** Parti pendant le chargement : un bot reprend sa place avec le héros que les autres ont déjà assis. */
BS_TEST(FBSNetPvpGhostTest, "BestSlayer.Net.PvpLeaverKeepsHisHero")
{
	BSNetTestKit::FTable T;
	BS_TRUE("salon", T.Gather(2));
	FBSNetOptions O = T.Host.Session.GetLobby().Options;
	O.Mode = FBSNetCatalog::Pvp();
	T.Host.Session.SetOptions(O);
	T.A.bLoads = false;
	T.B.bLoads = false;
	T.Host.Session.Start(3);
	T.Run(1.0);
	const int32 Gone = T.B.Session.GetSlot();
	FString Hero;
	for (const FBSNetPlayer& P : T.Host.Session.GetSetup().Players) { if (P.Slot == Gone) { Hero = P.HeroId; } }
	T.B.Session.Leave();
	T.Run(0.5);
	T.A.bLoads = true;
	BS_TRUE("partie", T.Until([&T]() { return T.A.Session.GetState() == EBSNetState::Running; }, 20.0));
	BS_EQ("quatre héros", T.Host.Game.Heroes.Num(), 4);
	BS_TRUE("le même héros", !Hero.IsEmpty() && T.Host.Game.HeroOf(Gone) == Hero);
	for (const FBSNetPlayer& P : T.Host.Session.GetSetup().Players)
	{
		BS_TRUE("un bot à sa place", P.bBot == (P.Slot != FBSNetSlots::HostSlot && P.Slot != T.A.Session.GetSlot()));
	}
	BS_PASS;
}

BS_TEST(FBSNetHostileTest, "BestSlayer.Net.HostileMessages")
{
	// Octets au hasard sur tous les canaux, avant et après l'entrée : l'hôte ne plante pas, ne change rien et borne tout
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	T.Spawn();
	BSNetTestKit::FRandom Dice(31337);
	const int32 Players = T.Host.Session.GetSlots().All().Num();
	for (int32 I = 0; I < 4000; ++I)
	{
		TArray<uint8> Junk;
		const int32 Size = static_cast<int32>(Dice.Next() % 90u);
		Junk.Add(static_cast<uint8>(I % 60));
		for (int32 K = 0; K < Size; ++K)
		{
			Junk.Add(static_cast<uint8>(Dice.Next() & 0xFFu));
		}
		T.A.Link.Send(IBSNetTransport::HostPeer, static_cast<EBSNetChannel>(I % 3), Junk);
		if (I % 8 == 0)
		{
			// L'invité aussi reçoit n'importe quoi, sans passer par la liaison
			T.B.Session.OnPeerMessage(IBSNetTransport::HostPeer, static_cast<EBSNetChannel>(I % 3), Junk.Num() > 0 && Junk[0] != 34 && Junk[0] != 33 ? Junk : TArray<uint8>());
			T.Step();
		}
	}
	T.Run(2.0);
	BS_EQ("personne de plus ni de moins", T.Host.Session.GetSlots().All().Num(), Players);
	BS_TRUE("l'hôte joue", T.Host.Session.GetState() == EBSNetState::Running);
	BS_TRUE("messages écartés comptés", T.Host.Session.Counters.Malformed + T.Host.Session.Counters.RateLimited > 100);
	TArray<uint8> Noise;
	for (int32 I = 0; I < 3000; ++I)
	{
		Noise.Reset();
		for (int32 K = static_cast<int32>(Dice.Next() % 1300u); K > 0; --K)
		{
			Noise.Add(static_cast<uint8>(Dice.Next() & 0xFFu));
		}
		T.Host.Link.Receive(I % 2 == 0 ? FString(TEXT("6.6.6.6:666")) : T.A.Port.Address, Noise, T.Net.Now);
	}
	T.Run(1.0);
	BS_TRUE("bruit sur la prise sans effet", T.A.Session.GetState() == EBSNetState::Running && !T.A.Session.IsReconnecting());
	BS_PASS;
}

#endif
