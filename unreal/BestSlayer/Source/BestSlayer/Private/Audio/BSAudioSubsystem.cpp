#include "Audio/BSAudioSubsystem.h"

#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioDataLoader.h"
#include "Audio/BSMusicModel.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Data/BSAssetPaths.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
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
}

void UBSAudioSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Active.Reset();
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
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		BindActor(*It);
		FBSArenaStage Stage;
		if (BSArenaStage::Describe(*It, Stage))
		{
			MapId = Stage.MapId;
		}
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UBSAudioSubsystem::HandleActorSpawned));
	EnsureTheme(FBSMusicModel::ArenaTheme());
	EnsureTheme(FBSMusicModel::HubTheme());
	// Pistes de fin préchargées : pas d'à-coup de chargement à l'écran de fin
	EnsureTheme(Config.Music.EndVictory, false);
	EnsureTheme(Config.Music.EndDefeat, false);
	EnsureTheme(Config.Music.EndDraw, false);
	PlayAmbience(FBSAudioDataLoader::LoadMapAmbience(UBSGameDataSubsystem::ResolveDataDirectory(), MapId));
}

void UBSAudioSubsystem::Tick(float DeltaTime)
{
	Clock += DeltaTime;
	PollBosses();
	TickVoices(DeltaTime);
	TickMusic(DeltaTime);
}

// --- Écoute du jeu --------------------------------------------------------------------------------------------------

void UBSAudioSubsystem::HandleActorSpawned(AActor* Actor)
{
	BindActor(Actor);
	FBSArenaStage Stage;
	if (BSArenaStage::Describe(Actor, Stage) && Stage.MapId != MapId)
	{
		// Arène construite par le mode de jeu après le chargement du niveau
		MapId = Stage.MapId;
		PlayAmbience(FBSAudioDataLoader::LoadMapAmbience(UBSGameDataSubsystem::ResolveDataDirectory(), MapId));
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
	if (UBSHeroCombatComponent* Combat = Actor->FindComponentByClass<UBSHeroCombatComponent>())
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
		Combat->OnOrbsReflectedBP.AddUniqueDynamic(this, &UBSAudioSubsystem::HandleOrbsReflected);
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
		}
	}
}

void UBSAudioSubsystem::HandleCombatEvent(const FBSCombatEventInfo& Info)
{
	const FVector At = HeroLocation();
	switch (Info.Kind)
	{
	case EBSCombatEventKind::SwingActive:
		// Souffle de la lame au premier tick actif, quand l'entaille se trace (`hero_hit_present.gd > show_sword_arc`)
		if (Info.IsFirstActive() && (Info.bMoulinet || !Info.bDisc))
		{
			const EBSHeroSwingKind Kind = FBSAudioRules::SwingKind(false, Info.bMoulinet, Info.bFinisher, false);
			PlayCueInternal(FString(TEXT("hero.")) + FBSAudioRules::SwingKey(Kind), true, At, HeroId, false);
		}
		break;
	case EBSCombatEventKind::LungeStart:
		PlayCueInternal(TEXT("hero.thrust"), true, At, HeroId, false);
		break;
	case EBSCombatEventKind::ChargeFull:
		PlayCueInternal(TEXT("hero.charge_full"), true, At, HeroId, false);
		break;
	case EBSCombatEventKind::RisingSlash:
		PlayCueInternal(TEXT("hero.swing"), true, At, HeroId, false);
		break;
	case EBSCombatEventKind::DashStart:
		PlayCueInternal(TEXT("hero.dash"), true, At, HeroId, false);
		break;
	case EBSCombatEventKind::PlungeLand:
		PlayCueInternal(TEXT("hero.plunge_land"), true, At, HeroId, false);
		break;
	default:
		break;
	}
}

void UBSAudioSubsystem::HandleFantassinEvent(const FBSFantassinEventData& Event)
{
	const TCHAR* Cue = nullptr;
	switch (Event.Type)
	{
	case EBSFantassinEvent::BladeThrow:
	case EBSFantassinEvent::SpinThrow: Cue = TEXT("hero.blade_throw"); break;
	case EBSFantassinEvent::BladeCatch: Cue = TEXT("hero.blade_catch"); break;
	case EBSFantassinEvent::EmpriseRip: Cue = TEXT("hero.emprise_rip"); break;
	case EBSFantassinEvent::EmpriseBurst: Cue = TEXT("hero.emprise_burst"); break;
	case EBSFantassinEvent::UltWindup: Cue = TEXT("hero.ult_windup"); break;
	case EBSFantassinEvent::UltRelease: Cue = TEXT("hero.ult_release"); break;
	default: return;
	}
	PlayCueInternal(Cue, true, Event.At * 100.0, HeroId, false); // positions du kit en mètres
}

void UBSAudioSubsystem::HandleHitLanded(const FBSHitLandedInfo& Hit)
{
	// Impact du héros une fois par tick (à sa position : les touches du même tick sont des doublons, `dedup_ms`)
	PlayCueInternal(TEXT("hero.impact"), true, HeroLocation(), HeroId, false);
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
	for (const FString& Layer : LayerScratch)
	{
		PlayResolved(Layer, true, At);
	}
}

void UBSAudioSubsystem::HandleHeroHurt(const FBSHeroHurtInfo& Hurt)
{
	if (Hurt.MaxHealth > 0.f)
	{
		HeroHpRatio = FMath::Clamp(Hurt.Health / Hurt.MaxHealth, 0.f, 1.f);
	}
	const FVector At = HeroLocation();
	if (Hurt.bReadDodge)
	{
		PlayCueInternal(TEXT("hero.read_dodge"), true, At, HeroId, false);
	}
	else if (!Hurt.bEvaded && !Hurt.bSoft && Hurt.bLanded)
	{
		// Un coup doux (brûlure) n'a que l'éclair, sans son (`hero_hurt.gd`)
		PlayCueInternal(TEXT("hero.hurt"), true, At, HeroId, false);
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
		PlayResolved(Line, true, HeroLocation());
	}
}

void UBSAudioSubsystem::HandleOrbsReflected(int32 Count, FName SoundEvent)
{
	if (Count > 0)
	{
		PlayCueInternal(SoundEvent.IsNone() ? FString(TEXT("hero.reflect")) : SoundEvent.ToString(), true, HeroLocation(), HeroId, false);
	}
}

void UBSAudioSubsystem::HandleEnemyPhase(ABSEnemyBase* Enemy, EBSEnemyPhase NewPhase)
{
	if (IsValid(Enemy) && NewPhase == EBSEnemyPhase::Windup)
	{
		// Préparation propre au type (P1, jamais coupée) + sa vocalisation (P3)
		PlayCueInternal(TEXT("enemy.windup"), true, Enemy->GetActorLocation(), Enemy->EnemyId.ToString(), false);
	}
}

void UBSAudioSubsystem::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	if (IsValid(Enemy))
	{
		PlayCueInternal(TEXT("enemy.death"), true, Enemy->GetActorLocation(), Enemy->EnemyId.ToString(), false);
	}
}

void UBSAudioSubsystem::HandleMatchPhase(EBSMatchPhase NewPhase, int32 WaveNumber)
{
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
	FBSCueContext Ctx;
	Ctx.Who = Who;
	Ctx.bBoss = bBoss;
	Ctx.HeroSfx = &HeroSfx;
	Ctx.ReadDodgeSound = ReadDodgeSound;
	FBSAudioRules::ResolveCue(Config, Cues, CueName, Ctx, ResolvedScratch);
	for (const FString& Ev : ResolvedScratch)
	{
		PlayResolved(Ev, bHasPos, At);
	}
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
	if (Voices.IsDuplicate(EventId, bHasPos, At, Now, Config.DedupMs, Config.DedupRadiusM * 100.f))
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
	const FBSVoiceRequest Request = Voices.Request(EventId, Ev->Priority, Now);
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
	Voices.NoteStarted(EventId, bHasPos, At, Now);
	if (Ev->Priority == FBSVoiceModel::P1)
	{
		LastP1Ms = Now;   // R10 : pas de réplique parlée sur un télégraphe
	}
	bool bBossPresent = false;
	for (const TWeakObjectPtr<ABSBossBase>& B : Bosses)
	{
		bBossPresent = bBossPresent || (B.IsValid() && !B->IsDead());
	}
	if (FBSAudioRules::Ducks(Ev->Duck, bBossPresent))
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
	}
	const float Pitch = FBSAudioRules::FinalPitch(*Ev, FBSVoiceModel::VariationPitch(CosmeticU(), FBSAudioRules::PitchVarOf(Config, *Ev)));
	const float VariationDb = FBSVoiceModel::VariationVolumeDb(CosmeticU(), Config.VolumeVariationDb);
	const float Db = FBSAudioRules::FinalVolumeDb(Config, *Ev, VariationDb, DistanceDb, Voices.DuckDb(Now, Config.DuckDb));
	const float Linear = BSAudioMath::DbToLinear(Db) * BusLinear(Ev->Bus);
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
	}
	if (Comp == nullptr)
	{
		Voices.Release(Request.Id);
		return;
	}
	FActiveVoice& V = Active.AddDefaulted_GetRef();
	V.Id = Request.Id;
	V.Comp = Comp;
	V.BaseLinear = Linear;
	V.LengthS = Ev->LengthS;
	V.FadeS = FMath::Max(Ev->FadeS, 0.01f);
	V.bP4 = Ev->Priority >= 4;
}

void UBSAudioSubsystem::TickVoices(float Dt)
{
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
		if (V.LengthS <= 0.f || (bPaused && !Comp->bIsUISound))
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
		const float StartDb = BSAudioMath::LinearToDb(FMath::Max(V.BaseLinear, 1e-6f));
		Comp->SetVolumeMultiplier(BSAudioMath::DbToLinear(StartDb + (AmbienceSilentDb - StartDb) * T));
	}
	// Ambiance : fondus d'entrée et de sortie
	const float Step = (0.f - AmbienceSilentDb) * Dt / FMath::Max(Config.AmbienceFadeS, 0.01f);
	if (IsValid(Ambience))
	{
		AmbienceDb = FMath::Min(AmbienceDb + Step, AmbienceTargetDb);
		const FBSSoundEventDef* Ev = Config.FindEvent(AmbienceEvent);
		Ambience->SetVolumeMultiplier(BSAudioMath::DbToLinear(AmbienceDb) * BusLinear(Ev != nullptr ? Ev->Bus : FString()));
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
		Comp->Stop();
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

USoundBase* UBSAudioSubsystem::SoundFor(const FString& File, const FString& Folder)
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
	if (Sound == nullptr && !MissingLogged.Contains(Key))
	{
		MissingLogged.Add(Key);
		UE_LOG(LogBestSlayer, Verbose, TEXT("Son absent (lancer unreal/tools/import_audio.py) : %s"), *ObjectPath);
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
		if (USoundBase* S = SoundFor(FString::Printf(TEXT("%s_%d"), *Theme, L), TEXT("music")))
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
		Comp->SetLowPassFilterFrequency(PauseLowPassHz);
		MusicComps.Add(Comp);
		MusicCompTheme.Add(Index);
		MusicCompLayer.Add(L);
	}
}

void UBSAudioSubsystem::TickMusic(float Dt)
{
	const FBSMusicConfig& M = Config.Music;
	const UBSMatchFeed* F = Feed.Get();
	FString Theme;
	float Layers[3] = {0.f, 0.f, 0.f};
	if (F == nullptr || !F->IsLive())
	{
		const FBSMusicTarget T = FBSMusicModel::Targets(M, EBSMusicPhase::Menu, 0.f, FString(), false, MapId, 0);
		Theme = T.Theme;
		Layers[0] = T.Layers[0];
		Layers[1] = T.Layers[1];
		Layers[2] = T.Layers[2];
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
			const float Raw = FBSMusicModel::Intensity(M, F->GetAlive(), DefaultMaxAlive, HeroHpRatio, Wave);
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
			const FString BossId = Boss != nullptr ? Boss->BossId.ToString() : FString();
			const FBSMusicTarget T = FBSMusicModel::Targets(M, Phase, Intensity, BossId, bHeroDead, MapId, Wave);
			Theme = T.Theme;
			Layers[0] = T.Layers[0];
			Layers[1] = T.Layers[1];
			Layers[2] = T.Layers[2];
			if (Phase == EBSMusicPhase::Boss && Boss != nullptr)
			{
				// Boss épiques : la base seule pendant l'entrée, puis les couches montent de phase en phase
				if (CurrentBoss.Get() != Boss)
				{
					CurrentBoss = Boss;
					BossSeenAt = Clock;
				}
				const FBSBossData Data = Boss->GetBossData();
				int32 BossPhase = 1;
				int32 PhaseCount = 1;
				FBSMusicModel::BossPhaseOf(Boss->GetHealth() / FMath::Max(Boss->GetMaxHealth(), 1.f), Data.PhaseThresholds,
					BossPhase, PhaseCount);
				FBSMusicModel::BossLayers(M, Clock - BossSeenAt < Data.IntroTime, BossPhase, PhaseCount, bHeroDead, Layers);
			}
		}
	}
	EnsureTheme(Theme);
	const FString Playable = Mixer.PlayableTheme(Theme);
	Mixer.Request(M, Playable, Layers);
	Mixer.Tick(M, Dt, Voices.DuckDb(NowMs(), Config.DuckDb), FBSAudioRules::BusTrimDb(Config, TEXT("Musique")));
	ApplyMusicCommands();
}

void UBSAudioSubsystem::ApplyMusicCommands()
{
	const UWorld* World = GetWorld();
	const bool bPaused = World != nullptr && World->IsPaused();
	const bool bPauseChanged = bPaused != bMusicPaused;
	bMusicPaused = bPaused;
	const float Bus = BusLinear(TEXT("Musique"));
	for (int32 I = 0; I < MusicComps.Num(); ++I)
	{
		UAudioComponent* Comp = MusicComps[I];
		if (!IsValid(Comp))
		{
			continue;
		}
		const int32 Theme = MusicCompTheme[I];
		if (Mixer.Starts().Contains(Theme))
		{
			Comp->Play(0.f);   // les couches d'un thème démarrent ensemble, synchronisées
		}
		else if (Mixer.Stops().Contains(Theme))
		{
			Comp->Stop();
		}
		if (bPauseChanged)
		{
			Comp->SetLowPassFilterEnabled(bPaused);
		}
		const float Db = Mixer.LayerDb(Theme, MusicCompLayer[I]);
		Comp->SetVolumeMultiplier(Db <= FBSMusicMixer::SilentDb ? 0.f : BSAudioMath::DbToLinear(Db) * Bus);
	}
	Mixer.ClearCommands();
}
