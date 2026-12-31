// Le corps, le danger et les lieux qu'on entend (BestSlayer.Audio.Corps / Danger / Lieux / Mixage) : cloud et Unreal.
// Données réelles : BSAudioTestData (audio.json et audio_cues.json > audio_overlay).

#include "Audio/BSAudioRules.h"
#include "Audio/BSWorldSoundRules.h"
#include "BSAudioTestData.h"
#include "Net/BSNetHurtTale.h"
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
	BS_TRUE("un Faucheur marche léger (audit du 2026-12-25, I6)", Cfg.Bodies.Find(TEXT("faucheur")) != nullptr && Cfg.Bodies.Find(TEXT("faucheur"))->Weight == TEXT("leger"));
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

BS_TEST(FBSWorldSoundPlatesTest, "BestSlayer.Audio.Corps.PierreOuFerSousLePied")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSWalkerDef& Me = *Cfg.Bodies.Find(TEXT("fantassin"));
	const auto Step = [&](const TCHAR* Map, float X, float Y, float Z) { return FBSWorldSoundRules::StepEvent(Cfg.Bodies, Map, Me, FVector(X, Y, Z)); };
	BS_TRUE("Le torse du moule sonne", Step(TEXT("fonderie"), 11.6f, 0.f, 0.f) == TEXT("pas_metal_moyen"));
	BS_TRUE("Sa jambe reflétée aussi", Step(TEXT("fonderie"), -12.9f, 4.1f, 0.f) == TEXT("pas_metal_moyen")
		&& Step(TEXT("fonderie"), -12.9f, -4.1f, 0.f) == TEXT("pas_metal_moyen"));
	BS_TRUE("La pierre entre les jambes, non", Step(TEXT("fonderie"), -12.9f, 1.f, 0.f) == TEXT("pas_pierre_moyen"));
	BS_TRUE("Le bord de la cour non plus", Step(TEXT("fonderie"), 5.f, 18.f, 0.f) == TEXT("pas_pierre_moyen"));
	// Grille en x 0, z -16 des fiches : devant, à 16 m sur l'axe X d'Unreal
	BS_TRUE("Une grille sonne à sa place", Step(TEXT("fonderie"), 16.f, 2.2f, 0.f) == TEXT("pas_metal_moyen")
		&& Step(TEXT("debordement"), -9.f, 35.5f, 0.f) == TEXT("pas_metal_moyen"));
	BS_TRUE("Au milieu de la grande cour : pierre", Step(TEXT("debordement"), 0.f, 0.f, 0.f) == TEXT("pas_pierre_moyen"));
	BS_TRUE("Debout sur un îlot : fer", Step(TEXT("fonderie"), 5.f, 18.f, 0.8f) == TEXT("pas_metal_moyen"));
	BS_TRUE("Une carte sans plaque ne change pas", Step(TEXT("radome"), 11.6f, 0.f, 0.f) == TEXT("pas_dalle_moyen"));
	int32 Iron = 0, All = 0;
	for (float X = -22.f; X <= 22.f; X += 0.5f)
	{
		for (float Y = -22.f; Y <= 22.f; Y += 0.5f) { ++All; Iron += Step(TEXT("fonderie"), X, Y, 0.f) == TEXT("pas_metal_moyen") ? 1 : 0; }
	}
	BS_TRUE("Le fer reste un événement : de 8 à 25 % de la cour", Iron > All * 0.08 && Iron < All * 0.25);
	for (const FBSWalkerDef& W : Cfg.Bodies.Walkers)
	{
		for (const TCHAR* Map : {TEXT("fonderie"), TEXT("debordement")})
		{
			for (const FVector& P : {FVector(16.0, 0.0, 0.0), FVector(0.0, 0.0, 0.0), FVector(36.0, 8.5, 0.0)})
			{
				const FString Id = FBSWorldSoundRules::StepEvent(Cfg.Bodies, Map, W, P);
				BS_TRUE("Chaque pas a son son", Id.IsEmpty() || Cfg.HasEvent(Id));
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSSwingPitchTest, "BestSlayer.Audio.SouffleQuiMonte")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	BS_TRUE("Le deuxième coup monte", FBSAudioRules::SwingPitch(Cfg, 0) < 1.f && FBSAudioRules::SwingPitch(Cfg, 1) > 1.f);
	BS_NEAR("Le dernier a son propre son : hauteur d'origine", FBSAudioRules::SwingPitch(Cfg, 2), 1.f, 0.0001f);
	BS_NEAR("Au-delà, le dernier", FBSAudioRules::SwingPitch(Cfg, 9), 1.f, 0.0001f);
	BS_NEAR("Sans réglage, rien", FBSAudioRules::SwingPitch(FBSAudioConfig(), 1), 1.f, 0.0001f);
	BS_PASS;
}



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
		// La mort s'entend toujours : le corps tombe sur le bus des effets, la voix est en plus
		TArray<FString> Death;
		FBSAudioRules::ResolveCue(Cfg, BSAudioTestData::Cues(), TEXT("hero.death"), WsOf(H), Death);
		BS_TRUE("mort : le corps, puis la voix", Death.Num() == 2 && Death[0] == FString(TEXT("mort_corps_")) + H && Death[1] == V + TEXT("_mort"));
		const FBSSoundEventDef* Fall = Cfg.FindEvent(FString(TEXT("mort_corps_")) + H);
		BS_TRUE("le corps ignore le curseur des voix", Fall != nullptr && Fall->Bus == FString(TEXT("Effets")) && Fall->Mouth.IsEmpty() && Fall->Priority == 1);
		BS_TRUE("tout dans la même bouche", Cfg.FindEvent(V + TEXT("_effort"))->Mouth == V && Cfg.FindEvent(V + TEXT("_mort"))->Mouth == V);
		BS_TRUE("bus Voix : son curseur les règle", Cfg.FindEvent(V + TEXT("_effort"))->Bus == FString(TEXT("Voix")));
	}
	// Voix éteintes dans les données : plus une voix, le choc reste
	FBSAudioConfig Mute = Cfg;
	Mute.HeroVoices.bOn = false;
	TArray<FString> Out;
	FBSAudioRules::ResolveCue(Mute, BSAudioTestData::Cues(), TEXT("hero.hurt"), WsOf(TEXT("breche")), Out);
	BS_TRUE("éteintes : le choc seul", Out.Num() == 1 && Out[0] == FString(TEXT("hurt")));
	FBSAudioRules::ResolveCue(Mute, BSAudioTestData::Cues(), TEXT("hero.death"), WsOf(TEXT("demain_9")), Out);
	BS_TRUE("éteintes : la mort s'entend encore", Out.Num() == 1 && Out[0] == FString(TEXT("mort_corps_demain_9")));
	FBSAudioRules::ResolveCue(Cfg, BSAudioTestData::Cues(), TEXT("hero.hurt"), WsOf(TEXT("breche")), Out);
	BS_EQ("allumées : le choc et la douleur", Out.Num(), 2);
	BS_TRUE("la douleur coupe l'effort", FBSWorldSoundRules::MouthTakes(2, 3));
	BS_FALSE("l'effort ne coupe pas la mort", FBSWorldSoundRules::MouthTakes(3, 1));
	BS_PASS;
}

BS_TEST(FBSWorldSoundEffortTest, "BestSlayer.Audio.Corps.UnSouffleParEnchainement")
{
	using namespace BSWorldSoundTestImpl;
	const FBSHeroVoiceRules& Rules = BSAudioTestData::Config().HeroVoices;
	for (const float Dt : {1.f / 30.f, 1.f / 60.f, 1.f / 144.f})
	{
		for (const float GapS : {0.3f, 0.45f, 0.8f})
		{
			// Une minute de mêlée sans lâcher la touche
			FBSEffortCounter C;
			TArray<float> At;
			float Since = 0.f;
			for (float T = 0.f; T < 60.f; T += Dt)
			{
				Since = Since + Dt >= GapS ? 0.f : Since + Dt;
				if (C.Tick(Since, Dt, Rules)) { At.Add(T); }
			}
			BS_TRUE("10 à 15 souffles par minute, quelle que soit la cadence", At.Num() >= 10 && At.Num() <= 15);
			float Short = 100.f, Long = 0.f;
			for (int32 I = 1; I < At.Num(); ++I)
			{
				Short = FMath::Min(Short, At[I] - At[I - 1]);
				Long = FMath::Max(Long, At[I] - At[I - 1]);
			}
			BS_TRUE("jamais en cadence", Long - Short > 1.f);
		}
	}
	FBSEffortCounter Alone;
	int32 Breaths = 0;
	for (int32 I = 0; I < 5; ++I)
	{
		for (float S = 0.f; S < 2.f; S += 1.f / 60.f) { Breaths += Alone.Tick(S, 1.f / 60.f, Rules) ? 1 : 0; }
	}
	BS_EQ("coups isolés : aucun", Breaths, 0);
	// La Trempe : le finisher souffle une fois au plus, et son marteau ne prend pas la bouche du héros
	FBSEffortCounter Forge;
	int32 Voices = 0;
	for (int32 Step = 0; Step < 3; ++Step)
	{
		for (float S = 0.f; S < 0.5f; S += 1.f / 60.f) { Voices += Forge.Tick(S, 1.f / 60.f, Rules) ? 1 : 0; }
	}
	BS_EQ("combo fini par la Trempe : une seule voix", Voices, 1);
	for (const TCHAR* H : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		for (const TCHAR* Cue : {TEXT("hero.temper"), TEXT("hero.rebound"), TEXT("hero.rebound_full"), TEXT("hero.heat_lost")})
		{
			TArray<FString> Steel;
			FBSAudioRules::ResolveCue(BSAudioTestData::Config(), BSAudioTestData::Cues(), Cue, WsOf(H), Steel);
			const FBSSoundEventDef* Ev = Steel.Num() == 1 ? BSAudioTestData::Config().FindEvent(Steel[0]) : nullptr;
			BS_TRUE("rebond et Trempe : de l'acier, jamais une voix", Ev != nullptr && Ev->Mouth.IsEmpty() && Ev->Bus != TEXT("Voix"));
		}
	}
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
		{TEXT("grand_recycleur"), TEXT("saws")}, {TEXT("grand_recycleur"), TEXT("magnet")}, {TEXT("grand_recycleur"), TEXT("meltdown")},
		{TEXT("contremaitre"), TEXT("purge")}, {TEXT("contremaitre"), TEXT("exhaust")}, {TEXT("mere_crachat"), TEXT("pustules")}, {TEXT("mere_crachat"), TEXT("glands")}, {TEXT("mere_crachat"), TEXT("pounce")},
		{TEXT("grand_recycleur"), TEXT("scrap")}, {TEXT("grand_recycleur"), TEXT("rebuild")}, {TEXT("astrarique"), TEXT("perigee")}, {TEXT("astrarique"), TEXT("dark_side")}};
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

BS_TEST(FBSWorldSoundStrikeTest, "BestSlayer.Audio.Danger.ChaqueFrappeSonne")
{
	using namespace BSWorldSoundTestImpl;
	BS_TRUE("le Faucheur frappe (avant : muet)", WsFirst(TEXT("enemy.strike"), WsOf(TEXT("faucheur"))) == FString(TEXT("faucheur_frappe")));
	BS_TRUE("masse du Tank (avant : le coup du héros)", WsFirst(TEXT("tank.slam"), WsOf(TEXT("tank"))) == FString(TEXT("tank_masse")));
	BS_TRUE("le Tank n'en joue pas deux", WsFirst(TEXT("enemy.strike"), WsOf(TEXT("tank"))).IsEmpty());
	BS_TRUE("ennemi nouveau : frappe générique", WsFirst(TEXT("enemy.strike"), WsOf(TEXT("ennemi_nouveau"))) == FString(TEXT("ennemi_frappe")));

	BS_PASS;
}

BS_TEST(FBSWorldSoundMissTest, "BestSlayer.Audio.Danger.FrappeRateeDePeu")
{
	const FBSNearMissRules& Rules = BSAudioTestData::Config().NearMiss;
	// L'ennemi part de StartM, passe à SideM de moi pendant LungeS, puis s'arrête (enemies.json : Faucheur, Tank, Volant)
	struct FWsLunge { const TCHAR* Who; float StartM, SpeedMs, LungeS; };
	const FWsLunge Faucheur{TEXT("faucheur"), 3.2f, 14.f, 0.2f}, Tank{TEXT("tank"), 2.6f, 0.f, 0.15f}, Volant{TEXT("volant"), 9.f, 17.f, 0.55f};
	auto Told = [&Rules](const FWsLunge& L, float SideM, float Dot, float Dt, float StruckAt, float DeadAt)
	{
		FBSMissWatch W;
		float X = L.StartM;
		W.Strike(std::sqrt(X * X + SideM * SideM), Dot, Rules);
		int32 N = 0;
		for (float T = Dt; T < 1.5f; T += Dt)
		{
			const bool bStriking = T < L.LungeS;
			if (bStriking) { X -= L.SpeedMs * Dt; }
			if (StruckAt >= 0.f && T >= StruckAt) { W.Cancel(); }
			if (DeadAt >= 0.f && T >= DeadAt) { W.Cancel(); }
			N += W.Tick(std::sqrt(X * X + SideM * SideM), bStriking, Dt, Rules.Reach.Get(L.Who, 0.f)) ? 1 : 0;
		}
		return N;
	};
	for (const float Dt : {1.f / 30.f, 1.f / 60.f, 1.f / 144.f})
	{
		BS_EQ("bond du Faucheur esquivé de côté", Told(Faucheur, 1.8f, 1.f, Dt, -1.f, -1.f), 1);
		BS_EQ("masse du Tank juste devant moi", Told(Tank, 1.f, 1.f, Dt, -1.f, -1.f), 1);
		BS_EQ("plongée du Volant partie de 9 m (avant : jamais armée)", Told(Volant, 1.6f, 1.f, Dt, -1.f, -1.f), 1);
		BS_EQ("plongée qui tombe à 5 m : rien", Told(Volant, 5.f, 1.f, Dt, -1.f, -1.f), 0);
		BS_EQ("touché pendant la frappe : rien", Told(Volant, 1.f, 1.f, Dt, 0.4f, -1.f), 0);
		BS_EQ("touché au dernier instant : rien", Told(Faucheur, 1.f, 1.f, Dt, 0.21f, -1.f), 0);
		BS_EQ("Faucheur tué en plein bond : rien", Told(Faucheur, 1.8f, 1.f, Dt, -1.f, 0.1f), 0);
		BS_EQ("frappe dans l'autre sens : rien", Told(Faucheur, 1.8f, -1.f, Dt, -1.f, -1.f), 0);
	}
	BS_FALSE("un Tireur ne se rate pas au corps à corps", Rules.Reach.Has(TEXT("tireur")));
	BS_PASS;
}

BS_TEST(FBSWorldSoundShotTest, "BestSlayer.Audio.Danger.TirRateDePeuJamaisTirTouche")
{
	const FBSNearMissRules& Rules = BSAudioTestData::Config().NearMiss;
	constexpr float LingerS = 0.16f;   // BSEnemyProjectile.h > PopLingerSeconds : l'orbe éclaté reste là
	constexpr float TouchM = 0.75f;
	enum class EWsEnd { Pass, Touch, Reflect, Wall };
	// Tir à SpeedMs parti de 10 m, décalé de SideM ; EndM : où il s'arrête sur sa route (0 = à ma hauteur)
	auto Told = [&Rules](EWsEnd End, float SpeedMs, float SideM, float EndM, float Dt, bool bGuest)
	{
		FBSPassBy P;
		float X = 10.f, Left = LingerS, V = -SpeedMs;
		bool bPopped = false, bBack = false;
		int32 N = 0;
		for (float T = 0.f; T < 4.f; T += Dt)
		{
			if (!bPopped) { X += V * Dt; }
			const float D = std::sqrt(X * X + SideM * SideM);
			bPopped = bPopped || (End == EWsEnd::Touch && D <= TouchM) || (End == EWsEnd::Wall && X <= EndM);
			if (End == EWsEnd::Reflect && !bBack && D <= EndM) { bBack = true; V = SpeedMs * 1.8f; }
			if (bPopped && (Left -= Dt) <= 0.f) { break; }
			N += P.Tick(D, !bPopped && !bBack, Dt, Rules.ShotM, bGuest ? TouchM : 0.f) ? 1 : 0;
		}
		return N;
	};
	for (const float Dt : {1.f / 30.f, 1.f / 60.f, 1.f / 144.f})
	{
		for (const float Speed : {7.f, 11.f, 18.f})
		{
			BS_EQ("il me touche : jamais « raté »", Told(EWsEnd::Touch, Speed, 0.2f, 0.f, Dt, false), 0);
			BS_EQ("il me touche de biais : non plus", Told(EWsEnd::Touch, Speed, 0.7f, 0.f, Dt, false), 0);
			BS_EQ("je le renvoie à 1,3 m : non", Told(EWsEnd::Reflect, Speed, 0.3f, 1.3f, Dt, false), 0);
			BS_EQ("il éclate sur le mur devant moi : non", Told(EWsEnd::Wall, Speed, 1.f, 0.9f, Dt, false), 0);
			BS_EQ("il éclate sur le mur à ma hauteur : non", Told(EWsEnd::Wall, Speed, 1.f, -0.1f, Dt, false), 0);
			BS_EQ("il me frôle à 1 m et continue : une fois", Told(EWsEnd::Pass, Speed, 1.f, 0.f, Dt, false), 1);
			BS_EQ("il me frôle chez un invité : une fois", Told(EWsEnd::Pass, Speed, 1.f, 0.f, Dt, true), 1);
			BS_EQ("il me traverse chez un invité, l'hôte n'a pas répondu : silence", Told(EWsEnd::Pass, Speed, 0.3f, 0.f, Dt, true), 0);
			BS_EQ("il passe à 5 m : rien", Told(EWsEnd::Pass, Speed, 5.f, 0.f, Dt, false), 0);
		}
	}
	// Mon tir renvoyé, vu chez un invité : un orbe neuf qui naît contre moi et s'en va
	FBSPassBy Mine;
	int32 N = 0;
	for (float D = 1.2f; D < 15.f; D += 0.3f) { N += Mine.Tick(D, true, 1.f / 60.f, Rules.ShotM) ? 1 : 0; }
	BS_EQ("né contre moi : rien", N, 0);
	// Touché par autre chose pendant qu'il passe
	FBSPassBy Cut;
	for (float X = 6.f; X > -6.f; X -= 0.2f)
	{
		if (X < 0.5f) { Cut.Cancel(); }
		N += Cut.Tick(std::sqrt(X * X + 1.f), true, 1.f / 60.f, Rules.ShotM) ? 1 : 0;
	}
	BS_EQ("touché pendant qu'il passe : rien", N, 0);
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
	const FBSReadyRules& Ready = BSAudioTestData::Config().Ready;
	struct FWsTold { int32 Full = 0, Soft = 0; };
	auto Told = [&Ready](float RechargeS, float LullS, bool bFights, int32 Uses)
	{
		// Uses recharges de RechargeS, relancées LullS après « prêt » ; bFights : un coup toutes les 0,4 s, sans arrêt
		FBSReadyWatch W;
		FWsTold N;
		float Since = 100.f;
		auto Step = [&](float Left)
		{
			Since = bFights && Since >= 0.4f ? 0.f : Since + WsDt;
			const EBSReadyTell Tell = W.Tick(Left, Since, WsDt, Ready);
			N.Full += Tell == EBSReadyTell::Full;
			N.Soft += Tell == EBSReadyTell::Soft;
		};
		for (float T = 0.f; T < 1.f; T += WsDt) { Step(0.f); }
		for (int32 Use = 0; Use < Uses; ++Use)
		{
			for (float T = 0.f; T < RechargeS; T += WsDt) { Step(1.f - T / RechargeS); }
			for (float T = 0.f; T < LullS; T += WsDt) { Step(0.f); }
		}
		return N;
	};
	const FWsTold Idle = Told(3.f, 0.f, false, 0);
	BS_TRUE("prête dès l'arrivée : silence", Idle.Full + Idle.Soft == 0);
	const FBSFloatTable Real = BSAudioTestData::SkillCooldowns();
	for (const TCHAR* H : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		const float S = Real.Get(H, 0.f);
		BS_TRUE("vraie recharge lue", S > 1.f && S < 20.f);
		const FWsTold Calm = Told(S, 8.f, false, 3);
		BS_TRUE("vraie recharge, au répit : dite à chaque fois (avant : jamais, sauf Brèche)", Calm.Full == 3 && Calm.Soft == 0);
		const FWsTold Fight = Told(S, 0.2f, true, 10);
		BS_TRUE("en plein enchaînement : dite, mais plus bas", Fight.Full == 0 && Fight.Soft == 10);
		const int32 Uses = FMath::RoundToInt(60.f / (S + 0.2f));
		const FWsTold Minute = Told(S, 0.2f, false, Uses);
		BS_TRUE("relancée sans arrêt une minute : 10 fois au plus à pleine voix, aucune perdue", Minute.Full <= 10 && Minute.Full + Minute.Soft == Uses);
	}
	BS_TRUE("plus bas s'entend plus bas", Ready.SoftDb <= -4.f);
	const FWsTold Cut = Told(Real.Get(TEXT("demain_9"), 0.f) * 0.7f, 8.f, false, 3);
	BS_TRUE("Demain-9 avec 30 % de recharge en moins : toujours dite", Cut.Full == 3);
	const FWsTold Short = Told(1.4f, 3.f, false, 5);
	BS_TRUE("recharge réduite à 1,4 s : muette", Short.Full + Short.Soft == 0);
	FBSReadyWatch None;
	BS_TRUE("pas de compétence : rien", None.Tick(-1.f, 100.f, WsDt, Ready) == EBSReadyTell::None);
	for (const TCHAR* H : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		const FBSSoundEventDef* Grain = BSAudioTestData::Config().FindEvent(FString(TEXT("pret_competence_")) + H);
		BS_TRUE("un grain, 3 prises", Grain != nullptr && Grain->Files.Num() == 3);
		FBSMusicPush Quiet;
		if (Grain) { Quiet.Feed(BSAudioTestData::Config().MusicPush, Grain->Id, Grain->Priority, 0.f); }
		BS_NEAR("il ne creuse pas la musique", Quiet.Tick(BSAudioTestData::Config().MusicPush, 0.03f), 0.f, 0.001f);
	}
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
	for (int32 Ms = 1; Ms <= 1200; ++Ms)
	{
		const float Db = P.Tick(R, 0.001f);
		Deep = FMath::Min(Deep, Db);
		if (DownAt < 0.f && Db <= -5.8f) { DownAt = static_cast<float>(Ms); }
		if (DownAt > 0.f && BackAt < 0.f && Db >= -0.1f) { BackAt = static_cast<float>(Ms); }
	}
	BS_NEAR("creux de 6 dB sur une annonce", Deep, -6.f, 0.15f);
	BS_TRUE("en 30 ms, avant la fin de l'attaque", DownAt > 0.f && DownAt <= 32.f);
	BS_TRUE("revenue en 0,4 à 0,6 s après la tenue", BackAt - 150.f >= 400.f && BackAt - 150.f <= 600.f);
	for (int32 I = 0; I < 600; ++I) { P.Tick(R, WsDt); }
	P.Feed(R, TEXT("fantassin_swing"), 3, 0.f);
	BS_NEAR("un souffle de lame n'écarte rien", P.Tick(R, 0.03f), 0.f, 0.001f);
	P.Feed(R, TEXT("explosion"), 2, -20.f);
	BS_NEAR("un coup lointain non plus", P.Tick(R, 0.03f), 0.f, 0.001f);
	BS_NEAR("le creux et le ducking ne s'ajoutent pas", FBSWorldSoundRules::MusicDipDb(-6.f, -4.f), -2.f, 0.001f);
	BS_NEAR("le ducking seul suffit", FBSWorldSoundRules::MusicDipDb(-2.f, -4.f), 0.f, 0.001f);
	for (const TCHAR* Small : {TEXT("low_health"), TEXT("hurt_light"), TEXT("fantassin_impact"), TEXT("pret_ultime_severe"), TEXT("crit")})
	{
		FBSMusicPush Still;
		Still.Feed(R, Small, 2, 0.f);
		BS_NEAR("le cœur, la petite blessure, « prêt » et mes coups n'écartent rien", Still.Tick(R, 0.03f), 0.f, 0.001f);
	}
	const FBSMasterDynamics& M = BSAudioTestData::Config().Master;
	BS_TRUE("compresseur calmé (avant : -12 dB, 3:1)", M.CompThresholdDb >= -6.f && M.CompRatio <= 2.f);
	BS_PASS;
}

BS_TEST(FBSWorldSoundMeleePushTest, "BestSlayer.Audio.Mixage.LaMusiquePorteLaMelee")
{
	using namespace BSWorldSoundTestImpl;
	const FBSMusicPushRules& R = BSAudioTestData::Config().MusicPush;
	for (const float PerS : {4.f, 6.f, 8.f})
	{
		// 20 s de mêlée : PerS annonces par seconde, à écarts inégaux, et autant de coups ordinaires
		FBSMusicPush P;
		float Next = 0.f, Sum = 0.f, Was = 0.f, Turn = 0.f;
		int32 N = 0, Seen = 0, Swings = 0;
		bool bRising = false;
		for (float T = 0.f; T < 20.f; T += WsDt)
		{
			if (T >= Next)
			{
				P.Feed(R, TEXT("telegraph_tank"), 1, 0.f);
				P.Feed(R, TEXT("explosion"), 2, 0.f);
				Next += (0.5f + static_cast<float>((N++ * 7) % 11) / 10.f) / PerS;
			}
			const float Db = P.Tick(R, WsDt);
			if (T < 2.f) { Was = Turn = Db; continue; }
			Sum += Db;
			++Seen;
			// Une oscillation s'entend à partir de 1 dB
			if (bRising ? Db < Turn - 1.f : Db > Turn + 1.f) { bRising = !bRising; Turn = Db; ++Swings; }
			Turn = bRising ? FMath::Max(Turn, Db) : FMath::Min(Turn, Db);
			Was = Db;
		}
		BS_TRUE("creux moyen de 2 dB au plus (avant : 4 à 5)", Sum / static_cast<float>(Seen) >= -2.f);
		BS_TRUE("elle s'écarte encore un peu", Sum / static_cast<float>(Seen) <= -0.5f);
		BS_TRUE("moins d'une oscillation par seconde (avant : 2,6)", static_cast<float>(Swings) / 2.f / 18.f < 1.f);
		BS_TRUE("sans remonter au-dessus de son niveau", Was <= 0.f);
	}
	BS_PASS;
}

BS_TEST(FBSWorldSoundLowLifeTest, "BestSlayer.Audio.Mixage.MusiqueEtouffeeAVieBasse")
{
	const FBSLowLifeFilter& Filter = BSAudioTestData::Config().LowLife;
	BS_TRUE("réglé", Filter.Hz >= 800.f && Filter.Hz <= 3000.f);
	for (const float Dt : {1.f / 30.f, 1.f / 60.f, 1.f / 144.f})
	{
		float Hz = FBSWorldSoundRules::OpenHz;
		for (float T = 0.f; T < Filter.RampS * 0.5f; T += Dt) { Hz = FBSWorldSoundRules::LowLifeHz(Hz, true, Filter, Dt); }
		BS_TRUE("à mi-descente : ni ouvert ni fermé", Hz < 9000.f && Hz > Filter.Hz * 1.5f);
		for (float T = 0.f; T < Filter.RampS; T += Dt) { Hz = FBSWorldSoundRules::LowLifeHz(Hz, true, Filter, Dt); }
		BS_NEAR("étouffée", Hz, Filter.Hz, 0.5f);
		for (float T = 0.f; T < Filter.RampS + 0.1f; T += Dt) { Hz = FBSWorldSoundRules::LowLifeHz(Hz, false, Filter, Dt); }
		BS_NEAR("soigné : elle se rouvre", Hz, FBSWorldSoundRules::OpenHz, 0.5f);
	}
	BS_NEAR("sans la clé : rien ne change", FBSWorldSoundRules::LowLifeHz(FBSWorldSoundRules::OpenHz, true, FBSLowLifeFilter(), 0.1f), FBSWorldSoundRules::OpenHz, 0.5f);
	BS_PASS;
}

BS_TEST(FBSWorldSoundBossPushTest, "BestSlayer.Audio.Mixage.LaMusiquePorteLeBoss")
{
	using namespace BSWorldSoundTestImpl;
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSMusicPushRules& R = Cfg.MusicPush;
	BS_NEAR("l'ancien ducking sans rampe ne s'ajoute plus", FBSWorldSoundRules::DuckDb(R, -4.f), 0.f, 0.001f);
	BS_NEAR("sans music_push : comme Godot", FBSWorldSoundRules::DuckDb(FBSMusicPushRules(), -4.f), -4.f, 0.001f);
	const TCHAR* Moves[] = {TEXT("hook"), TEXT("pilon"), TEXT("chain"), TEXT("furnace"), TEXT("ram"), TEXT("leap")};
	struct FWsPace { float GapS, WindupS; };
	for (const FWsPace& Pace : {FWsPace{2.5f, 0.9f}, FWsPace{1.8f, 0.7f}, FWsPace{1.5f, 0.6f}})
	{
		// Une minute de Contremaître : annonce courte, geste, frappe, impact, avec les priorités des vraies données
		FBSMusicPush P;
		float Sum = 0.f, Turn = 0.f;
		int32 Seen = 0, Low = 0, Swings = 0, Move = 0;
		bool bRising = false, bStruck = true;
		float Start = 0.f;
		auto Feed = [&P, &Cfg, &R](const FString& Id)
		{
			if (const FBSSoundEventDef* Ev = Cfg.FindEvent(Id)) { P.Feed(R, Id, Ev->Priority, 0.f); }
		};
		for (float T = 0.f; T < 60.f; T += WsDt)
		{
			const FString Name = Moves[Move % 6];
			if (bStruck && T >= Start)
			{
				Feed(TEXT("telegraph_court_contremaitre"));
				Feed(FString(TEXT("bos_contremaitre_windup_")) + Name);
				bStruck = false;
			}
			if (!bStruck && T >= Start + Pace.WindupS)
			{
				Feed(FString(TEXT("bos_contremaitre_attack_")) + Name);
				Feed(TEXT("boss_impact_contremaitre"));
				bStruck = true;
				Start += Pace.GapS;
				++Move;
			}
			const float Db = P.Tick(R, WsDt);
			Sum += Db;
			++Seen;
			Low += Db < -1.f;
			if (bRising ? Db < Turn - 1.f : Db > Turn + 1.f) { bRising = !bRising; Turn = Db; ++Swings; }
			Turn = bRising ? FMath::Max(Turn, Db) : FMath::Min(Turn, Db);
		}
		BS_TRUE("creux moyen de 1 dB au plus", Sum / static_cast<float>(Seen) >= -1.f);
		BS_TRUE("creusée moins d'un tiers du temps (avant : 52 à 80 %)", Low * 3 < Seen);
		BS_TRUE("un souffle par annonce au plus, jamais à la frappe", Swings <= 2 * Move + 2);
	}
	BS_PASS;
}

BS_TEST(FBSWorldSoundGuestHurtTest, "BestSlayer.Audio.Danger.InviteEntendLaVraieBlessure")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	struct FWsWound { float MaxHp, Lost; const TCHAR* Cue; };
	for (const FWsWound& W : {FWsWound{100.f, 5.f, TEXT("hero.hurt_light")}, FWsWound{100.f, 15.f, TEXT("hero.hurt")},
		FWsWound{100.f, 30.f, TEXT("hero.hurt_heavy")}, FWsWound{160.f, 30.f, TEXT("hero.hurt")}, FWsWound{160.f, 40.f, TEXT("hero.hurt_heavy")}})
	{
		const int32 Sent = FBSNetHurtTeller::LossOf(W.MaxHp, W.MaxHp - W.Lost);
		const FString Guest = FBSAudioRules::HurtCue(Cfg, FBSNetHurtTeller::ShareOf(Sent, W.MaxHp));
		BS_TRUE("l'invité entend la taille du coup (avant : petite s'il étourdit, moyenne sinon)", Guest == FString(W.Cue));
		BS_TRUE("la même que chez l'hôte", Guest == FString(FBSAudioRules::HurtCue(Cfg, W.Lost / W.MaxHp)));
	}
	BS_TRUE("PV inconnus : moyenne", FString(FBSAudioRules::HurtCue(Cfg, FBSNetHurtTeller::ShareOf(20, 0.f))) == FString(TEXT("hero.hurt")));
	BS_PASS;
}

#endif
