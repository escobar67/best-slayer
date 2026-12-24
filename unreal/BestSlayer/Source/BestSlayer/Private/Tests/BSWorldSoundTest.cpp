// Le corps, le danger et les lieux qu'on entend (BestSlayer.Audio.Corps / Danger / Lieux / Mixage) : cloud et Unreal.
// Données réelles : BSAudioTestData (audio.json et audio_cues.json > audio_overlay).

#include "Audio/BSAudioRules.h"
#include "Audio/BSWorldSoundRules.h"
#include "BSAudioTestData.h"
#include "BSTestMacros.h"

#include <cmath>

#if WITH_DEV_AUTOMATION_TESTS || defined(BS_CLOUD_TESTS)

namespace BSWorldSoundTestImpl
{
	constexpr float WsDt = 1.f / 60.f;

	struct FWsHeard { int32 Steps = 0, Jumps = 0, Lands = 0, Hard = 0, Rustles = 0; };

	void WsHear(FWsHeard& H, const FBSBodySounds& S)
	{
		H.Steps += S.bStep; H.Jumps += S.bJump; H.Lands += S.bLand; H.Hard += S.bHardLand; H.Rustles += S.bRustle;
	}

	/** Pieds d'une course : PerS pas par seconde, chaque pied levé de LiftM. */
	void WsFeet(FBSBodyFrame& F, float T, float PerS, float LiftM)
	{
		const double W = 3.14159265358979 * static_cast<double>(PerS) * static_cast<double>(T);
		F.bFeet = true;
		F.FootM[0] = 0.09f + LiftM * static_cast<float>(FMath::Max(0.0, std::sin(W)));
		F.FootM[1] = 0.09f + LiftM * static_cast<float>(FMath::Max(0.0, -std::sin(W)));
	}

	/** Saut : départ à V0, gravité G, jusqu'au sol. */
	FWsHeard WsLeap(FBSBodyTracker& T, float V0, float G, float HardMs)
	{
		FWsHeard H;
		float V = V0, Z = 0.f;
		FBSBodyFrame F;
		F.Dt = WsDt;
		do
		{
			F.bGrounded = false;
			F.RiseMs = V;
			WsHear(H, T.Tick(F, 1.9f, HardMs, 13.f));
			Z += V * WsDt;
			V -= G * WsDt;
		} while (Z > 0.f);
		F.bGrounded = true;
		F.RiseMs = 0.f;
		for (int32 I = 0; I < 5; ++I) { WsHear(H, T.Tick(F, 1.9f, HardMs, 13.f)); }
		return H;
	}

	FString WsFirst(const FString& Cue, const FBSCueContext& Ctx)
	{
		TArray<FString> Out;
		FBSAudioRules::ResolveCue(BSAudioTestData::Config(), BSAudioTestData::Cues(), Cue, Ctx, Out);
		return Out.Num() > 0 ? Out[0] : FString();
	}

	FBSCueContext WsOf(const TCHAR* Who, bool bBoss = false, const TCHAR* Attack = TEXT(""))
	{
		FBSCueContext Ctx;
		Ctx.Who = Who;
		Ctx.bBoss = bBoss;
		Ctx.Attack = Attack;
		return Ctx;
	}
}

// --- S2 : le corps du héros ------------------------------------------------------------------------------------------

BS_TEST(FBSWorldSoundStepTest, "BestSlayer.Audio.Corps.UnSonParPiedPose")
{
	using namespace BSWorldSoundTestImpl;
	// 10 s de course à 3,4 pas par seconde : avant, aucun son ; maintenant un par pied posé
	FBSBodyTracker T;
	FWsHeard H;
	for (int32 I = 0; I < 600; ++I)
	{
		FBSBodyFrame F;
		F.Dt = WsDt;
		F.SpeedMs = 7.f;
		WsFeet(F, static_cast<float>(I) * WsDt, 3.4f, 0.3f);
		WsHear(H, T.Tick(F, 1.9f, 11.f, 13.f));
	}
	BS_TRUE("33 à 35 pas en 10 s", H.Steps >= 33 && H.Steps <= 35);
	// Sans os de pied (ennemi, modèle non importé) : une foulée de 1,5 m, 45 m parcourus
	FBSBodyTracker NoFeet;
	FWsHeard Far;
	for (int32 I = 0; I < 900; ++I)
	{
		FBSBodyFrame F;
		F.Dt = WsDt;
		F.SpeedMs = 3.f;
		WsHear(Far, NoFeet.Tick(F, 1.5f, 11.f, 13.f));
	}
	BS_TRUE("30 pas pour 45 m", Far.Steps >= 29 && Far.Steps <= 31);
	// Pieds figés (animation coupée) : la distance reprend la main, jamais de silence
	FBSBodyTracker Frozen;
	FWsHeard Still;
	for (int32 I = 0; I < 600; ++I)
	{
		FBSBodyFrame F;
		F.Dt = WsDt;
		F.SpeedMs = 7.f;
		F.bFeet = true;
		F.FootM[0] = F.FootM[1] = 0.1f;
		WsHear(Still, Frozen.Tick(F, 1.9f, 11.f, 13.f));
	}
	BS_TRUE("pieds figés : encore des pas", Still.Steps >= 20);
	BS_PASS;
}

BS_TEST(FBSWorldSoundStepQuietTest, "BestSlayer.Audio.Corps.PasDePasArretNiDash")
{
	using namespace BSWorldSoundTestImpl;
	FBSBodyTracker T;
	FWsHeard Idle, Dash;
	for (int32 I = 0; I < 300; ++I)
	{
		FBSBodyFrame F;
		F.Dt = WsDt;
		WsFeet(F, static_cast<float>(I) * WsDt, 0.5f, 0.01f);   // l'attente balance un peu le poids
		WsHear(Idle, T.Tick(F, 1.9f, 11.f, 13.f));
	}
	BS_EQ("à l'arrêt : aucun pas", Idle.Steps, 0);
	for (int32 I = 0; I < 12; ++I)
	{
		FBSBodyFrame F;
		F.Dt = WsDt;
		F.SpeedMs = 22.f;
		WsHear(Dash, T.Tick(F, 1.9f, 11.f, 13.f));
	}
	BS_EQ("dash : il a déjà son son", Dash.Steps, 0);
	BS_PASS;
}

BS_TEST(FBSWorldSoundJumpTest, "BestSlayer.Audio.Corps.SautEtDeuxReceptions")
{
	using namespace BSWorldSoundTestImpl;
	const float Hard = BSAudioTestData::Config().Bodies.HardLandMs;
	FBSBodyTracker T;
	FBSBodyFrame Ground;
	Ground.Dt = WsDt;
	T.Tick(Ground, 1.9f, Hard, 13.f);
	const FWsHeard Small = WsLeap(T, 8.f, 21.6f, Hard);
	BS_EQ("saut entendu", Small.Jumps, 1);
	BS_EQ("réception entendue", Small.Lands, 1);
	BS_EQ("réception légère", Small.Hard, 0);
	const FWsHeard Big = WsLeap(T, 13.f, 21.6f, Hard);
	BS_EQ("chute de plus haut : réception lourde", Big.Hard, 1);
	// Un bord de dalle (deux images en l'air) ne fait ni saut ni réception
	FWsHeard Edge;
	FBSBodyFrame Air = Ground;
	Air.bGrounded = false;
	Air.SpeedMs = Ground.SpeedMs = 6.f;
	WsHear(Edge, T.Tick(Air, 1.9f, Hard, 13.f));
	WsHear(Edge, T.Tick(Air, 1.9f, Hard, 13.f));
	WsHear(Edge, T.Tick(Ground, 1.9f, Hard, 13.f));
	BS_TRUE("bord de dalle : silence", Edge.Jumps == 0 && Edge.Lands == 0);
	BS_PASS;
}

BS_TEST(FBSWorldSoundRustleTest, "BestSlayer.Audio.Corps.TissuAuxChangements")
{
	using namespace BSWorldSoundTestImpl;
	FBSBodyTracker T;
	FWsHeard H;
	auto Walk = [&T, &H](float Speed, float Heading, int32 Frames)
	{
		for (int32 I = 0; I < Frames; ++I)
		{
			FBSBodyFrame F;
			F.Dt = WsDt;
			F.SpeedMs = Speed;
			F.HeadingDeg = Heading;
			WsHear(H, T.Tick(F, 1.9f, 11.f, 13.f));
		}
	};
	Walk(0.f, 0.f, 60);
	BS_EQ("immobile : rien", H.Rustles, 0);
	Walk(7.f, 0.f, 120);
	BS_EQ("départ", H.Rustles, 1);
	Walk(7.f, 170.f, 120);
	BS_EQ("demi-tour", H.Rustles, 2);
	Walk(0.f, 170.f, 60);
	BS_EQ("arrêt net", H.Rustles, 3);
	BS_PASS;
}

BS_TEST(FBSWorldSoundFloorTest, "BestSlayer.Audio.Corps.SolEtPoidsDeclares")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const TCHAR* Maps[] = {TEXT("cour"), TEXT("cour_jour"), TEXT("proto_portails"), TEXT("fonderie"), TEXT("debordement"),
		TEXT("radome"), TEXT("astres_morts"), TEXT("hub")};
	const TCHAR* Walkers[] = {TEXT("fantassin"), TEXT("demain_9"), TEXT("breche"), TEXT("tank"), TEXT("fissureur")};
	for (const TCHAR* Map : Maps)
	{
		for (const TCHAR* Who : Walkers)
		{
			const FBSWalkerDef* W = Cfg.Bodies.Find(Who);
			const FBSSoundEventDef* Ev = W ? Cfg.FindEvent(FBSWorldSoundRules::StepEvent(Cfg.Bodies, Map, *W)) : nullptr;
			BS_TRUE("pas déclaré, 6 prises", Ev != nullptr && Ev->Files.Num() == 6);
			BS_TRUE("un pas cède sa voix aux coups", Ev != nullptr && Ev->Priority >= 3);
		}
	}
	const FBSWalkerDef* Tank = Cfg.Bodies.Find(TEXT("tank"));
	const FBSWalkerDef* Thin = Cfg.Bodies.Find(TEXT("demain_9"));
	BS_TRUE("le Tank pèse plus que Demain-9", Cfg.FindEvent(FBSWorldSoundRules::StepEvent(Cfg.Bodies, TEXT("cour"), *Tank))->VolumeDb
		> Cfg.FindEvent(FBSWorldSoundRules::StepEvent(Cfg.Bodies, TEXT("cour"), *Thin))->VolumeDb + 2.f);
	const FBSWalkerDef* Severe = Cfg.Bodies.Find(TEXT("severe"));
	BS_TRUE("Sévère flotte : aucun pas", Severe && FBSWorldSoundRules::StepEvent(Cfg.Bodies, TEXT("cour"), *Severe).IsEmpty());
	BS_TRUE("mais sa tenue s'entend", Severe && Cfg.HasEvent(Severe->Gear) && Cfg.HasEvent(Severe->Rustle));
	BS_TRUE("un Faucheur ne pèse pas", Cfg.Bodies.Find(TEXT("faucheur")) == nullptr);
	for (const FBSWalkerDef& W : Cfg.Bodies.Walkers)
	{
		for (const FString& Id : {W.Gear, W.Rustle, W.Jump, W.Land, W.LandHard})
		{
			BS_TRUE("son de corps déclaré", Id.IsEmpty() || Cfg.HasEvent(Id));
		}
	}
	BS_PASS;
}

// --- S1 : voix -------------------------------------------------------------------------------------------------------

BS_TEST(FBSWorldSoundVoiceTest, "BestSlayer.Audio.Corps.VoixDesQuatreHeros")
{
	using namespace BSWorldSoundTestImpl;
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const TCHAR* Heroes[] = {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")};
	for (const TCHAR* H : Heroes)
	{
		const FString V = FString(TEXT("voix_")) + H;
		BS_TRUE("effort", WsFirst(TEXT("hero.effort"), WsOf(H)) == V + TEXT("_effort"));
		BS_TRUE("ultime", WsFirst(TEXT("hero.ultimate_voice"), WsOf(H)) == V + TEXT("_ultime"));
		BS_TRUE("mort", WsFirst(TEXT("hero.death"), WsOf(H)) == V + TEXT("_mort"));
		BS_TRUE("tout dans la même bouche", Cfg.FindEvent(V + TEXT("_effort"))->Mouth == V && Cfg.FindEvent(V + TEXT("_mort"))->Mouth == V);
		BS_TRUE("bus Voix : son curseur les règle", Cfg.FindEvent(V + TEXT("_effort"))->Bus == FString(TEXT("Voix")));
	}
	// Voix éteintes dans les données : plus une voix, le choc reste
	FBSAudioConfig Mute = Cfg;
	Mute.HeroVoices.bOn = false;
	TArray<FString> Out;
	FBSAudioRules::ResolveCue(Mute, BSAudioTestData::Cues(), TEXT("hero.hurt"), WsOf(TEXT("breche")), Out);
	BS_TRUE("éteintes : le choc seul", Out.Num() == 1 && Out[0] == FString(TEXT("hurt")));
	FBSAudioRules::ResolveCue(Cfg, BSAudioTestData::Cues(), TEXT("hero.hurt"), WsOf(TEXT("breche")), Out);
	BS_EQ("allumées : le choc et la douleur", Out.Num(), 2);
	BS_TRUE("la douleur coupe l'effort", FBSWorldSoundRules::MouthTakes(2, 3));
	BS_FALSE("l'effort ne coupe pas la mort", FBSWorldSoundRules::MouthTakes(3, 1));
	BS_PASS;
}

BS_TEST(FBSWorldSoundEffortTest, "BestSlayer.Audio.Corps.UnSouffleParEnchainement")
{
	FBSHeroVoiceRules Rules;
	Rules.bOn = true;
	FBSEffortCounter C;
	auto Attacks = [&C, &Rules](int32 Count, float GapS)
	{
		int32 Breaths = 0;
		for (int32 I = 0; I < Count; ++I)
		{
			for (float S = 0.f; S < GapS; S += 1.f / 60.f) { Breaths += C.Tick(S, Rules) ? 1 : 0; }
		}
		return Breaths;
	};
	BS_EQ("9 coups enchaînés : 3 souffles", Attacks(9, 0.4f), 3);
	BS_EQ("coups isolés : aucun", Attacks(5, 2.f), 0);
	BS_PASS;
}

// --- S6 à S9, S11, S12 : le danger ------------------------------------------------------------------------------------

BS_TEST(FBSWorldSoundFuseTest, "BestSlayer.Audio.Danger.MecheEnTroisPaliers")
{
	using namespace BSWorldSoundTestImpl;
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	float Before = -100.f;
	TArray<FString> Seen;
	for (const float P : {0.f, 0.3f, 0.6f, 0.9f})
	{
		const FString Id = WsFirst(FBSAudioRules::FuseCue(P), WsOf(TEXT("petard")));
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		BS_TRUE("tic déclaré, P1, 3 prises", Ev != nullptr && Ev->Priority == 1 && Ev->Files.Num() == 3);
		if (!Ev) { continue; }
		BS_TRUE("jamais plus bas que le précédent", Ev->VolumeDb >= Before);
		Before = Ev->VolumeDb;
		if (!Seen.Contains(Id)) { Seen.Add(Id); }
	}
	BS_EQ("trois paliers", Seen.Num(), 3);
	BS_PASS;
}

BS_TEST(FBSWorldSoundBossTest, "BestSlayer.Audio.Danger.ChaqueGesteDeBossSonne")
{
	using namespace BSWorldSoundTestImpl;
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const TCHAR* Gestures[][2] = {{TEXT("contremaitre"), TEXT("hook")}, {TEXT("contremaitre"), TEXT("pilon")}, {TEXT("contremaitre"), TEXT("chain")},
		{TEXT("contremaitre"), TEXT("furnace")}, {TEXT("contremaitre"), TEXT("ram")}, {TEXT("contremaitre"), TEXT("leap")},
		{TEXT("mere_crachat"), TEXT("mortar")}, {TEXT("mere_crachat"), TEXT("gulp")}, {TEXT("mere_crachat"), TEXT("jet")}, {TEXT("mere_crachat"), TEXT("brood")},
		{TEXT("astrarique"), TEXT("alignment")}, {TEXT("astrarique"), TEXT("pendulum")}, {TEXT("astrarique"), TEXT("orbits")}, {TEXT("astrarique"), TEXT("dial")},
		{TEXT("grand_recycleur"), TEXT("claws")}, {TEXT("grand_recycleur"), TEXT("press")}, {TEXT("grand_recycleur"), TEXT("cubes")},
		{TEXT("grand_recycleur"), TEXT("saws")}, {TEXT("grand_recycleur"), TEXT("magnet")}, {TEXT("grand_recycleur"), TEXT("meltdown")}};
	TArray<FString> Files;
	for (const auto& G : Gestures)
	{
		const FString Id = FString(TEXT("bos_")) + G[0] + TEXT("_windup_") + G[1];
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		BS_TRUE("geste déclaré en P1", Ev != nullptr && Ev->Priority == 1);
		BS_TRUE("annonce commune courte", WsFirst(TEXT("boss.windup"), WsOf(G[0], true, G[1])) == FString(TEXT("telegraph_court_")) + G[0]);
		if (!Ev) { continue; }
		for (const FString& F : Ev->Files)
		{
			BS_FALSE("un fichier par geste (avant : ram = chain, leap = furnace)", Files.Contains(F));
			Files.Add(F);
		}
	}
	// Une attaque ajoutée sans son : l'annonce entière du boss, jamais le silence
	BS_TRUE("attaque nouvelle : repli entier", WsFirst(TEXT("boss.windup"), WsOf(TEXT("contremaitre"), true, TEXT("attaque_nouvelle"))) == FString(TEXT("telegraph_contremaitre")));
	BS_TRUE("boss inconnu : télégraphe commun", WsFirst(TEXT("boss.windup"), WsOf(TEXT("boss_nouveau"), true, TEXT("x"))) == FString(TEXT("telegraph")));
	BS_PASS;
}

BS_TEST(FBSWorldSoundStrikeTest, "BestSlayer.Audio.Danger.FrappeEtRateDePeu")
{
	using namespace BSWorldSoundTestImpl;
	BS_TRUE("le Faucheur frappe (avant : muet)", WsFirst(TEXT("enemy.strike"), WsOf(TEXT("faucheur"))) == FString(TEXT("faucheur_frappe")));
	BS_TRUE("masse du Tank (avant : le coup du héros)", WsFirst(TEXT("tank.slam"), WsOf(TEXT("tank"))) == FString(TEXT("tank_masse")));
	BS_TRUE("le Tank n'en joue pas deux", WsFirst(TEXT("enemy.strike"), WsOf(TEXT("tank"))).IsEmpty());
	BS_TRUE("ennemi nouveau : frappe générique", WsFirst(TEXT("enemy.strike"), WsOf(TEXT("ennemi_nouveau"))) == FString(TEXT("ennemi_frappe")));

	const FBSNearMissRules& Rules = BSAudioTestData::Config().NearMiss;
	auto Miss = [&Rules](float DistanceM, float Dot, bool bStruck)
	{
		FBSMissWatch W;
		W.Strike(FVector(100, 0, 0), DistanceM, Dot, Rules);
		int32 Told = 0;
		for (int32 I = 0; I < 60; ++I)
		{
			if (bStruck && I == 5) { W.Struck(); }
			Told += W.Tick(WsDt) ? 1 : 0;
		}
		return Told;
	};
	BS_EQ("frappe évitée de près : dite une fois", Miss(2.f, 1.f, false), 1);
	BS_EQ("touché : rien", Miss(2.f, 1.f, true), 0);
	BS_EQ("frappe loin de moi : rien", Miss(9.f, 1.f, false), 0);
	BS_EQ("frappe dans l'autre sens : rien", Miss(2.f, -1.f, false), 0);

	auto Shot = [&Rules](float SideM)
	{
		FBSPassBy P;
		int32 Told = 0;
		for (float X = -12.f; X < 12.f; X += 0.2f) { Told += P.Tick(std::sqrt(X * X + SideM * SideM), Rules.ShotM) ? 1 : 0; }
		return Told;
	};
	BS_EQ("tir qui frôle : une fois", Shot(1.f), 1);
	BS_EQ("tir au loin : rien", Shot(5.f), 0);
	BS_PASS;
}

BS_TEST(FBSWorldSoundHurtTest, "BestSlayer.Audio.Danger.TroisTaillesDeBlessure")
{
	using namespace BSWorldSoundTestImpl;
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FString Small = WsFirst(FBSAudioRules::HurtCue(Cfg, 0.03f), WsOf(TEXT("severe")));
	const FString Mid = WsFirst(FBSAudioRules::HurtCue(Cfg, 0.12f), WsOf(TEXT("severe")));
	const FString Big = WsFirst(FBSAudioRules::HurtCue(Cfg, 0.35f), WsOf(TEXT("severe")));
	BS_TRUE("petit, moyen, grave", Small == FString(TEXT("hurt_light")) && Mid == FString(TEXT("hurt")) && Big == FString(TEXT("hurt_heavy")));
	BS_TRUE("taille inconnue (invité) : moyenne", FString(FBSAudioRules::HurtCue(Cfg, -1.f)) == FString(TEXT("hero.hurt")));
	FBSAudioConfig Old = Cfg;
	Old.Hurt.bOn = false;
	BS_TRUE("sans la clé : comme avant", FString(FBSAudioRules::HurtCue(Old, 0.35f)) == FString(TEXT("hero.hurt")));
	for (const TCHAR* Type : {TEXT("foudre"), TEXT("faille"), TEXT("feu")})
	{
		const FBSSoundEventDef* Ev = Cfg.FindEvent(FBSAudioRules::DamageTypeEvent(Cfg, Type));
		BS_TRUE("élément : 3 prises courtes", Ev != nullptr && Ev->Files.Num() == 3 && Ev->Priority <= 3);
	}
	BS_PASS;
}

// --- S10, S15 : prêt, raretés ------------------------------------------------------------------------------------------

BS_TEST(FBSWorldSoundReadyTest, "BestSlayer.Audio.Danger.PretUneFoisParCharge")
{
	using namespace BSWorldSoundTestImpl;
	FBSReadyWatch W;
	int32 Told = 0;
	for (int32 I = 0; I < 60; ++I) { Told += W.Tick(0.f) ? 1 : 0; }
	BS_EQ("prête dès l'arrivée : silence", Told, 0);
	for (int32 Use = 0; Use < 3; ++Use)
	{
		for (int32 I = 60; I >= 0; --I) { Told += W.Tick(static_cast<float>(I) / 60.f) ? 1 : 0; }
		for (int32 I = 0; I < 60; ++I) { Told += W.Tick(0.f) ? 1 : 0; }
	}
	BS_EQ("trois recharges : trois sons", Told, 3);
	for (int32 I = 0; I < 10; ++I) { Told += W.Tick(-1.f) ? 1 : 0; }
	BS_EQ("pas de compétence : rien", Told, 3);
	TArray<FString> Files;
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	for (const TCHAR* H : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		for (const TCHAR* Cue : {TEXT("hero.skill_ready"), TEXT("hero.ultimate_ready")})
		{
			const FBSSoundEventDef* Ev = Cfg.FindEvent(WsFirst(Cue, WsOf(H)));
			BS_TRUE("son propre au héros", Ev != nullptr && Ev->bUi && !Files.Contains(Ev->Files[0]));
			if (Ev) { Files.Add(Ev->Files[0]); }
		}
	}
	float Before = -100.f;
	for (const int32 Rank : {0, 1, 3, 4})
	{
		const FBSSoundEventDef* Ev = Cfg.FindEvent(WsFirst(FBSAudioRules::RarityCue(Rank), FBSCueContext()));
		BS_TRUE("la rareté monte", Ev != nullptr && Ev->VolumeDb > Before && !Files.Contains(Ev->Files[0]));
		if (Ev) { Before = Ev->VolumeDb; Files.Add(Ev->Files[0]); }
	}
	const FBSSoundEventDef* Win = Cfg.FindEvent(TEXT("boss_victory"));
	const FBSSoundEventDef* Level = Cfg.FindEvent(TEXT("level_up"));
	BS_TRUE("boss vaincu : plus le son du niveau", Win && Level && Win->Files[0] != Level->Files[0]);
	BS_PASS;
}

// --- S13 : les lieux ---------------------------------------------------------------------------------------------------

BS_TEST(FBSWorldSoundPlacesTest, "BestSlayer.Audio.Lieux.PointsEtEvenementsRares")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	for (const TCHAR* Map : {TEXT("cour"), TEXT("cour_jour"), TEXT("fonderie"), TEXT("radome"), TEXT("astres_morts"), TEXT("debordement"), TEXT("hub")})
	{
		const TArray<FBSPlacePoint>* Points = Cfg.Places.Find(Map);
		BS_TRUE("7 à 10 points (avant : un fond en 2D)", Points != nullptr && Points->Num() >= 7 && Points->Num() <= 10);
		if (!Points) { continue; }
		float Total = 0.f;
		for (int32 I = 0; I < Points->Num(); ++I)
		{
			const FBSPlacePoint& P = (*Points)[I];
			const FBSSoundEventDef* Ev = Cfg.FindEvent(P.Event);
			BS_TRUE("événement déclaré, dernier servi", Ev != nullptr && Ev->Priority == 4);
			if (!P.IsRare()) { continue; }
			Total += 60.f / ((P.MinS + P.MaxS) * 0.5f);
			for (int32 N = 1; N < 40; ++N)
			{
				const float D = FBSWorldSoundRules::RareDelay(P, I, N);
				BS_TRUE("dans l'intervalle, sans hasard", D >= P.MinS && D <= P.MaxS && FMath::Abs(D - FBSWorldSoundRules::RareDelay(P, I, N)) < 0.001f);
			}
		}
		BS_TRUE("4 à 18 événements par minute : un lieu, pas un vacarme", Total >= 4.f && Total <= 18.f);
	}
	BS_TRUE("carte inconnue : rien", Cfg.Places.Find(TEXT("inconnue")) == nullptr);
	BS_TRUE("le fond monte et la musique baisse au calme", Cfg.Places.CalmLiftDb >= 6.f && Cfg.Places.CalmMusicDb <= -3.f);
	BS_PASS;
}

// --- S14 : mixage --------------------------------------------------------------------------------------------------------

BS_TEST(FBSWorldSoundPushTest, "BestSlayer.Audio.Mixage.LaMusiqueSEcarteDevantLesCoups")
{
	using namespace BSWorldSoundTestImpl;
	const FBSMusicPushRules& R = BSAudioTestData::Config().MusicPush;
	FBSMusicPush P;
	BS_NEAR("au repos", P.Tick(R, WsDt), 0.f, 0.001f);
	P.Feed(R, TEXT("telegraph_tank"), 1, 0.f);
	float Deep = 0.f, DownAt = -1.f, BackAt = -1.f;
	for (int32 Ms = 1; Ms <= 800; ++Ms)
	{
		const float Db = P.Tick(R, 0.001f);
		Deep = FMath::Min(Deep, Db);
		if (DownAt < 0.f && Db <= -5.9f) { DownAt = static_cast<float>(Ms); }
		if (DownAt > 0.f && BackAt < 0.f && Db >= -0.1f) { BackAt = static_cast<float>(Ms); }
	}
	BS_NEAR("creux de 6 dB sur une annonce", Deep, -6.f, 0.05f);
	BS_TRUE("en 30 ms, avant la fin de l'attaque", DownAt > 0.f && DownAt <= 32.f);
	BS_TRUE("revenue en moins de 0,45 s", BackAt > 150.f && BackAt < 450.f);
	P.Feed(R, TEXT("fantassin_swing"), 3, 0.f);
	BS_NEAR("un souffle de lame n'écarte rien", P.Tick(R, 0.03f), 0.f, 0.001f);
	P.Feed(R, TEXT("explosion"), 2, -20.f);
	BS_NEAR("un coup lointain non plus", P.Tick(R, 0.03f), 0.f, 0.001f);
	BS_NEAR("le creux et le ducking ne s'ajoutent pas", FBSWorldSoundRules::MusicDipDb(-6.f, -4.f), -2.f, 0.001f);
	BS_NEAR("le ducking seul suffit", FBSWorldSoundRules::MusicDipDb(-2.f, -4.f), 0.f, 0.001f);
	const FBSMasterDynamics& M = BSAudioTestData::Config().Master;
	BS_TRUE("compresseur calmé (avant : -12 dB, 3:1)", M.CompThresholdDb >= -6.f && M.CompRatio <= 2.f);
	BS_PASS;
}

#endif
