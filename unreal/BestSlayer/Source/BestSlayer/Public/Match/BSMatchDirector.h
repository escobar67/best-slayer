#pragma once

#include "CoreMinimal.h"
#include "Arena/BSArenaFade.h"
#include "Bosses/BSBossTeam.h"
#include "Core/BSRunSave.h"
#include "Enemies/BSBestiaryMeet.h"
#include "GameFramework/Actor.h"
#include "Match/BSMatchLoot.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchRun.h"
#include "Progression/BSMutators.h"
#include "Templates/UniquePtr.h"
#include "UI/Hud/BSRunHudAnnounce.h"
#include "Waves/BSMatchFeed.h"
#include "Waves/BSWaveWorld.h"
#include "BSMatchDirector.generated.h"

class ABSBossBase;
class ABSEnemyBase;
class ABSMatchMarker;
class ABSMatchNight;
class UBSMatchHeroRig;
class UBSProgressionSubsystem;
class UStaticMesh;
enum class EBSMatchMark : uint8;

/** Message court de la partie, lu par le HUD (événement, Faille, vague spéciale, gain). */
struct BESTSLAYER_API FBSMatchToast
{
	FString Title;
	FString Sub;
	FLinearColor Color = FLinearColor::White;
	/** Grande annonce au centre haut, sinon ligne discrète au-dessus de la vie. */
	bool bBig = false;
	/** Durée d'une grande annonce (s) : la suivante attend son tour. */
	static constexpr double BigLifeS = 3.6;
	/** Durée de cette annonce (s), si elle est grande. */
	double LifeS = BigLifeS;
	/** Horloge du monde à l'affichage (s). */
	double At = 0.0;
	/** Ce qui passe devant quand plusieurs grandes annonces se suivent (FBSRunHudNewsQueue). */
	EBSAnnounce Kind = EBSAnnounce::Event;
	/** Ordre d'arrivée, posé par Say : chaque annonce n'est dite et envoyée qu'une fois. */
	int32 Serial = 0;
	/** Ne regarde que le joueur de ce poste (sa transformation, ses esquives) : jamais envoyée aux alliés. */
	bool bPersonal = false;
};

/** Lieu à retrouver quand il sort de l'image : événement, coffre le plus proche, portail de la Faille. */
struct BESTSLAYER_API FBSMatchGuide
{
	/** À hauteur de poitrine. */
	FVector At = FVector::ZeroVector;
	/** Nom affiché au-dessus du lieu quand il est dans l'image ; vide : aucun. */
	FString Title;
	FLinearColor Color = FLinearColor::White;
	/** Porte de la vague : montrée seulement hors de l'image, par une arche ; elle bat tant qu'elle n'est qu'annoncée. */
	bool bGate = false;
	bool bAnnounced = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnMatchBossSpawned, ABSBossBase* /*Boss*/);

/**
 * Directeur d'une partie complète dans Unreal : il fait tourner FBSMatchRun à pas fixe, relève le monde pour lui (héros,
 * ennemis, dangers) et joue ce qu'elle produit (ennemis, boss, réapparitions, récompenses, sons, repères). Toutes les
 * règles sont dans FBSMatchRun et ses données JSON.
 *
 * Posé au centre de l'arène, au sol. Les réglages se posent avant FinishSpawning ; la partie démarre dès que le héros du
 * joueur est prêt. Un seul joueur dans cette version (emplacement 1).
 */
UCLASS()
class BESTSLAYER_API ABSMatchDirector : public AActor, public IBSMatchHost
{
	GENERATED_BODY()

public:
	ABSMatchDirector();

	/** Mode et boss final ; vides : `arena_waves.json > default_mode`, boss du mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") FString Mode;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") FString FinalBoss;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") FString Map = TEXT("fonderie");
	/** Vide : `arena_waves.json > default_difficulty`. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") FString Difficulty;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") int32 Seed = 1;
	/** Mutateurs imposés, séparés par des virgules (essai, capture) ; « off » : aucun ; vide : ceux tirés au sort par la partie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") FString Mutators;
	/** Épreuves du Banc d'épreuve choisies à l'accueil (« t_face_cachee,t_derniers_mots ») : elles s'ajoutent au tirage. Solo seulement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") FString Epreuves;
	/** Porte d'entrée du Contremaître. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Partie") TObjectPtr<AActor> BossDoor;

	/** Menu de départ ouvert : la partie attend. */
	bool bHold = false;
	/** Reprend la partie suspendue que tient UBSProfileSubsystem : elle fixe mode, arène, difficulté, boss final et graine. */
	bool bResume = false;

	// --- Équipe (coop en ligne, hôte) ------------------------------------------------------------------------------------
	/** Règles coop : chacun est relevé ou revient, l'équipe perd quand tous sont à terre. À poser avant le lancement. */
	bool bTeamPlay = false;
	/** Ajoute les autres héros de l'équipe (et leur regard, même ordre) à la suite du joueur local ; relu à chaque image. */
	TFunction<void(FBSMatchWorldInput&)> ReadAllies;
	/** Un allié tombe ; son retour arrive par OnAllyEvent. */
	void NoteAllyDown(int32 Slot, const FVector2D& Pos);
	/** Un allié est touché : la relève qu'il donne marque une pause, sauf sous un dégât continu (bSoft). */
	void NoteAllyHurt(int32 Slot, int32 Damage, bool bSoft = false);
	/** HeroRespawn ou HeroRevived d'un allié : à qui le tient de le remettre debout. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnAllyEvent, const FBSMatchEvent&);
	FOnAllyEvent OnAllyEvent;
	/** Volant d'un allié : bonus, soins et pactes lui arrivent comme au joueur de ce poste. Nul en solo. */
	TFunction<UBSMatchHeroRig*(int32)> RigOfAlly;
	/** Emplacement de l'allié que cet acteur incarne ; 0 si ce n'en est pas un. Nul en solo : tout revient au joueur. */
	TFunction<int32(const AActor*)> SlotOfAlly;
	/** Un allié s'assoit : ses PV max de départ servent au plancher des pactes. */
	void NoteAllySeated(int32 Slot, float MaxHealth);
	/** Petit message pour un allié (achat, coffre, pacte), ou pour tous (Slot 0) ; Cue : son, vide sans. À qui les tient de le montrer. */
	DECLARE_MULTICAST_DELEGATE_FiveParams(FOnAllySay, int32 /*Slot*/, const FString& /*Title*/, const FString& /*Sub*/, const FLinearColor&, const FString& /*Cue*/);
	FOnAllySay OnAllySay;
	/** Son que toute l'équipe entend (portes, Faille, autel, dernier coup, chute d'un boss), avec sa secousse ; bEvent : nom d'audio.json. */
	DECLARE_MULTICAST_DELEGATE_FiveParams(FOnTeamSound, const FString& /*Name*/, bool /*bEvent*/, const FVector& /*At*/, bool /*bPlaced*/, float /*Shake*/);
	FOnTeamSound OnTeamSound;
	/** Joue un son de la partie et le dit aux alliés (OnTeamSound). */
	void TeamSound(const TCHAR* Name, bool bEvent, const FVector& At, bool bPlaced, float Shake = 0.f) const;
	/** Le coup de Slot a vidé la vague : à lui l'éclat entier, une part de la secousse aux autres. Son compris. */
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnWaveFinale, int32 /*Slot*/, const FVector& /*Feet*/);
	FOnWaveFinale OnWaveFinale;
	/** Réglages de ce dernier coup (feedback.json > last_kill). */
	struct FFinale
	{
		bool bOn = true;
		float WindowS = 0.35f, StopMs = 150.f, Trauma = 0.75f, BurstS = 0.5f, AllyShare = 0.4f, KickM = 0.09f;
		void Read(const FBSFlatJson& Feel);
	};
	const FFinale& GetFinale() const { return Finale; }
	/** Tous les alliés présents ont déjà vu entrer ce boss. Nul en solo. */
	TFunction<bool(const FString& /*BossId*/)> AlliesKnowBoss;
	/** Un boss fait son entrée : les survivants s'en vont, les cartes attendent. */
	bool IsBossEntering() const { return bEntrance; }
	/** Boss vaincu : chaque joueur présent a reçu son offre ; à qui tient les absents de garder la leur. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnBossReward, const FString& /*MinRarity*/);
	FOnBossReward OnBossReward;
	/** Maillage importé d'un repère d'après son chemin Godot ; nul s'il manque : formes simples. */
	static UStaticMesh* LoadMarkModel(const FString& GodotPath);
	/** Ce qu'un joueur a au contact, et ses demandes ; mêmes règles pour tous. Refus : code ou phrase, vide si c'est fait. */
	FString PromptOf(int32 Slot, bool& bOutActs) const;
	const FBSMerchantStall* StallOf(int32 Slot) const;
	FString InteractAs(int32 Slot);
	FString BuyAs(int32 Slot, int32 Index);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Joueur -----------------------------------------------------------------------------------------------------
	/** [Interagir] : point d'intérêt ou portail au contact ; sinon le Forgeron, entre les vagues. */
	void PressInteract();
	/** Forge refermée : seul, la pause garde au moins forge_grace s (arena_waves.json > rhythm). */
	void NoteForgeClosed();
	/** Achat de l'article Index (0 à 2) de l'étal ouvert, au contact du Marchand. */
	void PressBuy(int32 Index);

	// --- Partie suspendue (BSMatchDirectorSuspend.cpp) ----------------------------------------------------------------
	/** Une partie en solo que le profil peut garder : la pause montre « Suspendre ». */
	bool IsSuspendable() const;
	/** Maintenant : entre deux vagues, héros debout, aucune carte à l'écran. */
	bool CanSuspend() const { return SuspendBar() == EBSSuspendBar::None; }
	/** Ce qui empêche de suspendre à cet instant, pour le dire au joueur (BSMatchPlay::SuspendText). */
	EBSSuspendBar SuspendBar() const;
	/**
	 * Écrit la partie et cesse de la compter ; il ne reste qu'à quitter la carte. Faux : rien n'est perdu, la partie
	 * continue, et le profil a dit pourquoi au joueur.
	 */
	bool Suspend();

	// --- Lecture (HUD) ----------------------------------------------------------------------------------------------
	const FBSMatchRun& GetRun() const { return *Run; }
	bool IsRunning() const { return Run.IsValid() && Run->IsStarted(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") bool IsOver() const { return IsRunning() && Run->GetState().IsOver(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") bool IsVictory() const;
	const TArray<FString>& GetFallenBosses() const { return FallenBosses; }
	/** Type de l'ennemi qui a frappé le joueur de ce poste en dernier ; vide : décor. */
	FString GetStriker() const;
	/** Boss debout le plus entamé : son identifiant et la vie qui lui reste, en % (1 à 100) ; 0 : aucun. */
	int32 GetBossLeft(FString& OutId) const;
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") int32 GetAliveEnemies() const { return Enemies.Num(); }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") ABSBossBase* GetBoss() const { return Boss.Get(); }
	/** Boss debout ; deux avec le mutateur Double Boss. GetBoss est celui que le joueur vient de frapper. */
	const TArray<TWeakObjectPtr<ABSBossBase>>& GetBosses() const { return Bosses; }
	/** Noms des mutateurs de la partie, dans l'ordre du tirage. */
	TArray<FString> GetMutatorNames() const;
	/** Ce que prendre cette carte apporterait : « Puissance 2/3 → Bourreau » ; texte vide sinon. */
	FBSTransformationProgress GetCardProgress(const FBSItemDef& Item) const { return Loot.GetInventory().CardProgress(Item); }
	/** Motif d'un lancement impossible (données absentes), vide sinon. */
	const FString& GetFailure() const { return Failure; }
	const TArray<FBSMatchToast>& GetToasts() const { return Toasts; }
	/** Annonce d'un système voisin (transformation gagnée, forge fermée). */
	void Announce(const FString& Title, const FString& Sub, const FLinearColor& Color, bool bBig = true) { Say(Title, Sub, Color, bBig); }
	/** Invite [Interagir], et étal du Marchand s'il est ouvert et au contact ; vides hors de portée. */
	FString GetPrompt() const;
	/** L'invite attend une touche ; faux si elle ne fait qu'informer. */
	bool DoesPromptAct() const { return IsRunning() && Run->PromptActs(1); }
	/** La touche [Interagir] sert ici même (coffre, pacte, portail) ; sinon elle appelle le Forgeron. */
	bool IsInteractTaken() const { return IsRunning() && Run->IsInteractTaken(1); }
	const FBSMerchantStall* GetStall() const;
	/** Étal montré par le HUD : à plusieurs seulement ; en solo il s'ouvre en écran, partie en pause (BSMerchantStage). */
	const FBSMerchantStall* GetHudStall() const { return bTeamPlay ? GetStall() : nullptr; }
	/** Lieux de la partie à montrer au bord de l'écran. */
	TArray<FBSMatchGuide> GetGuides() const;
	/** Hauteur visée par la flèche d'un lieu (cm), et sa couleur selon l'événement (Faille : Breach). */
	FVector GuideSpot(const FVector2D& Point) const { return FloorAt(Point) + FVector(0.f, 0.f, 140.f); }
	static FLinearColor GuideColor(EBSMatchEventType Type);
	/** Événement en cours et secondes restantes ; vide sans événement. */
	FString GetEventLine(bool& bOutUrgent) const;
	/** Le boss se dévoile : gel court, et secousse si son arrivée n'est pas déjà mise en scène. Appelé par le HUD avec sa carte-titre. */
	void PunchBossReveal(bool bStaged);
	/** Le boss vaincu tombe encore (chocs, carillon) : l'écran de victoire attend, 6 s au plus. */
	bool IsBossFalling() const { return IsVictory() && DeathAge >= 0.f && (CorpseHits.Num() > 0 || ChimeAt >= 0.f) && DeathAge < 6.f; }
	/** Passe la fin de la chute : la victoire est annoncée tout de suite (Échap ou Start), donc jamais comptée comme un abandon. */
	void SkipBossFall();
	/** Convoi : part du trajet faite, et s'il avance (le joueur est assez près) ; faux sans convoi. */
	bool GetEscort(float& OutShare, bool& bOutNear) const;
	/** Ennemis vivants de la partie. */
	const TArray<TWeakObjectPtr<ABSEnemyBase>>& GetEnemies() const { return Enemies; }
	bool IsHeroDown() const { return bHeroDown; }
	/** Joueurs connectés de la partie, au moins 1 (PV et déséquilibre des boss). */
	int32 TeamSize() const;
	/** Niveau, or et part d'XP du joueur ; faux si la progression n'est pas lancée. */
	bool GetProgress(int32& OutLevel, int32& OutGold, float& OutXpShare) const;
	UBSMatchHeroRig* GetRig() const { return Rig.Get(); }

	FBSOnMatchBossSpawned OnBossSpawned;

	// --- IBSMatchHost -----------------------------------------------------------------------------------------------
	virtual void Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains) override;
	virtual FString SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const override;
	virtual bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs) override;
	virtual bool MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const override;
	virtual bool AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source) override;
	virtual void RemoveModifiers(int32 Slot, const FString& Source) override;
	virtual void OpenRewardOffer(int32 Slot, const FString& MinRarity) override;
	virtual void NoteBossReward(const FString& MinRarity) override { OnBossReward.Broadcast(MinRarity); }
	virtual TArray<FBSItemDef> DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& Rng) override;
	virtual bool GiveItem(int32 Slot, const FBSItemDef& Item) override;
	virtual TArray<FBSResourceAmount> RollChest(int32 Wave, int32 Slot) override;
	virtual void RewardWave(int32 Wave) override;
	virtual void RewardMidBoss(int32 Wave) override;
	virtual void CollectLoot() override;

	/** Seul, toute la partie va à Share de son allure pendant RealS secondes réelles (exécution d'un boss). Rien en ligne. */
	void SlowFor(float Share, float RealS);

private:
	struct FMarkEntry
	{
		int32 Group = 0;
		int32 Id = 0;
		TWeakObjectPtr<ABSMatchMarker> Mark;
	};

	/** Reprise, avant Begin : les choix de la partie suspendue remplacent ceux de la carte. Faux : rien à reprendre. */
	bool ReadSuspended();
	/** Reprise, progression inscrite et objets branchés : niveau, objets, bourse, offres. Faux : rien n'a pu être rendu. */
	bool ResumeProgress();
	/** Progression impossible à rendre : la partie n'est pas lancée, le profil la garde. */
	void CancelResume();
	/** Reprise ratée, voile levé : la partie reste sur le disque, le joueur revient à l'accueil, prévenu. */
	void LeaveFailedResume();
	/** Reprise, à la fin du lancement : vagues et compteurs, puis pactes et état du héros. */
	void ResumeMatch();
	void TickResume(float Dt);
	/** Lance la partie dès que le héros est prêt ; faux tant qu'il faut attendre. */
	bool TryStart();
	void ReadHero(FBSMatchWorldInput& World);
	void ReadEnemies(FBSMatchWorldInput& World);
	void PlayMatchEvents();
	void PlayWaveEvents();
	void PlayWaveEvent(const FBSWaveEvent& E);
	void PlayNotices();
	/** Moment, vague, ennemis et faits de la partie vers UBSMatchFeed : musique, sons, menus et pilote. */
	void PublishState();
	/** Niveau, cartes et objets pris, vers les menus, seulement quand ils changent. */
	void PublishBuild();
	void SpawnBoss(const FBSMatchBossOrder& Order);
	/** L'arène se vide devant le boss (bosses.json > retreat) : survivants, tirs et zones de la vague. */
	void ClearForBoss(const ABSBossBase& Arriving, const FVector& Feet);
	/** Fin de l'entrée : la garde se réveille, les cartes retenues s'ouvrent. */
	void TickEntrance();
	/** Un joueur est parti ou revenu : les boss debout changent de taille avec l'équipe. */
	void FollowTeam(float Dt);
	// --- Mutateurs et objets (BSMatchDirectorBuild.cpp) ---
	/** Mutateurs de la partie : règles des boss, ennemis, nuit, et leur bannière à venir. */
	void StartMutators();
	void TickMutators(float Dt);
	/** Cadence Folle : posée sur chaque ennemi avant son BeginPlay, d'où qu'il vienne. */
	void HandleActorSpawned(AActor* Spawned);
	/** Sang Chaud : une élimination soigne son auteur. */
	void HealOnKill(int32 Slot);
	/** Volant du joueur de cet emplacement ; nul s'il n'y en a pas. */
	UBSMatchHeroRig* RigOf(int32 Slot) const;
	/** Emplacements de l'équipe, joueur de ce poste en tête. */
	TArray<int32> TeamSlots() const;
	/** Joueur à créditer d'un coup de grâce. */
	int32 CreditOf(const AActor* Killer) const;
	/** Peut encore agir : partie en cours, héros debout. */
	bool CanAct(int32 Slot) const;
	/** Jumeau du Double Boss : attend que le premier ait fini son entrée, s'annonce, puis surgit. */
	/** Le boss que le HUD montre suit les coups du joueur. */
	void FollowBoss();
	/** Objet pris : stats, effets, puis transformations atteintes et leur mise en scène. */
	void TakeItem(const FBSItemDef& Item);
	void ReturnHero(const FVector2D& Point, float HealthRatio, float InvulnerabilityS);
	void WatchBoss();
	void Finish();
	/** Dépouille d'un boss (feedback.json > boss_death) : chocs au sol, carillon, puis l'offre épique d'un mi-parcours. */
	void TickBossDeath(float Dt);
	/** Arrêt sur image de StopMs ms réelles ; ne raccourcit jamais un ralenti en cours. */
	void Freeze(float StopMs);
	/** Ponctue le coup qui vide une vague (feedback.json > last_kill) : arrêt sur image, secousse, gerbe d'éclats. */
	void PlayFinale();
	void RefreshMarks();
	/** Pose, garde ou retire un repère unique (Group 0). Model : maillage importé du repère (convoi), nul par défaut. */
	ABSMatchMarker* KeepMark(int32 Id, EBSMatchMark Kind, bool bWanted, const FVector2D& Point, const FVector2D& Toward,
		UStaticMesh* Model = nullptr);
	void DropMarks(int32 Group, float FadeS);
	FVector FloorAt(const FVector2D& Point) const;
	void Say(const FString& Title, const FString& Sub, const FLinearColor& Color, bool bBig, EBSAnnounce Kind = EBSAnnounce::Event, double LifeS = FBSMatchToast::BigLifeS);
	/** Son d'interface de la partie, sans place dans l'arène. */
	void Chime(const TCHAR* EventId) const;
	/** Les boss vaincus laissent leur piège dans l'arène ; nul si Data/arena_mue.json manque ou est éteint. */
	TWeakObjectPtr<class ABSArenaShift> Shift;
	/** Boss vaincus dont le piège attend que la dépouille soit à terre et l'arène libre ; vide : rien à poser. */
	TArray<FString> ShiftDue;
	/** Pose le piège de ce boss ; bFormed : déjà en place (partie reprise). Faux s'il n'en laisse pas. */
	bool LayTrap(const FString& Boss, bool bFormed);
	/** Pose le piège attendu une fois le corps à terre, et n'éveille les pièges que pendant les combats. */
	void TickShift();
	/** L'arène se transforme, ou va le faire : aucune carte ne coupe ce moment. */
	bool IsShifting() const;
	void Refuse(const FString& Code);
	/** Son d'un événement qui commence, propre à son type. */
	void SoundEventStart(EBSMatchEventType Type) const;
	void Sound(const TCHAR* Name, const FVector& At, const FString& Who = FString(), bool bBoss = false) const;
	void SyncStats();

	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);
	/** Chassé par un boss : pas une élimination, mais son expérience reste à l'équipe. */
	UFUNCTION() void HandleEnemyLeft(ABSEnemyBase* Enemy);
	int32 XpOf(const ABSEnemyBase& Enemy, const UBSWaveSpawnInfo& Info);
	UFUNCTION() void HandleBossDied();
	UFUNCTION() void HandleBossPhase(int32 Phase);
	UFUNCTION() void HandleBossAdds(ABSBossBase* Caller, FName Type, const TArray<FVector>& Points);

	TUniquePtr<FBSMatchRun> Run;
	/** Le décor qui perd ses couleurs avec le temps de la partie. */
	FBSArenaFade Fade;
	/** Modèles des événements (events.json > model, sinon Data/match_models.json), chargés au début de la partie et non à leur apparition. */
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UStaticMesh>> EventModels;
	/** Coffre de la Faille modélisé (Data/match_models.json > breach_chest) ; nul : formes simples. */
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> ChestModel;
	/** Porte des vagues modélisée (Data/match_models.json > gate). */
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> GateModel;
	TUniquePtr<FBSWaveWorldGround> Ground;
	FBSFlatJson BossJson;
	/** Emblèmes des objets (assets/ui/cards/card_art.json), pour les menus. */
	FBSFlatJson CardArt;
	FString Failure;
	bool bFailed = false;
	/** Le son d'arrivée du héros attend que l'image soit visible. */
	bool bArrivalDue = false;
	/** Attente du héros au lancement ; au-delà de 8 s, l'écran d'échec s'affiche. */
	float WaitS = 0.f;
	bool bFinished = false;
	/** Dernier événement posé : son type ne se lit plus une fois retiré. */
	EBSMatchEventType LastEvent = EBSMatchEventType::None;
	FFinale Finale;
	/** Un temps fort de boss (feedback.json > boss_show) : gel (ms) et secousse. */
	struct FBossBeat
	{
		float StopMs = 0.f, Shake = 1.f;
	};
	FBossBeat RevealBeat = {90.f, 1.f};
	FBossBeat PhaseBeat = {180.f, 0.9f};
	FBossBeat DeathBeat = {260.f, 1.f};
	struct FCorpseHit
	{
		float At = 0.f, Power = 1.f;
	};
	/** Chocs de la dépouille au sol qui restent à jouer, dans l'ordre. */
	TArray<FCorpseHit> CorpseHits;
	/** Celui qui tombe, et ses chocs déjà joués. */
	TWeakObjectPtr<ABSBossBase> FallingBoss;
	int32 CorpseHitsDone = 0;
	FVector CorpseAt = FVector::ZeroVector;
	/** Temps de jeu depuis la mort du boss ; négatif : rien à jouer. */
	float DeathAge = -1.f;
	/** Instant du carillon de victoire ; négatif : déjà joué. */
	float ChimeAt = -1.f;
	float CorpseShake = 0.9f, ChimeDelayS = 0.45f, OfferDelayS = 3.6f;
	/** Boss adaptatifs : ouvre la mémoire des esquives, y inscrit le héros et relaie la réplique du boss au HUD. */
	void WatchHabits(UBSMatchHeroRig& Hero);
	/** Offres retenues le temps de voir tomber le boss, dans l'ordre. */
	bool bHoldOffers = false;
	TArray<FBSMatchHeldOffer> HeldOffers;
	double LastKillAt = -1.0;
	FVector LastKillFeet = FVector::ZeroVector;
	int32 LastKillSlot = 0;
	bool bEnraged = false;
	/** Heure réelle (s) de la fin du ralenti qui suit le dernier coup d'une vague ou de la partie. */
	double SlowUntil = -1.0;
	/** Vitesse choisie par un joueur seul, déjà posée au monde ; les ralentis y reviennent. */
	float Pace = 1.f;
	void KeepPace();

	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	TWeakObjectPtr<UBSProgressionSubsystem> Progress;
	FDelegateHandle ItemHandle;
	FDelegateHandle HabitHandle;
	FDelegateHandle DodgeHandle;
	/** Au moins une image du héros écoulée : ses PV de départ sont connus. */
	float BaseMaxHealth = 0.f;
	/** Les mêmes, pour chaque allié assis. */
	TMap<int32, float> AllyBaseHealth;
	/** Dernier relevé envoyé aux menus : niveau et or restent lisibles une fois la progression fermée. */
	FBSMatchFeedRun Facts;
	int32 ShownLevel = 0;
	/** Empreinte de la liste des cartes déjà envoyée. */
	uint32 ShownSign = 0;
	bool bHeroDown = false;

	TArray<TWeakObjectPtr<ABSEnemyBase>> Enemies;
	TWeakObjectPtr<ABSBossBase> Boss;
	/** Boss debout, le premier arrivé en tête ; leurs PV au dernier relevé, et l'heure du dernier coup reçu. */
	TArray<TWeakObjectPtr<ABSBossBase>> Bosses;
	struct FBossSeen
	{
		float Health = -1.f;
		double HitAt = -100.0;
		/** Phase au dernier relevé : dit lequel des deux boss vient d'en changer. */
		int32 Phase = 1;
	};
	TArray<FBossSeen> BossSeen;
	/** Un boss au moins est encore dans son entrée. */
	bool bEntrance = false;
	FBSBossTeam BossTeam;
	/** Boss qui n'est pas le dernier : il tombe sans carillon de victoire. */
	bool bQuietDeath = false;
	FBSMatchLoot Loot;
	bool bLoot = false;
	FBSEnemyMutation Mutation;
	float KillHealPct = 0.f;
	/** Reste d'expérience quand un mutateur change le nombre d'ennemis (FBSMatchTwist::KillXp). */
	double XpCarry = 0.0;
	/** Boss tombés dans cette partie, pour les trophées du hub. */
	TArray<FString> FallenBosses;
	/** Attente de la bannière des mutateurs ; négatif : dite, ou rien à dire. */
	float BannerIn = -1.f;
	bool bNightWaits = false;
	TWeakObjectPtr<ABSMatchNight> Night;
	FBSFlatJson MutatorsJson;
	FDelegateHandle SpawnHandle;
	FString BossId;
	/** Un boss vivant est attendu : s'il disparaît ou tombe, la partie ne doit pas rester bloquée. */
	bool bBossUp = false;
	float BossOrderDamage = 1.f;
	/** Rang du boss de mi-parcours : multiplie son XP. */
	int32 BossXpScale = 1;
	TWeakObjectPtr<ABSBossBase> Corpse;
	/** Portail de la Faille à l'écran, et accepté : ignoré, il se referme avec un son et un mot. */
	bool bPortalUp = false;
	bool bPortalTaken = false;
	FVector PortalFeet = FVector::ZeroVector;

	/** Partie reprise, le temps du lancement. */
	TUniquePtr<FBSRunSave> Suspended;
	/** Objets rejoués : leurs effets reviennent, sans annonce ni secousse. */
	bool bReplaying = false;
	/** Offres gardées par la suspension : rouvertes une fois l'arène visible. */
	TArray<FBSRunOfferSave> KeptOffers;
	float ReopenIn = -1.f;
	/** La partie reprise a quitté le disque et se joue, ou la reprise est abandonnée. */
	bool bResumeTaken = false;
	bool bResumeLeft = false;
	/** Suspension refusée par le disque : les cartes gagnées avec le butin ramassé attendent la fin de la pause. */
	bool bReopenLoot = false;

	double Accumulator = 0.0;
	int32 Steps = 0;
	TArray<FMarkEntry> Marks;
	TArray<FBSMatchToast> Toasts;
	int32 LastToast = 0;
	/** Ennemis à règle que ce joueur n'a jamais croisés. */
	FBSBestiaryMeet Meet;
};
