#include "Audio/BSAudioSubsystem.h"

#include "Arena/BSArenaStage.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Audio/BSAudioDataLoader.h"
#include "Audio/BSMusicModel.h"
#include "Audio/BSWorldSoundSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Data/BSAssetPaths.h"
#include "Data/BSGameDataSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/ReverbEffect.h"
#include "Tutorial/BSTutorialStage.h"
#include "UI/Menus/BSMenuHubActor.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"
#include "Waves/BSMatchFeed.h"

namespace
{
	/** Passe-bas du bus Musique pendant la pause (`default_bus_layout.tres > AudioEffectLowPassFilter > cutoff_hz`). */
	constexpr float PauseLowPassHz = 900.f;
	/** Au-delà, un son est une boucle (USoundBase renvoie INDEFINITELY_LOOPING_DURATION) : pas de ducking sans fin. */
	constexpr float MaxDuckSoundS = 60.f;
	/** Volume de départ et d'arrivée des fondus d'ambiance (`audio_service.gd > play_ambience`). */
	constexpr float AmbienceSilentDb = -60.f;
	/** Vivants maximum quand la partie ne le dit pas (`music_service.gd > _follow_match`, repli 30). */
	constexpr int32 DefaultMaxAlive = 30;
	/** Graine du hasard cosmétique des sons (aucun flux de gameplay). */
	constexpr int32 CosmeticSeed = 0x5B5A0D10;
	/** Présence des boss (`boss_soundscape.gd`) : départ silencieux, poursuite du volume (×6/s), fondu de mort. */
	constexpr float PresenceStartDb = -80.f;
	constexpr float PresenceFollowPerS = 6.f;
	constexpr float PresenceDeathFadeS = 1.5f;
	/** Décalage de départ entre deux boucles (deux boss identiques ne sonnent pas en phase). */
	constexpr float PresenceStartStepS = 1.37f;
	/** Étiquette et priorité de la réverbération de la carte (ActivateReverbEffect). */
	const FName ArenaReverbTag(TEXT("BSArenaReverb"));
	constexpr float ArenaReverbFadeS = 1.f;
	/** Envoi de réverbération des sons du jeu (0..1, réglage manuel de l'atténuation PanOnly). */
	constexpr float PanOnlyReverbSend = 0.5f;
	/** Écart entre les deux côtés d'un son stéréo posé dans l'arène (cm). 200 par défaut : presque mono à la distance de la caméra ;
	 * ici un coup proche s'ouvre sur toute l'image et un coup lointain se resserre. Sans effet sur un son mono. */
	constexpr float StereoSpreadCm = 1200.f;

	EBSMusicPhase MusicPhaseOf(EBSMatchPhase Phase)
	{
		switch (Phase)
		{
		case EBSMatchPhase::Prep: return EBSMusicPhase::Prep;
		case EBSMatchPhase::Wave: return EBSMusicPhase::Wave;
		case EBSMatchPhase::Break: return EBSMusicPhase::Break;
		case EBSMatchPhase::Boss: return EBSMusicPhase::Boss;
		default: return EBSMusicPhase::Over;
		}
	}
}

// --- Cycle de vie ---------------------------------------------------------------------------------------------------

void UBSAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString DataDir = UBSGameDataSubsystem::ResolveDataDirectory();
	TArray<FString> Errors;
	FBSAudioDataLoader::Load(DataDir, Config, Errors);
	FBSAudioDataLoader::LoadCues(FBSAudioDataLoader::DefaultCuesFile(), Cues, Errors);
	FBSAudioDataLoader::LoadOverlay(FBSAudioDataLoader::DefaultCuesFile(), Config, Errors);   // sons propres à Unreal
	if (const FString Pack = BSGamePaths::Project(TEXT("Data/audio_refonte.json")); FPaths::FileExists(Pack))   // pack de bruitages (tools/sfx_aaa), absent du dépôt public
	{
		FBSAudioDataLoader::LoadOverlay(Pack, Config, Errors);
	}
	FBSAudioDataLoader::LoadHeroSfx(DataDir, HeroId, HeroSfx, Errors);
	ReadDodgeSound = FBSAudioDataLoader::LoadReadDodgeSound(DataDir);
	for (const FString& E : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Son : %s"), *E);
	}
	Voices = FBSVoiceModel(Config.MaxVoices, Config.MaxPerSound);
	Cosmetic.Initialize(CosmeticSeed);
	// Spatialisation sans atténuation du moteur : F2 est calculée au départ du son (comme le lecteur 3D de Godot réglé
	// en ATTENUATION_DISABLED), le moteur ne garde que la direction.
	PanOnly = NewObject<USoundAttenuation>(this);
	PanOnly->Attenuation.bAttenuate = false;
	PanOnly->Attenuation.bSpatialize = true;
	PanOnly->Attenuation.StereoSpread = StereoSpreadCm;
	// Envoi de réverbération fixe (pas la courbe par distance du moteur, trop mouillée au loin) : avec Gain 0,32 de
	// UReverbEffect et le volume de la carte, l'écho reste vers −20 dB comme le wet 0,08 à 0,16 de Godot.
	PanOnly->Attenuation.bEnableReverbSend = true;
	PanOnly->Attenuation.ReverbSendMethod = EReverbSendMethod::Manual;
	PanOnly->Attenuation.ManualReverbSendLevel = PanOnlyReverbSend;
}

void UBSAudioSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Active.Reset();
	if (MasterCompressor)
	{
		UAudioMixerBlueprintLibrary::RemoveMasterSubmixEffect(this, MasterCompressor);
	}
	if (MasterLimiter)
	{
		UAudioMixerBlueprintLibrary::RemoveMasterSubmixEffect(this, MasterLimiter);
	}
	if (ArenaReverb)
	{
		UGameplayStatics::DeactivateReverbEffect(this, ArenaReverbTag);
	}
	Super::Deinitialize();
}

bool UBSAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBSAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSAudioSubsystem, STATGROUP_Tickables);
}

void UBSAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Avant le BeginPlay des acteurs : la première annonce du directeur est entendue
	if (UBSMatchFeed* NewFeed = InWorld.GetSubsystem<UBSMatchFeed>())
	{
		Feed = NewFeed;
		NewFeed->OnPhase.AddUObject(this, &UBSAudioSubsystem::HandleMatchPhase);
		NewFeed->OnBoss.AddUObject(this, &UBSAudioSubsystem::HandleBossSpawned);
		NewFeed->OnHeroDown.AddUObject(this, &UBSAudioSubsystem::HandleHeroDied);
		NewFeed->OnHeroReturn.AddUObject(this, &UBSAudioSubsystem::HandleHeroReturn);
	}
	// Tous les sons déclarés sont chargés d'avance (comme `audio_service.gd > _ready`) : pas d'à-coup au premier coup.
	for (const FBSSoundEventDef& Ev : Config.Events)
	{
		if (!Ev.bLocalOnly)
		{
			for (const FString& File : Ev.Files)
			{
				SoundFor(File, TEXT("sfx"));
			}
		}
	}
	bool bArenaFound = false;
	// S27 : le hub recharge la carte de la Fonderie comme décor ; ni son ambiance d'arène ni sa réverbération au menu
	// S42 : le tutoriel se joue dans le même hub, posé sur la même carte
	const AGameModeBase* Mode = InWorld.GetAuthGameMode();
	bMenuWorld = Mode != nullptr && (Mode->IsA<ABSMenuHubGameMode>() || Mode->IsA<ABSTutorialGameMode>());
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		BindActor(*It);
		FBSArenaStage Stage;
		if (BSArenaStage::Describe(*It, Stage))
		{
			MapId = Stage.MapId;
			StageCenter = Stage.Center;
			bArenaFound = true;
		}
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UBSAudioSubsystem::HandleActorSpawned));
	EnsureTheme(FBSMusicModel::ArenaTheme());
	EnsureTheme(FBSMusicModel::HubTheme());
	// Pistes de fin préchargées : pas d'à-coup de chargement à l'écran de fin
	EnsureTheme(Config.Music.EndVictory, false);
	EnsureTheme(Config.Music.EndDefeat, false);
	EnsureTheme(Config.Music.EndDraw, false);
	// S33 : l'accueil et le choix du héros vivent dans le monde de la partie ; l'arène se tait tant que rien n'a commencé
	bAwaitMatch = InWorld.GetAuthGameMode() != nullptr && InWorld.GetAuthGameMode()->IsA<ABSMatchGameMode>();
	bHasArena = bArenaFound;
	SoundArena();
	ApplyMasterDynamics();
	ReportMissingSounds();
}

void UBSAudioSubsystem::Tick(float DeltaTime)
{
	Clock += DeltaTime;
	PollBosses();
	const UWorld* TickWorld = GetWorld();
	if (TickWorld == nullptr || !TickWorld->IsPaused())
	{
		for (int32 I = PendingCues.Num() - 1; I >= 0; --I)
		{
			PendingCues[I].LeftS -= DeltaTime;
			if (PendingCues[I].LeftS <= 0.f)
			{
				const FPendingCue Due = PendingCues[I];
				PendingCues.RemoveAt(I);
				PlayCueInternal(Due.Name, true, Due.At, Due.Who, Due.bBoss);
			}
		}
	}
	TickCalm(DeltaTime);
	TickVoices(DeltaTime);
	TickPresence(DeltaTime);
	TickHums(DeltaTime);
	// Temps réel : l'arrêt sur image et le ralenti ne freinent pas la lecture des pistes
	TickMusic(TickWorld != nullptr ? MusicClock.Step(TickWorld->GetRealTimeSeconds()) : DeltaTime);
	TickHeart(DeltaTime);
}

// --- Écoute du jeu --------------------------------------------------------------------------------------------------

void UBSAudioSubsystem::HandleActorSpawned(AActor* Actor)
{
	BindActor(Actor);
	FBSArenaStage Stage;
	if (!bMenuWorld && BSArenaStage::Describe(Actor, Stage))
	{
		// Arène construite par le mode de jeu après le chargement du niveau (même la Fonderie, carte par défaut : S20)
		MapId = Stage.MapId;
		StageCenter = Stage.Center;
		bHasArena = true;
		SoundArena();
	}
	if (const ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(Actor))
	{
		// Tir d'un ennemi à distance, au départ du projectile (`enemy_ranged.gd > Audio.play_enemy_shot`)
		if (const ABSEnemyBase* Shooter = Cast<ABSEnemyBase>(Orb->GetOwner()))
		{
			PlayCueInternal(TEXT("enemy.shot"), true, Orb->GetActorLocation(), Shooter->EnemyId.ToString(), false);
		}
	}
}

void UBSAudioSubsystem::BindActor(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return;
	}
	UBSHeroCombatComponent* Combat = Actor->FindComponentByClass<UBSHeroCombatComponent>();
	if (Combat && (!bChosenHero || Hero.Get() == Actor))
	{
		Hero = Actor;
		const FString NewHeroId = Combat->HeroId.ToString();
		if (NewHeroId != HeroId && !NewHeroId.IsEmpty())
		{
			// Sons d'attaque du héros joué (`heroes/<id>.json > sfx`) : un autre héros que le Fantassin se branche seul
			HeroId = NewHeroId;
			HeroSfx = FBSStringTable();   // aucun son du héros précédent ne reste
			TArray<FString> Errors;
			FBSAudioDataLoader::LoadHeroSfx(UBSGameDataSubsystem::ResolveDataDirectory(), HeroId, HeroSfx, Errors);
			for (const FString& E : Errors)
			{
				UE_LOG(LogBestSlayer, Warning, TEXT("Son : %s"), *E);
			}
		}
		Combat->OnCombatEventBP.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleCombatEvent);
		Combat->OnFantassinEvent.RemoveAll(this);
		Combat->OnFantassinEvent.AddUObject(this, &UBSAudioSubsystem::HandleFantassinEvent);
		Combat->OnHitLandedBP.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleHitLanded);
		Combat->OnHeroHurtBP.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleHeroHurt);
		Combat->OnHeroDiedBP.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleHeroDied);
		// Renvoi d'orbe : plus écouté ici, chaque orbe joue son son (S28, ABSEnemyProjectile::ReceiveHeroHit)
	}
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor))
	{
		Enemy->OnPhaseChanged.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleEnemyPhase);
		Enemy->OnDied.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleEnemyDied);
	}
	if (ABSBossBase* NewBoss = Cast<ABSBossBase>(Actor))
	{
		bool bKnown = false;
		for (const TWeakObjectPtr<ABSBossBase>& B : Bosses)
		{
			bKnown = bKnown || B.Get() == NewBoss;
		}
		if (!bKnown)
		{
			Bosses.Add(NewBoss);
			BossLastState.Add(static_cast<uint8>(NewBoss->GetBossState()));
			StartPresence(NewBoss);
		}
	}
}

void UBSAudioSubsystem::FollowHero(AActor* Local)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UBSHeroCombatComponent* Other = *It != Local ? It->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
		if (!Other)
		{
			continue;
		}
		Other->OnCombatEventBP.RemoveDynamic(this, &UBSAudioSubsystem::HandleCombatEvent);
		Other->OnFantassinEvent.RemoveAll(this);
		Other->OnHitLandedBP.RemoveDynamic(this, &UBSAudioSubsystem::HandleHitLanded);
		Other->OnHeroHurtBP.RemoveDynamic(this, &UBSAudioSubsystem::HandleHeroHurt);
		Other->OnHeroDiedBP.RemoveDynamic(this, &UBSAudioSubsystem::HandleHeroDied);
	}
	bChosenHero = true;
	Hero = Local;
	HeroHpRatio = 1.f;
	bHeroDead = false;
	BindActor(Local);
}

FString UBSAudioSubsystem::CombatCue(const FBSCombatEventInfo& Info)
{
	switch (Info.Kind)
	{
	case EBSCombatEventKind::SwingActive:
		// Souffle de la lame au premier tick actif, quand l'entaille se trace (`hero_hit_present.gd > show_sword_arc`)
		if (Info.IsFirstActive() && (Info.bMoulinet || !Info.bDisc))
		{
			const EBSHeroSwingKind Kind = FBSAudioRules::SwingKind(false, Info.bMoulinet, Info.bFinisher, false);
			return FString(TEXT("hero.")) + FBSAudioRules::SwingKey(Kind);
		}
		return FString();
	case EBSCombatEventKind::LungeStart:
		return TEXT("hero.thrust");
	case EBSCombatEventKind::ChargeReady:
		return TEXT("hero.charge_ready");
	case EBSCombatEventKind::DashCatch:
		return TEXT("hero.dash_catch");
	case EBSCombatEventKind::ChargeFull:
		return TEXT("hero.charge_full");
	case EBSCombatEventKind::ReturnCutSpent:
		return TEXT("hero.return_cut");
	case EBSCombatEventKind::RisingSlash:
		return TEXT("hero.swing");
	case EBSCombatEventKind::DashStart:
		return TEXT("hero.dash");
	case EBSCombatEventKind::PlungeLand:
		return TEXT("hero.plunge_land");
	default:
		return FString();
	}
}

void UBSAudioSubsystem::HandleCombatEvent(const FBSCombatEventInfo& Info)
{
	const FString Cue = CombatCue(Info);
	const FAside Mine(this, 0.f);
	if (!Cue.IsEmpty()) { PlayCueInternal(Cue, true, HeroLocation(), HeroId, false); }
}

FString UBSAudioSubsystem::FantassinCue(const FBSFantassinEventData& Event)
{
	switch (Event.Type)
	{
	case EBSFantassinEvent::BladeThrow:
	case EBSFantassinEvent::SpinThrow: return TEXT("hero.blade_throw");
	case EBSFantassinEvent::BladeRecall: return TEXT("hero.blade_recall");
	case EBSFantassinEvent::BladeCatch: return Event.bEmpowered ? TEXT("hero.return_ready") : TEXT("hero.blade_catch");
	case EBSFantassinEvent::BladeTurn: return Event.bSecondary ? FString() : FString(TEXT("hero.blade_turn"));
	case EBSFantassinEvent::EmpriseMark: return Event.bEmpowered ? FString(TEXT("hero.emprise_full")) : FString();
	case EBSFantassinEvent::EmpriseRip: return TEXT("hero.emprise_rip");
	case EBSFantassinEvent::EmpriseBurst: return TEXT("hero.emprise_burst");
	case EBSFantassinEvent::UltWindup: return TEXT("hero.ult_windup");
	case EBSFantassinEvent::UltRelease: return TEXT("hero.ult_release");
	case EBSFantassinEvent::UltCaught: return TEXT("hero.ult_caught");
	default: return FString();
	}
}

void UBSAudioSubsystem::HandleFantassinEvent(const FBSFantassinEventData& Event)
{
	const FString Cue = FantassinCue(Event);
	const FAside Mine(this, 0.f);
	if (!Cue.IsEmpty()) { PlayCueInternal(Cue, true, Event.At * 100.0, HeroId, false); } // positions du kit en mètres
}

void UBSAudioSubsystem::HandleHitLanded(const FBSHitLandedInfo& Hit)
{
	// Impact du héros une fois par tick (à sa position : les touches du même tick sont des doublons, `dedup_ms`)
	PlayHit(Hit, HeroLocation());
}

void UBSAudioSubsystem::PlayHit(const FBSHitLandedInfo& Hit, const FVector& From)
{
	const FAside Blade(this, 0.f);   // la mienne, ou celle d'un allié déjà mis en retrait par son corps
	PlayCueInternal(TEXT("hero.impact"), true, From, HeroId, false);
	AActor* Target = Hit.Target;
	if (!IsValid(Target))
	{
		return;
	}
	const FVector At = Target->GetActorLocation();
	if (Hit.bCrit)
	{
		PlayResolved(Config.CombatEvents.Get(TEXT("crit")), true, At);
	}
	// Matière de la cible (`audio_service.gd > impact_layers`) : claque + masse d'un ennemi, matière d'un boss
	EBSImpactTarget Kind = EBSImpactTarget::Hero;
	FString Id;
	if (const ABSBossBase* HitBoss = Cast<ABSBossBase>(Target))
	{
		Kind = EBSImpactTarget::Boss;
		Id = HitBoss->BossId.ToString();
	}
	else if (const ABSEnemyBase* HitEnemy = Cast<ABSEnemyBase>(Target))
	{
		Kind = EBSImpactTarget::Enemy;
		Id = HitEnemy->EnemyId.ToString();
	}
	FBSAudioRules::ImpactLayers(Config, Kind, Id, false, true, Hit.FinalDamage, LayerScratch);
	const FAside Matter(this, 0.f, Kind != EBSImpactTarget::Enemy);   // un corps d'ennemi appartient à la foule
	for (const FString& Layer : LayerScratch)
	{
		PlayResolved(Layer, true, At);
	}
}

void UBSAudioSubsystem::HandleHeroHurt(const FBSHeroHurtInfo& Hurt)
{
	float Share = -1.f;
	if (Hurt.MaxHealth > 0.f)
	{
		Share = FMath::Max(HeroHpRatio - Hurt.Health / Hurt.MaxHealth, 0.f);
		HeroHpRatio = FMath::Clamp(Hurt.Health / Hurt.MaxHealth, 0.f, 1.f);
	}
	const FVector At = HeroLocation();
	const FAside Mine(this, 0.f);
	if (Hurt.bReadDodge)
	{
		PlayCueInternal(TEXT("hero.read_dodge"), true, At, HeroId, false);
	}
	else if (!Hurt.bEvaded && !Hurt.bSoft && Hurt.bLanded)
	{
		// Un coup doux (brûlure) n'a que l'éclair, sans son (`hero_hurt.gd`) ; chez un invité, le message du coup a le son
		const UBSMatchHeroRig* Told = UBSMatchHeroRig::Of(Hero.Get());
		if (Told == nullptr || !Told->bHurtSoundElsewhere) { PlayCueInternal(FBSAudioRules::HurtCue(Config, Share), true, At, HeroId, false); }
	}
	if (Hurt.bDied)
	{
		HandleHeroDied();
	}
}

void UBSAudioSubsystem::HandleHeroDied()
{
	if (bHeroDead)
	{
		return;
	}
	bHeroDead = true;
	// Réplique de mort (R10) : sans effet tant qu'aucune voix n'est livrée
	const FString Line = FBSAudioRules::VoiceEvent(Config, TEXT("hero_death"), HeroId);
	const int64 Now = NowMs();
	if (!Line.IsEmpty() && FBSAudioRules::VoiceAllowed(Now, LastVoiceMs, LastP1Ms,
		static_cast<int64>(Config.VoiceMinGapS * 1000.f), static_cast<int64>(Config.VoiceTelegraphGuardS * 1000.f)))
	{
		LastVoiceMs = Now;
		const FAside Mine(this, 0.f);
		PlayResolved(Line, true, HeroLocation());
	}
}

void UBSAudioSubsystem::HandleEnemyPhase(ABSEnemyBase* Enemy, EBSEnemyPhase NewPhase)
{
	if (IsValid(Enemy) && NewPhase == EBSEnemyPhase::Windup)
	{
		// Préparation propre au type (P1, jamais coupée) + sa vocalisation (P3)
		PlayCueInternal(TEXT("enemy.windup"), true, Enemy->GetActorLocation(), Enemy->EnemyId.ToString(), false);
	}
	else if (IsValid(Enemy) && NewPhase == EBSEnemyPhase::Active && !Enemy->IsDead())
	{
		// La frappe elle-même (S9) : un ennemi qui a déjà son tir, son explosion ou sa masse n'en joue pas une seconde
		PlayCueInternal(TEXT("enemy.strike"), true, Enemy->GetActorLocation(), Enemy->EnemyId.ToString(), false);
		if (UBSWorldSoundSubsystem* Around = GetWorld() ? GetWorld()->GetSubsystem<UBSWorldSoundSubsystem>() : nullptr) { Around->NoteStrike(*Enemy); }
	}
}

void UBSAudioSubsystem::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	if (IsValid(Enemy))
	{
		PlayCueInternal(TEXT("enemy.death"), true, Enemy->GetActorLocation(), Enemy->EnemyId.ToString(), false);
	}
}

void UBSAudioSubsystem::SoundArena()
{
	if (!FBSAudioRules::ArenaSounds(bMenuWorld, bAwaitMatch, Feed.IsValid() && Feed->IsLive()))
	{
		return;
	}
	// Rien ne se relance si la carte n'a pas changé (AmbienceEvent, ReverbMapId)
	PlayAmbience(FBSAudioDataLoader::LoadMapAmbience(UBSGameDataSubsystem::ResolveDataDirectory(), MapId));
	if (bHasArena)
	{
		ApplyArenaReverb();
	}
}

void UBSAudioSubsystem::HandleMatchPhase(EBSMatchPhase NewPhase, int32 WaveNumber)
{
	SoundArena();
	if (NewPhase == EBSMatchPhase::Wave)
	{
		// `wave_manager.gd > _start_next_wave` : annonce de vague, et le gong d'ouverture à la première
		PlayCueInternal(TEXT("match.wave_start"), false, FVector::ZeroVector, FString(), false);
		if (WaveNumber == 1)
		{
			PlayCueInternal(TEXT("match.stage_start"), false, FVector::ZeroVector, FString(), false);
		}
	}
	else if (NewPhase == EBSMatchPhase::Victory)
	{
		Outcome = 1;
	}
	else if (NewPhase == EBSMatchPhase::Defeat)
	{
		Outcome = 2;
	}
}

void UBSAudioSubsystem::HandleBossSpawned(ABSBossBase* SpawnedBoss)
{
	if (!IsValid(SpawnedBoss))
	{
		return;
	}
	BindActor(SpawnedBoss);
	PlayCueInternal(TEXT("boss.spawn"), true, SpawnedBoss->GetActorLocation(), SpawnedBoss->BossId.ToString(), true);
}

void UBSAudioSubsystem::HandleHeroReturn()
{
	// Vie de réserve : la musique et la réplique de mort repartent comme pour un héros debout
	bHeroDead = false;
	HeroHpRatio = 1.f;
}

void UBSAudioSubsystem::PollBosses()
{
	// Les préparations des boss ne sont exposées qu'en événement Blueprint : on suit leur état (`boss_base.gd` joue
	// sa préparation au passage en WINDUP).
	for (int32 I = Bosses.Num() - 1; I >= 0; --I)
	{
		ABSBossBase* B = Bosses[I].Get();
		if (!IsValid(B))
		{
			Bosses.RemoveAt(I);
			BossLastState.RemoveAt(I);
			continue;
		}
		const EBSBossState State = B->GetBossState();
		if (static_cast<uint8>(State) != BossLastState[I])
		{
			BossLastState[I] = static_cast<uint8>(State);
			if (State == EBSBossState::Windup)
			{
				PlayCueInternal(TEXT("boss.windup"), true, B->GetActorLocation(), B->BossId.ToString(), true);
			}
			else if (State == EBSBossState::Dead)
			{
				// Mort du boss : `boss_base.gd` passe par Combat.killed → enemy_deaths, sinon combat_events.killed
				PlayCueInternal(TEXT("boss.death"), true, B->GetActorLocation(), B->BossId.ToString(), true);
			}
		}
	}
}

// --- Sons -----------------------------------------------------------------------------------------------------------

void UBSAudioSubsystem::Cue(const UObject* WorldContext, const FString& CueName, const FVector& At, const FString& Who,
	bool bBoss, bool bHasPosition)
{
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (UBSAudioSubsystem* Audio = World != nullptr ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr)
	{
		Audio->PlayCueInternal(CueName, bHasPosition, At, Who, bBoss);
	}
}

void UBSAudioSubsystem::CueAfter(const UObject* WorldContext, float DelayS, const FString& CueName, const FVector& At,
	const FString& Who, bool bBoss)
{
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UBSAudioSubsystem* Audio = World != nullptr ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio == nullptr)
	{
		return;
	}
	if (DelayS <= 0.f)
	{
		Audio->PlayCueInternal(CueName, true, At, Who, bBoss);
		return;
	}
	FPendingCue P;
	P.Name = CueName;
	P.At = At;
	P.Who = Who;
	P.bBoss = bBoss;
	P.LeftS = DelayS;
	Audio->PendingCues.Add(P);
}

void UBSAudioSubsystem::BossAnimCue(const UObject* WorldContext, const FString& BossId, const FString& Clip,
	const FString& SoundEvent, bool bVoice, const FVector& At)
{
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UBSAudioSubsystem* Audio = World != nullptr ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio == nullptr || !FBSAudioRules::BossAnimSoundHere(Audio->Cues, BossId, Clip))
	{
		return;
	}
	Audio->PlayResolved(SoundEvent, true, At);
	if (bVoice)
	{
		// Réplique d'entrée ou de phase (R10, `Audio.play_voice("boss_" + clip)`) : sans effet tant qu'aucune voix n'est livrée
		const FString Line = FBSAudioRules::VoiceEvent(Audio->Config, FString(TEXT("boss_")) + Clip, BossId);
		const int64 Now = Audio->NowMs();
		if (!Line.IsEmpty() && FBSAudioRules::VoiceAllowed(Now, Audio->LastVoiceMs, Audio->LastP1Ms,
			static_cast<int64>(Audio->Config.VoiceMinGapS * 1000.f), static_cast<int64>(Audio->Config.VoiceTelegraphGuardS * 1000.f)))
		{
			Audio->LastVoiceMs = Now;
			Audio->PlayResolved(Line, true, At);
		}
	}
}

void UBSAudioSubsystem::BossSound(const UObject* WorldContext, const FString& BossId, const FString& EventId, const FVector& At)
{
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UBSAudioSubsystem* Audio = World != nullptr ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio != nullptr && !EventId.IsEmpty() && !FBSAudioRules::BossOwnsSounds(Audio->Cues, BossId))
	{
		Audio->PlayResolved(EventId, true, At);
	}
}

bool UBSAudioSubsystem::ShockwaveSounds(const UObject* WorldContext, FName Feel)
{
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UBSAudioSubsystem* Audio = World != nullptr ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	return Audio != nullptr && !Feel.IsNone() && Audio->Cues.ShockwaveFeelsWithSound.Contains(Feel.ToString());
}

void UBSAudioSubsystem::PlayEvent(const FString& EventId, FVector Location, bool bSpatial)
{
	PlayResolved(EventId, bSpatial, Location);
}

void UBSAudioSubsystem::PlayCue(const FString& CueName, FVector Location, const FString& Who, bool bBoss, bool bSpatial)
{
	PlayCueInternal(CueName, bSpatial, Location, Who, bBoss);
}

void UBSAudioSubsystem::PlayCueInternal(const FString& CueName, bool bHasPos, const FVector& At, const FString& Who, bool bBoss)
{
	if (bBoss) { OnBossCue.Broadcast(CueName, At, Who); }
	FBSCueContext Ctx;
	Ctx.Who = Who;
	Ctx.bBoss = bBoss;
	Ctx.HeroSfx = &HeroSfx;
	Ctx.ReadDodgeSound = ReadDodgeSound;
	if (bBoss && CueName == TEXT("boss.windup")) { Ctx.Attack = AttackOf(Who, At); }
	OnCueHeard.Broadcast(CueName, At, bHasPos, Ctx.Attack.IsEmpty() ? Who : Who + TEXT(".") + Ctx.Attack);
	FBSAudioRules::ResolveCue(Config, Cues, CueName, Ctx, ResolvedScratch);
	for (const FString& Ev : ResolvedScratch)
	{
		PlayResolved(Ev, bHasPos, At);
	}
}

FString UBSAudioSubsystem::AttackOf(const FString& Who, const FVector& At) const
{
	const ABSBossBase* Near = nullptr;
	for (const TWeakObjectPtr<ABSBossBase>& Known : Bosses)
	{
		const ABSBossBase* B = Known.Get();
		if (!IsValid(B) || B->IsDead() || B->BossId.ToString() != Who) { continue; }
		if (Near == nullptr || FVector::DistSquared(B->GetActorLocation(), At) < FVector::DistSquared(Near->GetActorLocation(), At)) { Near = B; }
	}
	return Near == nullptr || Near->GetCurrentAttack().IsNone() ? FString() : Near->GetCurrentAttack().ToString();
}

UBSAudioSubsystem::FAside::FAside(const UObject* Context, float Db, bool bHero)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	Audio = World ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (UBSAudioSubsystem* Mine = Audio.Get())
	{
		Before = Mine->Scope;
		Mine->Scope = Before.Open(Db, bHero);
	}
}

UBSAudioSubsystem::FAside::~FAside()
{
	if (UBSAudioSubsystem* Mine = Audio.Get()) { Mine->Scope = Before; }
}

void UBSAudioSubsystem::PlayResolved(const FString& EventId, bool bHasPos, const FVector& At)
{
	const FBSSoundEventDef* Ev = Config.FindEvent(EventId);
	UWorld* World = GetWorld();
	if (Ev == nullptr || Ev->bLocalOnly || Ev->Files.Num() == 0 || World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const int64 Now = NowMs();
	// En retrait : compté à part, pour ne jamais faire taire le même son joué par le joueur
	const bool bAside = Scope.Db < 0.f;
	const FString Voice = bAside ? EventId + TEXT("+") : EventId;
	const int32 Priority = bAside && Ev->Priority != FBSVoiceModel::P1 ? FMath::Min(Ev->Priority + 1, 4) : Ev->Priority;
	if (Voices.IsDuplicate(Voice, bHasPos, At, Now, Config.DedupMs, Config.DedupRadiusM * 100.f))
	{
		return;
	}
	// Délai minimal propre à l'événement (refus martelé : un « non » net, pas une rafale) ; horodaté une fois le son accepté
	const int64* LastMs = Ev->MinIntervalS > 0.f ? LastPlayMs.Find(Voice) : nullptr;
	if (LastMs != nullptr && Now - *LastMs < static_cast<int64>(Ev->MinIntervalS * 1000.f))
	{
		return;
	}
	// Variante tirée parmi les fichiers réellement importés (`audio_service.gd` ne garde que les flux chargés) :
	// un import partiel ne fait jamais sauter le son au hasard.
	TArray<int32>& Loaded = LoadedVariants.FindOrAdd(EventId);
	if (Loaded.Num() == 0)
	{
		for (int32 F = 0; F < Ev->Files.Num(); ++F)
		{
			if (SoundFor(Ev->Files[F], TEXT("sfx")) != nullptr)
			{
				Loaded.Add(F);
			}
		}
		if (Loaded.Num() == 0)
		{
			Loaded.Add(INDEX_NONE);   // aucun fichier : mémorisé pour ne plus chercher
		}
	}
	if (Loaded[0] == INDEX_NONE)
	{
		return;
	}
	int32& Last = LastVariant.FindOrAdd(EventId, -1);
	const int32 Pick = FBSVoiceModel::PickVariant(Loaded.Num(), Last, (CosmeticU() + 1.f) * 0.5f);
	const int32 Variant = Loaded[Pick];
	USoundBase* Sound = SoundFor(Ev->Files[Variant], TEXT("sfx"));
	if (Sound == nullptr)
	{
		return;
	}
	const FString Mouth = Ev->Mouth.IsEmpty() || !bAside ? Ev->Mouth : Ev->Mouth + TEXT("+");
	if (!Mouth.IsEmpty())
	{
		// Une bouche ne dit qu'une chose : le cri de douleur coupe l'effort, jamais l'inverse
		for (int32 I = Active.Num() - 1; I >= 0; --I)
		{
			if (Active[I].Mouth != Mouth) { continue; }
			if (!FBSWorldSoundRules::MouthTakes(Priority, Active[I].Priority)) { return; }
			StopVoice(I);
		}
	}
	const FBSVoiceRequest Request = Voices.Request(Voice, Priority, Now);
	if (!Request.bOk)
	{
		return;
	}
	Last = Pick;
	for (const int32 StopId : Request.Stop)
	{
		for (int32 I = 0; I < Active.Num(); ++I)
		{
			if (Active[I].Id == StopId)
			{
				StopVoice(I);
				break;
			}
		}
	}
	Voices.NoteStarted(Voice, bHasPos, At, Now);
	if (Ev->Priority == FBSVoiceModel::P1)
	{
		LastP1Ms = Now;   // R10 : pas de réplique parlée sur un télégraphe
	}
	bool bBossPresent = false;
	for (const TWeakObjectPtr<ABSBossBase>& B : Bosses)
	{
		bBossPresent = bBossPresent || (B.IsValid() && !B->IsDead());
	}
	if (!bAside && FBSAudioRules::Ducks(Ev->Duck, bBossPresent))
	{
		// Un son en boucle annonce une durée « infinie » : on retombe alors sur duck_hold_s
		const float Length = Sound->GetDuration();
		const float Hold = FMath::Max(Length < MaxDuckSoundS ? Length : 0.f, Config.DuckHoldS);
		Voices.StartDuck(Now, static_cast<int64>(Hold * 1000.f));
	}
	const bool bUi = Ev->bUi || !bHasPos;
	float DistanceDb = 0.f;
	if (!bUi)
	{
		bool bListener = false;
		const FVector Ear = ListenerLocation(bListener);
		const float DistanceM = bListener ? static_cast<float>((At - Ear).Size()) / 100.f : 0.f;
		DistanceDb = FBSVoiceModel::AttenuationDb(DistanceM, Ev->Priority, Config.SpatialFullM, Config.SpatialSilentM,
			Config.SpatialP1FloorDb);
		if (Ev->Bus == TEXT("Ambiance")) { DistanceDb = FMath::Max(DistanceDb, Config.Places.FloorDb); }
	}
	const float Pitch = FBSAudioRules::FinalPitch(*Ev, FBSVoiceModel::VariationPitch(CosmeticU(), FBSAudioRules::PitchVarOf(Config, *Ev)));
	const float VariationDb = FBSVoiceModel::VariationVolumeDb(CosmeticU(), Config.VolumeVariationDb);
	const float Db = FBSAudioRules::FinalVolumeDb(Config, *Ev, VariationDb, DistanceDb, Voices.DuckDb(Now, Config.DuckDb)) + Scope.Db
		+ (Ev->Bus == TEXT("Ambiance") ? AmbienceLiftDb() : 0.f);
	MusicPush.Feed(Config.MusicPush, EventId, Priority, DistanceDb + Scope.Db);
	// Une annonce prend le premier plan ou s'efface derrière plus grave qu'elle ; au premier plan, la mêlée s'écarte devant elle
	const EBSDangerCall Kind = bUi ? EBSDangerCall::None : FBSDangerMix::Of(Config, EventId, Ev->Priority);
	float CallDb = 0.f;
	float CallHz = 0.f;
	if (Kind != EBSDangerCall::None) { RankCall(EventId, Kind, At, Now, CallDb, CallHz); }
	float CrowdM = -1.f;
	if (!bUi && FBSDangerMix::InCrowd(Config.FxPush, *Ev, Kind, Scope.bMine))
	{
		// Les plus proches gardent leur force : la foule grossit, le fond seul s'efface
		CrowdM = static_cast<float>(FVector::Dist(At, HeroLocation())) / 100.f;
		int32 Closer = 0;
		for (const FActiveVoice& Other : Active) { Closer += Other.CrowdM >= 0.f && Other.CrowdM < CrowdM ? 1 : 0; }
		CallDb = FBSDangerMix::CrowdDb(Config.FxPush, Ev->Priority, Active.Num(), Closer);
	}
	const float Linear = BSAudioMath::DbToLinear(Db + CallDb) * BusLinear(Ev->Bus);
	UAudioComponent* Comp = nullptr;
	if (bUi)
	{
		// Son d'interface : joue aussi pendant la pause (le lecteur 2D de l'autoload Godot est PROCESS_MODE_ALWAYS)
		Comp = UGameplayStatics::CreateSound2D(this, Sound, Linear, Pitch, 0.f, nullptr, false, true);
		if (Comp != nullptr)
		{
			Comp->bIsUISound = true;
			Comp->Play(0.f);
		}
	}
	else
	{
		Comp = UGameplayStatics::SpawnSoundAtLocation(this, Sound, At, FRotator::ZeroRotator, Linear, Pitch, 0.f, PanOnly,
			nullptr, true);
		if (Comp != nullptr && CallHz > 0.f)
		{
			Comp->SetLowPassFilterEnabled(true);
			Comp->SetLowPassFilterFrequency(CallHz);
		}
		if (Comp != nullptr && Ev->Priority == FBSVoiceModel::P1)
		{
			// Télégraphe (P1) : le moteur classe ses voix par priorité × volume ; un P1 lointain, ramené à son plancher,
			// ne doit jamais céder sa place à un P4 proche. Relancé dans la même image avec bAlwaysPlay (inaudible).
			Comp->bAlwaysPlay = true;
			Comp->Play(0.f);
		}
	}
	if (Comp == nullptr)
	{
		Voices.Release(Request.Id);
		return;
	}
	if (Ev->MinIntervalS > 0.f)
	{
		LastPlayMs.Add(Voice, Now);   // horodaté une fois le son réellement lancé
	}
	FActiveVoice& V = Active.AddDefaulted_GetRef();
	V.Id = Request.Id;
	V.Comp = Comp;
	V.BaseLinear = Linear;
	V.LengthS = Ev->LengthS;
	V.FadeS = FMath::Max(Ev->FadeS, 0.01f);
	V.bP4 = Priority >= 4;
	V.Mouth = Mouth;
	V.Priority = Priority;
	V.PushDb = bUi ? 0.f : FBSDangerMix::PushDb(Config.FxPush, *Ev, Kind, Ev->Priority, Scope.bMine);
	V.CrowdM = CrowdM;
}

void UBSAudioSubsystem::RankCall(const FString& EventId, EBSDangerCall Kind, const FVector& At, int64 Now, float& OutDb, float& OutHz)
{
	bool bView = false;
	const FVector View = ListenerLocation(bView);
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const bool bBehind = bView && Camera != nullptr && FVector::DotProduct(At - View, Camera->GetCameraRotation().Vector()) < 0.0;
	const FVector Me = HeroLocation();
	const float DistM = static_cast<float>(FVector::Dist(At, Me)) / 100.f;
	float MateM = -1.f;
	for (TActorIterator<ACharacter> It(GetWorld()); Kind == EBSDangerCall::Enemy && It; ++It)
	{
		const UBSMatchHeroRig* Rig = *It != Hero.Get() ? UBSMatchHeroRig::Of(*It) : nullptr;
		if (Rig == nullptr || Rig->IsDead()) { continue; }
		const float Far = static_cast<float>(FVector::Dist(At, It->GetActorLocation())) / 100.f;
		MateM = MateM < 0.f ? Far : FMath::Min(MateM, Far);
	}
	const int32 Rank = Calls.Take(Config.Danger, At, FBSDangerMix::Score(Config.Danger, EventId, Kind, DistM, MateM, bBehind), Now);
	const bool bCovers = FBSDangerMix::Covers(Config.Danger, EventId, Kind, DistM);
	const bool bFront = FBSDangerMix::Front(Config.Danger, bCovers, Rank);
	OutDb = bFront ? 0.f : Config.Danger.OtherDb;
	OutHz = FBSDangerMix::FilterHz(Config.Danger, Kind, bFront, bBehind);
	const bool bBoss = Kind == EBSDangerCall::Boss;
	if (bCovers && (bBoss || DistM <= Config.FxPush.NearM)) { FxPush.Feed(Config.FxPush, bBoss); }
}

void UBSAudioSubsystem::TickVoices(float Dt)
{
	const bool bPushed = FxPush.Now() > 0.f;
	const float Share = FxPush.Tick(Config.FxPush, Dt);
	const UWorld* World = GetWorld();
	const bool bPaused = World != nullptr && World->IsPaused();
	for (int32 I = Active.Num() - 1; I >= 0; --I)
	{
		FActiveVoice& V = Active[I];
		UAudioComponent* Comp = V.Comp.Get();
		if (!IsValid(Comp) || !Comp->IsPlaying())
		{
			Voices.Release(V.Id);
			Active.RemoveAt(I);
			continue;
		}
		if (bPaused && !Comp->bIsUISound)
		{
			continue;
		}
		V.Age += Dt;
		const float DipDb = FBSDangerMix::DipDb(Config.FxPush, V.PushDb, Share, V.Age);
		if (V.PushDb < 0.f && (Share > 0.f || bPushed))
		{
			Comp->SetVolumeMultiplier(V.BaseLinear * BSAudioMath::DbToLinear(DipDb));
		}
		if (V.LengthS <= 0.f)
		{
			continue;
		}
		// Coupe courte : `length_s` puis fondu de volume_db vers −60 dB en `fade_s` (tween de Godot)
		V.Elapsed += Dt;
		if (V.Elapsed <= V.LengthS)
		{
			continue;
		}
		const float T = (V.Elapsed - V.LengthS) / V.FadeS;
		if (T >= 1.f)
		{
			StopVoice(I);
			continue;
		}
		const float StartDb = BSAudioMath::LinearToDb(FMath::Max(V.BaseLinear, 1e-6f)) + DipDb;
		Comp->SetVolumeMultiplier(BSAudioMath::DbToLinear(StartDb + (AmbienceSilentDb - StartDb) * T));
	}
	// Ambiance : fondus d'entrée et de sortie
	const float Step = (0.f - AmbienceSilentDb) * Dt / FMath::Max(Config.AmbienceFadeS, 0.01f);
	if (IsValid(Ambience))
	{
		AmbienceDb = FMath::Min(AmbienceDb + Step, AmbienceTargetDb);
		const FBSSoundEventDef* Ev = Config.FindEvent(AmbienceEvent);
		Ambience->SetVolumeMultiplier(BSAudioMath::DbToLinear(AmbienceDb + AmbienceLiftDb()) * BusLinear(Ev != nullptr ? Ev->Bus : FString()));
	}
	for (int32 I = FadingOut.Num() - 1; I >= 0; --I)
	{
		UAudioComponent* Old = FadingOut[I];
		FadingOutDb[I] -= Step;
		if (!IsValid(Old) || FadingOutDb[I] <= AmbienceSilentDb)
		{
			if (IsValid(Old))
			{
				Old->Stop();
				Old->DestroyComponent();
			}
			FadingOut.RemoveAt(I);
			FadingOutDb.RemoveAt(I);
			continue;
		}
		Old->SetVolumeMultiplier(BSAudioMath::DbToLinear(FadingOutDb[I]) * BusLinear(TEXT("Ambiance")));
	}
}

void UBSAudioSubsystem::StopVoice(int32 Index)
{
	FActiveVoice& V = Active[Index];
	if (UAudioComponent* Comp = V.Comp.Get())
	{
		Comp->FadeOut(0.025f, 0.f);   // voix volée : fondu de 25 ms, jamais de coupure franche (clic)
	}
	Voices.Release(V.Id);
	Active.RemoveAt(Index);
}

void UBSAudioSubsystem::PlayAmbience(const FString& EventId)
{
	if (EventId == AmbienceEvent && IsValid(Ambience))
	{
		return;
	}
	if (IsValid(Ambience))
	{
		FadingOut.Add(Ambience);
		FadingOutDb.Add(AmbienceDb);
	}
	Ambience = nullptr;
	AmbienceEvent.Reset();
	const FBSSoundEventDef* Ev = Config.FindEvent(EventId);
	USoundBase* Sound = Ev != nullptr && Ev->Files.Num() > 0 ? SoundFor(Ev->Files[0], TEXT("sfx")) : nullptr;
	if (Sound == nullptr)
	{
		return;
	}
	if (Ev->bLoop && Sound->GetDuration() < MaxDuckSoundS)
	{
		// La boucle se règle à l'import (import_audio.py, d'après events.<id>.loop) : l'asset n'est pas modifié ici
		UE_LOG(LogBestSlayer, Warning, TEXT("Son : ambiance %s importée sans boucle, relancer import_audio.py"), *EventId);
	}
	Ambience = UGameplayStatics::CreateSound2D(this, Sound, 0.f, 1.f, 0.f, nullptr, false, false);
	if (Ambience == nullptr)
	{
		return;
	}
	Ambience->bIsUISound = true;
	AmbienceEvent = EventId;
	AmbienceDb = AmbienceSilentDb;
	AmbienceTargetDb = Ev->VolumeDb + FBSAudioRules::BusTrimDb(Config, Ev->Bus);
	Ambience->Play(0.f);
}

USoundBase* UBSAudioSubsystem::SoundFor(const FString& File, const FString& Folder, bool bOptional)
{
	const FString Key = Folder + TEXT("/") + File;
	if (const TObjectPtr<USoundBase>* Found = Sounds.Find(Key))
	{
		return Found->Get();
	}
	const FString ObjectPath = BSAssetPaths::GodotToUnreal(FString(TEXT("res://assets/audio/")) + Key);
	USoundBase* Sound = nullptr;
	if (!ObjectPath.IsEmpty() && FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(ObjectPath)))
	{
		Sound = LoadObject<USoundBase>(nullptr, *ObjectPath);
	}
	if (Sound == nullptr && bOptional)
	{
		OptionalKeys.Add(Key);
	}
	else if (Sound == nullptr && !MissingLogged.Contains(Key))
	{
		MissingLogged.Add(Key);
		UE_LOG(LogBestSlayer, Verbose, TEXT("Son absent (lancer unreal/tools/import_audio.py) : %s"), *ObjectPath);
		if (bMissingReported)
		{
			// Après le bilan du lancement : chaque nouveau manque se voit aussi dans le journal
			UE_LOG(LogBestSlayer, Warning, TEXT("Son absent (lancer unreal/tools/import_audio.py) : %s"), *ObjectPath);
		}
	}
	Sounds.Add(Key, Sound);
	return Sound;
}

FVector UBSAudioSubsystem::HeroLocation() const
{
	if (const AActor* H = Hero.Get())
	{
		return H->GetActorLocation();
	}
	bool bValid = false;
	return ListenerLocation(bValid);
}

FVector UBSAudioSubsystem::ListenerLocation(bool& bOutValid) const
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	bOutValid = Cam != nullptr;
	return Cam != nullptr ? Cam->GetCameraLocation() : FVector::ZeroVector;
}

void UBSAudioSubsystem::SetBusVolume(const FString& Bus, float Linear)
{
	BusVolumes.Add(Bus, FMath::Clamp(Linear, 0.f, 1.f));
}

float UBSAudioSubsystem::BusLinear(const FString& Bus) const
{
	const float* Own = BusVolumes.Find(Bus);
	float V = Own != nullptr ? *Own : 1.f;
	// L'Ambiance est envoyée vers les Effets (`default_bus_layout.tres`) : le curseur Effets la règle aussi
	if (Bus == TEXT("Ambiance"))
	{
		const float* Fx = BusVolumes.Find(TEXT("Effets"));
		V *= Fx != nullptr ? *Fx : 1.f;
	}
	return V;
}

int64 UBSAudioSubsystem::NowMs() const
{
	return static_cast<int64>(FPlatformTime::Seconds() * 1000.0);
}

float UBSAudioSubsystem::CosmeticU()
{
	return Cosmetic.FRandRange(-1.f, 1.f);
}

// --- Musique --------------------------------------------------------------------------------------------------------

void UBSAudioSubsystem::EnsureTheme(const FString& Theme, bool bLoop)
{
	if (Theme.IsEmpty() || Mixer.Find(Theme) >= 0)
	{
		return;
	}
	// `music_model.gd > resolve_files` : 3 couches `<thème>_<i>`, sinon une piste unique `<thème>`, sinon rien
	TArray<USoundBase*> Files;
	for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
	{
		if (USoundBase* S = SoundFor(FString::Printf(TEXT("%s_%d"), *Theme, L), TEXT("music"), true))
		{
			Files.Add(S);
		}
	}
	EBSMusicMode Mode = EBSMusicMode::Layers;
	if (Files.Num() < FBSMusicModel::LayerCount)
	{
		Files.Reset();
		if (USoundBase* Single = SoundFor(Theme, TEXT("music")))
		{
			Files.Add(Single);
		}
		Mode = Files.Num() == 1 ? EBSMusicMode::Single : EBSMusicMode::None;
	}
	float Duration = 0.f;
	if (Files.Num() > 0)
	{
		// Durée réelle (GetDuration renvoie une durée « infinie » pour un son en boucle)
		const USoundWave* First = Cast<USoundWave>(Files[0]);
		Duration = First != nullptr ? First->Duration : Files[0]->GetDuration();
	}
	const int32 Index = Mixer.AddTheme(Theme, Mode, Duration, bLoop);
	for (int32 L = 0; L < Files.Num(); ++L)
	{
		// Boucle et lecture silencieuse (couches calées entre elles) réglées à l'import (import_audio.py)
		if (Files[L]->VirtualizationMode != EVirtualizationMode::PlayWhenSilent)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Musique : %s doit jouer en silence (PlayWhenSilent), relancer import_audio.py"), *Files[L]->GetName());
		}
		UAudioComponent* Comp = UGameplayStatics::CreateSound2D(this, Files[L], 0.f, 1.f, 0.f, nullptr, false, false);
		if (Comp == nullptr)
		{
			continue;
		}
		// La musique continue pendant la pause, étouffée par le passe-bas (`music_service.gd > _apply_pause_filter`)
		Comp->bIsUISound = true;
		Comp->bAlwaysPlay = true;   // jamais retirée par la limite de voix du moteur (couches calées entre elles)
		MusicComps.Add(Comp);
		MusicCompTheme.Add(Index);
		MusicCompLayer.Add(L);
		MusicCompHz.Add(-1.f);
	}
}

void UBSAudioSubsystem::TickMusic(float Dt)
{
	const FBSMusicConfig& M = Config.Music;
	const UBSMatchFeed* F = Feed.Get();
	FString Theme;
	FBSMusicMoment Moment;
	Moment.bPaused = GetWorld() != nullptr && GetWorld()->IsPaused();
	float Layers[3] = {0.f, 0.f, 0.f};
	if (F == nullptr || !F->IsLive())
	{
		CrowdPeak = 0;
		const FString Wanted = F != nullptr ? F->MenuTheme : FString();
		EnsureTheme(Wanted);
		if (!Wanted.IsEmpty() && Mixer.ModeOf(Wanted) != EBSMusicMode::None)
		{
			// Salon PvP (`music_service.gd`) : son thème propre, sinon celui de l'accueil
			Theme = Wanted;
			Layers[0] = Layers[1] = Layers[2] = 1.f;
		}
		else
		{
			const FBSMusicTarget T = FBSMusicModel::Targets(M, EBSMusicPhase::Menu, 0.f, FString(), false, MapId, 0);
			Theme = T.Theme;
			Layers[0] = T.Layers[0];
			Layers[1] = T.Layers[1];
			Layers[2] = T.Layers[2];
		}
	}
	else if (F->HasDuel() && F->GetDuel().bOver)
	{
		// Fin du Débordement : la piste de victoire ou de défaite, une fois ; silence à égalité
		const FBSMatchFeedDuel& Duel = F->GetDuel();
		const FString End = FBSMusicModel::EndThemeFor(M, Duel.bWon ? 1 : 2, Duel.bDraw);
		EnsureTheme(End, false);
		if (Mixer.ModeOf(End) != EBSMusicMode::None)
		{
			Theme = End;
			Layers[0] = 1.f;
		}
	}
	else if (F->HasDuel())
	{
		// `music_service.gd > _follow_pvp` : thème du boss commun tant qu'il vit, sinon celui des vagues ; les couches suivent la tension
		const FBSMatchFeedDuel& Duel = F->GetDuel();
		HeroHpRatio = F->GetHeroLife();
		Intensity = FBSMusicModel::Smooth(M, Intensity,
			FBSMusicModel::PvpIntensity(M, Duel.Mine, Duel.Theirs, Duel.bBreachOpen, HeroHpRatio, Duel.bSudden), Dt);
		const ABSBossBase* Boss = nullptr;
		for (const TWeakObjectPtr<ABSBossBase>& B : Bosses)
		{
			if (B.IsValid() && !B->IsDead()) { Boss = B.Get(); }
		}
		Theme = FBSMusicModel::Targets(M, Boss ? EBSMusicPhase::Boss : EBSMusicPhase::Wave, Intensity, Boss ? Boss->BossId.ToString() : FString(), bHeroDead,
			MapId, F->GetWave()).Theme;
		FBSMusicModel::PvpLayers(M, Intensity, Boss != nullptr, bHeroDead, Layers);
		if (Boss != nullptr)
		{
			Moment.BossId = Boss->BossId.ToString();
			Moment.BossKey = Boss->GetUniqueID();
			int32 PhaseCount = 1;
			FBSMusicModel::BossPhaseOf(Boss->GetHealth() / FMath::Max(Boss->GetMaxHealth(), 1.f), Boss->GetBossData().PhaseThresholds,
				Moment.BossPhase, PhaseCount);
			Moment.BossPhases = PhaseCount;
		}
	}
	else
	{
		const EBSMusicPhase Phase = MusicPhaseOf(F->GetPhase());
		if (Phase == EBSMusicPhase::Over)
		{
			// Fin de partie : la piste de victoire ou de défaite, une fois, sans boucle ; sinon le silence
			const FString End = FBSMusicModel::EndThemeFor(M, Outcome);
			EnsureTheme(End, false);
			if (Mixer.ModeOf(End) != EBSMusicMode::None)
			{
				Theme = End;
				Layers[0] = 1.f;
			}
		}
		else
		{
			const int32 Wave = F->GetWave();
			if (F->HasHero())
			{
				HeroHpRatio = F->GetHeroLife();
			}
			// Le plafond d'ennemis grandit avec la partie : une foule est pleine quand elle égale la plus grande déjà vue
			CrowdPeak = FMath::Max3(CrowdPeak, F->GetAlive(), M.Score.CrowdFloor);
			const float Raw = FBSMusicModel::Intensity(M, F->GetAlive(), M.Score.bOn ? CrowdPeak : DefaultMaxAlive, HeroHpRatio, Wave);
			Intensity = FBSMusicModel::Smooth(M, Intensity, Raw, Dt);
			ABSBossBase* Boss = nullptr;
			for (const TWeakObjectPtr<ABSBossBase>& B : Bosses)
			{
				if (B.IsValid() && !B->IsDead())
				{
					Boss = B.Get();
					break;
				}
			}
			// Chute du boss : la partie reste « Boss » le temps de sa chute, mais le combat musical est fini. Godot passe à
			// la fin (`music_service.gd > _follow_match`) : son thème s'éteint en fondu, jamais le thème de vague.
			// Seulement pour le boss final (dernière vague) : un boss intermédiaire mort rend la main au thème des vagues.
			// Mémorisé : le corps peut disparaître (PollBosses) avant l'écran de fin.
			const bool bFinalBoss = F->GetFinalWave() > 0 && Wave >= F->GetFinalWave();
			if (Boss != nullptr || Phase != EBSMusicPhase::Boss || !bFinalBoss)
			{
				FallenFinalBossId.Reset();
			}
			else
			{
				for (const TWeakObjectPtr<ABSBossBase>& B : Bosses)
				{
					if (B.IsValid() && B->IsDead())
					{
						FallenFinalBossId = B->BossId.ToString();
					}
				}
			}
			const bool bFallen = Boss == nullptr && !FallenFinalBossId.IsEmpty();
			const FString BossId = Boss != nullptr ? Boss->BossId.ToString() : FallenFinalBossId;
			const FBSMusicTarget T = FBSMusicModel::Targets(M, Phase, Intensity, BossId, bHeroDead, MapId, Wave);
			Theme = T.Theme;
			const float Keep = bFallen ? 0.f : 1.f;
			Layers[0] = T.Layers[0] * Keep;
			Layers[1] = T.Layers[1] * Keep;
			Layers[2] = T.Layers[2] * Keep;
			if (Phase == EBSMusicPhase::Boss && Boss != nullptr)
			{
				// Boss épiques : la base seule pendant l'entrée, puis les couches montent de phase en phase
				if (CurrentBoss.Get() != Boss)
				{
					CurrentBoss = Boss;
					BossSeenAt = MusicBossId == Boss->BossId.ToString() ? BossSeenAt : Clock;
				}
				const FBSBossData Data = Boss->GetBossData();
				int32 BossPhase = 1;
				int32 PhaseCount = 1;
				FBSMusicModel::BossPhaseOf(Boss->GetHealth() / FMath::Max(Boss->GetMaxHealth(), 1.f), Data.PhaseThresholds,
					BossPhase, PhaseCount);
				FBSMusicModel::BossLayers(M, Clock - BossSeenAt < Data.IntroTime, BossPhase, PhaseCount, bHeroDead, Layers);
				if (!bHeroDead && Clock - BossSeenAt >= Data.IntroTime) { FBSMusicModel::BossMelee(M, Intensity, Layers); }
				Moment.BossId = Boss->BossId.ToString();
				Moment.BossKey = Boss->GetUniqueID();
				Moment.BossPhase = BossPhase;
				Moment.BossPhases = PhaseCount;
			}
		}
	}
	Moment.bOver = F != nullptr && (F->IsOver() || (F->HasDuel() && F->GetDuel().bOver));
	MusicBossId = Moment.BossId;
	EnsureTheme(Theme);   // chargés pendant le motif : pas d'à-coup à leur premier temps
	const FString Finale = M.Score.Finale.Get(Theme);
	EnsureTheme(Finale);
	Moment.bFinaleReady = Mixer.ModeOf(Finale) == EBSMusicMode::Layers;
	int32 BeatsPerBar = 0;
	FBSMusicModel::TempoOf(M, Mixer.AppliedTheme(), Moment.BeatS, BeatsPerBar);
	Moment.BeatS = Moment.BeatS > 0.f ? 60.f / Moment.BeatS : 0.f;
	Moment.ToBeatS = SecondsToBeat(1.f);
	const FBSMusicScene Scene = Scenes.Tick(M, Moment, Dt);
	if (!Scene.Sting.IsEmpty())
	{
		Stings.Push(Scene.Sting, Scene.bStingOnBeat ? Moment.ToBeatS : 0.f);
	}
	if (Moment.bOver || F == nullptr || !F->IsLive())
	{
		Stings.Reset();   // un motif en attente ne sonne pas par-dessus la fin
	}
	// Dernière phase, ou chute du boss pendant elle : son thème de fin, s'il est importé
	if (Moment.bFinaleReady && (Scene.bFinale || (Moment.BossId.IsEmpty() && Mixer.RequestedTheme() == Finale)))
	{
		Theme = Finale;
	}
	const FString Playable = Scene.bHold ? FString() : Mixer.PlayableTheme(Theme);
	const bool bLayered = M.Score.bOn && Mixer.ModeOf(Playable) == EBSMusicMode::Layers;
	if (bLayered && (Scene.bBreak || Moment.bPaused))
	{
		// Pause des cartes et nouvelle phase : la forge s'arrête, le morceau reste clair (plus de passe-bas, S50). Dernière phase : il se tait
		for (int32 L = 0; L < FBSMusicModel::LayerCount; ++L)
		{
			Layers[L] = Scene.bAlone ? 0.f : FMath::Min(Layers[L], M.Score.Break[L]);
		}
	}
	Mixer.SetMoment(Scene.bNow, Scene.FadeS);
	Mixer.Request(M, Playable, Layers);
	const FString Due = Stings.Tick(Dt);
	if (!Due.IsEmpty())
	{
		PlayResolved(Due, false, FVector::ZeroVector);
	}
	const float DuckNow = FBSWorldSoundRules::DuckDb(Config.MusicPush, Voices.DuckDb(NowMs(), Config.DuckDb));
	Mixer.Tick(M, Dt, DuckNow, FBSAudioRules::BusTrimDb(Config, TEXT("Musique")));
	// Au calme, elle laisse aussi la place au lieu ; pas au hub, où elle est déjà basse, ni en couches, déjà allégées (prep, break)
	const float CalmDb = bMenuWorld || (M.Score.bOn && Mixer.ModeOf(Mixer.AppliedTheme()) == EBSMusicMode::Layers) ? 0.f : Calm * Config.Places.CalmMusicDb;
	MusicDipDb = FBSWorldSoundRules::MusicDipDb(FBSWorldSoundRules::PushUnderFilter(MusicPush.Tick(Config.MusicPush, Dt), LowLifeHz, Config.LowLife), DuckNow) + CalmDb;
	ApplyMusicCommands();
}

void UBSAudioSubsystem::UltimateReady()
{
	const FString Sting = FBSMusicScenes::UltimateSting(Config.Music, Mixer.AppliedTheme());
	if (Sting.IsEmpty() || Config.FindEvent(Sting) == nullptr)
	{
		return;
	}
	Stings.Push(Sting, SecondsToBeat(2.f));
}

float UBSAudioSubsystem::SecondsToBeat(float PerBeat) const
{
	float Bpm = 0.f;
	int32 Beats = 0;
	FBSMusicModel::TempoOf(Config.Music, Mixer.AppliedTheme(), Bpm, Beats);
	const int32 Index = Mixer.Find(Mixer.AppliedTheme());
	return Index >= 0 ? FBSMusicModel::SecondsToNextBar(Mixer.Theme(Index).PositionS, Bpm * PerBeat, 1) : 0.f;
}

void UBSAudioSubsystem::ApplyMusicCommands()
{
	const UWorld* World = GetWorld();
	const bool bPaused = World != nullptr && World->IsPaused();
	const float Bus = BusLinear(TEXT("Musique"));
	for (int32 I = 0; I < MusicComps.Num(); ++I)
	{
		UAudioComponent* Comp = MusicComps[I];
		if (!IsValid(Comp))
		{
			continue;
		}
		const int32 Theme = MusicCompTheme[I];
		// Avant Play : un thème qui part à vie basse ou en pause a déjà son filtre
		const bool bLayered = Config.Music.Score.bOn && Mixer.Theme(Theme).Mode == EBSMusicMode::Layers;
		const float FilterHz = FBSWorldSoundRules::MusicHz(bPaused, bLayered, LowLifeHz, PauseLowPassHz);
		if (FMath::Abs(FilterHz - MusicCompHz[I]) > 0.5f)
		{
			MusicCompHz[I] = FilterHz;
			Comp->SetLowPassFilterFrequency(FilterHz);
			Comp->SetLowPassFilterEnabled(FilterHz < FBSWorldSoundRules::OpenHz - 1.f);
		}
		if (Mixer.Starts().Contains(Theme))
		{
			Comp->Play(0.f);   // les couches d'un thème démarrent ensemble, synchronisées
		}
		else if (Mixer.Stops().Contains(Theme))
		{
			Comp->Stop();
		}
		const float Db = Mixer.LayerDb(Theme, MusicCompLayer[I]);
		Comp->SetVolumeMultiplier(Db <= FBSMusicMixer::SilentDb ? 0.f : BSAudioMath::DbToLinear(Db + MusicDipDb) * Bus);
	}
	Mixer.ClearCommands();
}

// --- Présence des boss, sortie, réverbération ------------------------------------------------------------------------

void UBSAudioSubsystem::StartPresence(ABSBossBase* Boss)
{
	if (!IsValid(Boss) || GetWorld() == nullptr || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FString Id = Boss->BossId.ToString();
	int32 ConfigIndex = INDEX_NONE;
	for (int32 I = 0; I < Config.Presence.Num(); ++I)
	{
		ConfigIndex = Config.Presence[I].BossId == Id ? I : ConfigIndex;
	}
	if (ConfigIndex == INDEX_NONE)
	{
		return;
	}
	const FBSBossPresence& Cfg = Config.Presence[ConfigIndex];
	FPresence P;
	P.Boss = Boss;
	P.ConfigIndex = ConfigIndex;
	P.LastPos = Boss->GetActorLocation();
	const float BossSpeed = Boss->GetBossData().Speed;
	P.MoveRefMS = FMath::Max(BossSpeed > 0.f ? BossSpeed : 4.f, 0.5f);
	P.bMoveRefKnown = BossSpeed > 0.f;   // `move_speed`, 4 sans
	P.VocalLeftS = Cfg.bIdleVocal ? FBSAudioRules::PresenceVocalDelay(0, Cfg.IdleVocalMinS, Cfg.IdleVocalMaxS) * 0.5f : 0.f;
	for (int32 L = 0; L < Cfg.Loops.Num(); ++L)
	{
		const FBSPresenceLoop& Loop = Cfg.Loops[L];
		if (Cues.PresenceLoopsElsewhere.Contains(Loop.Event))
		{
			continue;   // déjà jouée par une mise en scène (scies du Recycleur)
		}
		const FBSSoundEventDef* Ev = Config.FindEvent(Loop.Event);
		USoundBase* Sound = Ev != nullptr && Ev->Files.Num() > 0 ? SoundFor(Ev->Files[0], TEXT("sfx")) : nullptr;
		if (Sound == nullptr)
		{
			continue;
		}
		const USoundWave* Wave = Cast<USoundWave>(Sound);
		const float Length = Wave != nullptr ? Wave->Duration : 0.f;
		const float StartS = Length > 0.2f ? FMath::Fmod(static_cast<float>(P.Comps.Num()) * PresenceStartStepS, Length - 0.1f) : 0.f;
		// Collée au boss, spatialisée sans atténuation du moteur (F2 recalculée à chaque image), figée avec la pause
		UAudioComponent* Comp = UGameplayStatics::SpawnSoundAttached(Sound, Boss->GetRootComponent(), NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, 0.f, 1.f, StartS, PanOnly, nullptr, false);
		if (Comp == nullptr)
		{
			continue;
		}
		P.Comps.Add(Comp);
		P.LoopIndex.Add(L);
		P.CurrentDb.Add(PresenceStartDb);
	}
	Presences.Add(P);
}

void UBSAudioSubsystem::Hum(AActor* Source, const FString& EventId)
{
	UWorld* World = IsValid(Source) ? Source->GetWorld() : nullptr;
	UBSAudioSubsystem* Audio = World != nullptr && World->GetNetMode() != NM_DedicatedServer ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	const FBSSoundEventDef* Ev = Audio != nullptr ? Audio->Config.FindEvent(EventId) : nullptr;
	USoundBase* Sound = Ev != nullptr && Ev->Files.Num() > 0 ? Audio->SoundFor(Ev->Files[0], TEXT("sfx")) : nullptr;
	if (Sound == nullptr)
	{
		return;
	}
	FHum H;
	H.Source = Source;
	H.At = Source->GetActorLocation();
	H.VolumeDb = Ev->VolumeDb;
	// Spatialisée sans atténuation du moteur : le niveau selon la distance est recalculé à chaque image (TickHums)
	H.Comp = UGameplayStatics::SpawnSoundAttached(Sound, Source->GetRootComponent(), NAME_None, FVector::ZeroVector,
		EAttachLocation::KeepRelativeOffset, true, 0.f, 1.f, 0.f, Audio->PanOnly, nullptr, false); // coupée au pire avec son lieu
	if (H.Comp.IsValid())
	{
		Audio->Hums.Add(H);
	}
}

bool UBSAudioSubsystem::PlacesSound() const
{
	return bMenuWorld || (bHasArena && FBSAudioRules::ArenaSounds(false, bAwaitMatch, Feed.IsValid() && Feed->IsLive()) && !(Feed.IsValid() && Feed->IsOver()));
}

void UBSAudioSubsystem::HumAt(const FVector& At, const FString& EventId)
{
	UWorld* World = GetWorld();
	const FBSSoundEventDef* Ev = World != nullptr && World->GetNetMode() != NM_DedicatedServer ? Config.FindEvent(EventId) : nullptr;
	USoundBase* Sound = Ev != nullptr && Ev->Files.Num() > 0 ? SoundFor(Ev->Files[0], TEXT("sfx")) : nullptr;
	if (Sound == nullptr) { return; }
	FHum H;
	H.bPlaced = true;
	H.At = At;
	H.Bus = Ev->Bus;
	H.VolumeDb = Ev->VolumeDb;
	H.Comp = UGameplayStatics::SpawnSoundAtLocation(this, Sound, At, FRotator::ZeroRotator, 0.f, 1.f, 0.f, PanOnly, nullptr, false);
	if (H.Comp.IsValid()) { Hums.Add(H); }
}

void UBSAudioSubsystem::TickCalm(float Dt)
{
	// Entre les vagues et avant la première, le lieu reprend sa place ; au premier ennemi, il la rend
	const UBSMatchFeed* F = Feed.Get();
	const bool bCalm = bMenuWorld || (F != nullptr && F->IsLive() && !F->HasDuel() && (F->GetPhase() == EBSMatchPhase::Prep || F->GetPhase() == EBSMatchPhase::Break));
	const float Step = Dt / Config.Places.LiftS;
	Calm = FMath::Clamp(Calm + (bCalm ? Step : -2.f * Step), 0.f, 1.f);
}

float UBSAudioSubsystem::AmbienceLiftDb() const
{
	// Au hub, la musique est plus basse et le feu tout près : la moitié suffit
	return Calm * Config.Places.CalmLiftDb * (bMenuWorld ? 0.5f : 1.f);
}

void UBSAudioSubsystem::EndHum(const AActor* Source, float FadeS)
{
	const UWorld* World = Source != nullptr ? Source->GetWorld() : nullptr;
	if (UBSAudioSubsystem* Audio = World != nullptr ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr)
	{
		for (FHum& H : Audio->Hums)
		{
			if (H.Source.Get() == Source && !H.bEnding)
			{
				H.bEnding = true;
				H.FallS = FMath::Clamp(FadeS, 0.05f, H.FallS);
			}
		}
	}
}

void UBSAudioSubsystem::TickHums(float Dt)
{
	const UWorld* World = GetWorld();
	if (Hums.Num() == 0 || World == nullptr || World->IsPaused() || Dt <= 0.f)
	{
		return;
	}
	constexpr float RiseS = 0.3f;
	bool bListener = false;
	const FVector Ear = ListenerLocation(bListener);
	const bool bMatchOver = !bMenuWorld && Feed.IsValid() && Feed->IsOver();
	for (int32 I = Hums.Num() - 1; I >= 0; --I)
	{
		FHum& H = Hums[I];
		const AActor* Source = H.Source.Get();
		H.bEnding = H.bEnding || bMatchOver || (!H.bPlaced && (!IsValid(Source) || Source->IsHidden()));
		H.Fade = FMath::Clamp(H.Fade + (H.bEnding ? -Dt / H.FallS : Dt / RiseS), 0.f, 1.f);
		UAudioComponent* Comp = H.Comp.Get();
		if (!IsValid(Comp) || (H.bEnding && H.Fade <= 0.f))
		{
			if (IsValid(Comp))
			{
				Comp->Stop();
				Comp->DestroyComponent();
			}
			Hums.RemoveAt(I);
			continue;
		}
		if (IsValid(Source))
		{
			H.At = Source->GetActorLocation();
		}
		const float DistanceM = bListener ? static_cast<float>((H.At - Ear).Size()) / 100.f : 0.f;
		const float Db = H.VolumeDb + FBSAudioRules::BusTrimDb(Config, H.Bus) + (H.bPlaced ? AmbienceLiftDb() : 0.f) + FBSVoiceModel::AttenuationDb(DistanceM, 3, Config.SpatialFullM, Config.SpatialSilentM, PresenceStartDb);
		Comp->SetVolumeMultiplier(BSAudioMath::DbToLinear(Db) * BusLinear(H.Bus) * H.Fade);
	}
}

void UBSAudioSubsystem::TickHeart(float Dt)
{
	// `music_service.gd > _update_low_health` : le fichier de Godot est privé, le battement est propre à Unreal
	const UWorld* World = GetWorld();
	const UBSMatchFeed* F = Feed.Get();
	if (World == nullptr || World->IsPaused())
	{
		return; // figé avec la partie, il reprend où il en était
	}
	const bool bFight = F != nullptr && F->IsLive() && F->HasHero() && !F->IsOver() && !(F->HasDuel() && F->GetDuel().bOver) && !bHeroDead;
	// S19 : la musique s'étouffe avec le battement ; toi d'abord, elle ensuite
	const float Life = bFight ? F->GetHeroLife() : 1.f;
	LowLifeHz = FBSWorldSoundRules::LowLifeHz(LowLifeHz, bFight && Life > 0.f && Life < Config.Music.LowHealthRatio, Config.LowLife, Dt);
	if (FBSAudioRules::LowHealthBeat(Life, Config.Music.LowHealthRatio, bFight, Dt, HeartLeftS))
	{
		PlayCueInternal(TEXT("hero.low_life"), false, FVector::ZeroVector, FString(), false);
	}
}

void UBSAudioSubsystem::TickPresence(float Dt)
{
	const UWorld* World = GetWorld();
	if (World == nullptr || World->IsPaused() || Dt <= 0.f)
	{
		return;   // `PROCESS_MODE_PAUSABLE` : la présence se fige avec la partie
	}
	bool bListener = false;
	const FVector Ear = ListenerLocation(bListener);
	const float TrimDb = FBSAudioRules::BusTrimDb(Config, TEXT("Effets"));
	const float Bus = BusLinear(TEXT("Effets"));
	for (int32 I = Presences.Num() - 1; I >= 0; --I)
	{
		FPresence& P = Presences[I];
		ABSBossBase* Boss = P.Boss.Get();
		// Écran de fin (S19) : le boss figé ne gronde plus, ses boucles s'éteignent comme à sa mort
		const bool bMatchOver = Feed.IsValid() && (Feed->IsOver() || (Feed->HasDuel() && Feed->GetDuel().bOver));
		const bool bAlive = IsValid(Boss) && !Boss->IsDead() && !bMatchOver;
		if (!bAlive && !P.bFading)
		{
			P.bFading = true;   // mort, retiré ou partie finie : les boucles s'éteignent (`fade_out`)
		}
		if (P.bFading)
		{
			P.Fade = FMath::Max(P.Fade - Dt / PresenceDeathFadeS, 0.f);
		}
		if (P.Fade <= 0.f)
		{
			for (const TWeakObjectPtr<UAudioComponent>& C : P.Comps)
			{
				if (UAudioComponent* Comp = C.Get())
				{
					Comp->Stop();
					Comp->DestroyComponent();
				}
			}
			Presences.RemoveAt(I);
			continue;
		}
		const FBSBossPresence& Cfg = Config.Presence[P.ConfigIndex];
		float MoveShare = 0.f;
		FVector At = P.LastPos;
		if (IsValid(Boss))
		{
			At = Boss->GetActorLocation();
			if (!P.bMoveRefKnown)
			{
				// S18 : vitesse réelle du boss dès qu'elle est lue (BeginPlay), pas le repli de 4 m/s
				const float BossSpeed = Boss->GetBossData().Speed;
				P.bMoveRefKnown = BossSpeed > 0.f;
				P.MoveRefMS = P.bMoveRefKnown ? FMath::Max(BossSpeed, 0.5f) : P.MoveRefMS;
			}
			const float SpeedMS = static_cast<float>(FVector::Dist2D(At, P.LastPos) / 100.0) / Dt;
			MoveShare = FMath::Clamp(SpeedMS / P.MoveRefMS, 0.f, 1.f);
			P.LastPos = At;
		}
		const float DistanceM = bListener ? static_cast<float>((At - Ear).Size()) / 100.f : 0.f;
		const float DistanceDb = FBSVoiceModel::AttenuationDb(DistanceM, 3, Config.SpatialFullM, Config.SpatialSilentM, PresenceStartDb);
		const float FadeDb = BSAudioMath::LinearToDb(FMath::Max(P.Fade, 0.0001f));
		const float Follow = FMath::Clamp(Dt * PresenceFollowPerS, 0.f, 1.f);
		for (int32 L = 0; L < P.Comps.Num(); ++L)
		{
			UAudioComponent* Comp = P.Comps[L].Get();
			if (!IsValid(Comp))
			{
				continue;
			}
			const FBSPresenceLoop& Loop = Cfg.Loops[P.LoopIndex[L]];
			const float Target = FBSAudioRules::PresenceLoopDb(Loop, MoveShare) + DistanceDb + TrimDb + FadeDb;
			P.CurrentDb[L] = FMath::Lerp(P.CurrentDb[L], Target, Follow);
			Comp->SetVolumeMultiplier(BSAudioMath::DbToLinear(P.CurrentDb[L]) * Bus);
			// Pas de rouages suivis ici (la scie du Recycleur a sa propre mise en scène) : rpm 0, comme Godot sans rouages
			Comp->SetPitchMultiplier(FBSAudioRules::PresenceLoopPitch(Loop, 0.f));
		}
		if (bAlive && !P.bFading && Cfg.bIdleVocal)
		{
			P.VocalLeftS -= Dt;
			if (P.VocalLeftS <= 0.f)
			{
				P.VocalN += 1;
				P.VocalLeftS = FBSAudioRules::PresenceVocalDelay(P.VocalN, Cfg.IdleVocalMinS, Cfg.IdleVocalMaxS);
				// Pas par-dessus une préparation (elle a sa voix) : seulement au choix de l'attaque ou en marche
				const EBSBossState State = Boss->GetBossState();
				if (State == EBSBossState::Choose || State == EBSBossState::Reposition)
				{
					PlayCueInternal(TEXT("boss.vocal"), true, At, Boss->BossId.ToString(), true);
				}
			}
		}
	}
}

void UBSAudioSubsystem::ApplyMasterDynamics()
{
	if (MasterCompressor != nullptr || GetWorld() == nullptr || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Compresseur puis limiteur dur : les sons s'additionnent sans saturer (boss, explosions, foule). Godot : −12 dB, 3:1 ;
	// ici −6 dB, 2:1 (audio_cues.json > master) : la musique s'écarte déjà devant les coups, le mixage ne pompe plus (S14).
	const FBSMasterDynamics D = FBSDangerMix::Dynamics(Config, bNight);
	USubmixEffectDynamicsProcessorPreset* Comp = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
	SetCompressor(*Comp, D);
	USubmixEffectDynamicsProcessorPreset* Limit = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
	FSubmixEffectDynamicsProcessorSettings LimitSettings;
	LimitSettings.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
	LimitSettings.ThresholdDb = D.LimiterCeilingDb;
	LimitSettings.AttackTimeMsec = 1.f;
	LimitSettings.PeakMode = ESubmixEffectDynamicsPeakMode::Peak;   // crêtes, pas la moyenne : rien au-dessus du plafond
	LimitSettings.bAnalogMode = false;
	LimitSettings.LookAheadMsec = 3.f;
	LimitSettings.KneeBandwidthDb = 0.f;   // limiteur dur, comme Godot (S21)
	LimitSettings.ReleaseTimeMsec = D.LimiterReleaseMs;
	Limit->SetSettings(LimitSettings);
	MasterCompressor = Comp;
	MasterLimiter = Limit;
	UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(this, MasterCompressor);
	UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(this, MasterLimiter);
}

void UBSAudioSubsystem::SetCompressor(USubmixEffectDynamicsProcessorPreset& Comp, const FBSMasterDynamics& D)
{
	FSubmixEffectDynamicsProcessorSettings CompSettings;
	CompSettings.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Compressor;
	CompSettings.ThresholdDb = D.CompThresholdDb;
	CompSettings.Ratio = D.CompRatio;
	CompSettings.OutputGainDb = D.CompGainDb;
	CompSettings.AttackTimeMsec = FMath::Max(D.CompAttackMs, 1.f);   // 20 µs chez Godot, 1 ms au plus court ici
	CompSettings.ReleaseTimeMsec = D.CompReleaseMs;
	CompSettings.KneeBandwidthDb = 0.f;   // genou franc et sans anticipation, comme le compresseur de Godot
	CompSettings.LookAheadMsec = 0.f;
	Comp.SetSettings(CompSettings);
}

void UBSAudioSubsystem::SetListening(bool bInMono, bool bInNight)
{
	// Mono : un son du monde arrive pareil aux deux oreilles ; les suivants le prennent, ceux qui sonnent finissent en place
	if (PanOnly != nullptr) { PanOnly->Attenuation.bSpatialize = !bInMono; }
	if (bNight == bInNight) { return; }
	bNight = bInNight;
	if (USubmixEffectDynamicsProcessorPreset* Comp = Cast<USubmixEffectDynamicsProcessorPreset>(MasterCompressor)) { SetCompressor(*Comp, FBSDangerMix::Dynamics(Config, bNight)); }
}

void UBSAudioSubsystem::ApplyArenaReverb()
{
	if (MapId == ReverbMapId || GetWorld() == nullptr || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	ReverbMapId = MapId;
	// `Audio.set_arena_reverb` : réverbération de la carte sur les Effets ; carte sans « reverb » : sèche
	const FBSArenaReverb R = FBSAudioDataLoader::LoadMapReverb(UBSGameDataSubsystem::ResolveDataDirectory(), MapId);
	if (ArenaReverb != nullptr)
	{
		UGameplayStatics::DeactivateReverbEffect(this, ArenaReverbTag);
		ArenaReverb = nullptr;
	}
	if (!R.bOn)
	{
		return;
	}
	const FBSReverbParams P = FBSReverbParams::From(R);
	UReverbEffect* Effect = NewObject<UReverbEffect>(this);
	Effect->DecayTime = P.DecayTime;
	Effect->DecayHFRatio = P.DecayHFRatio;
	Effect->Diffusion = P.Diffusion;
	Effect->Density = P.Density;
	Effect->GainHF = P.GainHF;
	Effect->ReflectionsDelay = P.ReflectionsDelay;
	Effect->LateDelay = P.LateDelay;
	ArenaReverb = Effect;
	UGameplayStatics::ActivateReverbEffect(this, ArenaReverb, ArenaReverbTag, 1.f, P.Volume, ArenaReverbFadeS);
}

void UBSAudioSubsystem::ReportMissingSounds()
{
	if (bMissingReported)
	{
		return;
	}
	bMissingReported = true;
	int32 Missing = 0;
	int32 Wanted = 0;
	for (const TPair<FString, TObjectPtr<USoundBase>>& Pair : Sounds)
	{
		if (!OptionalKeys.Contains(Pair.Key))
		{
			++Wanted;
			Missing += Pair.Value == nullptr ? 1 : 0;
		}
	}
	if (Missing > 0)
	{
		// Un import oublié ne passe plus inaperçu : un seul avertissement, avec le total, dans le journal de chaque partie
		UE_LOG(LogBestSlayer, Warning, TEXT("Son : %d fichiers sur %d absents du projet. Lancer unreal/tools/import_audio.py."),
			Missing, Wanted);
	}
}
