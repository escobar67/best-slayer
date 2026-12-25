// Annonces au premier plan, mêlée qui s'écarte, mode nuit, pas des ennemis (BestSlayer.Audio.Premier) : cloud et Unreal.
// Données réelles. À l'échelle d'un combat : unreal/tools/check_melee_mix.py.

#include "Audio/BSAudioRules.h"
#include "Audio/BSDangerMix.h"
#include "Audio/BSWorldSoundRules.h"
#include "BSAudioTestData.h"
#include "BSTestMacros.h"

#if WITH_DEV_AUTOMATION_TESTS || defined(BS_CLOUD_TESTS)

BS_TEST(FBSDangerWhoTest, "BestSlayer.Audio.Premier.QuiAnnonce")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const auto Kind = [&Cfg](const TCHAR* Id)
	{
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		return Ev != nullptr ? FBSDangerMix::Of(Cfg, Id, Ev->Priority) : EBSDangerCall::None;
	};
	BS_TRUE("le Faucheur annonce", Kind(TEXT("telegraph_faucheur")) == EBSDangerCall::Enemy);
	BS_TRUE("la mèche du Pétard aussi", Kind(TEXT("telegraph_petard_3")) == EBSDangerCall::Enemy);
	BS_TRUE("la surcharge du Bourdon, déclarée à part", Kind(TEXT("bourdon_overload")) == EBSDangerCall::Enemy);
	BS_TRUE("le geste d'un boss", Kind(TEXT("bos_contremaitre_windup_pilon")) == EBSDangerCall::Boss);
	BS_TRUE("un appel de boss", Kind(TEXT("telegraph_court_astrarique")) == EBSDangerCall::Boss);
	BS_TRUE("un coup d'épée n'annonce rien", Kind(TEXT("fantassin_swing")) == EBSDangerCall::None);
	BS_TRUE("une frappe non plus", Kind(TEXT("tank_masse")) == EBSDangerCall::None);
	for (const FString& Id : Cfg.EnemyTelegraphs.Values)
	{
		if (Id == TEXT("telegraph_soigneur")) { continue; }   // un soin n'est pas un danger
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		BS_TRUE("toute annonce d'ennemi compte", Ev == nullptr || FBSDangerMix::Of(Cfg, Id, Ev->Priority) == EBSDangerCall::Enemy);
	}
	for (const FString& Id : Cfg.Danger.Also) { BS_TRUE("annonce déclarée à part : elle existe", Cfg.HasEvent(Id)); }
	BS_PASS;
}

BS_TEST(FBSDangerRankTest, "BestSlayer.Audio.Premier.LaPlusGravePasseDevant")
{
	const FBSDangerRules& Rules = BSAudioTestData::Config().Danger;
	BS_TRUE("règles lues", Rules.bOn && Rules.FullCount >= 1 && Rules.OtherDb < 0.f);
	const FString Melee(TEXT("telegraph_faucheur"));
	const FString Sniper(TEXT("telegraph_tireur"));
	const auto Score = [&Rules](const FString& Id, float DistM, float MateM, bool bBehind)
	{
		return FBSDangerMix::Score(Rules, Id, EBSDangerCall::Enemy, DistM, MateM, bBehind);
	};
	BS_TRUE("le plus proche est le plus grave", Score(Melee, 2.f, -1.f, false) < Score(Melee, 6.f, -1.f, false));
	BS_TRUE("un tir porte de loin", Score(Sniper, 8.f, -1.f, false) < Score(Melee, 8.f, -1.f, false));
	BS_TRUE("dans le dos, plus grave", Score(Melee, 3.f, -1.f, true) < Score(Melee, 3.f, -1.f, false));
	BS_TRUE("plus près de mon allié : c'est pour lui", Score(Melee, 5.f, 1.f, false) > Score(Melee, 5.f, -1.f, false));
	BS_TRUE("allié plus loin que moi : rien ne change", Score(Melee, 2.f, 9.f, false) == Score(Melee, 2.f, -1.f, false));

	FBSDangerRank Calls;
	for (int32 I = 0; I < Rules.FullCount; ++I)
	{
		const int32 Rank = Calls.Take(Rules, FVector(1000.f * I, 0.f, 0.f), Score(Melee, 2.f, -1.f, false), 100);
		BS_TRUE("les premières à pleine voix", FBSDangerMix::Front(Rules, EBSDangerCall::Enemy, Rank));
	}
	const int32 Far = Calls.Take(Rules, FVector(0.f, 9000.f, 0.f), Score(Melee, 7.f, -1.f, false), 200);
	BS_TRUE("une lointaine de plus s'efface", !FBSDangerMix::Front(Rules, EBSDangerCall::Enemy, Far));
	const int32 Near = Calls.Take(Rules, FVector(0.f, 5000.f, 0.f), Score(Melee, 1.f, -1.f, false), 220);
	BS_EQ("une plus proche passe devant tout le monde", Near, 0);
	const int32 Boss = Calls.Take(Rules, FVector(0.f, -5000.f, 0.f), FBSDangerMix::Score(Rules, Melee, EBSDangerCall::Boss, 30.f, -1.f, false), 230);
	BS_TRUE("un boss passe toujours", FBSDangerMix::Front(Rules, EBSDangerCall::Boss, Boss) && FBSDangerMix::Front(Rules, EBSDangerCall::Boss, 9));
	const int64 Later = 230 + static_cast<int64>(Rules.WindowS * 1000.f);
	BS_EQ("une annonce ne tient sa place qu'un moment", Calls.Take(Rules, FVector(0.f, 9000.f, 0.f), 5.f, Later), 0);

	FBSDangerRank Fuse;
	for (int32 I = 0; I < 6; ++I) { BS_EQ("les tics d'une même mèche ne se gênent pas", Fuse.Take(Rules, FVector(10.f * I, 0.f, 0.f), 1.f - 0.1f * I, 100 * I), 0); }
	BS_TRUE("sans règle, tout reste devant", FBSDangerMix::Front(FBSDangerRules(), EBSDangerCall::Enemy, 12));
	BS_PASS;
}

BS_TEST(FBSDangerPushTest, "BestSlayer.Audio.Premier.LaMeleeSEcarte")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSFxPushRules& Rules = Cfg.FxPush;
	BS_TRUE("règles lues", Rules.bOn);
	const auto Dip = [&Cfg, &Rules](const TCHAR* Id)
	{
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		return Ev != nullptr ? FBSDangerMix::PushDb(Rules, *Ev, FBSDangerMix::Of(Cfg, Id, Ev->Priority), Ev->Priority) : 1.f;
	};
	BS_TRUE("la lame du héros s'écarte", Dip(TEXT("fantassin_swing")) < 0.f);
	BS_TRUE("la mort d'un ennemi aussi", Dip(TEXT("enemy_die")) < 0.f);
	BS_EQ("une annonce jamais", Dip(TEXT("telegraph_faucheur")), 0.f);
	BS_EQ("l'annonce d'un boss jamais", Dip(TEXT("bos_contremaitre_windup_pilon")), 0.f);
	BS_EQ("un coup grave reçu jamais", Dip(TEXT("hurt_heavy")), 0.f);
	BS_TRUE("l'ultime garde plus que la lame", Dip(TEXT("fantassin_ult_release")) > Dip(TEXT("fantassin_swing")));

	FBSFxPush Push;
	BS_EQ("au repos, rien", Push.Tick(Rules, 0.016f), 0.f);
	Push.Feed(Rules);
	float Top = 0.f;
	float Biggest = 0.f;
	float Before = 0.f;
	for (int32 I = 0; I < 60; ++I)
	{
		const float Share = Push.Tick(Rules, 1.f / 60.f);
		Top = FMath::Max(Top, Share);
		Biggest = FMath::Max(Biggest, FMath::Abs(Share - Before));
		Before = Share;
	}
	BS_EQ("creux entier", Top, 1.f);
	BS_TRUE("jamais une marche : pas de clic", Biggest < 0.7f);
	BS_EQ("rendu en moins d'une seconde", Push.Now(), 0.f);

	BS_EQ("le claquement part entier", FBSDangerMix::DipDb(Rules, -6.f, 1.f, 0.f), 0.f);
	BS_EQ("puis sa queue s'efface", FBSDangerMix::DipDb(Rules, -6.f, 1.f, 1.f), -6.f);

	FBSFxPush Off;
	Off.Feed(FBSFxPushRules());
	BS_EQ("sans règle, rien ne s'écarte", Off.Tick(FBSFxPushRules(), 0.02f), 0.f);
	BS_PASS;
}

BS_TEST(FBSDangerListenTest, "BestSlayer.Audio.Premier.DosNuitEtPas")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSDangerRules& Rules = Cfg.Danger;
	BS_EQ("devant moi, clair", FBSDangerMix::FilterHz(Rules, EBSDangerCall::Enemy, true, false), 0.f);
	BS_EQ("dans mon dos, un peu sourd", FBSDangerMix::FilterHz(Rules, EBSDangerCall::Enemy, true, true), Rules.BehindHz);
	BS_TRUE("mais bien plus clair qu'une annonce au second plan", Rules.BehindHz > 2.f * Rules.OtherHz);
	BS_EQ("un coup n'est jamais filtré", FBSDangerMix::FilterHz(Rules, EBSDangerCall::None, true, true), 0.f);

	const FBSMasterDynamics Day = FBSDangerMix::Dynamics(Cfg, false);
	const FBSMasterDynamics Night = FBSDangerMix::Dynamics(Cfg, true);
	BS_EQ("le jour, rien ne change", Day.CompThresholdDb, Cfg.Master.CompThresholdDb);
	BS_EQ("le jour, aucun gain", Day.CompGainDb, 0.f);
	const auto Out = [](const FBSMasterDynamics& D, float In)
	{
		return In + D.CompGainDb - FMath::Max(In - D.CompThresholdDb, 0.f) * (1.f - 1.f / D.CompRatio);
	};
	BS_TRUE("la nuit, un son faible remonte", Out(Night, -30.f) > Out(Day, -30.f) + 3.f);
	BS_TRUE("et un son fort baisse", Out(Night, 0.f) < Out(Day, 0.f) - 3.f);

	BS_TRUE("les pas les plus proches s'entendent", FBSWorldSoundRules::FoeHeard(Cfg.Bodies, 0) && FBSWorldSoundRules::FoeHeard(Cfg.Bodies, Cfg.Bodies.FoesMax - 1));
	BS_TRUE("pas toute la horde", !FBSWorldSoundRules::FoeHeard(Cfg.Bodies, Cfg.Bodies.FoesMax));
	BS_TRUE("sans limite réglée, tous", FBSWorldSoundRules::FoeHeard(FBSBodyRules(), 40));
	for (const TCHAR* Foe : {TEXT("faucheur"), TEXT("petard"), TEXT("volant")})
	{
		const FBSWalkerDef* Walker = Cfg.Bodies.Find(Foe);
		BS_TRUE("il s'entend venir", Walker != nullptr && Cfg.HasEvent(Walker->Gear));
	}

	TArray<FString> Layers;
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		FBSAudioRules::ImpactLayers(Cfg, EBSImpactTarget::Hero, Hero, false, true, 12, Layers);
		BS_TRUE("ma lame dit quel héros elle touche", Layers.Num() == 1 && Cfg.HasEvent(Layers[0]));
	}
	BS_PASS;
}

#endif
