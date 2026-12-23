#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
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

#endif
