// Tests de la logique pure des sons et de la musique (BestSlayer.Audio.*) : cloud (g++) et Unreal (PC).
// Données réelles du jeu : BSAudioTestData (audio.json, heroes/fantassin.json, arena_maps.json).

#include "Hero/Common/BSHeroReflex.h"
#include "Audio/BSAudioRules.h"
#include "Audio/BSMusicMixer.h"
#include "Audio/BSMusicModel.h"
#include "Audio/BSMusicScenes.h"
#include "Audio/BSWorldSoundRules.h"
#include "Audio/BSVoiceModel.h"
#include "Enemies/BSSurvivorExit.h"
#include "BSAudioTestData.h"
#include "BSTestMacros.h"

#include <cmath>

#if WITH_DEV_AUTOMATION_TESTS || defined(BS_CLOUD_TESTS)

// --- Voix (R3, CA-02) ------------------------------------------------------------------------------------------------

BS_TEST(FBSAudioVoiceLimitTest, "BestSlayer.Audio.Voix.LimiteParSonEtGlobale")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	BS_EQ("48 voix (audio.json)", Cfg.MaxVoices, 48);
	BS_EQ("4 par son", Cfg.MaxPerSound, 4);
	FBSVoiceModel V(Cfg.MaxVoices, Cfg.MaxPerSound);
	// CA-02 : 20 Pétards explosent au même tick → au plus 4 explosions
	for (int32 I = 0; I < 20; ++I)
	{
		V.Request(TEXT("petard_explosion"), 2, 1000);
	}
	BS_EQ("4 explosions", V.CountOf(TEXT("petard_explosion")), 4);
	// 44 autres sons P3 : la limite globale de 48 est atteinte
	const TCHAR* Names[] = {TEXT("hit_a"), TEXT("hit_b"), TEXT("hit_c"), TEXT("hit_d"), TEXT("hit_e"), TEXT("hit_f"),
		TEXT("hit_g"), TEXT("hit_h"), TEXT("hit_i"), TEXT("hit_j"), TEXT("hit_k"), TEXT("hit_l"), TEXT("hit_m"), TEXT("hit_n")};
	for (int32 I = 0; I < 56; ++I)
	{
		V.Request(Names[I % 14], 3, 1000 + I);
	}
	BS_EQ("limite globale atteinte", V.Count(), 48);
	// Un P4 est refusé quand tout est plein de sons plus importants
	const int32 Before = V.Count();
	const FBSVoiceRequest P4 = V.Request(TEXT("gem"), 4, 2000);
	BS_TRUE("P4 refusé", !P4.bOk || V.Count() <= Before);
	// Un télégraphe de boss simultané est joué (un P1 n'est jamais refusé)
	const FBSVoiceRequest P1 = V.Request(TEXT("telegraph_contremaitre"), 1, 2000);
	BS_TRUE("le P1 joue", P1.bOk);
	BS_PASS;
}

BS_TEST(FBSAudioVoiceStealTest, "BestSlayer.Audio.Voix.VolDeLaMoinsImportante")
{
	FBSVoiceModel V(3, 4);
	const FBSVoiceRequest A = V.Request(TEXT("gem"), 4, 10);
	V.Request(TEXT("hit"), 3, 20);
	V.Request(TEXT("hurt"), 2, 30);
	// Pleine : un P2 vole le P4 (le moins important)
	const FBSVoiceRequest R = V.Request(TEXT("hurt2"), 2, 40);
	BS_TRUE("acceptée", R.bOk);
	BS_EQ("une voix coupée", R.Stop.Num(), 1);
	BS_TRUE("c'est la gemme", R.Stop.Num() == 1 && R.Stop[0] == A.Id);
	BS_FALSE("gemme libérée", V.HasVoice(A.Id));
	// Les P1 ne sont jamais volés : 3 P1, puis un P1 de plus dépasse la limite
	FBSVoiceModel W(2, 4);
	W.Request(TEXT("t1"), 1, 0);
	W.Request(TEXT("t2"), 1, 0);
	BS_FALSE("un P3 ne vole pas un P1", W.Request(TEXT("hit"), 3, 1).bOk);
	BS_TRUE("un P1 passe quand même", W.Request(TEXT("t3"), 1, 1).bOk);
	BS_EQ("3 voix au-delà de la limite", W.Count(), 3);
	// Par son : un son moins important que la plus ancienne instance est refusé
	FBSVoiceModel S(48, 1);
	S.Request(TEXT("x"), 2, 0);
	BS_FALSE("P3 refusé derrière un P2 du même son", S.Request(TEXT("x"), 3, 1).bOk);
	BS_TRUE("P2 remplace", S.Request(TEXT("x"), 2, 2).bOk);
	BS_EQ("toujours 1", S.CountOf(TEXT("x")), 1);
	BS_PASS;
}

// --- Variation (R4, CA-04) -------------------------------------------------------------------------------------------

BS_TEST(FBSAudioVariationTest, "BestSlayer.Audio.Variation.JamaisDeuxFoisLaMeme")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSSoundEventDef* Swing = Cfg.FindEvent(TEXT("fantassin_swing"));
	BS_TRUE("fantassin_swing déclaré", Swing != nullptr);
	const int32 N = Swing ? Swing->Files.Num() : 4;
	int32 Last = -1;
	TArray<int32> Seen;
	for (int32 K = 0; K < 10; ++K)
	{
		const float U = static_cast<float>((K * 37) % 100) / 100.f;   // suite fixe (déterministe)
		const int32 I = FBSVoiceModel::PickVariant(N, Last, U);
		BS_TRUE("dans les bornes", I >= 0 && I < N);
		BS_TRUE("jamais la précédente", I != Last);
		if (!Seen.Contains(I)) Seen.Add(I);
		Last = I;
	}
	BS_TRUE("au moins 3 variantes sur 10 coups (CA-04)", Seen.Num() >= 3);
	BS_EQ("une seule variante : 0", FBSVoiceModel::PickVariant(1, 0, 0.9f), 0);
	// Hauteur : 1 ± pitch_var (0,09 sur l'impact du Fantassin) ; volume ± volume_variation_db / 2 (fidèle au Godot)
	const FBSSoundEventDef* Impact = Cfg.FindEvent(TEXT("fantassin_impact"));
	BS_NEAR("pitch_var propre", Impact ? FBSAudioRules::PitchVarOf(Cfg, *Impact) : 0.f, 0.09f, 1e-5);
	BS_NEAR("pitch_variation commun", Swing ? FBSAudioRules::PitchVarOf(Cfg, *Swing) : 0.f, Cfg.PitchVariation, 1e-6);
	BS_NEAR("hauteur max", FBSVoiceModel::VariationPitch(1.f, 0.09f), 1.09f, 1e-5);
	BS_NEAR("hauteur bornée", FBSVoiceModel::VariationPitch(-3.f, 0.09f), 0.91f, 1e-5);
	BS_NEAR("volume ±1 dB pour 2 dB", FBSVoiceModel::VariationVolumeDb(1.f, Cfg.VolumeVariationDb), Cfg.VolumeVariationDb * 0.5f, 1e-5);
	BS_PASS;
}

BS_TEST(FBSAudioDedupTest, "BestSlayer.Audio.Voix.DoublonDuMemeCoup")
{
	FBSVoiceModel V;
	const FVector Here(100.0, 0.0, 0.0);
	V.NoteStarted(TEXT("fantassin_impact"), true, Here, 1000);
	BS_TRUE("même coup, 1 m plus loin", V.IsDuplicate(TEXT("fantassin_impact"), true, FVector(200.0, 0.0, 0.0), 1020, 40, 150.f));
	BS_FALSE("trop loin", V.IsDuplicate(TEXT("fantassin_impact"), true, FVector(400.0, 0.0, 0.0), 1020, 40, 150.f));
	BS_FALSE("trop tard", V.IsDuplicate(TEXT("fantassin_impact"), true, Here, 1040, 40, 150.f));
	BS_FALSE("un autre son", V.IsDuplicate(TEXT("hit"), true, Here, 1010, 40, 150.f));
	V.NoteStarted(TEXT("card_pick"), false, FVector::ZeroVector, 0);
	BS_TRUE("sans position", V.IsDuplicate(TEXT("card_pick"), false, FVector::ZeroVector, 10, 40, 150.f));
	BS_FALSE("l'un avec, l'autre sans", V.IsDuplicate(TEXT("card_pick"), true, Here, 10, 40, 150.f));
	BS_PASS;
}

// --- Ducking (R2, CA-03) et atténuation (F2) -------------------------------------------------------------------------

BS_TEST(FBSAudioDuckTest, "BestSlayer.Audio.Mixage.DuckingDuTelegrapheDeBoss")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSSoundEventDef* Tel = Cfg.FindEvent(FBSAudioRules::BossTelegraphEvent(Cfg, TEXT("contremaitre")));
	BS_TRUE("télégraphe du Contremaître déclaré", Tel != nullptr);
	FBSVoiceModel V;
	BS_NEAR("rien avant", V.DuckDb(0, Cfg.DuckDb), 0.f, 1e-6);
	if (Tel && FBSAudioRules::Ducks(Tel->Duck, true))
	{
		V.StartDuck(1000, static_cast<int64>(Cfg.DuckHoldS * 1000.f));
	}
	BS_NEAR("−4 dB pendant (CA-03)", V.DuckDb(1500, Cfg.DuckDb), -4.f, 1e-6);
	BS_NEAR("revient après", V.DuckDb(2001, Cfg.DuckDb), 0.f, 1e-6);
	// Le ducking touche les P4 et la musique, jamais les autres sons
	FBSSoundEventDef P4;
	P4.Priority = 4;
	FBSSoundEventDef P3;
	P3.Priority = 3;
	BS_NEAR("P4 baissé", FBSAudioRules::FinalVolumeDb(Cfg, P4, 0.f, 0.f, -4.f), -4.f, 1e-5);
	BS_NEAR("P3 intact", FBSAudioRules::FinalVolumeDb(Cfg, P3, 0.f, 0.f, -4.f), 0.f, 1e-5);
	// Musique : la couche jouée baisse de 4 dB
	FBSMusicMixer Mix;
	Mix.AddTheme(TEXT("boss_contremaitre"), EBSMusicMode::Single, 120.f, true);
	const float Full[3] = {1.f, 1.f, 1.f};
	Mix.Request(Cfg.Music, TEXT("boss_contremaitre"), Full);
	for (int32 K = 0; K < 200; ++K) Mix.Tick(Cfg.Music, 1.f / 60.f, 0.f, 0.f);
	const float Normal = Mix.LayerDb(0, 0);
	Mix.Tick(Cfg.Music, 1.f / 60.f, -4.f, 0.f);
	BS_NEAR("musique −4 dB", Mix.LayerDb(0, 0) - Normal, -4.f, 1e-3);
	// Ducking « boss » : pas de boss présent, pas de ducking
	BS_FALSE("sans boss", FBSAudioRules::Ducks(EBSDuckRule::BossOnly, false));
	BS_PASS;
}

BS_TEST(FBSAudioAttenuationTest, "BestSlayer.Audio.Mixage.AttenuationF2")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const float F = Cfg.SpatialFullM, S = Cfg.SpatialSilentM, P = Cfg.SpatialP1FloorDb;
	BS_NEAR("plein à 5 m", FBSVoiceModel::AttenuationDb(5.f, 3, F, S, P), 0.f, 1e-5);
	BS_NEAR("moitié de l'amplitude à 22,5 m", FBSVoiceModel::AttenuationDb(22.5f, 3, F, S, P), -6.0206f, 1e-3);
	BS_NEAR("silence à 40 m", FBSVoiceModel::AttenuationDb(40.f, 3, F, S, P), -80.f, 1e-5);
	BS_NEAR("P1 jamais sous −18 dB", FBSVoiceModel::AttenuationDb(60.f, 1, F, S, P), -18.f, 1e-5);
	FBSSoundEventDef Door;
	Door.bHasFloorDb = true;
	Door.FloorDb = -3.f;
	BS_NEAR("plancher d'un son de mise en scène", FBSAudioRules::DistanceFloorDb(-80.f, Door), -3.f, 1e-6);
	BS_PASS;
}

// --- Choix des sons (tables d'audio.json) ----------------------------------------------------------------------------

BS_TEST(FBSAudioTablesTest, "BestSlayer.Audio.Choix.ParTypeEtParBoss")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	BS_TRUE("préparation du Tank", FBSAudioRules::TelegraphEvent(Cfg, TEXT("tank")) == FString(TEXT("telegraph_tank")));
	BS_TRUE("type inconnu : générique", FBSAudioRules::TelegraphEvent(Cfg, TEXT("inconnu")) == FString(TEXT("telegraph")));
	BS_TRUE("mort du Faucheur", FBSAudioRules::DeathEvent(Cfg, TEXT("faucheur")) == FString(TEXT("enemy_faucheur_death")));
	BS_TRUE("mort générique", FBSAudioRules::DeathEvent(Cfg, TEXT("inconnu")) == Cfg.CombatEvents.Get(TEXT("killed")));
	BS_TRUE("tir du Tireur", FBSAudioRules::ShotEvent(Cfg, TEXT("tireur")) == FString(TEXT("enemy_tireur_shot")));
	BS_TRUE("le Faucheur ne tire pas", FBSAudioRules::ShotEvent(Cfg, TEXT("faucheur")).IsEmpty());
	BS_TRUE("voix du Contremaître", FBSAudioRules::BossVocalEvent(Cfg, TEXT("contremaitre")) == FString(TEXT("voc_contremaitre")));
	TArray<FString> Layers;
	FBSAudioRules::ImpactLayers(Cfg, EBSImpactTarget::Enemy, TEXT("tank"), false, true, 12, Layers);
	BS_EQ("2 couches sur le Tank", Layers.Num(), 2);
	FBSAudioRules::ImpactLayers(Cfg, EBSImpactTarget::Boss, TEXT("contremaitre"), false, true, 12, Layers);
	BS_EQ("matière du boss", Layers.Num(), 1);
	FBSAudioRules::ImpactLayers(Cfg, EBSImpactTarget::Enemy, TEXT("tank"), true, true, 12, Layers);
	BS_EQ("coup doux : rien", Layers.Num(), 0);
	FBSAudioRules::ImpactLayers(Cfg, EBSImpactTarget::Enemy, TEXT("tank"), false, true, 0, Layers);
	BS_EQ("sans dégâts : rien", Layers.Num(), 0);
	FBSAudioRules::ImpactLayers(Cfg, EBSImpactTarget::Hero, TEXT("fantassin"), false, false, 12, Layers);
	BS_EQ("héros touché : rien", Layers.Num(), 0);
	BS_TRUE("feu", FBSAudioRules::DamageTypeEvent(Cfg, TEXT("feu")) == FString(TEXT("impact_feu")));
	BS_TRUE("foudre (S12)", FBSAudioRules::DamageTypeEvent(Cfg, TEXT("foudre")) == FString(TEXT("impact_foudre")) && Cfg.HasEvent(TEXT("impact_foudre")));
	BS_TRUE("ambiance de La Fonderie déclarée", Cfg.HasEvent(BSAudioTestData::FonderieAmbience()));
	BS_TRUE("esquive lue déclarée", Cfg.HasEvent(BSAudioTestData::ReadDodgeSound()));
	BS_PASS;
}

BS_TEST(FBSAudioCoverageTest, "BestSlayer.Audio.Choix.TelegraphesDistinctsCA06")
{
	// CA-06 : chaque ennemi et boss de la partie courte a sa préparation, aucun fichier partagé entre deux types
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const TCHAR* Enemies[] = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard")};
	TArray<FString> Files;
	TArray<FString> Events;
	for (const TCHAR* E : Enemies)
	{
		Events.Add(FBSAudioRules::TelegraphEvent(Cfg, E));
	}
	Events.Add(FBSAudioRules::BossTelegraphEvent(Cfg, TEXT("contremaitre")));
	for (const FString& Id : Events)
	{
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		BS_TRUE("préparation déclarée", Ev != nullptr && Ev->Files.Num() > 0);
		BS_TRUE("préparation en P1", Ev != nullptr && Ev->Priority == 1);
		if (Ev == nullptr) continue;
		for (const FString& F : Ev->Files)
		{
			BS_FALSE("fichier non partagé", Files.Contains(F));
			Files.Add(F);
		}
	}
	// Toute entrée d'une table renvoie à un événement déclaré (ou est vide : son pas encore produit)
	const FBSStringTable* Tables[] = {&Cfg.EnemyTelegraphs, &Cfg.EnemyDeaths, &Cfg.EnemyShots, &Cfg.EnemyVocals,
		&Cfg.BossTelegraphs, &Cfg.BossVocals, &Cfg.CombatEvents};
	for (const FBSStringTable* T : Tables)
	{
		for (const FString& V : T->Values)
		{
			BS_TRUE("événement de table déclaré", V.IsEmpty() || Cfg.HasEvent(V));
		}
	}
	BS_PASS;
}

BS_TEST(FBSAudioHeroTest, "BestSlayer.Audio.Choix.SonsDuFantassin")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSStringTable Sfx = BSAudioTestData::FantassinSfx();
	auto Key = [](bool bThrust, bool bMoulinet, bool bFinisher, bool bDash)
	{
		return FString(FBSAudioRules::SwingKey(FBSAudioRules::SwingKind(bThrust, bMoulinet, bFinisher, bDash)));
	};
	BS_TRUE("coup simple", Key(false, false, false, false) == FString(TEXT("swing")));
	BS_TRUE("finisher", Key(false, false, true, false) == FString(TEXT("finisher")));
	BS_TRUE("finisher du dash : souffle simple", Key(false, false, true, true) == FString(TEXT("swing")));
	BS_TRUE("moulinet", Key(false, true, true, false) == FString(TEXT("spin")));
	BS_TRUE("percée", Key(true, false, false, false) == FString(TEXT("thrust")));
	const TCHAR* Keys[] = {TEXT("swing"), TEXT("spin"), TEXT("finisher"), TEXT("thrust"), TEXT("impact"), TEXT("dash"), TEXT("plunge")};
	for (const TCHAR* K : Keys)
	{
		BS_TRUE("son d'attaque déclaré", Cfg.HasEvent(FBSAudioRules::HeroSfx(Sfx, K)));
	}
	BS_TRUE("clé absente : repli", FBSAudioRules::HeroSfx(Sfx, TEXT("parry"), TEXT("shield_block")) == FString(TEXT("shield_block")));
	BS_PASS;
}

BS_TEST(FBSAudioVoiceLineTest, "BestSlayer.Audio.Choix.RepliquesR10")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	BS_TRUE("aucune réplique produite", FBSAudioRules::VoiceEvent(Cfg, TEXT("boss_intro"), TEXT("contremaitre")).IsEmpty());
	FBSAudioConfig With = Cfg;
	FBSSoundEventDef& Line = With.Events.AddDefaulted_GetRef();
	Line.Id = TEXT("vo_intro_cm");
	With.VoiceEvents.Set(TEXT("boss_intro_contremaitre"), TEXT("vo_intro_cm"));
	BS_TRUE("réplique précise", FBSAudioRules::VoiceEvent(With, TEXT("boss_intro"), TEXT("contremaitre")) == FString(TEXT("vo_intro_cm")));
	BS_TRUE("une réplique libre", FBSAudioRules::VoiceAllowed(10000, -1, -1, 8000, 1000));
	BS_FALSE("8 s entre deux", FBSAudioRules::VoiceAllowed(10000, 5000, -1, 8000, 1000));
	BS_FALSE("pas sur un télégraphe", FBSAudioRules::VoiceAllowed(10000, -1, 9500, 8000, 1000));
	BS_PASS;
}

BS_TEST(FBSAudioCuesTest, "BestSlayer.Audio.Choix.DeclencheursAudioCues")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSCueTable Cues = BSAudioTestData::Cues();
	const FBSStringTable Sfx = BSAudioTestData::FantassinSfx();
	BS_TRUE("table lue", Cues.Cues.Num() > 20);
	TArray<FString> Out;
	FBSCueContext Tank;
	Tank.Who = TEXT("tank");
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("enemy.windup"), Tank, Out);
	BS_EQ("préparation + voix", Out.Num(), 2);
	BS_TRUE("préparation du Tank d'abord", Out.Num() == 2 && Out[0] == FString(TEXT("telegraph_tank")));
	FBSCueContext Petard;
	Petard.Who = TEXT("petard");
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("enemy.fuse_tick"), Petard, Out);
	BS_EQ("tic de mèche : préparation seule", Out.Num(), 1);
	FBSCueContext Boss;
	Boss.Who = TEXT("contremaitre");
	Boss.bBoss = true;
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("boss.windup"), Boss, Out);
	BS_TRUE("préparation du boss", Out.Num() == 2 && Out[0] == FString(TEXT("telegraph_contremaitre")));
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("boss.death"), Boss, Out);
	BS_EQ("mort du boss : un son (enemy_deaths, sinon combat_events.killed)", Out.Num(), 1);
	FBSCueContext Hero;
	Hero.Who = TEXT("fantassin");
	Hero.HeroSfx = &Sfx;
	Hero.ReadDodgeSound = BSAudioTestData::ReadDodgeSound();
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("hero.finisher"), Hero, Out);
	BS_TRUE("finisher du Fantassin", Out.Num() == 1 && Out[0] == FString(TEXT("fantassin_finisher")));
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("hero.parry"), Hero, Out);
	BS_TRUE("parade absente du kit : repli", Out.Num() == 1 && Out[0] == FString(TEXT("shield_block")));
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("hero.read_dodge"), Hero, Out);
	BS_TRUE("esquive lue", Out.Num() == 1 && Out[0] == FString(TEXT("esquive_lue")));
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("crit"), Hero, Out);
	BS_TRUE("hors table : l'événement du même nom", Out.Num() == 1);
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("rien_du_tout"), Hero, Out);
	BS_EQ("inconnu : rien", Out.Num(), 0);
	// La vague qui cède l'arène : un son par manière de partir, déclaré, bref, et chacun le sien
	TArray<FString> Heard;
	for (const EBSExitStyle Style : {EBSExitStyle::Flee, EBSExitStyle::Blast, EBSExitStyle::Magnet, EBSExitStyle::Rift})
	{
		FBSAudioRules::ResolveCue(Cfg, Cues, BSExitCue::Of(Style), Boss, Out);
		BS_TRUE("départ : un ou deux sons ensemble", Out.Num() == 1 || Out.Num() == 2);
		for (const FString& One : Out)
		{
			BS_TRUE("déclaré", Cfg.HasEvent(One));
			BS_TRUE("aucun son commun à deux manières de partir", !Heard.Contains(One));
			Heard.Add(One);
		}
	}
	BS_TRUE("ceux qui restent ne font aucun bruit de départ", FString(BSExitCue::Of(EBSExitStyle::None)).IsEmpty());
	// Chaque déclencheur fixe (hors règles par type) joue au moins un son déclaré pour le Fantassin et la partie courte
	FBSCueContext Any = Hero;
	for (int32 I = 0; I < Cues.Cues.Num(); ++I)
	{
		const FString& Cue = Cues.Cues[I];
		Any.bBoss = Cue.StartsWith(TEXT("boss."));
		Any.Who = Cue.StartsWith(TEXT("enemy.")) ? FString(TEXT("tireur")) : (Any.bBoss ? FString(TEXT("contremaitre")) : FString(TEXT("fantassin")));
		FBSAudioRules::ResolveCue(Cfg, Cues, Cue, Any, Out);
		const bool bOptional = Cue == FString(TEXT("hero.ult_windup")) || Cue == FString(TEXT("hero.ult_release"))
			|| Cue == FString(TEXT("hero.blade_throw")) || Cue == FString(TEXT("hero.blade_catch"))
			|| Cue == FString(TEXT("enemy.strike"));   // le Tireur frappe par son tir (enemy.shot)
		BS_TRUE("le déclencheur joue un son", bOptional || Out.Num() > 0);
	}
	BS_PASS;
}

// Contrôle AAA n° 3 (S26, E27) : sons propres à Unreal (audio_cues.json > audio_overlay) fusionnés à audio.json
BS_TEST(FBSAudioOverlayTest, "BestSlayer.Audio.Choix.SonsPropresUnreal")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSCueTable Cues = BSAudioTestData::Cues();
	TArray<FString> Out;
	FBSCueContext Ui;
	FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("ui.refuse"), Ui, Out);
	BS_TRUE("refus : son propre", Out.Num() == 1 && Out[0] == FString(TEXT("ui_refuse")));
	const FBSSoundEventDef* Refuse = Cfg.FindEvent(TEXT("ui_refuse"));
	BS_TRUE("refus sur le bus Interface, jamais spatialisé", Refuse != nullptr && Refuse->Bus == TEXT("Interface") && Refuse->bUi);
	BS_TRUE("refus martelé : délai minimal", Refuse != nullptr && Refuse->MinIntervalS > 0.1f);
	BS_TRUE("refus distinct de la validation", Refuse != nullptr && !Refuse->Files.Contains(TEXT("hero_lock_1.wav")) && !Refuse->Files.Contains(TEXT("shield_block_1.wav")));
	for (const TCHAR* Who : {TEXT("soigneur"), TEXT("volant")})
	{
		FBSCueContext Enemy;
		Enemy.Who = Who;
		FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("enemy.death"), Enemy, Out);
		BS_TRUE("mort propre", Out.Num() == 1 && Out[0] == FString(TEXT("enemy_")) + Who + TEXT("_death"));
		FBSAudioRules::ResolveCue(Cfg, Cues, TEXT("enemy.windup"), Enemy, Out);
		BS_TRUE("annonce + voix propres", Out.Num() == 2 && Out[1] == FString(TEXT("enemy_")) + Who + TEXT("_voc"));
		const FBSSoundEventDef* Tele = Out.Num() > 0 ? Cfg.FindEvent(Out[0]) : nullptr;
		BS_TRUE("annonce faite pour Unreal (plus la voix du boss)", Tele != nullptr && Tele->Files.Num() > 0 && Tele->Files[0].StartsWith(TEXT("ue_")));
		const TArray<FString>* Impacts = Cfg.EnemyImpacts.Find(Who);
		BS_TRUE("impacts propres", Impacts != nullptr && Impacts->Num() == 2);
	}
	// Frappe au rebond : un son à elle par annonce, jamais celui d'une reprise d'arme, d'un renvoi ou d'un critique
	TSet<FString> Forged;
	for (const TCHAR* Cue : {TEXT("hero.rebound_first"), TEXT("hero.rebound"), TEXT("hero.rebound_full"), TEXT("hero.temper"), TEXT("hero.heat_lost")})
	{
		FBSAudioRules::ResolveCue(Cfg, Cues, Cue, Ui, Out);
		const FBSSoundEventDef* Own = Out.Num() == 1 ? Cfg.FindEvent(Out[0]) : nullptr;
		BS_TRUE("rebond : son propre", Own != nullptr && Own->Files.Num() == 1 && Own->Files[0].StartsWith(TEXT("ue_")));
		if (Own != nullptr) { Forged.Add(Own->Files[0]); }
	}
	BS_EQ("rebond : cinq annonces, cinq sons", Forged.Num(), 5);
	// Attaque de dash essoufflée, puis de nouveau entière : jamais muettes, jamais l'une pour l'autre ni pour la chaleur perdue
	for (const EBSHeroReflexKind Kind : {EBSHeroReflexKind::RushTired, EBSHeroReflexKind::RushReady})
	{
		FBSHeroReflexEvent Told;
		Told.Kind = Kind;
		FBSAudioRules::ResolveCue(Cfg, Cues, *BSHeroReflexCue(Told), Ui, Out);
		const FBSSoundEventDef* Own = Out.Num() == 1 ? Cfg.FindEvent(Out[0]) : nullptr;
		BS_TRUE("dash essoufflé : un son", Own != nullptr && Own->Files.Num() > 0 && !Forged.Contains(Own->Files[0]));
		BS_TRUE("aucun délai : chaque attaque s'entend", Own != nullptr && Own->MinIntervalS <= 0.f);
		if (Own != nullptr) { Forged.Add(Own->Files[0]); }
	}
	const FBSSoundEventDef* Heal = Cfg.FindEvent(TEXT("soigneur_soin"));
	BS_TRUE("soin : plus le son des récompenses", Heal != nullptr && !Heal->Files.Contains(TEXT("level_up_1.wav")) && !Heal->Files.Contains(TEXT("gem_1.wav")));
	int32 Count = 0;
	for (const FBSSoundEventDef& E : Cfg.Events)
	{
		Count += E.Id == TEXT("soigneur_soin") ? 1 : 0;
	}
	BS_EQ("remplacé, pas doublé", Count, 1);
	BS_PASS;
}

// --- Musique (F1, R9, CA-05) -----------------------------------------------------------------------------------------

BS_TEST(FBSMusicIntensityTest, "BestSlayer.Audio.Musique.IntensiteCA05")
{
	FBSMusicConfig M = BSAudioTestData::Config().Music;
	M.Score.bOn = false;   // règles de Godot
	const float I = FBSMusicModel::Intensity(M, 20, 30, 0.5f, 10);
	BS_NEAR("0,58", I, 0.5833f, 1e-3);
	const FBSMusicTarget T = FBSMusicModel::Targets(M, EBSMusicPhase::Wave, I, TEXT(""), false, TEXT(""), 10);
	BS_NEAR("base", T.Layers[0], 1.f, 1e-6);
	BS_NEAR("percussions", T.Layers[1], 1.f, 1e-6);
	BS_NEAR("pas de cuivres", T.Layers[2], 0.f, 1e-6);
	const FBSMusicTarget Dead = FBSMusicModel::Targets(M, EBSMusicPhase::Boss, 1.f, TEXT("contremaitre"), true, TEXT(""), 3);
	BS_NEAR("héros à terre : percussions ≤ 0,4", Dead.Layers[1], 0.4f, 1e-6);
	BS_NEAR("héros à terre : cuivres coupés", Dead.Layers[2], 0.f, 1e-6);
	// Lissage : après smoothing_s, ~63 % du chemin
	float S = 0.f;
	for (int32 K = 0; K < 120; ++K) S = FBSMusicModel::Smooth(M, S, 1.f, M.SmoothingS / 120.f);
	BS_NEAR("lissage exponentiel", S, 1.f - FMath::Exp(-1.f), 1e-3);
	BS_PASS;
}

BS_TEST(FBSMusicScoreTest, "BestSlayer.Audio.Musique.CouchesQuiMontent")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	BS_TRUE("partition lue", M.Score.bOn);
	const auto At = [&M](EBSMusicPhase Phase, float I) { return FBSMusicModel::Targets(M, Phase, I, TEXT(""), false, TEXT(""), 1); };
	const FBSMusicTarget Prep = At(EBSMusicPhase::Prep, 0.f), Break = At(EBSMusicPhase::Break, 1.f), Calm = At(EBSMusicPhase::Wave, 0.f);
	for (int32 L = 1; L < FBSMusicModel::LayerCount; ++L)
	{
		BS_TRUE("la vague la plus calme reste plus vive que la pause", Calm.Layers[L] > Break.Layers[L] && Break.Layers[L] >= Prep.Layers[L]);
		float Last = Calm.Layers[L];
		for (int32 K = 1; K <= 100; ++K)
		{
			const float Now = At(EBSMusicPhase::Wave, static_cast<float>(K) / 100.f).Layers[L];
			BS_TRUE("monte sans saut", Now >= Last && Now - Last < 0.05f);
			Last = Now;
		}
		BS_NEAR("tout au plus fort", Last, 1.f, 1e-6);
	}
	// Première vague, foule du moment pleine, vie pleine : la batterie est là
	const float First = FBSMusicModel::Intensity(M, 8, 8, 1.f, 1);
	BS_TRUE("batterie pleine dès la première vraie foule", At(EBSMusicPhase::Wave, First).Layers[1] > 0.95f);
	float Boss[3];
	FBSMusicModel::BossLayers(M, true, 1, 3, false, Boss);
	BS_NEAR("entrée du boss : batterie coupée", Boss[1], 0.f, 1e-6);
	FBSMusicModel::BossLayers(M, false, 3, 3, false, Boss);
	BS_NEAR("dernière phase : tout", Boss[2], 1.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSMusicThemesTest, "BestSlayer.Audio.Musique.ThemesDeLaFonderieEtDuBoss")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	const FString A = TEXT("arena_fonderie_a"), B = TEXT("arena_fonderie_b");
	BS_TRUE("vague 1 : a", FBSMusicModel::ArenaThemeOf(M, TEXT("fonderie"), 1, EBSMusicPhase::Wave) == A);
	BS_TRUE("vague 2 : a", FBSMusicModel::ArenaThemeOf(M, TEXT("fonderie"), 2, EBSMusicPhase::Wave) == A);
	BS_TRUE("pause après la vague 2 : b (au calme)", FBSMusicModel::ArenaThemeOf(M, TEXT("fonderie"), 2, EBSMusicPhase::Break) == B);
	BS_TRUE("vague 3 : b", FBSMusicModel::ArenaThemeOf(M, TEXT("fonderie"), 3, EBSMusicPhase::Wave) == B);
	BS_TRUE("vague 5 : a", FBSMusicModel::ArenaThemeOf(M, TEXT("fonderie"), 5, EBSMusicPhase::Wave) == A);
	BS_TRUE("carte inconnue : arena", FBSMusicModel::ArenaThemeOf(M, TEXT("nulle_part"), 1, EBSMusicPhase::Wave) == FString(TEXT("arena")));
	BS_TRUE("thème du Contremaître", FBSMusicModel::ThemeFor(M, EBSMusicPhase::Boss, TEXT("contremaitre"), TEXT("fonderie"), 3)
		== FString(TEXT("boss_contremaitre")));
	BS_TRUE("menu : hub", FBSMusicModel::Targets(M, EBSMusicPhase::Menu, 0.f, TEXT(""), false, TEXT(""), 0).Theme == FString(TEXT("hub")));
	TArray<FString> Local;
	FBSMusicModel::BossLocalThemes(M, TEXT("contremaitre"), true, Local);
	BS_EQ("final, propre (le repli est le même)", Local.Num(), 2);
	BS_TRUE("combat_final d'abord", Local.Num() > 0 && Local[0] == FString(TEXT("combat_final")));
	BS_TRUE("victoire", FBSMusicModel::EndThemeFor(M, 1) == M.EndVictory);
	BS_TRUE("égalité : son propre thème (S18), plus de silence", FBSMusicModel::EndThemeFor(M, 2, true) == FString(TEXT("bs_egalite")));
	BS_PASS;
}

BS_TEST(FBSMusicBossLayersTest, "BestSlayer.Audio.Musique.CouchesDuBossParPhase")
{
	FBSMusicConfig M = BSAudioTestData::Config().Music;
	M.Score.bOn = false;   // règles de Godot
	float L[3];
	FBSMusicModel::BossLayers(M, true, 1, 3, false, L);
	BS_NEAR("entrée : base seule", L[1], 0.f, 1e-6);
	FBSMusicModel::BossLayers(M, false, 1, 3, false, L);
	BS_NEAR("phase 1 : percussions", L[1], 1.f, 1e-6);
	BS_NEAR("phase 1 : pas de cuivres", L[2], 0.f, 1e-6);
	FBSMusicModel::BossLayers(M, false, 2, 3, false, L);
	BS_NEAR("phase 2 : à mi-chemin", L[2], 0.5f, 1e-6);
	FBSMusicModel::BossLayers(M, false, 3, 3, false, L);
	BS_NEAR("dernière phase : tout", L[2], 1.f, 1e-6);
	int32 Phase = 0, Count = 0;
	TArray<float> Thr;
	Thr.Add(0.66f);
	Thr.Add(0.33f);
	FBSMusicModel::BossPhaseOf(0.4f, Thr, Phase, Count);
	BS_EQ("phase 2", Phase, 2);
	BS_EQ("sur 3", Count, 3);
	BS_PASS;
}

BS_TEST(FBSMusicTempoTest, "BestSlayer.Audio.Musique.CalageSurLaMesure")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	BS_NEAR("mesure de 2 s à 120 bpm", FBSMusicModel::SecondsToNextBar(2.5f, 120.f, 4), 1.5f, 1e-4);
	BS_NEAR("sur la barre", FBSMusicModel::SecondsToNextBar(4.f, 120.f, 4), 0.f, 1e-6);
	BS_NEAR("tempo inconnu", FBSMusicModel::SecondsToNextBar(1.f, 0.f, 4), 0.f, 1e-6);
	float Bpm = 0.f;
	int32 Beats = 0;
	FBSMusicModel::TempoOf(M, TEXT("arena"), Bpm, Beats);
	BS_NEAR("arena 80 bpm", Bpm, 80.f, 1e-4);
	FBSMusicModel::TempoOf(M, TEXT("local_arena"), Bpm, Beats);
	BS_NEAR("local_<nom> prend <nom>", Bpm, 80.f, 1e-4);
	FBSMusicModel::TempoOf(M, TEXT("absent"), Bpm, Beats);
	BS_NEAR("défaut", Bpm, M.Bpm, 1e-4);
	// Mixeur : arena (80 bpm, mesure de 3 s) joue depuis 1 s ; le passage au thème du boss attend 2 s
	FBSMusicMixer Mix;
	const int32 Arena = Mix.AddTheme(TEXT("arena"), EBSMusicMode::Single, 300.f, true);
	const int32 Boss = Mix.AddTheme(TEXT("boss_contremaitre"), EBSMusicMode::Single, 300.f, true);
	const float Base[3] = {1.f, 0.f, 0.f};
	Mix.Request(M, TEXT("arena"), Base);
	BS_TRUE("arena démarre", Mix.Starts().Contains(Arena));
	Mix.ClearCommands();
	for (int32 K = 0; K < 60; ++K) Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
	const float Full[3] = {1.f, 1.f, 1.f};
	Mix.Request(M, TEXT("boss_contremaitre"), Full);
	Mix.ClearCommands();
	for (int32 K = 0; K < 60; ++K) Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
	BS_TRUE("1 s après : pas encore appliqué", Mix.AppliedTheme() == FString(TEXT("arena")));
	for (int32 K = 0; K < 66; ++K) Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
	BS_TRUE("à la barre : le boss", Mix.AppliedTheme() == FString(TEXT("boss_contremaitre")));
	// Fondu croisé : l'arène s'éteint en theme_fade_s puis s'arrête ; le boss monte en layer_fade_s
	for (int32 K = 0; K < static_cast<int32>(M.ThemeFadeS * 60.f) + 5; ++K) Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
	BS_TRUE("arena arrêtée", Mix.Stops().Contains(Arena));
	BS_FALSE("arena ne joue plus", Mix.Theme(Arena).bPlaying);
	BS_NEAR("boss au plein", Mix.Theme(Boss).Vol[0], 1.f, 1e-4);
	BS_NEAR("piste unique : couche 0 seule", Mix.LayerDb(Boss, 1), FBSMusicMixer::SilentDb, 1e-6);
	BS_PASS;
}

namespace BSMusicTestKit
{
	/** Trois thèmes à couches, la vague en cours sur l'arène, tout au plein. */
	void Start(const FBSMusicConfig& M, FBSMusicMixer& Mix)
	{
		Mix.AddTheme(TEXT("arena"), EBSMusicMode::Layers, 108.f, true);
		Mix.AddTheme(TEXT("boss_contremaitre"), EBSMusicMode::Layers, 127.f, true);
		const float Full[3] = {1.f, 1.f, 1.f};
		Mix.Request(M, TEXT("arena"), Full);
		for (int32 K = 0; K < 500; ++K) { Mix.Tick(M, 1.f / 60.f, 0.f, 0.f); }
		Mix.ClearCommands();
	}

	/** Une image comme UBSAudioSubsystem::TickMusic. */
	FBSMusicScene Step(const FBSMusicConfig& M, FBSMusicMixer& Mix, FBSMusicScenes& Scenes, const FBSMusicMoment& Moment,
		const TCHAR* Theme, float Drums = 1.f)
	{
		FBSMusicMoment Now = Moment;
		int32 Beats = 0;
		FBSMusicModel::TempoOf(M, Mix.AppliedTheme(), Now.BeatS, Beats);
		const int32 Playing = Mix.Find(Mix.AppliedTheme()); // -1 pendant un silence
		Now.ToBeatS = FBSMusicModel::SecondsToNextBar(Playing >= 0 ? Mix.Theme(Playing).PositionS : 0.f, Now.BeatS, 1);
		Now.BeatS = 60.f / Now.BeatS;
		const FBSMusicScene Scene = Scenes.Tick(M, Now, 1.f / 60.f);
		const float Down = Scene.bBreak || Moment.bPaused ? M.Score.Break[1] : 1.f;
		const float Alone = Scene.bAlone ? 0.f : 1.f;
		const float L[3] = {Alone, FMath::Min(Drums, Down) * Alone, Alone};
		Mix.SetMoment(Scene.bNow, Scene.FadeS);
		Mix.Request(M, Scene.bHold ? FString() : FString(Theme), L);
		Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
		return Scene;
	}
}

// S18 : l'arrivée d'un boss coupe la vague net, son motif joue seul, puis son thème attaque sur son premier temps
BS_TEST(FBSMusicBossEntryTest, "BestSlayer.Audio.Musique.LeBossArriveSurSonMotif")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	FBSMusicScenes Scenes;
	BSMusicTestKit::Start(M, Mix);
	FBSMusicMoment Now;
	BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("arena"));
	Now.BossId = TEXT("contremaitre");
	const FBSMusicScene First = BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("boss_contremaitre"));
	BS_TRUE("motif du boss dès son apparition", First.Sting == FString(TEXT("mus_boss_contremaitre")) && First.bHold);
	float ArenaGoneAt = -1.f, BossFullAt = -1.f;
	int32 Stings = 0;
	for (int32 K = 1; K < 400; ++K)
	{
		Stings += BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("boss_contremaitre")).Sting.IsEmpty() ? 0 : 1;
		const float At = static_cast<float>(K) / 60.f;
		if (ArenaGoneAt < 0.f && Mix.Theme(Mix.Find(TEXT("arena"))).Vol[0] <= 0.001f) { ArenaGoneAt = At; }
		if (BossFullAt < 0.f && Mix.Theme(Mix.Find(TEXT("boss_contremaitre"))).Vol[0] >= 0.999f) { BossFullAt = At; }
	}
	const float Hold = M.Score.BossHoldS.Get(TEXT("contremaitre"));
	BS_TRUE("la vague se tait en moins de 0,3 s (3 s de barre puis 2 s de fondu avant)", ArenaGoneAt > 0.f && ArenaGoneAt < 0.3f);
	BS_NEAR("le thème du boss est là à la fin du motif, sans fondu d'entrée", BossFullAt, Hold, 0.1f);
	BS_EQ("motif joué une seule fois", Stings, 0);
	BS_PASS;
}

BS_TEST(FBSMusicPhaseBreakTest, "BestSlayer.Audio.Musique.NouvellePhaseEtPauseRetombentSurLaBarre")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	FBSMusicScenes Scenes;
	BSMusicTestKit::Start(M, Mix);
	FBSMusicMoment Now;
	Now.BossId = TEXT("contremaitre");
	for (int32 K = 0; K < 600; ++K) { BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("boss_contremaitre")); }
	const FBSMusicThemeState& Boss = Mix.Theme(Mix.Find(TEXT("boss_contremaitre")));
	BS_NEAR("batterie pleine au combat", Boss.Vol[1], 1.f, 1e-3);
	const float Bar = 4.f * 60.f / 113.f;
	float ReturnAt = 0.f;
	const auto CutThenBack = [&](int32 HeldFrames)
	{
		float Low = 1.f, BackAt = -1.f, LastPos = 0.f;
		for (int32 K = 0; K < 400; ++K)
		{
			if (K == HeldFrames) { Now.bPaused = false; }
			BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("boss_contremaitre"));
			Low = FMath::Min(Low, Boss.Vol[1]);
			if (BackAt < 0.f && K > 60 && Boss.Vol[1] > 0.3f && Low < 0.1f) { BackAt = ReturnAt = Boss.PositionS; LastPos = std::fmod(BackAt, Bar); }
		}
		BS_TRUE("la batterie se tait", Low < 0.01f);
		BS_TRUE("elle revient d'un coup sur la barre (moins de 0,06 s après)", BackAt > 0.f && (LastPos < 0.06f || Bar - LastPos < 0.02f));
	};
	Now.BossPhase = 2;
	const float CutAt = Boss.PositionS;
	CutThenBack(-1);       // nouvelle phase
	BS_TRUE("trou d'une mesure et 1,2 s au plus", ReturnAt - CutAt >= 1.2f && ReturnAt - CutAt <= 1.2f + Bar + 0.06f);
	Now.bPaused = true;
	CutThenBack(90);       // pause des cartes
	// Soin du boss puis nouvelle descente : pas de motif rejoué pour une phase déjà vue
	Now.BossPhase = 1;
	BS_TRUE("retour en arrière muet", Scenes.Tick(M, Now, 0.016f).Sting.IsEmpty());
	Now.BossPhase = 2;
	BS_TRUE("phase déjà vue muette", Scenes.Tick(M, Now, 0.016f).Sting.IsEmpty());
	Now.BossPhase = 3;
	BS_TRUE("phase 3 : motif", Scenes.Tick(M, Now, 0.016f).Sting == FString(TEXT("mus_phase_contremaitre")));
	Now.bOver = true;
	Now.BossPhase = 4;
	const FBSMusicScene End = Scenes.Tick(M, Now, 0.016f);
	BS_TRUE("fin de partie : tout de suite, sans motif de phase", End.bNow && End.Sting.IsEmpty() && !End.bBreak);
	BS_PASS;
}

// Arrêt sur image : le monde ralentit à 4 %, la carte son non. L'horloge de la musique suit le temps réel
BS_TEST(FBSMusicRealClockTest, "BestSlayer.Audio.Musique.ArretSurImageNeDecalePasLaMusique")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	BSMusicTestKit::Start(M, Mix);
	const float From = Mix.Theme(Mix.Find(TEXT("arena"))).PositionS;
	FBSMusicClock RealClock;
	double Real = 50.0;
	float World = 0.f;
	BS_NEAR("première image : pas de saut", RealClock.Step(Real), 0.f, 1e-6);
	for (int32 K = 0; K < 18; ++K)   // 180 ms
	{
		Real += 0.01;
		World += 0.01f * 0.04f;
		Mix.Tick(M, RealClock.Step(Real), 0.f, 0.f);
	}
	BS_NEAR("la musique a avancé de 180 ms", Mix.Theme(Mix.Find(TEXT("arena"))).PositionS - From, 0.18f, 1e-3);
	BS_TRUE("le monde, de 7 ms seulement", World < 0.008f);
	BS_NEAR("nouveau monde : l'horloge ne recule pas", RealClock.Step(1.0), 0.f, 1e-6);
	FBSMusicStings Stings;
	Stings.Push(TEXT("phase"), 0.1f);
	Stings.Push(TEXT("ultime"), 0.05f);
	BS_TRUE("rien avant l'heure", Stings.Tick(0.04f).IsEmpty());
	BS_TRUE("le plus proche d'abord", Stings.Tick(0.02f) == FString(TEXT("ultime")));
	BS_TRUE("l'autre n'est pas perdu", Stings.Tick(0.05f) == FString(TEXT("phase")) && Stings.Tick(1.f).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMusicEndSilenceTest, "BestSlayer.Audio.Musique.FinDePartieEteintLAncienTheme")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	FBSMusicScenes Scenes;
	BSMusicTestKit::Start(M, Mix);
	Mix.AddTheme(M.EndVictory, EBSMusicMode::Single, 16.f, false);
	FBSMusicMoment Now;
	Now.bOver = true;
	float GoneAt = -1.f, WonAt = -1.f;
	for (int32 K = 1; K <= 120; ++K)
	{
		BSMusicTestKit::Step(M, Mix, Scenes, Now, *M.EndVictory);
		const FBSMusicThemeState& Old = Mix.Theme(Mix.Find(TEXT("arena")));
		if (GoneAt < 0.f && Old.Vol[0] <= 0.001f && Old.Vol[1] <= 0.001f && Old.Vol[2] <= 0.001f) { GoneAt = K / 60.f; }
		if (WonAt < 0.f && Mix.Theme(Mix.Find(M.EndVictory)).Vol[0] >= 0.999f) { WonAt = K / 60.f; }
	}
	BS_TRUE("l'ancien thème est muet dans la coupure (1,2 s avant)", GoneAt > 0.f && GoneAt < M.Score.CutFadeS + 0.05f);
	BS_TRUE("il est arrêté", !Mix.Theme(Mix.Find(TEXT("arena"))).bPlaying);
	BS_TRUE("la victoire garde son attaque", WonAt > 0.f && WonAt < 0.1f);
	BS_PASS;
}

// Redemandée à chaque image pendant une minute, la piste de fin ne part qu'une fois (4 départs avant)
BS_TEST(FBSMusicEndOnceTest, "BestSlayer.Audio.Musique.PisteDeFinJoueeUneFois")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	FBSMusicScenes Scenes;
	BSMusicTestKit::Start(M, Mix);
	const int32 Won = Mix.AddTheme(M.EndVictory, EBSMusicMode::Single, 16.79f, false);
	FBSMusicMoment Now;
	Now.bOver = true;
	int32 Starts = 0;
	const auto Minute = [&]()
	{
		for (int32 K = 0; K < 3600; ++K)
		{
			BSMusicTestKit::Step(M, Mix, Scenes, Now, *M.EndVictory);
			Starts += Mix.Starts().Contains(Won) ? 1 : 0;
			Mix.ClearCommands();
		}
	};
	Minute();
	BS_EQ("un seul départ en 60 s", Starts, 1);
	BS_TRUE("puis le silence", !Mix.Theme(Won).bPlaying);
	Now.bOver = false;
	for (int32 K = 0; K < 300; ++K) { BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("arena")); }
	Mix.ClearCommands();
	Now.bOver = true;
	Minute();
	BS_EQ("à la partie suivante, elle rejoue une fois", Starts, 2);
	BS_PASS;
}

BS_TEST(FBSMusicBossMeleeTest, "BestSlayer.Audio.Musique.LaMeleeRemplitLePont")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	float Calm[3], Melee[3], Last[3];
	FBSMusicModel::BossLayers(M, false, 1, 3, false, Calm);
	FBSMusicModel::BossLayers(M, false, 1, 3, false, Melee);
	FBSMusicModel::BossMelee(M, 0.2f, Calm);
	FBSMusicModel::BossMelee(M, 0.9f, Melee);
	FBSMusicModel::BossLayers(M, false, 3, 3, false, Last);
	BS_NEAR("boss seul, phase 1 : la relève reste en retrait", Calm[2], M.Score.BossFirst[2], 1e-4);
	for (int32 L = 0; L < 3; ++L) { BS_NEAR("mêlée forte : comme la dernière phase", Melee[L], Last[L], 1e-4); }
	BS_NEAR("dernière phase : relève entière, le pont ne baisse plus", Last[2], 1.f, 1e-4);
	BS_PASS;
}

// La dernière phase d'un boss a sa musique : elle prend la suite sur la barre, sans mélanger deux tons, et ne revient pas en arrière
BS_TEST(FBSMusicFinaleTest, "BestSlayer.Audio.Musique.LaDernierePhaseASonTheme")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	FBSMusicScenes Scenes;
	BSMusicTestKit::Start(M, Mix);
	const FString First = TEXT("boss_contremaitre");
	const FString Last = M.Score.Finale.Get(First);
	const int32 Old = Mix.Find(First), New = Mix.AddTheme(Last, EBSMusicMode::Layers, 75.7f, true);
	FBSMusicMoment Now;
	Now.BossId = TEXT("contremaitre");
	Now.BossPhases = 3;
	Now.bFinaleReady = true;
	const auto Run = [&](float Seconds, FBSMusicScene& Out)
	{
		FString Heard;
		for (int32 K = 0; K < static_cast<int32>(Seconds * 60.f); ++K)
		{
			Out = BSMusicTestKit::Step(M, Mix, Scenes, Now, Out.bFinale ? *Last : *First);
			if (!Out.Sting.IsEmpty()) { Heard = Out.Sting; }
		}
		return Heard;
	};
	FBSMusicScene Scene;
	Run(12.f, Scene);
	Now.BossPhase = 2;
	BS_TRUE("phase 2 : motif ordinaire, même thème", Run(8.3f, Scene) == FString(TEXT("mus_phase_contremaitre")) && Mix.AppliedTheme() == First);
	Now.BossPhase = 3;
	FString Heard;
	const float Bar = 240.f / 113.f;
	float Left = -1.f, Both = 0.f;
	int32 Starts = 0;
	Mix.ClearCommands();
	for (int32 K = 0; K < 600; ++K)
	{
		const float At = Mix.Theme(Old).PositionS;
		Scene = BSMusicTestKit::Step(M, Mix, Scenes, Now, Scene.bFinale ? *Last : *First);
		if (!Scene.Sting.IsEmpty()) { Heard = Scene.Sting; }
		if (Left < 0.f && Mix.AppliedTheme() == Last)
		{
			Left = std::fmod(At, Bar);
			BS_TRUE("elle part de son premier temps", Mix.Theme(New).PositionS < 0.02f && Mix.Starts().Contains(New));
		}
		Starts += Mix.Theme(New).bPlaying && Mix.Theme(New).PositionS == 0.f && Mix.AppliedTheme() == Last;
		Both += Left >= 0.f && Mix.Theme(Old).Vol[0] > 0.05f ? 1.f / 60.f : 0.f;
		Mix.ClearCommands();
	}
	BS_TRUE("dernière phase : son motif", Heard == FString(TEXT("mus_finale_contremaitre")));
	BS_TRUE("bascule sur la barre du thème qui sort (à 0,05 s)", Left >= 0.f && (Left < 0.05f || Bar - Left < 0.05f));
	BS_TRUE("un seul départ", Starts <= 1);
	BS_TRUE("l'ancien ton s'efface en 0,3 s", Both < 0.3f && !Mix.Theme(Old).bPlaying);
	BS_NEAR("au plein", Mix.Theme(New).Vol[1], 1.f, 1e-3);
	Now.BossPhase = 2;
	Run(4.f, Scene);
	BS_TRUE("le boss se soigne : la musique ne recule pas", Mix.AppliedTheme() == Last);
	Now.BossKey = 7;
	Now.BossPhase = 1;
	Run(4.f, Scene);
	BS_TRUE("son jumeau, encore en phase 1, reprend le premier thème", Mix.AppliedTheme() == First);
	Now.BossPhase = 3;
	Now.bPaused = true;
	Run(5.f, Scene);
	BS_TRUE("en pause, pas de bascule", !Scene.bFinale && Mix.AppliedTheme() == First);
	Now.bPaused = false;
	Run(3.f, Scene);
	BS_TRUE("elle vient à la reprise", Scene.bFinale && Mix.AppliedTheme() == Last);
	FBSMusicScenes Single;
	FBSMusicMoment Lone;
	Lone.BossId = TEXT("astrarique");
	for (int32 K = 0; K < 600; ++K) { Scene = Single.Tick(M, Lone, 1.f / 60.f); }
	BS_TRUE("boss à une seule phase : jamais", !Scene.bFinale);
	// Thème de fin pas importé : une phase comme les autres, jamais un motif qui annonce un ton qui ne vient pas
	Lone.BossPhases = Lone.BossPhase = 3;
	Scene = Single.Tick(M, Lone, 1.f / 60.f);
	BS_TRUE("thème de fin absent : motif de phase", Scene.Sting == FString(TEXT("mus_phase_astrarique")) && Scene.bBreak && !Scene.bAlone);
	for (int32 K = 0; K < 600; ++K) { Scene = Single.Tick(M, Lone, 1.f / 60.f); }
	BS_TRUE("et pas de bascule", !Scene.bFinale);
	// Où que tombe la phase dans la mesure : l'ancien ton se tait, le motif a ses trois temps, puis la barre
	for (int32 Offset = 0; Offset < 127; Offset += 5)
	{
		FBSMusicMixer Again;
		FBSMusicScenes Fresh;
		BSMusicTestKit::Start(M, Again);
		const int32 Final = Again.AddTheme(Last, EBSMusicMode::Layers, 75.7f, true);
		Now.BossKey = 9;
		Now.BossPhase = 2;
		FBSMusicScene Turn;
		for (int32 K = 0; K < 720 + Offset; ++K) { Turn = BSMusicTestKit::Step(M, Again, Fresh, Now, *First); }
		Now.BossPhase = 3;
		const int32 Before = Again.Find(First);
		const float Beat = Bar / 4.f;
		const float StingAt = FBSMusicModel::SecondsToNextBar(Again.Theme(Before).PositionS, 113.f, 1);
		float At = 0.f, OldAtSting = -1.f;
		while (Again.AppliedTheme() != Last && At < 9.f)
		{
			Turn = BSMusicTestKit::Step(M, Again, Fresh, Now, Turn.bFinale ? *Last : *First);
			At += 1.f / 60.f;
			if (OldAtSting < 0.f && At >= StingAt + Beat) { OldAtSting = Again.Theme(Before).Vol[0]; }
		}
		BS_TRUE("dernière note entendue avant la bascule, sans vide de plus d'une mesure", At - StingAt > 2.95f * Beat && At - StingAt < 6.1f * Beat);
		BS_TRUE("l'ancien ton est muet à la première note", OldAtSting >= 0.f && OldAtSting < 0.001f);
		BS_TRUE("la fin part de son premier temps", Again.Theme(Final).PositionS < 0.02f);
	}
	BS_PASS;
}

// Les baisses de la musique ne s'additionnent pas : creux des annonces, vie basse, calme, pause, motifs
BS_TEST(FBSMusicDipsTest, "BestSlayer.Audio.Mixage.LesBaissesNeSAdditionnentPas")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const float Open = FBSWorldSoundRules::OpenHz;
	BS_NEAR("vie haute : creux entier", FBSWorldSoundRules::PushUnderFilter(-6.f, Open, Cfg.LowLife), -6.f, 1e-3);
	BS_NEAR("vie basse : l'annonce ne creuse plus que 2,1 dB sous une musique baissée de 1,5", FBSWorldSoundRules::PushUnderFilter(-6.f, Cfg.LowLife.Hz, Cfg.LowLife), -3.6f, 0.01f);
	BS_NEAR("pause, en couches : claire même à vie basse", FBSWorldSoundRules::MusicHz(true, true, Cfg.LowLife.Hz, 900.f), Open, 1e-3);
	BS_NEAR("pause, piste unique : étouffée", FBSWorldSoundRules::MusicHz(true, false, Open, 900.f), 900.f, 1e-3);
	for (const TCHAR* Id : {TEXT("mus_boss_astrarique"), TEXT("mus_phase_contremaitre"), TEXT("mus_ultime_11")})
	{
		const FBSSoundEventDef* Ev = Cfg.FindEvent(Id);
		FBSMusicPush P;
		if (Ev != nullptr) { P.Feed(Cfg.MusicPush, Id, Ev->Priority, 0.f); }
		BS_TRUE("un motif est de la musique : il ne la creuse pas", Ev != nullptr && P.Tick(Cfg.MusicPush, 0.03f) > -0.001f);
	}
	BS_PASS;
}

BS_TEST(FBSMusicPausedEntryTest, "BestSlayer.Audio.Musique.PausePendantLArriveeDuBoss")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	FBSMusicScenes Scenes;
	BSMusicTestKit::Start(M, Mix);
	FBSMusicMoment Now;
	Now.BossId = TEXT("contremaitre");
	BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("boss_contremaitre"));
	Now.bPaused = true;
	const float Hold = M.Score.BossHoldS.Get(TEXT("contremaitre"));
	for (int32 K = 0; K < static_cast<int32>((Hold + 0.2f) * 60.f); ++K) { BSMusicTestKit::Step(M, Mix, Scenes, Now, TEXT("boss_contremaitre")); }
	const FBSMusicThemeState& Boss = Mix.Theme(Mix.Find(TEXT("boss_contremaitre")));
	BS_TRUE("le thème suit son motif, même en pause", Boss.bPlaying && Boss.Vol[0] > 0.4f);
	BS_NEAR("au niveau de la pause : sans batterie", Boss.Vol[1], M.Score.Break[1], 1e-3);
	BS_PASS;
}

// Jumeaux : même nom, deux vies. Le second n'arrive pas une deuxième fois, et ses phases comptent
BS_TEST(FBSMusicTwinTest, "BestSlayer.Audio.Musique.BossJumeauxSuivisParActeur")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicScenes Scenes;
	FBSMusicMoment Now;
	Now.BossId = TEXT("contremaitre");
	Now.BossKey = 7;
	Scenes.Tick(M, Now, 0.016f);
	for (int32 K = 0; K < 300; ++K) { Scenes.Tick(M, Now, 0.016f); }
	Now.BossPhase = 3;
	const FBSMusicScene Third = Scenes.Tick(M, Now, 0.016f);
	BS_TRUE("premier jumeau : motif de phase, sur le temps", !Third.Sting.IsEmpty() && Third.bStingOnBeat);
	Now.BossKey = 8;
	Now.BossPhase = 1;
	const FBSMusicScene Next = Scenes.Tick(M, Now, 0.016f);
	BS_TRUE("le second prend la suite sans nouvelle arrivée", Next.Sting.IsEmpty() && !Next.bHold);
	Now.BossPhase = 2;
	BS_TRUE("sa phase 2 sonne (muette avant : phase déjà vue)", Scenes.Tick(M, Now, 0.016f).Sting == FString(TEXT("mus_phase_contremaitre")));
	BS_PASS;
}

// Chaque thème de combat a son tempo et son ton ; sans partition, rien ne change
BS_TEST(FBSMusicTonicTest, "BestSlayer.Audio.Musique.TempoEtTonDeChaqueTheme")
{
	const FBSAudioConfig& C = BSAudioTestData::Config();
	const FBSMusicConfig& M = C.Music;
	TArray<FString> Themes;
	for (const TArray<FString>& List : M.ArenaThemes.Values) { for (const FString& Theme : List) { Themes.Add(Theme); } }
	for (const TCHAR* Id : {TEXT("contremaitre"), TEXT("grand_recycleur"), TEXT("mere_crachat"), TEXT("astrarique")})
	{
		Themes.Add(FBSMusicModel::BossTheme(Id));
		BS_TRUE("motif d'arrivée livré", C.FindEvent(FString(TEXT("mus_boss_")) + Id) != nullptr);
		BS_TRUE("motif de phase livré", C.FindEvent(FString(TEXT("mus_phase_")) + Id) != nullptr);
		BS_TRUE("durée du motif connue", M.Score.BossHoldS.Get(Id) > 2.f);
		Themes.Add(M.Score.Finale.Get(FBSMusicModel::BossTheme(Id)));
		BS_TRUE("dernière phase : son propre thème et son motif", !Themes.Last().IsEmpty() && C.FindEvent(FString(TEXT("mus_finale_")) + Id) != nullptr);
	}
	for (const FString& Theme : Themes)
	{
		float Bpm = 0.f;
		int32 Beats = 0;
		FBSMusicModel::TempoOf(M, Theme, Bpm, Beats);
		BS_TRUE("tempo mesuré (8 thèmes sur 10 n'en avaient pas)", Bpm > 60.f && Beats == 4);
		BS_TRUE("ultime prêt : un motif dans le ton", C.FindEvent(FBSMusicScenes::UltimateSting(M, Theme)) != nullptr);
	}
	FBSMusicConfig Off = M;
	Off.Score = FBSMusicScore();
	FBSMusicScenes Scenes;
	FBSMusicMoment Now;
	Now.BossId = TEXT("contremaitre");
	Now.bPaused = true;
	const FBSMusicScene None = Scenes.Tick(Off, Now, 0.016f);
	BS_TRUE("éteint sans partition", None.Sting.IsEmpty() && !None.bNow && !None.bHold && FBSMusicScenes::UltimateSting(Off, TEXT("arena")).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMusicMixerTest, "BestSlayer.Audio.Musique.ReplisEtFinDePartie")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	FBSMusicMixer Mix;
	Mix.AddTheme(TEXT("arena"), EBSMusicMode::None, 0.f, true);
	Mix.AddTheme(TEXT("hub"), EBSMusicMode::Single, 60.f, true);
	Mix.AddTheme(TEXT("arena_fonderie_a"), EBSMusicMode::None, 0.f, true);
	BS_TRUE("thème sans fichier : repli sur le hub", Mix.PlayableTheme(TEXT("arena_fonderie_a")) == FString(TEXT("hub")));
	FBSMusicMixer Empty;
	BS_TRUE("rien : silence propre", Empty.PlayableTheme(TEXT("arena")).IsEmpty());
	// Fin de partie : piste jouée une fois, puis le silence
	const int32 Win = Mix.AddTheme(TEXT("victory"), EBSMusicMode::Single, 1.f, false);
	const float Base[3] = {1.f, 0.f, 0.f};
	Mix.Request(M, TEXT("victory"), Base);
	for (int32 K = 0; K < 30; ++K) Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
	BS_TRUE("joue", Mix.Theme(Win).bPlaying);
	for (int32 K = 0; K < 60; ++K) Mix.Tick(M, 1.f / 60.f, 0.f, 0.f);
	BS_FALSE("se tait à la fin", Mix.Theme(Win).bPlaying);
	BS_NEAR("muet", Mix.LayerDb(Win, 0), FBSMusicMixer::SilentDb, 1e-6);
	// Correction de volume par thème (theme_gain_db) et compensation du bus
	FBSMusicMixer G;
	G.AddTheme(TEXT("victory"), EBSMusicMode::Single, 100.f, true);
	G.Request(M, TEXT("victory"), Base);
	for (int32 K = 0; K < 200; ++K) G.Tick(M, 1.f / 60.f, 0.f, -6.f);
	BS_NEAR("gain du thème + bus", G.LayerDb(0, 0), FBSMusicModel::ThemeGainDb(M, TEXT("victory")) - 6.f, 1e-3);
	BS_PASS;
}

BS_TEST(FBSMusicPvpTest, "BestSlayer.Audio.Musique.Debordement")
{
	const FBSMusicConfig& M = BSAudioTestData::Config().Music;
	BS_NEAR("moitié à demi pleine, calme", FBSMusicModel::PvpIntensity(M, 0.5f, 0.f, false, 1.f, false), 0.3f, 1e-4);
	BS_NEAR("qui déborde en Brèche", FBSMusicModel::PvpIntensity(M, 1.f, 0.f, true, 1.f, false), 0.85f, 1e-4);
	BS_NEAR("mort subite", FBSMusicModel::PvpIntensity(M, 0.f, 0.f, false, 1.f, true), M.PvpSudden, 1e-4);
	float L[3];
	FBSMusicModel::PvpLayers(M, 0.f, false, false, L);
	BS_NEAR("calme", L[0], M.PvpCalmVolume, 1e-4);
	FBSMusicModel::PvpLayers(M, 0.2f, true, false, L);
	BS_NEAR("boss commun : tout", L[2], 1.f, 1e-4);
	BS_PASS;
}


// --- Boss : sons d'animation, présence (boss_soundscape), moteur (audit AAA S01, S03, S12, S13) -------------------

BS_TEST(FBSAudioBossAnimTest, "BestSlayer.Audio.Boss.SonsAnimationEtPresence")
{
	const FBSAudioConfig& Cfg = BSAudioTestData::Config();
	const FBSCueTable Cues = BSAudioTestData::Cues();
	// S01 : les clips du Contremaître sonnent ici ; l'Astrarique joue les siens ; l'intro est jouée par l'arrivée
	BS_TRUE("Contremaître : attaque", FBSAudioRules::BossAnimSoundHere(Cues, TEXT("contremaitre"), TEXT("attack_slam")));
	BS_FALSE("Astrarique : ses propres sons", FBSAudioRules::BossAnimSoundHere(Cues, TEXT("astrarique"), TEXT("attack")));
	BS_TRUE("Astrarique possède ses sons", FBSAudioRules::BossOwnsSounds(Cues, TEXT("astrarique")));
	BS_TRUE("Astrarique : réaction au coup sonorisée ici", FBSAudioRules::BossAnimSoundHere(Cues, TEXT("astrarique"), TEXT("hit")));
	// S02 : seules les ondes de Fonte font leur fracas au départ (les anneaux du Contremaître ont déjà sonné au choc)
	BS_TRUE("ondes de Fonte", Cues.ShockwaveFeelsWithSound.Contains(TEXT("meltdown_wave")));
	BS_FALSE("anneau du pilon muet", Cues.ShockwaveFeelsWithSound.Contains(TEXT("pilon_ring")));
	BS_FALSE("intro jouée ailleurs", FBSAudioRules::BossAnimSoundHere(Cues, TEXT("mere_crachat"), TEXT("intro")));
	// S03 : présence lue depuis audio.json > boss_soundscape
	const FBSBossPresence* Rec = Cfg.FindPresence(TEXT("grand_recycleur"));
	BS_TRUE("présence du Recycleur", Rec != nullptr);
	if (Rec)
	{
		BS_EQ("2 boucles", Rec->Loops.Num(), 2);
		BS_NEAR("moteur au repos", FBSAudioRules::PresenceLoopDb(Rec->Loops[0], 0.f), -11.f, 1e-4);
		BS_NEAR("moteur en marche", FBSAudioRules::PresenceLoopDb(Rec->Loops[0], 1.f), -7.f, 1e-4);
		BS_NEAR("part bornée", FBSAudioRules::PresenceLoopDb(Rec->Loops[0], 3.f), -7.f, 1e-4);
		BS_NEAR("scies à l'arrêt", FBSAudioRules::PresenceLoopPitch(Rec->Loops[1], 0.f), 0.85f, 1e-4);
		BS_NEAR("scies au régime", FBSAudioRules::PresenceLoopPitch(Rec->Loops[1], -720.f), 1.f, 1e-4);
		BS_NEAR("scies emballées", FBSAudioRules::PresenceLoopPitch(Rec->Loops[1], 5000.f), 1.5f, 1e-4);
		BS_NEAR("moteur : hauteur fixe", FBSAudioRules::PresenceLoopPitch(Rec->Loops[0], 5000.f), 1.f, 1e-4);
	}
	BS_TRUE("pas de présence inconnue", Cfg.FindPresence(TEXT("inconnu")) == nullptr);
	// Voix au repos : déterministe et dans l'intervalle
	for (int32 N = 0; N < 50; ++N)
	{
		const float D = FBSAudioRules::PresenceVocalDelay(N, 6.f, 11.f);
		BS_TRUE("dans [6, 11]", D >= 6.f && D <= 11.f);
		BS_NEAR("déterministe", D, FBSAudioRules::PresenceVocalDelay(N, 6.f, 11.f), 0.0);
	}
	BS_TRUE("varie", FBSAudioRules::PresenceVocalDelay(0, 6.f, 11.f) != FBSAudioRules::PresenceVocalDelay(1, 6.f, 11.f));
	// S16 : le cœur bat sous le seuil, plus vite près de la mort, et se tait au-dessus
	{
		const auto Beats = [&Cfg](float Life, bool bActive, float Seconds)
		{
			float Left = 0.f;
			int32 Count = 0;
			for (int32 I = 0; I < FMath::RoundToInt(Seconds * 60.f); ++I) { Count += FBSAudioRules::LowHealthBeat(Life, Cfg.Music.LowHealthRatio, bActive, 1.f / 60.f, Left) ? 1 : 0; }
			return Count;
		};
		BS_EQ("silence en bonne santé", Beats(0.21f, true, 10.f), 0);
		BS_TRUE("bat au seuil", Beats(0.2f, true, 10.f) >= 8);
		BS_TRUE("s'accélère", Beats(0.02f, true, 10.f) > Beats(0.2f, true, 10.f) + 2);
		BS_EQ("silence à la mort", Beats(0.f, true, 10.f), 0);
		BS_EQ("silence hors combat", Beats(0.1f, false, 10.f), 0);
	}
	// S14, S11 : trois gestes de carte, trois sons ; la Faille a sa boucle
	{
		const FBSSoundEventDef* Hover = Cfg.FindEvent(TEXT("card_hover"));
		const FBSSoundEventDef* Pick = Cfg.FindEvent(TEXT("card_pick"));
		const FBSSoundEventDef* Open = Cfg.FindEvent(TEXT("offer_open"));
		BS_TRUE("sons de cartes déclarés", Hover && Pick && Open);
		BS_TRUE("tous différents", Hover->Files[0] != Pick->Files[0] && Open->Files[0] != Pick->Files[0] && Open->Files[0] != Hover->Files[0]);
		BS_TRUE("bourdonnement et cœur déclarés", Cfg.FindEvent(TEXT("portal_hum")) != nullptr && Cfg.FindEvent(TEXT("low_health")) != nullptr);
	}
	// S13 : priorité moteur
	BS_NEAR("P1 gardé", FBSAudioRules::EnginePriority(1), 4.f, 1e-6);
	BS_NEAR("P4 coupé d'abord", FBSAudioRules::EnginePriority(4), 1.f, 1e-6);
	BS_NEAR("borné", FBSAudioRules::EnginePriority(9), 1.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAudioMixTest, "BestSlayer.Audio.Mixage.SortieEtReverberation")
{
	// S12 : compresseur et limiteur de sortie (default_bus_layout.tres)
	const FBSMasterDynamics D;
	BS_NEAR("compresseur à −12 dB", D.CompThresholdDb, -12.f, 1e-6);
	BS_NEAR("ratio 3:1", D.CompRatio, 3.f, 1e-6);
	BS_TRUE("plafond sous 0 dB", D.LimiterCeilingDb < 0.f);
	// Réverbération d'arène : sèche si wet 0, pleine à wet 0,2, durée selon room_size
	FBSArenaReverb R;
	R.bOn = true; R.RoomSize = 0.f; R.Wet = 0.f;
	FBSReverbParams P = FBSReverbParams::From(R);
	BS_NEAR("sèche", P.Volume, 0.f, 1e-6);
	BS_NEAR("petite salle", P.DecayTime, 0.3f, 1e-4);
	R.RoomSize = 1.f; R.Wet = 0.4f; R.PredelayMs = 900.f; R.Damping = 1.f;
	P = FBSReverbParams::From(R);
	BS_NEAR("volume plafonné", P.Volume, 1.f, 1e-6);
	BS_NEAR("grande salle", P.DecayTime, 3.f, 1e-4);
	BS_TRUE("pré-délai borné", P.ReflectionsDelay <= 0.3f);
	BS_TRUE("aigus amortis", P.DecayHFRatio < 0.5f);
	BS_PASS;
}

// S33 : l'accueil partage le monde de la partie ; la Fonderie ne s'y entend pas
BS_TEST(FBSAudioArenaGateTest, "BestSlayer.Audio.Ambiance.PasALAccueil")
{
	BS_FALSE("hub", FBSAudioRules::ArenaSounds(true, false, false));
	BS_FALSE("accueil de la partie", FBSAudioRules::ArenaSounds(false, true, false));
	BS_TRUE("partie commencée", FBSAudioRules::ArenaSounds(false, true, true));
	BS_TRUE("entraînement, PvP : dès l'arrivée", FBSAudioRules::ArenaSounds(false, false, false));
	BS_PASS;
}

#endif

