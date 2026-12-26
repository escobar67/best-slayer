// Départs, coupures et retours : ce que chacun garde, ce qui lui est redit, et ce qui ne doit pas se rejouer.

#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
#include "Net/BSNetBossFx.h"
#include "Net/BSNetWire.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetResumeTestImpl
{
	FBSNetCard Card(const TCHAR* Id)
	{
		FBSNetCard C;
		C.Id = FString(Id);
		return C;
	}
}

BS_TEST(FBSNetStatusTripTest, "BestSlayer.Net.StatusTrip")
{
	// Chaque champ a une valeur à lui : un décalage d'un rang se verrait
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(1));
	FBSNetStatus S;
	S.Phase = 2;
	S.Wave = 7;
	S.FinalWave = 21;
	S.Kills = 143;
	S.Streak = 5;
	S.Countdown = 11;
	S.bFinalBoss = true;
	S.Alive = 38;
	S.WaveLeft = 42;
	S.Escort = 73;
	S.bEscorted = true;
	S.Clock = 754;
	S.Special = FString(TEXT("Ruée"));
	T.Host.Session.World()->SetStatus(S.Values(), S.Special);
	T.Run(0.5);
	const FBSNetStatus& G = T.A.Game.Status;
	BS_TRUE("en direct", G.Phase == 2 && G.Wave == 7 && G.FinalWave == 21 && G.Kills == 143 && G.Streak == 5 && G.Countdown == 11 && G.bFinalBoss && G.Alive == 38);
	BS_TRUE("vague et convoi en direct", G.Clock == 754 && G.WaveLeft == 42 && G.Escort == 73 && G.bEscorted && G.Special == S.Special);
	T.A.Game.Status = FBSNetStatus();
	T.A.Session.SimulateCut();
	BS_TRUE("reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 30.0));
	BS_TRUE("dans l'image", G.Phase == 2 && G.Wave == 7 && G.Kills == 143 && G.Alive == 38);
	BS_TRUE("vague et convoi dans l'image", G.Clock == 754 && G.WaveLeft == 42 && G.Escort == 73 && G.bEscorted && G.Special == S.Special);
	S.Special = FString();
	T.Host.Session.World()->SetStatus(S.Values(), S.Special);
	T.Run(0.5);
	BS_TRUE("le nom seul change", G.Special.IsEmpty() && G.WaveLeft == 42);
	const FBSNetStatus Wild = S;
	S.Wave = -5;
	S.FinalWave = 2000000000;
	FBSNetEvent Odd(EBSNetEvent::Status);
	Odd.Int(1);
	for (const int32 V : S.Values()) { Odd.Int(V); }
	Odd.Text(FString());
	FBSNetStatus Kept;
	BS_TRUE("valeurs folles ramenées", FBSNetStatus::FromEvent(Odd, Kept) && Kept.Wave == 0 && Kept.FinalWave == 999 && Kept.Kills == Wild.Kills);
	FBSNetStatus Bad;
	BS_FALSE("incomplet refusé", FBSNetStatus::FromEvent(FBSNetEvent(EBSNetEvent::Status).Int(1).Int(2), Bad));
	BS_PASS;
}

BS_TEST(FBSNetOverflowTest, "BestSlayer.Net.FullPurseSaid")
{
	// Bourse pleine : l'XP reçue à la place se dit à son joueur, y compris quand son héros est prédit
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(1));
	T.Host.Session.World()->Push(FBSNetEvent(EBSNetEvent::Hero).Int(T.A.Session.GetSlot()).Int(static_cast<int32>(EBSNetHeroAct::Overflow)).Int(24));
	T.Run(0.5);
	BS_EQ("une fois", T.A.Game.OverflowXp, 24);
	BS_PASS;
}

BS_TEST(FBSNetGhostTest, "BestSlayer.Net.LeaveWhileHostLoads")
{
	BSNetTestKit::FTable T;
	BS_TRUE("salon", T.Gather(2));
	T.bHostLoads = false;
	T.Host.Session.Start(9);
	BS_TRUE("arène de l'hôte en cours", T.Until([&T]() { return T.Host.Game.Loads > 0; }, 20.0));
	BS_EQ("trois héros assis", T.Host.Game.Heroes.Num(), 3);
	T.B.Session.Leave();
	T.Run(0.5);
	T.bHostLoads = true;
	BS_TRUE("A joue", T.Until([&T]() { return T.A.Session.GetState() == EBSNetState::Running; }, 20.0));
	BS_EQ("le héros sans joueur est retiré", T.Host.Game.Left, 1);
	BS_EQ("deux héros en jeu", T.Host.Game.Heroes.Num(), 2);
	BS_EQ("et annoncés", T.A.Game.LastGo.Slots.Num(), 2);
	BS_PASS;
}

BS_TEST(FBSNetLeaveTest, "BestSlayer.Net.LeaveOrCut")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	T.A.Session.SimulateCut();
	T.Run(0.1);
	BS_EQ("coupure : la place attend", T.Host.Game.Left, 0);
	BS_TRUE("absent", T.Host.Game.Hero(2)->bAbsent);
	BS_TRUE("reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 30.0));
	T.A.Session.Leave();
	T.Run(0.3);
	BS_EQ("départ voulu : place rendue tout de suite", T.Host.Game.Left, 1);
	BS_TRUE("dit à l'hôte", BSNetTestKit::HasNotice(T.Host.Session.TakeNotices(), FBSNetNotice::EKind::PlayerLeft, TEXT("left")));
	BS_FALSE("plus de billet", T.A.Game.bTicket);

	// Le jeu de l'hôte se ferme sans avoir pu prévenir la session : seul l'adieu de la liaison arrive
	T.Host.Link.Close();
	T.Run(0.3);
	BS_TRUE("B n'attend pas une minute", T.B.Session.GetState() == EBSNetState::Offline);
	BS_EQ("ses gains sont soldés une fois", T.B.Game.Settled, 1);
	BS_TRUE("motif", BSNetTestKit::HasNotice(T.B.Session.TakeNotices(), FBSNetNotice::EKind::Closed, TEXT("host_left")));
	BS_PASS;
}

BS_TEST(FBSNetEndWhileLoadingTest, "BestSlayer.Net.EndWhileRejoining")
{
	// A relance son jeu et charge l'arène ; la partie finit avant qu'il soit prêt
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	T.Run(7.0);
	const FBSNetTicket Ticket = T.A.Game.Ticket;
	T.A.bOn = false;
	T.Run(17.0);
	T.C.bLoads = false;
	T.C.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), &Ticket, T.Net.Now, 1700000000 + T.Net.Now / 1000);
	BS_TRUE("arène en cours", T.Until([&T]() { return T.C.Session.GetState() == EBSNetState::Loading; }, 20.0));
	FBSNetEnded End;
	End.Result = FBSNetEnded::EResult::Won;
	T.Host.Session.MatchEnded(End);
	T.Run(1.0);
	BS_TRUE("au salon, pas bloqué", T.C.Session.GetState() == EBSNetState::Lobby);
	BS_TRUE("résultat reçu, une seule fois", T.C.Game.Ends == 1 && T.C.Game.Lobbies == 1);
	BS_FALSE("billet soldé", T.C.Game.bTicket);
	T.C.bLoads = true;
	BS_TRUE("il joue la suivante", T.Host.Session.Start(5) && T.Until([&T]() { return T.C.Session.GetState() == EBSNetState::Running; }, 20.0));
	BS_PASS;
}

/** Jeu relancé en pleine partie : son héros reste absent, donc épargné, tant que son voile n'est pas levé. */
BS_TEST(FBSNetSlowReturnTest, "BestSlayer.Net.SlowReturn")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	T.Run(7.0);
	const FBSNetTicket Ticket = T.A.Game.Ticket;
	T.A.bOn = false;
	T.Run(17.0);
	T.C.VeilTicks = 40 * 60;
	T.C.Session.Join(FString(TEXT("10.0.0.1")), FString(TEXT("severe")), &Ticket, T.Net.Now, 1700000000 + T.Net.Now / 1000);
	BS_TRUE("arène en cours", T.Until([&T]() { return T.C.Session.GetState() == EBSNetState::Loading; }, 20.0));
	T.Run(38.0);
	BS_TRUE("sous son voile : toujours absent, la partie des autres continue",
		T.C.Session.GetState() == EBSNetState::Loading && T.Host.Game.Hero(2)->bAbsent && T.B.Session.GetState() == EBSNetState::Running);
	BS_TRUE("voile levé : il revient", T.Until([&T]() { return T.C.Session.GetState() == EBSNetState::Running && !T.C.Session.IsReconnecting(); }, 6.0));
	BS_FALSE("il voit le jeu en revenant", T.C.bVeiledStart);
	BS_FALSE("son héros est de nouveau là", T.Host.Game.Hero(2)->bAbsent);
	BS_PASS;
}

BS_TEST(FBSNetLateReturnTest, "BestSlayer.Net.LateReturn")
{
	// Câble débranché pendant que l'hôte finit la partie et en lance une autre : le vrai motif, et ses gains
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	T.Net.Unplugged = T.A.Port.Address;
	T.Run(17.0);
	T.Host.Session.MatchEnded(FBSNetEnded());
	T.Run(0.5);
	BS_TRUE("nouvelle partie sans lui", T.Host.Session.Start(5) && T.Until([&T]() { return T.B.Session.GetState() == EBSNetState::Running; }, 20.0));
	BS_TRUE("il rappelle encore", T.A.Session.IsReconnecting());
	T.Net.Unplugged = FString();
	BS_TRUE("refusé", T.Until([&T]() { return T.A.Session.GetState() == EBSNetState::Offline; }, 20.0));
	const TArray<FBSNetNotice> Told = T.A.Session.TakeNotices();
	BS_TRUE("vrai motif", BSNetTestKit::HasNotice(Told, FBSNetNotice::EKind::Refused, TEXT("bad_rejoin")));
	BS_FALSE("pas « l'hôte est parti »", BSNetTestKit::HasNotice(Told, FBSNetNotice::EKind::Closed, TEXT("host_left")));
	BS_EQ("gains gardés, une fois", T.A.Game.Settled, 1);
	BS_PASS;
}

BS_TEST(FBSNetResumeStateTest, "BestSlayer.Net.ResumeState")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	const int32 Kept = T.Spawn();
	const int32 Lost = T.Spawn();
	T.Run(1.0);
	T.Host.Game.Shop.Prompt = FString(TEXT("Parler au Marchand"));
	T.Host.Game.Shop.bPromptActs = true;
	BSNetTestKit::FHostGame::FHeroNow* Hero = T.Host.Game.Hero(2);
	Hero->Offer = BSNetTestKit::FHostGame::MakeOffer(7, TEXT("alpha"));
	Hero->bOffer = true;

	// Il a choisi, mais la réponse est restée sur l'ancienne liaison
	T.A.Session.SimulateCut();
	T.Run(0.1);
	T.Host.Game.Taken.Add(FString(TEXT("alpha")));
	Hero->Offer = BSNetTestKit::FHostGame::MakeOffer(8, TEXT("beta"));
	T.Host.Game.Enemies.RemoveAll([Lost](int32 Id) { return Id == Lost; });
	T.Host.Session.World()->Kill(Lost, -1, EBSNetKill::Hit);
	T.Host.Session.World()->Remove(Lost);
	FBSNetZone Zone;
	Zone.Boss = Kept;
	Zone.Id = 3;
	T.Host.Session.World()->SetLasting({ Zone.ToEvent(),
		FBSNetEvent(EBSNetEvent::Match).Text(TEXT("mue")).Text(TEXT("1:28:105,-3,31")).Flag(true).Num(12.0).Vec(FVector(0.0, 0.0, 0.0)) });
	const int32 Quiet = T.A.Game.QuietSpawns;
	const int32 Live = T.A.Game.LiveSpawns;
	BS_TRUE("reprise", T.Until([&T]() { return !T.A.Session.IsReconnecting(); }, 30.0));
	T.Run(0.5);
	BS_TRUE("objet manqué redonné", T.A.Game.FreshLists == 1 && T.A.Game.Items.Num() == 1 && T.A.Game.Items[0].Id == FString(TEXT("alpha")));
	BS_EQ("offre encore ouverte", T.A.Game.Offer.Id, 8);
	BS_TRUE("ce qu'il a à portée", T.A.Game.Shops > 0 && T.A.Game.Shop.bPromptActs);
	BS_TRUE("l'ennemi connu n'est ni refait ni oublié", T.A.Game.Alive.Num() == 1 && T.A.Game.Alive[0] == Kept
		&& T.A.Game.QuietSpawns == Quiet && T.A.Game.LiveSpawns == Live);
	BS_EQ("celui mort pendant l'absence s'efface sans mourir à l'écran", T.A.Game.Forgotten, 1);
	BS_EQ("aucune mort jouée", T.A.Game.Kills, 0);
	BS_EQ("zone en cours dans l'image", T.A.Game.QuietFx, 1);
	BS_TRUE("pièges de l'arène dans l'image", T.A.Game.QuietTraps == FString(TEXT("1:28:105,-3,31")));
	BS_EQ("aucune image de secours", T.A.World.Counters.HashDiff, 0);
	T.Host.Session.ItemsChanged(2);
	T.Run(0.3);
	BS_TRUE("liste courante : les offres restent", T.A.Game.ItemLists == 2 && T.A.Game.FreshLists == 1);
	BS_EQ("rien pour B", T.B.Game.ItemLists, 0);
	BS_PASS;
}

BS_TEST(FBSNetWindupTest, "BestSlayer.Net.BossWindup")
{
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(1));
	const int32 Boss = T.Spawn();
	FBSNetReplicator* R = T.Host.Session.World();
	R->SetBoss(Boss, 1, FString(TEXT("slam")), 0.f);
	T.Run(0.3);
	BS_TRUE("annoncée sans durée", T.A.Game.BossAttack == FString(TEXT("slam")) && T.A.Game.BossWindup == 0.f);
	R->SetBoss(Boss, 1, FString(TEXT("slam")), 1.25f);
	T.Run(0.3);
	BS_NEAR("puis sa durée, une fois connue", T.A.Game.BossWindup, 1.25, 0.01);
	BS_PASS;
}

BS_TEST(FBSNetCardsTest, "BestSlayer.Net.CardsAndShop")
{
	using BSNetResumeTestImpl::Card;
	const TArray<FBSNetCard> Items = { Card(TEXT("a")), Card(TEXT("a")), Card(TEXT("b")), Card(TEXT("c")) };
	const TArray<FBSNetCard> Missing = BSNetCards::Missing({ FString(TEXT("c")), FString(TEXT("a")) }, Items);
	BS_TRUE("exemplaire par exemplaire", Missing.Num() == 2 && Missing[0].Id == FString(TEXT("a")) && Missing[1].Id == FString(TEXT("b")));
	BS_EQ("rien ne manque", BSNetCards::Missing({ FString(TEXT("a")), FString(TEXT("a")), FString(TEXT("b")), FString(TEXT("c")) }, Items).Num(), 0);

	FBSNetShop Shop;
	Shop.Prompt = FString(TEXT("Acheter"));
	Shop.bPromptActs = true;
	Shop.bOpen = true;
	FBSNetShop::FItem Item;
	Item.Card = Card(TEXT("blade"));
	Item.Card.bAltered = true;
	Item.Card.Name = FString(TEXT("Lame"));
	FBSNetCard::FStat Line;
	Line.Key = FString(TEXT("hp_pct"));
	Line.Value = -0.12f;
	Item.Card.Stats.Add(Line);
	Item.Price = 45;
	Item.Curse = FString(TEXT("Fragile"));
	Item.Pitch = FString(TEXT("Une affaire."));
	Item.Discount = 45;
	Shop.Stock.Add(Item);
	FBSNetWriter W;
	Shop.Write(W);
	FBSNetReader Reader(W.Bytes);
	FBSNetShop Back;
	BS_TRUE("étal relu", Back.Read(Reader) && Reader.Done() && Back == Shop);
	BS_TRUE("carte changée relue en entier", Back.Stock[0].Card.bAltered && Back.Stock[0].Card.Stats.Num() == 1 && Back.Stock[0].Card.Stats[0].Value < -0.11f);
	BS_EQ("remise relue", Back.Stock[0].Discount, 45);
	Back.Stock[0].Discount = 20;
	BS_FALSE("une remise change l'étal", Back == Shop);
	Back.Stock[0].Discount = 45;
	Back.Stock[0].bSold = true;
	BS_FALSE("une vente change l'étal", Back == Shop);
	BS_PASS;
}

BS_TEST(FBSNetForgeStateTest, "BestSlayer.Net.ForgeState")
{
	FBSNetSlotState State;
	State.bForgeOpen = true;
	State.Forged.Tracks.Add({ FString(TEXT("portee")), 2 });
	State.Forged.Mutations.Add(FString(TEXT("tranchant")));
	State.Forged.Enchants.Add({ FString(TEXT("lame")), FString(TEXT("foudre")), FString(TEXT("rare")) });
	FBSForgeSnapshot::FOffer Offer;
	Offer.ItemId = FString(TEXT("coeur"));
	Offer.Choices = { FString(TEXT("echo")), FString(TEXT("braise")) };
	State.Forged.Offers.Add(Offer);
	State.Forged.Rerolls = 4;
	State.Forged.Debts = 2;
	State.Forged.Burned.Add(FString(TEXT("cadence_commun")));
	State.Forged.Gifts.Add(FString(TEXT("geste_braise_cadence")));
	BS_EQ("seule la forge a changé", State.Changed(FBSNetSlotState()), static_cast<int32>(FBSNetSlotState::Forge));
	FBSNetWriter W;
	State.Write(W, FBSNetSlotState::Forge);
	FBSNetReader Reader(W.Bytes);
	FBSNetSlotState Back;
	int32 Groups = 0;
	Back.Read(Reader, Groups);
	BS_TRUE("forge relue", Groups == FBSNetSlotState::Forge && Back.bForgeOpen && Back.Changed(State) == 0);
	BS_TRUE("propositions gardées dans l'ordre", Back.Forged.Offers[0].Choices.Num() == 2 && Back.Forged.Offers[0].Choices[1] == FString(TEXT("braise")));
	Back.Forged.Tracks[0].Rank = 3;
	BS_EQ("un rang de plus repart", Back.Changed(State), static_cast<int32>(FBSNetSlotState::Forge));
	BS_TRUE("braises, dettes et relances relues", Back.Forged.Rerolls == 4 && Back.Forged.Debts == 2 && Back.Forged.Burned.Num() == 1 && Back.Forged.Burned[0] == State.Forged.Burned[0] && Back.Forged.Gifts.Num() == 1 && Back.Forged.Gifts[0] == State.Forged.Gifts[0]);
	FBSNetSlotState Burnt = State;
	Burnt.Forged.Burned.Add(FString(TEXT("lame_affutee")));
	BS_EQ("un objet brûlé de plus repart", Burnt.Changed(State), static_cast<int32>(FBSNetSlotState::Forge));

	// Un message coupé ne laisse jamais une forge à moitié lue
	TArray<uint8> Cut = W.Bytes;
	Cut.RemoveAt(Cut.Num() - 1);
	FBSNetReader Short(Cut);
	FBSNetSlotState Kept;
	Kept.Read(Short, Groups);
	BS_TRUE("message coupé : rien ne change", Groups == 0 && !Kept.bForgeOpen && Kept.Forged.Tracks.Num() == 0);
	BS_PASS;
}

BS_TEST(FBSNetResumeWhisperTest, "BestSlayer.Net.Resume.Whisper")
{
	const FBSNetWhisper All = FBSNetWhisper::From(FBSNetWhisper().ToText());
	BS_TRUE("grande annonce pour tous", All.bBig && All.Slot == 0 && All.IsFor(1) && All.IsFor(4) && All.Cue.IsEmpty());
	FBSNetWhisper One;
	One.Slot = 3;
	One.bBig = false;
	One.Cue = FString(TEXT("item_gain"));
	const FBSNetWhisper Back = FBSNetWhisper::From(One.ToText());
	BS_TRUE("achat : au joueur 3, en petit, avec son son", !Back.bBig && Back.Slot == 3 && Back.Cue == One.Cue);
	BS_TRUE("les autres ne le voient pas", Back.IsFor(3) && !Back.IsFor(2) && !Back.IsFor(1));
	One.bBig = true;
	One.Cue = FString();
	BS_TRUE("réplique de boss à un seul", FBSNetWhisper::From(One.ToText()).bBig && !FBSNetWhisper::From(One.ToText()).IsFor(2));
	One.Rank = 4;
	One.Cue = FString(TEXT("boss.vocal"));
	const FBSNetWhisper Voice = FBSNetWhisper::From(One.ToText());
	BS_TRUE("le rang de l'annonce voyage avec elle", Voice.Rank == 4 && Voice.Cue == One.Cue && Voice.Slot == 3 && All.Rank == FBSNetWhisper::RankEvent);
	FBSNetWhisper Rage;
	Rage.Rank = 3;
	BS_TRUE("rage du boss, à toute l'équipe", FBSNetWhisper::From(Rage.ToText()).Rank == 3 && FBSNetWhisper::From(Rage.ToText()).IsFor(4) && FBSNetWhisper::From(Rage.ToText()).Cue.IsEmpty());
	// Texte abîmé : jamais de perte d'une annonce de partie
	for (const TCHAR* Bad : { TEXT(""), TEXT("small"), TEXT("small:"), TEXT("small:x:"), TEXT("big:3"), TEXT("other") })
	{
		BS_TRUE("texte inconnu : pour tous", FBSNetWhisper::From(FString(Bad)).IsFor(2) && FBSNetWhisper::From(FString(Bad)).bBig);
	}
	BS_PASS;
}

#endif
