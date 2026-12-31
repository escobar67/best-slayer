#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioRules.h"
#include "Audio/BSAudioTypes.h"
#include "Audio/BSDangerMix.h"
#include "Audio/BSMusicMixer.h"
#include "Audio/BSMusicScenes.h"
#include "Audio/BSVoiceModel.h"
#include "Audio/BSWorldSoundRules.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Enemies/BSEnemyRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "Waves/BSWaveDirector.h"
#include "BSAudioSubsystem.generated.h"

struct FBSFantassinEventData;
class ABSBossBase;
class UBSMatchFeed;
class ABSEnemyBase;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USoundEffectSubmixPreset;
class USubmixEffectDynamicsProcessorPreset;
class UReverbEffect;

/**
 * Sons et musique de Best Slayer sous Unreal (GDD Sons & musique, ADR-0013) : portage de l'autoload « Audio »
 * (`audio_service.gd`) et de « Music » (`music_service.gd`). Purement présentation : il écoute les événements déjà
 * exposés par le combat, les ennemis, les boss et les vagues, sans rien écrire dans le jeu.
 *
 * - Sons : événements nommés d'`audio.json`, une variante jamais répétée d'affilée, variations de hauteur et de volume
 *   (hasard cosmétique, aucun flux de gameplay), voix limitées (48, 4 par son, P1 jamais coupé : FBSVoiceModel),
 *   atténuation F2 calculée au départ (le moteur garde la direction), ducking des P4 et de la musique sur un
 *   télégraphe de boss, coupes courtes (length_s, fade_s), sons d'interface qui jouent pendant la pause.
 * - Déclencheurs : `unreal/BestSlayer/Data/audio_cues.json` relie un déclencheur (« enemy.windup », « hero.dash »…)
 *   aux sons ; tout autre système joue un son en une ligne : `UBSAudioSubsystem::Cue(this, TEXT("petard.explode"), At)`.
 * - Musique : 3 couches par thème ou piste unique, intensité F1 lissée, thème de la carte à tour de rôle, thème du boss
 *   qui monte de phase en phase, fondus calés sur la mesure, piste de fin de partie, passe-bas pendant la pause.
 * - Bus : un volume par bus (réglages du joueur, 1 par défaut) multiplié par la compensation d'`audio.json > buses`.
 *
 * Assets : `res://assets/audio/<dossier>/<nom>.<ext>` → `/Game/BestSlayer/Audio/<dossier>/<nom>`, importés par
 * `unreal/tools/import_audio.py`. Un son absent est ignoré (une ligne au journal), jamais une erreur.
 */
UCLASS()
class BESTSLAYER_API UBSAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	/**
	 * Joue le déclencheur CueName (audio_cues.json) à At (bHasPosition faux : son non spatialisé). Who : type d'ennemi,
	 * id du boss ou du héros. Exemple : `UBSAudioSubsystem::Cue(this, TEXT("tank.shield_block"), GetActorLocation(), TEXT("tank"))`.
	 */
	static void Cue(const UObject* WorldContext, const FString& CueName, const FVector& At, const FString& Who = FString(),
		bool bBoss = false, bool bHasPosition = true);

	/** Réplique sonore d'un boss qui vient de partir (nom, place, boss) : la coop la redit aux invités. */
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnBossCue, const FString& /*CueName*/, const FVector& /*At*/, const FString& /*Who*/);
	FOnBossCue OnBossCue;
	/** Tout son déclenché sur ce poste, chez l'hôte comme chez l'invité : le HUD en tire les sous-titres. Who : qui sonne, et pour une annonce de boss « boss.attaque ». bPlace faux : il vient de partout. */
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnCueHeard, const FString& /*CueName*/, const FVector& /*At*/, bool /*bPlace*/, const FString& /*Who*/);
	FOnCueHeard OnCueHeard;

	/** Comme Cue, DelayS plus tard (temps du jeu : figé en pause). Ex. impacts du mortier égrenés (`sound_stagger_s`). */
	static void CueAfter(const UObject* WorldContext, float DelayS, const FString& CueName, const FVector& At,
		const FString& Who = FString(), bool bBoss = false);

	/**
	 * Signal sonore de l'animateur d'un boss (`boss_model.gd > _play`, `_steps`) : SoundEvent (bos_<id>_<clip> ou
	 * bos_<id>_step) à At, et la réplique boss_<clip> si bVoice. Rien pour un boss qui joue ses propres sons ou un clip
	 * joué ailleurs (audio_cues.json). Exemple : `UBSAudioSubsystem::BossAnimCue(this, TEXT("contremaitre"), Cue.Clip,
	 * Cue.SoundEvent, Cue.bVoice, Boss->GetActorLocation())`.
	 */
	static void BossAnimCue(const UObject* WorldContext, const FString& BossId, const FString& Clip, const FString& SoundEvent,
		bool bVoice, const FVector& At);

	/** Son d'un boss (fracas d'un choc au sol…) à At, sauf pour un boss qui joue ses propres sons (`boss_own_sounds`). */
	static void BossSound(const UObject* WorldContext, const FString& BossId, const FString& EventId, const FVector& At);

	/** L'onde de choc de ce ressenti fait-elle son fracas à son départ (`shockwave_feels_with_sound`, ondes de Fonte) ? */
	static bool ShockwaveSounds(const UObject* WorldContext, FName Feel);

	/**
	 * Boucle collée à un lieu (bourdonnement d'une Faille, `rift_director.gd > play_portal_hum`) : on la situe dos tourné.
	 * Elle monte en 0,3 s, se fige avec la pause et s'éteint quand Source disparaît, est cachée, ou que la partie finit.
	 */
	static void Hum(AActor* Source, const FString& EventId);
	/** Éteint la boucle de Source en FadeS (une demi-seconde au plus) : à appeler avant que Source ne parte. */
	static void EndHum(const AActor* Source, float FadeS = 0.5f);

	/** Boucle qui tient sa place dans le décor (point d'un lieu, `places`), au niveau de son événement ; elle finit avec la partie. */
	void HumAt(const FVector& At, const FString& EventId);
	/** Carte dont on entend le sol et les lieux : « hub » hors d'une partie. */
	FString GetSoundMap() const { return bMenuWorld ? FString(TEXT("hub")) : MapId; }
	/** Centre de l'arène, au sol. */
	const FVector& GetStageCenter() const { return StageCenter; }
	/** Les lieux s'entendent : au hub, ou dans une arène dont la partie est en cours. */
	bool PlacesSound() const;

	/** Joue l'événement d'audio.json EventId (Blueprint : « Play Sound Event »). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Son", meta = (DisplayName = "Play Sound Event"))
	void PlayEvent(const FString& EventId, FVector Location, bool bSpatial = true);

	/** Déclencheur depuis un Blueprint (« Play Sound Cue »). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Son", meta = (DisplayName = "Play Sound Cue"))
	void PlayCue(const FString& CueName, FVector Location, const FString& Who, bool bBoss, bool bSpatial = true);

	/** Le motif « ultime prêt », dans le ton de la musique entendue, sur la prochaine croche ; rien sans partition. */
	void UltimateReady();

	/** Volume d'un bus voulu par le joueur (0..1 ; Musique, Effets, Ambiance, Voix, Interface). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Son")
	void SetBusVolume(const FString& Bus, float Linear);
	/** Écoute choisie dans les options : sons du monde pareils aux deux oreilles, écarts réduits la nuit. */
	void SetListening(bool bInMono, bool bInNight);

	/** Volume d'un bus pour un son tenu hors de ce sous-système (boucle d'une mise en scène). */
	float GetBusLinear(const FString& Bus) const { return BusLinear(Bus); }

	/** Boucle d'ambiance de l'arène (`amb_<arène>`, bus Ambiance), en fondu ; "" coupe. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Son")
	void PlayAmbience(const FString& EventId);

	/** Voix actives (débogage, tests). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Son")
	int32 GetVoiceCount() const { return Voices.Count(); }

	/** Thème de musique entendu (débogage). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Son")
	FString GetMusicTheme() const { return Mixer.AppliedTheme(); }

	/** Intensité F1 lissée (débogage). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Son")
	float GetMusicIntensity() const { return Intensity; }

	const FBSAudioConfig& GetConfig() const { return Config; }

	/**
	 * Tant qu'il vit, les sons lancés ici sortent plus bas (Db, négatif) et cèdent leur voix avant ceux du joueur : les coups
	 * d'un allié s'entendent sans couvrir les annonces. 0 : ce sont ceux du joueur, que la foule ne baisse jamais (FBSVoiceScope) ;
	 * bHero faux : ce n'est pas un héros qui les lance. Pitch : hauteur de plus (souffle de la lame).
	 */
	class BESTSLAYER_API FAside
	{
	public:
		FAside(const UObject* Context, float Db, bool bHero = true, float Pitch = 1.f);
		~FAside();
		FAside(const FAside&) = delete;
		FAside& operator=(const FAside&) = delete;

	private:
		TWeakObjectPtr<UBSAudioSubsystem> Audio;
		FBSVoiceScope Before;
	};

	/**
	 * Partie à plusieurs héros : seul Local a les sons, la vie et la mort du joueur. Les autres se font entendre depuis
	 * leur place, par leur propre composant (CombatCue, FantassinCue, PlayHit).
	 */
	void FollowHero(AActor* Local);
	/** Déclencheur d'un moment du combat du Fantassin ; vide : aucun son. */
	static FString CombatCue(const FBSCombatEventInfo& Info);
	/** Hauteur du souffle d'un coup simple, selon sa place dans le combo (audio_cues.json > hero_swing_pitch) ; 1 pour tout le reste. */
	static float SwingPitch(const UObject* Context, const FBSCombatEventInfo& Info);
	static FString FantassinCue(const FBSFantassinEventData& Event);
	/** Coup porté du Fantassin : sa lame à From, la matière de la cible sur elle. */
	void PlayHit(const FBSHitLandedInfo& Hit, const FVector& From);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	// Écoute des acteurs du jeu
	void BindActor(AActor* Actor);
	void HandleActorSpawned(AActor* Actor);
	void HandleFantassinEvent(const FBSFantassinEventData& Event);
	UFUNCTION() void HandleCombatEvent(const FBSCombatEventInfo& Info);
	UFUNCTION() void HandleHitLanded(const FBSHitLandedInfo& Hit);
	UFUNCTION() void HandleHeroHurt(const FBSHeroHurtInfo& Hurt);
	UFUNCTION() void HandleHeroDied();
	UFUNCTION() void HandleEnemyPhase(ABSEnemyBase* Enemy, EBSEnemyPhase NewPhase);
	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);
	void HandleMatchPhase(EBSMatchPhase NewPhase, int32 WaveNumber);
	void HandleBossSpawned(ABSBossBase* SpawnedBoss);
	void HandleHeroReturn();

	// Lecture
	void PlayResolved(const FString& EventId, bool bHasPos, const FVector& At);
	/** Place d'une annonce parmi celles en cours : retrait et passe-bas s'il y a plus grave ; sinon la mêlée s'écarte. */
	void RankCall(const FString& EventId, EBSDangerCall Kind, const FVector& At, int64 Now, float& OutDb, float& OutHz);
	void PlayCueInternal(const FString& CueName, bool bHasPos, const FVector& At, const FString& Who, bool bBoss);
	/** bOptional : fichier facultatif (couches `<thème>_<i>` d'une musique) ; son absence n'est ni signalée ni comptée. */
	USoundBase* SoundFor(const FString& File, const FString& Folder, bool bOptional = false);
	FVector HeroLocation() const;
	FVector ListenerLocation(bool& bOutValid) const;
	float BusLinear(const FString& Bus) const;
	int64 NowMs() const;
	float CosmeticU();
	void TickVoices(float Dt);
	void StopVoice(int32 Index);

	// Musique
	/** Dt réel, non ralenti (MusicClock). */
	void TickMusic(float Dt);
	/** Attente (s) jusqu'au temps suivant du thème entendu ; PerBeat = 2 : jusqu'à la croche. */
	float SecondsToBeat(float PerBeat) const;
	void EnsureTheme(const FString& Theme, bool bLoop = true);
	void ApplyMusicCommands();
	void PollBosses();

	// Présence continue des boss (`boss_soundscape.gd`), sortie du mixage, réverbération de la carte
	void StartPresence(ABSBossBase* Boss);
	void TickPresence(float Dt);
	void ApplyMasterDynamics();
	static void SetCompressor(USubmixEffectDynamicsProcessorPreset& Comp, const FBSMasterDynamics& D);
	void ApplyArenaReverb();
	/** Ambiance et réverbération de la carte, une fois la partie commencée (FBSAudioRules::ArenaSounds). */
	void SoundArena();
	void ReportMissingSounds();

	FBSAudioConfig Config;
	FBSCueTable Cues;
	FBSStringTable HeroSfx;
	FString HeroId = TEXT("fantassin");
	FString ReadDodgeSound = TEXT("esquive_lue");
	FBSVoiceModel Voices;
	FBSMusicMixer Mixer;
	FBSMusicScenes Scenes;
	/** Motif court qui attend la prochaine croche. */
	FBSMusicStings Stings;
	FBSMusicClock MusicClock;
	FRandomStream Cosmetic;
	TArray<FString> ResolvedScratch;
	/** De qui viennent les sons en cours de lancement (FAside). */
	FBSVoiceScope Scope;
	TArray<FString> LayerScratch;

	/** Fichier → son chargé (nullptr mémorisé : absent, signalé une fois). */
	UPROPERTY() TMap<FString, TObjectPtr<USoundBase>> Sounds;
	TSet<FString> MissingLogged;
	/** Déclencheurs différés (CueAfter). */
	struct FPendingCue
	{
		FString Name;
		FVector At = FVector::ZeroVector;
		FString Who;
		bool bBoss = false;
		float LeftS = 0.f;
	};
	TArray<FPendingCue> PendingCues;
	/** Dernière lecture (ms) des événements à `min_interval_s`. */
	TMap<FString, int64> LastPlayMs;
	/** Fichiers facultatifs cherchés (hors du bilan des sons absents). */
	TSet<FString> OptionalKeys;
	TMap<FString, int32> LastVariant;
	/** Événement → index des fichiers réellement importés ({INDEX_NONE} : aucun). */
	TMap<FString, TArray<int32>> LoadedVariants;
	TMap<FString, float> BusVolumes;
	UPROPERTY() TObjectPtr<USoundAttenuation> PanOnly;

	struct FActiveVoice
	{
		int32 Id = 0;
		TWeakObjectPtr<UAudioComponent> Comp;
		float BaseLinear = 1.f;
		float Elapsed = 0.f;
		float LengthS = 0.f;
		float FadeS = 0.f;
		bool bP4 = false;
		FString Mouth;
		int32 Priority = 3;
		/** Creux devant une annonce (dB ≤ 0), et temps depuis le départ du son. */
		float PushDb = 0.f;
		float Age = 0.f;
		/** Distance au héros d'un son de la foule (m) ; négative : pas de la foule. */
		float CrowdM = -1.f;
	};
	TArray<FActiveVoice> Active;
	int64 LastVoiceMs = -1;
	int64 LastP1Ms = -1;

	UPROPERTY() TObjectPtr<UAudioComponent> Ambience;
	FString AmbienceEvent;
	/** Fondus d'ambiance en dB (comme le tween de volume_db de Godot) : de −60 vers la cible, et vers −60 en sortie. */
	float AmbienceTargetDb = 0.f;
	float AmbienceDb = -60.f;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> FadingOut;
	TArray<float> FadingOutDb;

	/** Couches de musique par thème (index du mixeur → 3 composants, ou 1 pour une piste unique). */
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> MusicComps;
	TArray<int32> MusicCompTheme;
	TArray<int32> MusicCompLayer;
	/** Passe-bas en place (Hz) ; -1 : jamais réglé. */
	TArray<float> MusicCompHz;
	/** Passe-bas posé sur la musique, et celui que la vie demande (Hz). */
	float LowLifeHz = FBSWorldSoundRules::OpenHz;

	TWeakObjectPtr<AActor> Hero;
	/** Le héros a été choisi (FollowHero) : un autre qui apparaît ne prend pas sa place. */
	bool bChosenHero = false;
	/** État de la partie, publié par le directeur, quel qu'il soit. */
	TWeakObjectPtr<UBSMatchFeed> Feed;
	TArray<TWeakObjectPtr<ABSBossBase>> Bosses;
	TArray<uint8> BossLastState;
	TWeakObjectPtr<ABSBossBase> CurrentBoss;
	double BossSeenAt = 0.0;
	/** Nom du boss suivi à l'image d'avant : un jumeau qui prend la suite ne rejoue pas l'entrée. */
	FString MusicBossId;
	float HeroHpRatio = 1.f;
	bool bHeroDead = false;
	float Intensity = 0.f;
	/** Plus grand nombre d'ennemis vus à la fois dans la partie. */
	int32 CrowdPeak = 0;
	int32 Outcome = 0;
	FString MapId = TEXT("fonderie");
	FDelegateHandle SpawnHandle;
	double Clock = 0.0;

	struct FPresence
	{
		TWeakObjectPtr<ABSBossBase> Boss;
		int32 ConfigIndex = INDEX_NONE;
		TArray<TWeakObjectPtr<UAudioComponent>> Comps;
		TArray<int32> LoopIndex;
		TArray<float> CurrentDb;
		FVector LastPos = FVector::ZeroVector;
		float MoveRefMS = 4.f;
		/** Vitesse lue dans les données du boss (sinon repli de 4 m/s, relu à chaque image : le boss est créé avant BeginPlay). */
		bool bMoveRefKnown = false;
		float VocalLeftS = 0.f;
		int32 VocalN = 0;
		float Fade = 1.f;
		bool bFading = false;
	};
	TArray<FPresence> Presences;

	/** Boucle d'un lieu (Hum). */
	struct FHum
	{
		TWeakObjectPtr<AActor> Source;
		TWeakObjectPtr<UAudioComponent> Comp;
		FVector At = FVector::ZeroVector;
		float VolumeDb = 0.f;
		float Fade = 0.f;
		float FallS = 0.5f;
		bool bEnding = false;
		/** Point du décor (HumAt) : pas d'acteur à suivre, bus de l'événement. */
		bool bPlaced = false;
		FString Bus = TEXT("Effets");
	};
	TArray<FHum> Hums;
	void TickHums(float Dt);
	/** Temps avant le prochain battement de vie basse. */
	float HeartLeftS = 0.f;
	void TickHeart(float Dt);
	/** La musique s'écarte devant les coups (`music_push`) ; creux du moment, déjà diminué du ducking. */
	FBSMusicPush MusicPush;
	FBSFxPush FxPush;
	FBSDangerRank Calls;
	bool bNight = false;
	float MusicDipDb = 0.f;
	/** Fond et points des lieux remontés entre les vagues, musique baissée en même temps (`places > calm_*`), 0..1. */
	float Calm = 0.f;
	void TickCalm(float Dt);
	/** Remontée du bus Ambiance (dB). */
	float AmbienceLiftDb() const;
	/** Attaque préparée par le boss Who le plus près de At ; "" si rien ne se prépare. */
	FString AttackOf(const FString& Who, const FVector& At) const;
	FVector StageCenter = FVector::ZeroVector;

	/** Compresseur puis limiteur sur la sortie (`default_bus_layout.tres`, bus Master). */
	UPROPERTY() TObjectPtr<USoundEffectSubmixPreset> MasterCompressor;
	UPROPERTY() TObjectPtr<USoundEffectSubmixPreset> MasterLimiter;
	/** Réverbération de la carte (`arena_maps.json > reverb`) ; carte jouée. */
	UPROPERTY() TObjectPtr<UReverbEffect> ArenaReverb;
	FString ReverbMapId;
	/** Monde du hub (ABSMenuHubGameMode, ABSTutorialGameMode) : ni ambiance ni réverbération de la carte chargée dessous (S27, S42). */
	bool bMenuWorld = false;
	/** Monde de la partie complète : l'accueil s'y affiche avant que le directeur ne publie (S33). */
	bool bAwaitMatch = false;
	/** Une arène a été trouvée dans ce monde. */
	bool bHasArena = false;
	/** Boss final tombé (son thème s'éteint en fondu jusqu'à l'écran de fin, `music_service.gd > _follow_match`). */
	FString FallenFinalBossId;
	bool bMissingReported = false;
};
