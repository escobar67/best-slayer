#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
#include "Net/BSNetMenuView.h"
#include "Net/BSNetPlay.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

BS_TEST(FBSNetClockTest, "BestSlayer.Net.TickClock")
{
	FBSNetTickClock Clock;
	int32 Ticks = 0;
	for (int32 I = 0; I < 600; ++I) { Ticks += Clock.Advance(1.0 / 60.0); }
	BS_EQ("60 images par seconde : un tick par image", Ticks, 600);
	Clock.Reset();
	Ticks = 0;
	for (int32 I = 0; I < 1440; ++I) { Ticks += Clock.Advance(1.0 / 144.0); }
	BS_TRUE("144 images par seconde : 60 ticks quand même", Ticks >= 599 && Ticks <= 600);
	Clock.Reset();
	BS_EQ("demi-tick : rien à jouer", Clock.Advance(1.0 / 120.0), 0);
	BS_NEAR("demi-tick : à mi-chemin", Clock.Alpha(), 0.5, 1.0e-6);
	Clock.Reset();
	BS_EQ("image figée 10 s : retard abandonné", Clock.Advance(10.0), 15);
	BS_EQ("temps qui recule : ignoré", Clock.Advance(-1.0), 0);
	BS_PASS;
}

BS_TEST(FBSNetLaunchTest, "BestSlayer.Net.LaunchOptions")
{
	FBSNetLaunch L;
	BS_TRUE("hôte", L.Parse(FString(TEXT("host")), 24680) && L.Kind == FBSNetLaunch::EKind::Host && L.Port == 24680);
	BS_TRUE("hôte, port choisi", L.Parse(FString(TEXT("host:24700")), 24680) && L.Port == 24700);
	BS_TRUE("invité", L.Parse(FString(TEXT("join:192.168.1.20:24681")), 24680) && L.Kind == FBSNetLaunch::EKind::Join
		&& L.Address == FString(TEXT("192.168.1.20:24681")));
	for (const TCHAR* Bad : {TEXT(""), TEXT("hos"), TEXT("host:"), TEXT("host:80"), TEXT("host:99999"), TEXT("host:12a4"), TEXT("join:"), TEXT("join:1.2.3.4:x")})
	{
		BS_FALSE("option mal écrite", L.Parse(FString(Bad), 24680));
		BS_TRUE("rien n'est lancé", L.Kind == FBSNetLaunch::EKind::None);
	}
	FBSNetCutPlan Cut;
	BS_TRUE("coupure", Cut.Parse(FString(TEXT("20:8.5"))) && Cut.IsOn());
	BS_NEAR("début", Cut.AtS, 20.0, 1.0e-9);
	BS_NEAR("durée", Cut.ForS, 8.5, 1.0e-9);
	for (const TCHAR* Bad : {TEXT(""), TEXT("20"), TEXT(":8"), TEXT("20:"), TEXT("20:0"), TEXT("-1:5"), TEXT("4000:5"), TEXT("10:500")})
	{
		BS_FALSE("coupure mal écrite", Cut.Parse(FString(Bad)));
		BS_FALSE("aucune coupure", Cut.IsOn());
	}
	BS_PASS;
}

BS_TEST(FBSNetDuelOptionsTest, "BestSlayer.Net.DuelOptions")
{
	FBSNetSetup S;
	S.Seed = 7;
	S.MySlot = 3;
	const TCHAR* const Heroes[4] = {TEXT("severe"), TEXT("breche"), TEXT("fantassin"), TEXT("demain_9")};
	for (const int32 Slot : {3, 1, 4, 2})
	{
		FBSNetPlayer P;
		P.Slot = Slot;
		P.HeroId = Heroes[Slot - 1];
		P.bBot = Slot == 2 || Slot == 4;
		S.Players.Add(P);
	}
	BS_TRUE("invité", BSNetPlay::DuelOptions(S, false)
		== FString(TEXT("game=/Script/BestSlayer.BSNetPvpGuestGameMode?BSPvpSeats=severe,breche,fantassin,demain_9?BSPvpHumans=1,3?BSPvpSlot=3?BSSeed=7")));
	S.MySlot = 1;
	BS_TRUE("hôte", BSNetPlay::DuelOptions(S, true).StartsWith(TEXT("game=/Script/BestSlayer.BSNetPvpHostGameMode?")));
	BS_PASS;
}

BS_TEST(FBSNetSignalPickTest, "BestSlayer.Net.TeamSignal")
{
	FBSFlatJson Hud;
	TArray<FString> Errors;
	FBSNetSignalTuning T;
	BS_TRUE("hud.json", BSNetTestKit::LoadJson(TEXT("hud.json"), Hud) && T.Load(Hud, Errors) && T.bEnabled);
	const FVector2D Mid(640.0, 360.0);
	const auto At = [](EBSNetSignal Kind, double X, double Y, double DistM)
	{
		FBSNetSignalTarget Out;
		Out.Kind = Kind;
		Out.Screen = FVector2D(X, Y);
		Out.DistM = DistM;
		return Out;
	};
	const FBSNetSignalTarget Object = At(EBSNetSignal::Object, 641.0, 360.0, 3.0);
	BS_EQ("rien : ralliement", BSNetPlay::PickSignal(Mid, 1.0, {}, T), -1);
	BS_EQ("l'ennemi passe devant l'objet mieux centré", BSNetPlay::PickSignal(Mid, 1.0, {Object, At(EBSNetSignal::Enemy, 690.0, 360.0, 20.0)}, T), 1);
	BS_EQ("ennemi trop loin du centre", BSNetPlay::PickSignal(Mid, 1.0, {Object, At(EBSNetSignal::Enemy, 740.0, 360.0, 20.0)}, T), 0);
	BS_EQ("ennemi hors de portée", BSNetPlay::PickSignal(Mid, 1.0, {Object, At(EBSNetSignal::Enemy, 640.0, 360.0, 46.0)}, T), 0);
	BS_EQ("presque alignés : le plus proche", BSNetPlay::PickSignal(Mid, 1.0, {At(EBSNetSignal::Enemy, 640.0, 360.0, 20.0), At(EBSNetSignal::Enemy, 643.0, 360.0, 9.0)}, T), 1);
	BS_EQ("écran 1440p : même geste", BSNetPlay::PickSignal(FVector2D(1280.0, 720.0), 2.0, {At(EBSNetSignal::Enemy, 1400.0, 720.0, 9.0)}, T), 0);
	// Devant un boss aux bras levés, le viseur descend dans l'image : le signal part de lui, pas du centre
	const FVector2D Lowered = BSNetPlay::Reticle(FVector2D(1280.0, 720.0), 0.4);
	BS_NEAR("viseur descendu", Lowered.Y, 504.0, 1e-6);
	BS_NEAR("toujours au milieu en largeur", Lowered.X, 640.0, 1e-6);
	const TArray<FBSNetSignalTarget> Both = {At(EBSNetSignal::Enemy, 640.0, 360.0, 8.0), At(EBSNetSignal::Enemy, 640.0, 500.0, 8.0)};
	BS_EQ("l'ennemi sous le viseur descendu", BSNetPlay::PickSignal(Lowered, 1.0, Both, T), 1);
	BS_EQ("viseur au repos : celui du centre", BSNetPlay::PickSignal(BSNetPlay::Reticle(FVector2D(1280.0, 720.0), 0.0), 1.0, Both, T), 0);
	const FVector Floor = BSNetPlay::GroundOnPlane(FVector(0.0, 0.0, 200.0), FVector(1.0, 0.0, -1.0), 0.0, 4500.0);
	BS_NEAR("sol visé", Floor.X, 200.0, 0.01);
	const FVector Sky = BSNetPlay::GroundOnPlane(FVector(0.0, 0.0, 200.0), FVector(1.0, 0.0, 0.2), 0.0, 4500.0);
	BS_TRUE("regard vers le ciel : devant, au sol", Sky.X > 4300.0 && Sky.Z == 0.0);
	BS_NEAR("plein", T.AlphaAt(0.f), 1.f, 1.0e-4f);
	BS_NEAR("éteint", T.AlphaAt(T.LifetimeS), 0.f, 1.0e-4f);
	BS_NEAR("arrivée", T.PopAt(0.f), 1.f + T.Pop, 1.0e-4f);
	BS_NEAR("posé", T.PopAt(1.f), 1.f, 1.0e-4f);
	BS_TRUE("texte d'un refus", BSNetPlay::TextKey(FString(TEXT("full")), true) == FString(TEXT("net.refuse.full")));
	BS_TRUE("texte d'une saisie", BSNetPlay::TextKey(FString(TEXT("bad_port")), false) == FString(TEXT("net.fail.bad_port")));
	BS_TRUE("texte d'une fin", BSNetPlay::TextKey(FString(TEXT("host_left")), false) == FString(TEXT("net.notice.host_left")));
	BS_PASS;
}

BS_TEST(FBSNetMenuActTest, "BestSlayer.Net.MenuActs")
{
	using EState = EBSNetState;
	using EAct = EBSNetMenuAct;
	const auto Restart = [](EState State, bool bArena, bool bGuest, bool bToHome) { return static_cast<int32>(BSNetPlay::OnRestart(State, bArena, bGuest, bToHome)); };
	const auto Is = [](EAct Act) { return static_cast<int32>(Act); };
	for (const bool bToHome : { false, true })
	{
		BS_EQ("hors ligne : rien ne change", Restart(EState::Offline, false, false, bToHome), Is(EAct::Solo));
		BS_EQ("hôte dont la session est fermée : partie solo", Restart(EState::Offline, true, false, bToHome), Is(EAct::Solo));
		BS_EQ("invité sans hôte : accueil", Restart(EState::Offline, true, true, bToHome), Is(EAct::LeaveForHome));
	}
	BS_EQ("rejouer, hôte : retour au salon", Restart(EState::Hosting, true, false, false), Is(EAct::Table));
	BS_EQ("rejouer, invité : retour au salon", Restart(EState::Lobby, true, true, false), Is(EAct::Table));
	BS_EQ("rejouer en pleine partie : personne n'est coupé", Restart(EState::Running, true, false, false), Is(EAct::Stay));
	BS_EQ("rejouer une partie solo, salon ouvert", Restart(EState::Hosting, false, false, false), Is(EAct::Solo));
	BS_EQ("accueil, hôte : quitte", Restart(EState::Running, true, false, true), Is(EAct::LeaveThenSolo));
	BS_EQ("accueil, invité : quitte", Restart(EState::Running, true, true, true), Is(EAct::LeaveForHome));

	// La partie solo suspendue n'est effacée que si le menu lance lui-même une partie (réponse Solo)
	BS_EQ("lancer hors ligne : comme avant", static_cast<int32>(BSNetPlay::OnLaunch(EState::Offline)), Is(EAct::Solo));
	BS_EQ("lancer, hôte : le groupe part", static_cast<int32>(BSNetPlay::OnLaunch(EState::Hosting)), Is(EAct::Start));
	BS_EQ("lancer, invité : prêt", static_cast<int32>(BSNetPlay::OnLaunch(EState::Lobby)), Is(EAct::Ready));
	for (const EState Open : { EState::Hosting, EState::Joining, EState::Lobby, EState::Loading, EState::Running })
	{
		BS_TRUE("salon ouvert : la partie suspendue reste", BSNetPlay::OnLaunch(Open) != EAct::Solo);
	}
	BS_PASS;
}

BS_TEST(FBSNetMenuViewTest, "BestSlayer.Net.MenuView")
{
	FBSNetLobby Table;
	Table.Options.Mode = FString(TEXT("complete"));
	Table.Options.Map = FString(TEXT("fonderie"));
	for (int32 Slot = 1; Slot <= 2; ++Slot)
	{
		FBSNetPlayer P;
		P.Slot = Slot;
		P.HeroId = FString(TEXT("severe"));
		Table.Players.Add(P);
	}
	FBSNetMenuFacts Facts;
	Facts.Catalog = &BSNetTestKit::Catalog();
	Facts.Address = FString(TEXT("192.168.1.20"));
	Facts.Name = FString(TEXT("Léa"));
	Table.Players[1].Name = FString(TEXT("Max {guest}"));
	BS_TRUE("mon nom reproposé", BSNetMenuView::Build(Facts).Name == Facts.Name);
	BS_TRUE("hors ligne", BSNetMenuView::Build(Facts).Stage == EBSMenuOnlineStage::Offline);
	BS_TRUE("dernière adresse proposée", BSNetMenuView::Build(Facts).Address == Facts.Address);
	BS_TRUE("Débordement proposé, sa carte seulement avec lui", BSNetMenuView::Build(Facts).Modes.Contains(FBSNetCatalog::Pvp()) && !BSNetMenuView::Build(Facts).Maps.Contains(FBSNetCatalog::Pvp()));
	Facts.State = EBSNetState::Joining;
	BS_TRUE("connexion", BSNetMenuView::Build(Facts).Stage == EBSMenuOnlineStage::Joining);

	Facts.State = EBSNetState::Hosting;
	Facts.bHost = true;
	Facts.MySlot = 1;
	Facts.Lobby = &Table;
	Facts.Nat = EBSNetNat::DoubleNat;
	Facts.Addresses = { FString(TEXT("192.168.1.5:24690")), FString(TEXT("100.90.1.2")), FString(TEXT("82.66.1.2:24690")) };
	const FBSMenuOnlineView Host = BSNetMenuView::Build(Facts);
	BS_TRUE("salon de l'hôte", Host.Stage == EBSMenuOnlineStage::Lobby && Host.bHost && Host.Players.Num() == 2);
	BS_TRUE("l'hôte est toujours prêt", Host.Players[0].bReady && !Host.Players[1].bReady);
	BS_TRUE("nom sans marque de phrase", Host.Players[1].Name == FString(TEXT("Max guest")) && Host.Players[0].Name.IsEmpty());
	BS_TRUE("un invité pas prêt : pas de départ", !Host.bCanStart);
	BS_TRUE("box derrière une box", Host.Nat == FString(TEXT("double_nat")));
	BS_TRUE("adresse locale", Host.Addresses[0].Reach == EBSMenuOnlineReach::Local);
	BS_TRUE("adresse de tunnel", Host.Addresses[1].Reach == EBSMenuOnlineReach::Tunnel);
	BS_TRUE("adresse publique, masquée à l'écran", Host.Addresses[2].Reach == EBSMenuOnlineReach::Public);
	BS_TRUE("rien de neuf", BSNetMenuView::Same(Host, BSNetMenuView::Build(Facts)));
	Table.Players[1].bReady = true;
	const FBSMenuOnlineView Ready = BSNetMenuView::Build(Facts);
	BS_TRUE("tous prêts : l'hôte peut lancer", Ready.bCanStart && !BSNetMenuView::Same(Host, Ready));
	++Facts.Notice.Serial;
	BS_TRUE("le même message deux fois se voit", !BSNetMenuView::Same(Ready, BSNetMenuView::Build(Facts)));

	Facts.State = EBSNetState::Lobby;
	Facts.bHost = false;
	Facts.MySlot = 2;
	BS_EQ("latence inconnue", BSNetMenuView::Build(Facts).PingMs, -1);
	Facts.PingMs = 41.0;
	const FBSMenuOnlineView Guest = BSNetMenuView::Build(Facts);
	BS_EQ("latence arrondie", Guest.PingMs, 40);
	BS_TRUE("un invité ne lance rien et ne voit pas d'adresse", !Guest.bCanStart && Guest.Addresses.Num() == 0 && Guest.Nat.IsEmpty());
	Facts.PingMs = 42.0;
	BS_TRUE("une milliseconde ne redessine rien", BSNetMenuView::Same(Guest, BSNetMenuView::Build(Facts)));
	Facts.State = EBSNetState::Running;
	BS_TRUE("en partie, l'écran se ferme", BSNetMenuView::Build(Facts).Stage == EBSMenuOnlineStage::Playing);
	BS_TRUE("clé d'avis", BSNetMenuView::NoticeKey(BSNetPlay::TextKey(FString(TEXT("full")), true)) == FString(TEXT("refuse.full")));
	BS_PASS;
}

#endif
