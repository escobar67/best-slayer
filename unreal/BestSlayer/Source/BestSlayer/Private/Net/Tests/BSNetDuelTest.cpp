// Débordement en ligne : une partie entière chez l'hôte, suivie par un invité à travers les vrais octets du réseau.

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../PvP/Tests/BSPvpItemsKit.h"
#include "../../PvP/Tests/BSPvpMatchUtil.h"
#include "BSNetTestKit.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetEvents.h"
#include "Net/BSNetHurtTale.h"
#include "Net/BSNetTime.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetHandshake.h"
#include "Net/BSNetPvpMirror.h"
#include "Net/BSNetWire.h"
#include "PvP/BSPvpAuras.h"
#include "PvP/BSPvpHud.h"

namespace BSNetDuelTests
{
	using namespace BSPvpMatchUtil;

	/** Un hôte, un invité, et entre les deux Delay ticks de trajet et d'affichage. */
	struct FOnline
	{
		FWorld Host;
		FBSPvpMatch Guest;
		int32 Delay;
		int64 Tick = 0;
		TArray<uint8> Key;
		struct FMail { int64 At = 0; TArray<uint8> State; TArray<FBSNetEvent> Facts; };
		TArray<FMail> Mails;
		TArray<FBSPvpEvent> Heard;
		TArray<int64> HeardAt;
		TArray<int64> HostBreach;
		TArray<int64> GuestBreach;
		int32 Sent = 0;
		int32 Largest = 0;
		int32 Bad = 0;
		int32 Read = 0;

		explicit FOnline(const FBSPvpMatchSetup& Setup, int32 InDelay = 9) : Host(Setup), Guest(Setup), Delay(InDelay) {}

		/** Un tick de l'hôte, puis ce que l'invité affiche à cet instant. */
		void Step()
		{
			++Tick;
			const bool bOpen = Host.Match.Breach().bOpen;
			Host.Run(Dt);
			Host.Flush(); // une partie décidée ne joue plus de tick, mais raconte sa fin
			if (Host.Match.Breach().bOpen != bOpen) { HostBreach.Add(Tick); }
			FMail Mail;
			Mail.At = Tick + Delay;
			for (int32 I = Read; I < Host.Log.Num(); ++I)
			{
				if (!FBSPvpMatch::IsTold(Host.Log[I].Type)) { continue; }
				const FBSNetEvent Fact = BSNetPvpMirror::Fact(Host.Log[I]);
				if (!BSNetEvents::Valid(Fact)) { ++Bad; }
				Mail.Facts.Add(Fact);
			}
			Read = Host.Log.Num();
			if (Tick % 6 == 0 || Host.Match.IsFinished())
			{
				const FBSPvpMirrorState Now = Host.Match.ReadMirror(Tick);
				const TArray<uint8> Fresh = BSNetPvpMirror::KeyOf(Now);
				bool bSame = Fresh.Num() == Key.Num();
				for (int32 I = 0; bSame && I < Key.Num(); ++I) { bSame = Fresh[I] == Key[I]; }
				if (!bSame)
				{
					Key = Fresh;
					Mail.State = BSNetPvpMirror::Encode(Now);
					Largest = FMath::Max(Largest, Mail.State.Num());
					++Sent;
				}
			}
			Mails.Add(Mail);
			while (Mails.Num() > 0 && Mails[0].At <= Tick)
			{
				if (Mails[0].State.Num() > 0)
				{
					FBSPvpMirrorState Told;
					if (BSNetPvpMirror::Decode(Mails[0].State, Told)) { Guest.FollowMirror(Told); }
					else { ++Bad; }
				}
				for (const FBSNetEvent& Fact : Mails[0].Facts)
				{
					FBSPvpEvent E;
					if (BSNetPvpMirror::ReadFact(Fact, E)) { Guest.HearFact(E); }
					else { ++Bad; }
				}
				Mails.RemoveAt(0);
			}
			if (!Guest.IsMirror()) { return; }
			Guest.SetHeroes(Host.Heroes);
			Guest.GlideTo(static_cast<double>(Tick - Delay));
			for (const FBSPvpEvent& E : Guest.TakeEvents())
			{
				Heard.Add(E);
				HeardAt.Add(Tick);
				if (E.Type == EBSPvpEventType::BreachesChanged && (GuestBreach.Num() % 2 == 0) == E.bOn) { GuestBreach.Add(Tick); }
			}
		}
		void Run(float Seconds)
		{
			for (int32 I = 0; I < FMath::RoundToInt(Seconds * 60.f); ++I) { Step(); }
		}
		int32 HeardCount(EBSPvpEventType Type) const
		{
			int32 N = 0;
			for (const FBSPvpEvent& E : Heard) { N += E.Type == Type ? 1 : 0; }
			return N;
		}
	};
}

BS_TEST(FBSNetDuelFollow, "BestSlayer.NetDuel.GuestSeesTheMatch")
{
	using namespace BSNetDuelTests;
	FOnline Net(Setup(100.f));
	for (int32 I = 0; I < 120; ++I)
	{
		Net.Run(1.f);
		Net.Host.Clear(EBSPvpTeam::Rouge, 1);
		if (I % 2 == 0) { Net.Host.Clear(EBSPvpTeam::Bleu, 2); }
		if (I == 40) { Net.Host.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("pack"), FString(), 1); }
		if (I == 60) { Net.Host.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("curse_fog"), FString(), 1); }
		if (I == 90) { Net.Host.Match.RequestSend(EBSPvpTeam::Rouge, TEXT("gift"), FString(), 1); }
	}
	// Le temps que le dernier état arrive
	Net.Run(0.5f);
	const FBSPvpMatch& Host = Net.Host.Match;
	const FBSPvpMatch& Guest = Net.Guest;
	BS_EQ("aucun paquet refusé", Net.Bad, 0);
	BS_TRUE("paquets petits", Net.Largest < 500);
	BS_NEAR("horloge en retard de l'affichage seulement", Host.Clock() - Guest.Clock(), Net.Delay / 60.0, 0.002);
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		BS_NEAR("Fanal", Guest.FanalHealth(Team), Host.FanalHealth(Team), 1.f);
		BS_EQ("vague", Guest.WaveOf(Team), Host.WaveOf(Team));
		BS_NEAR("Rancune", Guest.RancuneOf(Team), Host.RancuneOf(Team), 3.f);
		const TArray<FBSPvpMenuEntry> Mine = Host.Menu(Team);
		const TArray<FBSPvpMenuEntry> Theirs = Guest.Menu(Team);
		BS_EQ("menu", Theirs.Num(), Mine.Num());
		for (int32 K = 0; K < Mine.Num(); ++K)
		{
			BS_TRUE("même envoi", Mine[K].Kind == Theirs[K].Kind);
			BS_EQ("même prix", Theirs[K].Price, Mine[K].Price);
			BS_EQ("mêmes monstres", Theirs[K].Units, Mine[K].Units);
			BS_NEAR("même recharge", Theirs[K].CooldownLeft, Mine[K].CooldownLeft, 0.25f);
		}
	}
	BS_EQ("deux bascules de Brèche", Net.HostBreach.Num(), 2);
	BS_EQ("vues aussi chez l'invité", Net.GuestBreach.Num(), 2);
	for (int32 I = 0; I < 2; ++I)
	{
		BS_TRUE("au tick près, une fois le retard d'affichage retiré", FMath::Abs(static_cast<float>(Net.GuestBreach[I] - Net.HostBreach[I] - Net.Delay)) <= 1.f);
	}
	const EBSPvpEventType Told[] = { EBSPvpEventType::WaveStarted, EBSPvpEventType::SendLaunched, EBSPvpEventType::CurseChanged, EBSPvpEventType::GiftDropped,
		EBSPvpEventType::MonsterAnnounced };
	for (const EBSPvpEventType Type : Told)
	{
		BS_TRUE("il s'est passé quelque chose", Net.Host.Count(Type) > 0);
		BS_TRUE("entendu une fois chacun", Net.HeardCount(Type) >= Net.Host.Count(Type) - 3 && Net.HeardCount(Type) <= Net.Host.Count(Type));
	}
	BS_EQ("l'arrivée d'un monstre n'est pas racontée deux fois", Net.HeardCount(EBSPvpEventType::MonsterArrived), 0);
	BS_PASS;
}

BS_TEST(FBSNetDuelMiniboss, "BestSlayer.NetDuel.MinibossKeepsItsColumn")
{
	// Le mini-boss arrive dans sa colonne : ni l'hôte ni l'invité ne posent de repère de monstre par-dessus
	FBSPvpEvent Said;
	Said.Type = EBSPvpEventType::MonsterAnnounced;
	Said.Monster.Id = 7;
	Said.Monster.Sender = EBSPvpTeam::Bleu;
	for (const bool bMini : { true, false })
	{
		Said.Monster.bSent = true;
		Said.Monster.bMiniboss = bMini;
		Said.Monster.bNoPool = bMini;
		FBSPvpEvent Heard;
		BS_TRUE("annonce relue", BSNetPvpMirror::ReadFact(BSNetPvpMirror::Fact(Said), Heard));
		BS_TRUE("colonne seule pour le mini-boss", Heard.Monster.bNoPool == bMini && Heard.Monster.bMiniboss == bMini);
		BS_TRUE("signe de l'envoyeur", Heard.Monster.bSent && Heard.Monster.Sender == EBSPvpTeam::Bleu);
	}
	BS_PASS;
}

BS_TEST(FBSNetDuelItems, "BestSlayer.NetDuel.ObjetsRacontes")
{
	// Un objet de duel pris ou en action se dit en entier à l'invité ; un ancien jeu, lui, est refusé à l'entrée
	FBSPvpEvent Said;
	Said.Type = EBSPvpEventType::ItemMoment;
	Said.Slot = 3;
	Said.Team = EBSPvpTeam::Rouge;
	Said.Id = 2;
	Said.Kind = TEXT("pas_fossoyeur");
	Said.Text = TEXT("slow");
	Said.Amount = 1.2f;
	Said.Extra = -4.5f;
	Said.Extra2 = 7.25f;
	Said.At = FVector2D(3.0, -2.0);
	for (const EBSPvpEventType Type : { EBSPvpEventType::ItemMoment, EBSPvpEventType::ItemTaken })
	{
		Said.Type = Type;
		FBSPvpEvent Heard;
		BS_TRUE("relu", FBSPvpMatch::IsTold(Type) && BSNetPvpMirror::ReadFact(BSNetPvpMirror::Fact(Said), Heard));
		BS_TRUE("porteur, victime, objet, moment", Heard.Type == Type && Heard.Slot == 3 && Heard.Id == 2 && Heard.Kind == Said.Kind && Heard.Text == Said.Text);
		BS_NEAR("durée", Heard.Amount, 1.2, 1e-2);
		BS_NEAR("arrivée du trait", Heard.Extra2, 7.25, 1e-2);
		BS_FALSE("un moment passé ne se redit pas à qui revient", BSNetPvpMirror::IsRecall(Heard));
		FBSPvpEvent Again = Said;
		Again.bOn = true;
		Again.Count = 2;
		BS_TRUE("un état encore porté, si", BSNetPvpMirror::ReadFact(BSNetPvpMirror::Fact(Again), Heard) && BSNetPvpMirror::IsRecall(Heard) && Heard.Count == 2 && Heard.Id == 2);
	}
	Said.Type = EBSPvpEventType::HeroDown;
	Said.bOn = true;
	BS_FALSE("rien d'autre ne passe pour un rappel", BSNetPvpMirror::IsRecall(Said));
	BS_TRUE("version du réseau", FBSNetBuild::ProtocolVersion >= 113);
	BS_PASS;
}

BS_TEST(FBSNetDuelItemsBack, "BestSlayer.NetDuel.ObjetsApresCoupure")
{
	// Trajet complet : vrais objets chez l'hôte, vraie coupure, vraie image du monde ; à la fin, les deux postes montrent la même chose
	constexpr float Dt = 1.f / 60.f;
	BSNetTestKit::FTable T;
	BS_TRUE("partie", T.Play(2));
	BSPvpItemsKit::FStage S;
	FBSPvpAuras Host, Guest;
	const FBSPvpCards Cards = BSPvpItemsKit::Cards();
	BSPvpMatchUtil::FWorld World(BSPvpMatchUtil::Setup(0.f));
	FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), FBSMenuTexts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
	FBSPvpHudFrame Frame;
	Frame.LocalSlot = 1;
	for (int32 Slot = 1; Slot <= 4; ++Slot) { Frame.Players.Add({Slot, FString(TEXT("J")) + FString::FromInt(Slot), false, {}}); }
	Frame.Cards = &Cards;
	int32 Told = 0, Read = 0;
	const auto Tell = [&](const FBSPvpEvent& E)
	{
		Host.Hear(E);
		T.Host.Session.World()->Push(BSNetPvpMirror::Fact(E));
	};
	const auto Take = [&](int32 Slot, const TCHAR* Item)
	{
		S.Items.Take(Slot, Item);
		FBSPvpEvent E;
		E.Type = EBSPvpEventType::ItemTaken;
		E.Slot = Slot;
		E.Team = BSPvpTeams::ForSlot(Slot);
		E.Kind = Item;
		E.Count = S.Items.Count(Slot, Item);
		Tell(E);
	};
	const auto Run = [&](float Seconds)
	{
		for (int32 I = 0; I < FMath::RoundToInt(Seconds * 60.f); ++I)
		{
			S.Run(1);
			for (; Told < S.Host.Events.Num(); ++Told) { Tell(S.Host.Events[Told]); }
			// Ce que FBSNetHostWorld::PublishLasting redit à chaque tick
			TArray<FBSPvpEvent> Recall;
			for (int32 Slot = 1; Slot <= 4; ++Slot) { FBSPvpAuras::RecallItems(Slot, S.Items.OwnedBy(Slot), Recall); }
			Host.Recall(Recall);
			TArray<FBSNetEvent> Lasting;
			for (const FBSPvpEvent& E : Recall) { Lasting.Add(BSNetPvpMirror::Fact(E)); }
			T.Host.Session.World()->SetLasting(Lasting);
			T.Step();
			TArray<FBSPvpEvent> News;
			for (; Read < T.A.Game.Duel.Num(); ++Read)
			{
				FBSPvpEvent E;
				if (!BSNetPvpMirror::ReadFact(T.A.Game.Duel[Read], E)) { continue; }
				Guest.Hear(E);
				News.Add(E);
			}
			Host.Step(Dt);
			Guest.Step(Dt);
			Hud.Update(Dt, World.Match, News, Frame);
		}
	};
	const auto Same = [&]()
	{
		if (Host.List().Num() != Guest.List().Num()) { return false; }
		for (const FBSPvpAuras::FAura& A : Host.List())
		{
			const FBSPvpAuras::FAura* B = Guest.List().FindByPredicate([&A](const FBSPvpAuras::FAura& X) { return X.Slot == A.Slot && X.Kind == A.Kind; });
			if (!B || B->By != A.By || !(B->Item == A.Item) || FMath::Abs(B->Left - A.Left) > 0.25f) { return false; }
		}
		return true;
	};
	Take(2, TEXT("bouclier_rancune"));
	Take(2, TEXT("ecorce_vive"));
	Take(4, TEXT("sabots_foudre"));
	S.Of(4).SpeedMS = 7.f;
	Run(3.5f);
	BS_TRUE("avant la coupure : écorce et sabots, des deux côtés", Same() && Guest.Has(2, TEXT("bark")) && Guest.Has(4, TEXT("hooves")));

	T.A.Session.SimulateCut();
	// Pendant l'absence : une aura finit, deux naissent, deux objets sont pris
	S.Hurt(4, 5.f);
	Take(4, TEXT("garde_brisee"));
	Take(2, TEXT("coup_de_grace"));
	S.Of(4).SpeedMS = 0.f;
	S.Of(1).At = S.Of(4).At;
	for (int32 I = 0; I < 3; ++I) { S.Hurt(4, 1.f); }
	S.Hurt(2, 20.f);
	int32 Waited = 0;
	while (T.A.Session.IsReconnecting() && Waited++ < 40)
	{
		if (Waited % 2 == 0) { S.Hurt(2, 20.f); S.Of(2).Health = 100.f; }
		Run(0.1f);
	}
	BS_FALSE("revenu", T.A.Session.IsReconnecting());
	Run(0.5f);
	std::printf("        reprise en %.1f s : %d auras chez l'hôte, %d chez le joueur revenu, %d lignes d'objets\n", static_cast<double>(Waited) * 0.1, Host.List().Num(), Guest.List().Num(), Hud.FoeItems.Num());
	BS_TRUE("l'hôte a bien changé d'état", !Host.Has(4, TEXT("hooves")) && Host.List().Num() >= 2);
	BS_TRUE("mêmes auras, mêmes auteurs, même temps restant", Same());
	BS_EQ("mêmes objets adverses, ceux pris pendant l'absence compris", Hud.FoeItems.Num(), 5);
	Run(12.f);
	BS_TRUE("et elles finissent ensemble", Same());
	BS_PASS;
}

BS_TEST(FBSNetDuelEdge, "BestSlayer.NetDuel.BreachClosesWithoutLongForgiveness")
{
	FBSNetConfig Cfg;
	Cfg.PvpRewindMaxMs = 150;
	FBSNetPvpRewind Past(Cfg);
	constexpr int32 Slack = 2;
	for (int64 Tick = 0; Tick < 10; ++Tick) { Past.Record(Tick, TArray<FBSNetPositionHistory::FEntry>(), Tick < 5); }
	BS_FALSE("fermée depuis cinq ticks", Past.WasOpenLately(Slack));
	Past.Record(10, TArray<FBSNetPositionHistory::FEntry>(), true);
	Past.Record(11, TArray<FBSNetPositionHistory::FEntry>(), false);
	BS_TRUE("fermée à l'instant", Past.WasOpenLately(Slack));
	Past.Record(12, TArray<FBSNetPositionHistory::FEntry>(), false);
	BS_FALSE("le pardon s'arrête", Past.WasOpenLately(Slack));
	BS_PASS;
}

BS_TEST(FBSNetDuelPlainHit, "BestSlayer.NetDuel.PlainHitSaysSo")
{
	// Coup reçu sans étourdissement : le drapeau arrive, et se distingue d'un coup doux et d'un coup qui étourdit
	FBSNetBatch Sent;
	for (const int32 Extra : { 0, static_cast<int32>(FBSNetHit::Plain), static_cast<int32>(FBSNetHit::Soft) })
	{
		FBSNetHit Hit;
		Hit.Target = -2;
		Hit.Amount = 12;
		Hit.Flags = FBSNetHit::TargetHero | Extra;
		Sent.Hits.Add(Hit);
	}
	FBSNetBatch Heard;
	const FVector Lo(-32.0, -4.0, -32.0);
	const FVector Hi(32.0, 12.0, 32.0);
	int32 Refused = 0;
	BS_TRUE("lot relu", BSNetEvents::DecodeBatch(BSNetEvents::EncodeBatch(Sent, Lo, Hi), Lo, Hi, Heard, Refused));
	BS_EQ("trois coups", Heard.Hits.Num(), 3);
	for (int32 I = 0; I < 3; ++I)
	{
		BS_EQ("même nature", Heard.Hits[I].Flags & (FBSNetHit::Plain | FBSNetHit::Soft), Sent.Hits[I].Flags & (FBSNetHit::Plain | FBSNetHit::Soft));
	}
	BS_PASS;
}

BS_TEST(FBSNetDuelOneReaction, "BestSlayer.NetDuel.OneReactionPerHit")
{
	// Un étourdissement, puis un second à Gap ticks : collé, pendant le premier, et autour de la protection de blessure (36)
	for (const int32 Jitter : { 0, 1, 2, 4 })
	{
		for (int32 Gap = 6; Gap <= 60; ++Gap)
		{
			FBSNetHurtTeller Host;
			FBSNetHurtEcho Guest;
			int32 Heard = 0;
			int32 Stagger = 0;
			bool bFresh = false;
			for (int32 T = 0; T < 160; ++T)
			{
				// Le héros joue son tick, puis le monde frappe, puis l'accusé part
				Stagger = bFresh ? 15 : FMath::Max(Stagger - 1, 0);
				bFresh = T == 20 || T == 20 + Gap;
				Host.Publish();
				if (bFresh) { Host.Strike(true); }
				if (T == 23 + Gap) { Host.Strike(false); }   // coup léger, dit par son propre message
				Heard += Host.IsPlain() ? 1 : 0;
				FBSNetAck Sent;
				Sent.Tick = static_cast<uint32>(T);
				Sent.Stagger = Stagger;
				Sent.Flags = FBSNetAck::Floor;
				Sent.SetHitSerial(Host.GetSerial());
				Host.EndTick();
				// Un accusé tous les 3 ticks, avec de la gigue, et un sur cinq perdu
				if ((T + (T / 3) * Jitter % 3) % 3 != 0 || (Jitter > 0 && T % 15 == 0)) { continue; }
				FBSNetAck Read;
				BS_TRUE("accusé relu", Read.Decode(Sent.Encode()) && Read.Flags % 16 == FBSNetAck::Floor);
				if (Guest.Hear(Read.Tick, Read.HitSerial()))
				{
					++Heard;
					BS_TRUE("le corps réagit : l'accusé dit encore l'étourdissement", Read.Stagger > 0);
				}
				BS_FALSE("un vieil accusé en retard ne dit plus rien", Guest.Hear(Read.Tick - 3u, 9));
			}
			BS_EQ("une réaction par coup, ni plus ni moins", Heard, 3);
		}
	}
	FBSNetHurtTeller Burn;
	Burn.EndTick();
	BS_FALSE("une brûlure ne se raconte pas", Burn.WasStruck() || Burn.IsPlain());
	// Le numéro fait le tour sans se perdre ; revenir en cours de partie n'est pas un coup
	FBSNetHurtTeller Long;
	FBSNetHurtEcho Late;
	for (int32 I = 0; I < 5; ++I) { Long.Strike(true); }
	BS_EQ("rien de raconté avant que le héros ait joué", Long.GetSerial(), 0);
	Long.Publish();
	BS_FALSE("retour en cours de partie", Late.Hear(1u, Long.GetSerial()));
	int32 Told = 0;
	for (int32 I = 0; I < 100; ++I)
	{
		Long.Strike(true);
		Long.Publish();
		Told += Late.Hear(static_cast<uint32>(I + 2), Long.GetSerial()) ? 1 : 0;
	}
	BS_EQ("cent coups", Told, 100);
	BS_PASS;
}

BS_TEST(FBSNetDuelBroughtBack, "BestSlayer.NetDuel.BroughtBackWithoutGliding")
{
	const FBSNetConfig& Config = BSNetTestKit::Config();
	FBSNetInterpolation Foe;
	Foe.Push(10, FVector(40.0, 0.0, 0.0), 0.0);
	Foe.Push(12, FVector(40.4, 0.0, 0.0), 0.0);
	Foe.Push(14, FVector(35.0, 0.0, 0.0), 0.0);   // ramené dans la cour
	Foe.Push(16, FVector(35.0, 9.0, 0.0), 0.0);   // chute d'un boss : elle, se voit
	FVector At = FVector::ZeroVector;
	double Yaw = 0.0;
	Foe.Sample(11.0, At, Yaw, Config.EnemySnapM);
	BS_NEAR("la marche glisse", At.X, 40.2, 0.001);
	Foe.Sample(13.9, At, Yaw, Config.EnemySnapM);
	BS_NEAR("il tient sa place", At.X, 40.4, 0.001);
	Foe.Sample(14.0, At, Yaw, Config.EnemySnapM);
	BS_NEAR("puis il est au bon endroit", At.X, 35.0, 0.001);
	Foe.Sample(15.0, At, Yaw, Config.EnemySnapM);
	BS_NEAR("une chute glisse", At.Y, 4.5, 0.001);

	// Le plus long saut du Contremaître (26 m, 0,5 s au sol) glisse sans à-coup, un instantané tous les 3 ou 4 ticks
	for (const int32 Every : { 3, 4 })
	{
		FBSNetInterpolation Leap;
		const auto Place = [](double T) { const double K = FMath::Clamp(T / 30.0, 0.0, 1.0); return 26.0 * K * K * (3.0 - 2.0 * K); };
		double Before = 0.0;
		double Widest = 0.0;
		for (int32 T = 0; T <= 48; ++T)
		{
			if (T % Every == 0) { Leap.Push(T, FVector(Place(T), 0.0, 0.0), 0.0); }
			if (T < 8) { continue; }
			Leap.Sample(T - 8.0, At, Yaw, Config.EnemySnapM);
			Widest = FMath::Max(Widest, At.X - Before);
			Before = At.X;
		}
		BS_TRUE("jamais plus que sa vraie pointe", Widest < 1.35);
	}
	BS_PASS;
}

BS_TEST(FBSNetDuelRancuneGain, "BestSlayer.NetDuel.GuestSeesEachRancuneGain")
{
	using namespace BSNetDuelTests;
	FBSPvpMatch Host(Setup(200.f));
	FBSPvpMatch Guest(Setup(200.f));
	FBSPvpMirrorState Told = Host.ReadMirror(1);
	int64 Tick = 1;
	// Total de l'équipe rouge vu dans chaque état, et hausse que l'invité doit annoncer (0 : rien)
	struct FStep { float Total; float Gain; };
	for (const FStep& Step : TArray<FStep>{ {50.f, 0.f}, {53.f, 3.f}, {53.f, 0.f}, {20.f, 0.f}, {24.5f, 4.5f} })
	{
		Told.Tick = ++Tick;
		Told.Teams[0].Rancune = Step.Total;
		Guest.FollowMirror(Told);
		float Gain = 0.f;
		int32 Count = 0;
		for (const FBSPvpEvent& E : Guest.TakeEvents())
		{
			if (E.Type != EBSPvpEventType::RancuneGained) { continue; }
			++Count;
			Gain += E.Team == EBSPvpTeam::Rouge ? E.Amount : -100.f;
		}
		BS_EQ("une annonce par hausse", Count, Step.Gain > 0.f ? 1 : 0);
		BS_NEAR("montant", Gain, Step.Gain, 0.001);
	}
	BS_PASS;
}

BS_TEST(FBSNetDuelDamaged, "BestSlayer.NetDuel.DamagedStateIsHarmless")
{
	using namespace BSNetDuelTests;
	FOnline Net(Setup(200.f));
	Net.Run(30.f);
	const TArray<uint8> Good = BSNetPvpMirror::Encode(Net.Host.Match.ReadMirror(Net.Tick));
	uint32 Noise = 12345u;   // suite fixe : le même essai à chaque passage
	const auto Next = [&Noise]() { Noise = Noise * 1664525u + 1013904223u; return Noise >> 8; };
	int32 Refused = 0;
	int32 Wrong = 0;
	for (int32 Try = 0; Try < 5000; ++Try)
	{
		TArray<uint8> Bad = Good;
		const int32 Hits = 1 + static_cast<int32>(Next() % 4u);
		for (int32 K = 0; K < Hits; ++K) { Bad[static_cast<int32>(Next() % static_cast<uint32>(Bad.Num()))] = static_cast<uint8>(Next() & 255u); }
		FBSPvpMirrorState Read;
		if (!BSNetPvpMirror::Decode(Bad, Read)) { ++Refused; continue; }
		for (const FBSPvpMirrorState::FTeam& T : Read.Teams)
		{
			Wrong += T.FanalHp >= 0.f && T.FanalHp < 1e9f && T.Rancune >= 0.f && T.Rancune < 1e9f && T.Menu.Num() <= 64 ? 0 : 1;
		}
		Net.Guest.FollowMirror(Read);   // rien ne casse, même avec des valeurs fausses mais bornées
	}
	BS_TRUE("des paquets abîmés refusés", Refused > 0);
	BS_EQ("aucun paquet accepté hors bornes", Wrong, 0);
	BS_PASS;
}

BS_TEST(FBSNetDuelBoss, "BestSlayer.NetDuel.GuestSeesTheBoss")
{
	using namespace BSNetDuelTests;
	FOnline Net(Setup(689.f));
	Net.Run(2.f);
	BS_TRUE("boss au centre chez les deux", Net.Host.Match.IsBossAlive() && Net.Guest.IsBossAlive());
	BS_NEAR("même barre", Net.Guest.BossMaxHealth(), Net.Host.Match.BossMaxHealth(), 1.f);
	Net.Guest.OnBossKilled();
	BS_TRUE("l'invité ne le tue pas", Net.Guest.IsBossAlive());
	Net.Host.Match.OnBossDamaged(EBSPvpTeam::Bleu, Net.Host.Match.BossMaxHealth());
	Net.Host.Match.OnBossKilled();
	Net.Run(0.5f);
	BS_FALSE("mort chez l'invité aussi", Net.Guest.IsBossAlive());
	BS_EQ("arrivée annoncée une fois", Net.HeardCount(EBSPvpEventType::BossSpawned), 1);
	BS_EQ("victoire annoncée une fois", Net.HeardCount(EBSPvpEventType::BossDefeated), 1);
	BS_EQ("l'offre passe par l'écran de choix", Net.HeardCount(EBSPvpEventType::BossOffer), 0);
	BS_PASS;
}

BS_TEST(FBSNetDuelQuiet, "BestSlayer.NetDuel.GuestDecidesNothing")
{
	using namespace BSNetDuelTests;
	FOnline Net(Setup(152.f));
	Net.Run(6.f);
	BS_TRUE("Brèches ouvertes", Net.Guest.Breach().bOpen);
	const float Fanal = Net.Guest.FanalHealth(EBSPvpTeam::Bleu);
	Net.Host.Heroes[0].At = FVector2D(27.0, 6.0);
	BS_NEAR("son coup sur le Fanal attend l'hôte", Net.Guest.HitFanal(EBSPvpTeam::Bleu, 1), 0.0, 0.0);
	FBSPvpDuelHit Hit;
	Hit.AttackerSlot = 1;
	Hit.PveDamage = 40.f;
	Hit.Tag = TEXT("combo");
	BS_TRUE("son coup sur un héros aussi", Net.Guest.HitHero(2, Hit).bCapped);
	Net.Guest.Abandon(EBSPvpTeam::Rouge);
	Net.Guest.OnHeroKilled(2, 1);
	BS_FALSE("il ne finit pas la partie", Net.Guest.IsFinished());
	BS_NEAR("rien n'a bougé", Net.Guest.FanalHealth(EBSPvpTeam::Bleu), Fanal, 0.0);
	BS_EQ("ni K.O. compté", Net.Guest.Stats().Player(1).Kos, 0);

	Net.Guest.RequestSend(EBSPvpTeam::Rouge, TEXT("pack"), TEXT("x"), 1);
	Net.Guest.ConfirmSend(EBSPvpTeam::Rouge, 1);
	const TArray<FBSPvpAsk> Asks = Net.Guest.TakeAsks();
	BS_EQ("deux demandes pour l'hôte", Asks.Num(), 2);
	BS_TRUE("un envoi, puis un accord", Asks[0].Kind == TEXT("pack") && Asks[0].Affix == TEXT("x") && Asks[1].Kind.IsEmpty());
	BS_EQ("prises une fois", Net.Guest.TakeAsks().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSNetDuelDoor, "BestSlayer.NetDuel.BreachOpensForThePredictedHero")
{
	using namespace BSNetDuelTests;
	// Le héros prédit vit en avance sur l'image : son mur doit s'ouvrir au tick de l'hôte, pas à celui de l'écran
	FOnline Net(Setup(145.f), 20);
	int64 Open = 0;
	for (int32 I = 0; I < 60 * 8 && Open == 0; ++I)
	{
		Net.Step();
		const int64 Now = Net.Tick;
		if (Net.Guest.IsMirror())
		{
			BS_TRUE("même porte au même tick", Net.Guest.BreachOpenAt(static_cast<double>(Now)) == Net.Host.Match.Breach().bOpen);
		}
		if (Net.Host.Match.Breach().bOpen) { Open = Now; }
	}
	BS_TRUE("les Brèches se sont ouvertes", Open > 0);
	BS_FALSE("l'écran, lui, attend son heure", Net.Guest.Breach().bOpen);
	BS_PASS;
}

BS_TEST(FBSNetDuelEnd, "BestSlayer.NetDuel.EndAndLateReturn")
{
	using namespace BSNetDuelTests;
	FOnline Net(Setup(200.f));
	Net.Run(30.f);

	// Un joueur revenu en cours de partie reçoit l'état seul : tout est en place, sans fausse nouvelle
	FBSPvpMatch Back(Setup(200.f));
	FBSPvpMirrorState Image;
	BS_TRUE("image relue", BSNetPvpMirror::Decode(BSNetPvpMirror::Encode(Net.Host.Match.ReadMirror(Net.Tick)), Image));
	Back.FollowMirror(Image);
	Back.GlideTo(static_cast<double>(Net.Tick));
	BS_EQ("aucun évènement rejoué", Back.TakeEvents().Num(), 0);
	BS_TRUE("Brèches telles qu'elles sont", Back.Breach().bOpen == Net.Host.Match.Breach().bOpen);
	BS_NEAR("horloge", Back.Clock(), Net.Host.Match.Clock(), 0.002);

	Net.Host.Match.OnHeroKilled(2, 1);
	Net.Run(0.5f);
	Net.Host.Match.Abandon(EBSPvpTeam::Bleu);
	Net.Run(0.5f);
	BS_TRUE("fin reçue", Net.Guest.IsFinished() && Net.Guest.GetWinner() == EBSPvpWinner::Rouge && Net.Guest.GetEndReason() == TEXT("abandoned"));
	BS_EQ("annoncée une fois", Net.HeardCount(EBSPvpEventType::Decided), 1);
	BS_EQ("bilan du joueur", Net.Guest.Stats().Player(1).Kos, 1);
	BS_EQ("chutes", Net.Guest.Stats().Player(2).Deaths, 1);

	// Le bilan final porte les éliminations de l'hôte : un joueur revenu ne les a pas toutes vues
	FBSPvpMirrorState Final = Net.Host.Match.ReadMirror(Net.Tick);
	BS_TRUE("partie finie dans l'état", Final.bFinished);
	for (int32 I = 0; I < 4; ++I) { Final.Kills[I] = 10 * I + 3; }
	FBSPvpMirrorState Read;
	BS_TRUE("bilan relu", BSNetPvpMirror::Decode(BSNetPvpMirror::Encode(Final), Read));
	for (int32 I = 0; I < 4; ++I) { BS_EQ("éliminations", Read.Kills[I], 10 * I + 3); }

	TArray<uint8> Broken = BSNetPvpMirror::Encode(Net.Host.Match.ReadMirror(Net.Tick));
	Broken.Add(0);
	BS_FALSE("octet de trop refusé", BSNetPvpMirror::Decode(Broken, Image));
	for (int32 Cut = 1; Cut < Broken.Num() - 1; Cut += 7)
	{
		TArray<uint8> Short;
		for (int32 I = 0; I < Cut; ++I) { Short.Add(Broken[I]); }
		BS_FALSE("paquet coupé refusé", BSNetPvpMirror::Decode(Short, Image));
	}
	BS_PASS;
}

#endif
