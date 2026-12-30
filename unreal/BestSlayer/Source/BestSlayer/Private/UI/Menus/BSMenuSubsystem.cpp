#include "UI/Menus/BSMenuSubsystem.h"

#include "Tutorial/BSTutorialModel.h"
#include "UI/Menus/BSKeyGlyph.h"

#include "Core/BSCoreMenuBridge.h"
#include "Core/BSInputBinder.h"
#include "Core/BSKeyboardLayout.h"
#include "Core/BSHearth.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSaveJson.h"
#include "Core/BSRunSave.h"
#include "Core/BSSettingsSubsystem.h"
#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSGameMode.h"
#include "Game/BSPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"
#include "GameFramework/Character.h"
#include "Hero/BSHeroCharacter.h"
#include "Match/BSMatchAura.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Presentation/BSEndStage.h"
#include "Stats/Stats.h"
#include "Tutorial/BSPracticeRules.h"
#include "Tutorial/BSTrainingController.h"
#include "Tutorial/BSTutorialStage.h"
#include "UI/BSCombatHud.h"
#include "Net/BSNetGuestGameMode.h"
#include "Net/BSNetSubsystem.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuHearth.h"
#include "UI/Menus/BSMenuHubActor.h"
#include "UI/Menus/BSMenuSeed.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UI/Menus/BSMenuTravel.h"
#include "UI/Menus/BSMenuWidget.h"
#include "Vfx/BSVfxWorld.h"
#include "Core/BSLangue.h"

namespace BSMenuSubsystemDetail
{
	TAutoConsoleVariable<int32> CVarAuto(TEXT("bs.Menu.Auto"), 0,
		TEXT("1 : accueil au lancement, pause sur Échap / Start, écran de fin après la partie. 0 : aucun menu automatique."));

	/** Cartes et objets gardés en français, montrés dans la langue du joueur. */
	void Word(TArray<FBSMenuPicked>& Picked)
	{
		for (FBSMenuPicked& One : Picked)
		{
			One.Name = BSLangue::Tr(One.Name);
			One.Description = BSLangue::ShowLines(One.Description);
		}
	}

	/** Menus automatiques, sauf partie directe demandée au lancement (-BSNoMenu, ou pilote automatique -BSAutoPlay). */
	bool AutoMenus()
	{
		static const bool bDirect = FParse::Param(FCommandLine::Get(), TEXT("BSNoMenu")) || FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlay"));
		return !bDirect && CVarAuto.GetValueOnGameThread() != 0;
	}

	/** Ce qui survit au rechargement de la carte. */
	struct FSession
	{
		FBSMenuLaunch Launch;
		/** L'accueil a déjà été passé : « Rejouer » relance directement la partie. */
		bool bSkipHome = false;
		/** « Accueil » demandé depuis la pause ou la fin : s'ouvre même sans bs.Menu.Auto. */
		bool bOpenHome = false;
		/** Dernière partie lancée : la partie complète. Le parvis garde ainsi le bon catalogue. */
		bool bFullGame = false;
		/** Prochain accueil : entrée qui reçoit le focus, et phrase à dire une fois l'écran ouvert (vides : rien). */
		FString HomeFocus;
		FString HomeNotice;
		/** Session en ligne : elle continue pendant les changements de carte. */
		FBSMenuOnlineView Online;
		/** Dernier message du réseau lu avant de fermer l'écran. */
		FBSMenuOnlineNotice OnlineRead;
		/** Départ demandé par le joueur : la fin de session qui suit ne lui apprend rien. */
		bool bLeaving = false;
	};
	FSession& Session()
	{
		static FSession Instance;
		return Instance;
	}

	/** Ordre d'affichage : au-dessus du HUD (10) et de l'écran des cartes (20). */
	constexpr int32 WidgetZ = 50;
	/** Parties gardées dans l'historique. */
	constexpr int32 KeptRuns = 20;

	FString TagOf(EBSHitKind Kind)
	{
		return FString(BSHeroTags::Name(static_cast<EBSHitTag>(Kind))); // même ordre, vérifié dans BSHeroCombatComponent.h
	}

	bool JustPressed(const APlayerController* PC, const FKey& Keyboard, const FKey& Pad)
	{
		return PC->WasInputKeyJustPressed(Keyboard) || PC->WasInputKeyJustPressed(Pad);
	}

	void MenuCommand(const TArray<FString>& Args, UWorld* World)
	{
		UBSMenuSubsystem* Menus = World != nullptr ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
		if (Menus == nullptr || Args.Num() == 0)
		{
			UE_LOG(LogBestSlayer, Display, TEXT("bs.Menu accueil | heros | pause | victoire | defaite | options | credits | records | foyer | guide | hub | coop | reconnexion | fermer"));
			return;
		}
		Menus->RunCommand(Args[0]);
	}
	FAutoConsoleCommandWithWorldAndArgs GMenuCommand(TEXT("bs.Menu"),
		TEXT("Ouvre un menu : accueil, heros, pause, victoire, defaite, options, credits, records, foyer, guide, hub, coop, reconnexion, fermer."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MenuCommand));
}

// --- Vie du sous-système -------------------------------------------------------------------------------------------

bool UBSMenuSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBSMenuSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSMenuSubsystem, STATGROUP_Tickables);
}

const FBSMenuLaunch& UBSMenuSubsystem::GetLaunch()
{
	return BSMenuSubsystemDetail::Session().Launch;
}

void UBSMenuSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Settings = BSMenuDataLoader::LoadSettings();
	Profile = BSMenuDataLoader::LoadProfile();
	ApplyVolumes(1.f - UBSMenuTransit::Cover(GetWorld()));
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	bHomeWanted = Session.bOpenHome || (BSMenuSubsystemDetail::AutoMenus() && !Session.bSkipHome);
	Session.bOpenHome = false;
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		Feed->bMenusInCharge = bHomeWanted || BSMenuSubsystemDetail::AutoMenus();
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UBSMenuSubsystem::HandleActorSpawned));
}

void UBSMenuSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Stack.Reset();
	Overlay.Reset();
	if (Widget != nullptr)
	{
		Widget->SetScreen(nullptr);
		Widget->SetOverlay(nullptr);
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	Super::Deinitialize();
}

APlayerController* UBSMenuSubsystem::Player() const
{
	return GetWorld() != nullptr ? GetWorld()->GetFirstPlayerController() : nullptr;
}

FString UBSMenuSubsystem::HeroId() const
{
	const UBSMatchFeed* Feed = LiveFeed();
	if (Feed != nullptr && Feed->HasRun() && !Feed->GetRun().HeroId.IsEmpty())
	{
		return Feed->GetRun().HeroId;
	}
	const APlayerController* PC = Player();
	const UBSMatchHeroRig* Rig = PC != nullptr ? UBSMatchHeroRig::Of(PC->GetPawn()) : nullptr;
	if (Rig != nullptr)
	{
		return Rig->HeroId.ToString();
	}
	return HeroCombat.IsValid() ? HeroCombat->HeroId.ToString() : FString(TEXT("fantassin"));
}

const UBSMatchFeed* UBSMenuSubsystem::LiveFeed() const
{
	const UBSMatchFeed* Feed = UBSMatchFeed::Of(this);
	return Feed != nullptr && Feed->IsLive() ? Feed : nullptr;
}

bool UBSMenuSubsystem::IsFullGame() const
{
	const AGameModeBase* Mode = GetWorld() != nullptr ? GetWorld()->GetAuthGameMode() : nullptr;
	if (Mode == nullptr)
	{
		return false;
	}
	return Mode->GetClass()->GetPathName() == BSMenuTravel::FullGameMode() || Mode->IsA<ABSNetGuestGameMode>()
		|| (Mode->IsA<ABSMenuHubGameMode>() && BSMenuSubsystemDetail::Session().bFullGame);
}

bool UBSMenuSubsystem::EnsureReady()
{
	if (!bCatalogTried)
	{
		bCatalogTried = true;
		CatalogLangue = BSLangue::Revision();
		FBSMenuFiles Files;
		TArray<FString> Errors;
		BSMenuDataLoader::LoadFiles(Files, Errors);
		const UBSMatchFeed* Feed = LiveFeed();
		const int32 FinalWave = Feed != nullptr && Feed->GetFinalWave() > 0 ? Feed->GetFinalWave() : 3;
		FBSMenuAvailability Open = IsFullGame() ? BSMenuCatalog::FullGame(BSArenaStage::Known()) : BSMenuCatalog::ShortRun(FinalWave);
		if (!BSPractice::Available(UE_BUILD_SHIPPING != 0)) { BSMenuCatalog::HideTestEntries(Open); }
		if (!OnOnlineRequest().IsBound()) { Open.HiddenEntries.AddUnique(TEXT("online")); }
		// Un fichier abîmé ne ferme plus l'accueil : il y est nommé (Catalog.DataNotice) et ses valeurs prennent celles du code
		bCatalogOk = BSMenuCatalog::Build(Files, Open, Catalog, Errors);
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Menus : %s"), *Error);
		}
	}
	APlayerController* PC = Player();
	if (!bCatalogOk || PC == nullptr)
	{
		return false;
	}
	if (Widget == nullptr)
	{
		Widget = CreateWidget<UBSMenuWidget>(PC, UBSMenuWidget::StaticClass());
		if (Widget == nullptr)
		{
			return false;
		}
		Widget->Setup(Pictures());
		// Le grand fond d'abord : l'accueil, ses réglages et le chargement s'ouvrent dessus, sans le lire sur le fil de jeu
		Textures->LoadAhead(TEXT("../../unreal/BestSlayer/Data/fonds/accueil.jpg"));
		Textures->LoadAhead(BSMenuDraw::MatterFiles());
		Widget->SetScreen(nullptr);
		Widget->AddToViewport(BSMenuSubsystemDetail::WidgetZ);
	}
	return true;
}

// --- Suivi de la partie --------------------------------------------------------------------------------------------

void UBSMenuSubsystem::BindWorld()
{
	UWorld* World = GetWorld();
	if (!bFeedBound)
	{
		if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
		{
			bFeedBound = true;
			Feed->OnPhase.AddUObject(this, &UBSMenuSubsystem::HandlePhase);
			if (Feed->IsLive())
			{
				HandlePhase(Feed->GetPhase(), Feed->GetWave());
			}
		}
	}
	if (!bHudReady)
	{
		const APlayerController* PC = Player();
		const bool bHudOrHub = PC != nullptr && (Cast<ABSCombatHud>(PC->GetHUD()) != nullptr || World->GetAuthGameMode<ABSMenuHubGameMode>() != nullptr);
		if (bHudOrHub && PC->GetPawn() != nullptr)
		{
			// Premier instant où le HUD (il n'y en a pas au hub) et le joueur existent : les réglages gardés s'appliquent
			bHudReady = true;
			ApplySettings();
		}
	}
	if (const APlayerController* Mine = Player(); Mine != nullptr && Mine->GetPawn() != nullptr && GlowOn.Get() != Mine->GetPawn())
	{
		DressGlow(); // hub, partie, invité ou changement de héros : la lueur choisie suit le corps
	}
	if (!HeroCombat.IsValid())
	{
		const APlayerController* PC = Player();
		if (const ABSHeroCharacter* Hero = PC != nullptr ? Cast<ABSHeroCharacter>(PC->GetPawn()) : nullptr)
		{
			if (Hero->Combat != nullptr)
			{
				HeroCombat = Hero->Combat;
				Hero->Combat->OnHitLandedBP.AddUniqueDynamic(this, &UBSMenuSubsystem::HandleHit);
			}
		}
	}
	if (!Hub.IsValid() && World->GetAuthGameMode<ABSMenuHubGameMode>() != nullptr)
	{
		for (TActorIterator<ABSMenuHubActor> It(World); It; ++It)
		{
			ABSMenuHubDummy* Dummy = It->GetDummy();
			if (Dummy != nullptr && EnsureReady())
			{
				Hub = *It;
				Profile = BSMenuDataLoader::LoadProfile(); // la partie qui vient de finir a nourri le Foyer
				bHubGreeted = false;
				Dummy->OnDummyHit.AddUObject(this, &UBSMenuSubsystem::HandleDummyHit);
				Dummy->OnPractice.AddUObject(this, &UBSMenuSubsystem::HandlePractice);
				Overlay = MakeShared<FBSMenuHubOverlay>(Catalog);
				// Salon et fiches s'ouvrent avec leur décor et leurs héros détourés
				Textures->LoadAhead(TEXT("../../unreal/BestSlayer/Data/fonds/hub.jpg"));
				for (const auto& Known : Catalog.Heroes) { Textures->LoadAhead(Known.Cut); }
				Textures->LoadAhead(Catalog.TrialArt()); // le Banc d'épreuve les montre toutes d'un coup
				if (const UBSProfileSubsystem* Back = bFreshGain ? UBSProfileSubsystem::Get() : nullptr)
				{
					// La brique qui s'ouvre au retour de partie : ses images se lisent pendant le voile
					for (const TCHAR* Face : {TEXT("brique"), TEXT("brique_feu"), TEXT("brique_coeur")}) { Textures->LoadAhead(FString(TEXT("../../unreal/BestSlayer/Data/forge/")) + Face + TEXT(".png")); }
					for (const FBSHearthPiece& Opened : Back->GetStore().GetLastReport().Hearth.Lit)
					{
						const FString Art = Catalog.HearthArt(BSSaveJson::FromUtf8(Opened.Kind), BSSaveJson::FromUtf8(Opened.Target));
						if (!Art.IsEmpty()) { Textures->LoadAhead(Art); }
					}
				}
				Widget->SetOverlay(Overlay);
				if (UBSAudioSubsystem* Audio = World->GetSubsystem<UBSAudioSubsystem>())
				{
					Audio->PlayAmbience(TEXT("amb_cour")); // le Parvis des Astres, pas l'arène chargée dessous
				}
			}
			break;
		}
	}
}

void UBSMenuSubsystem::DressGlow()
{
	const APlayerController* PC = Player();
	ACharacter* Body = PC != nullptr ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	GlowOn = PC != nullptr ? PC->GetPawn() : nullptr;
	if (Body == nullptr || Kept == nullptr || ABSVfxWorld::Ensure(*GetWorld()) == nullptr) { return; }
	TArray<FLinearColor> Tints;
	for (const std::string& Hex : BSHearth::WornColors("lueur", Kept->GetStore().Get(), Kept->GetStore().HearthData()))
	{
		const FBSMenuColor C = BSMenuHearth::ParseColor(BSSaveJson::FromUtf8(Hex));
		Tints.Add(FLinearColor(FMath::Pow(C.R, 2.2f), FMath::Pow(C.G, 2.2f), FMath::Pow(C.B, 2.2f)));
	}
	UBSMatchAuraComponent::Wear(*Body, Tints);
}

void UBSMenuSubsystem::HandleActorSpawned(AActor* Actor)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor))
	{
		Enemy->OnDied.AddUniqueDynamic(this, &UBSMenuSubsystem::HandleEnemyDied);
	}
}

void UBSMenuSubsystem::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	if (Enemy != nullptr && bKilledByHero)
	{
		++KillCount;
	}
}

void UBSMenuSubsystem::HandleHit(const FBSHitLandedInfo& Hit)
{
	if (Hit.FinalDamage <= 0 || Hub.IsValid())
	{
		return;
	}
	Dealt += Hit.FinalDamage;
	const FString Tag = BSMenuSubsystemDetail::TagOf(Hit.Kind);
	for (FBSMenuTagDamage& Row : ByTag)
	{
		if (Row.Tag == Tag)
		{
			Row.Damage += Hit.FinalDamage;
			return;
		}
	}
	FBSMenuTagDamage Row;
	Row.Tag = Tag;
	Row.Damage = Hit.FinalDamage;
	ByTag.Add(Row);
}

void UBSMenuSubsystem::HandlePhase(EBSMatchPhase NewPhase, int32 WaveNumber)
{
	Run.Wave = WaveNumber;
	if (NewPhase != EBSMatchPhase::Victory && NewPhase != EBSMatchPhase::Defeat)
	{
		return;
	}
	bEndWon = NewPhase == EBSMatchPhase::Victory;
	Record(bEndWon, false);
	if (BSMenuSubsystemDetail::AutoMenus() && EnsureReady())
	{
		EndWait = StageEnd();
		// L'arène de fond se lit pendant la mise en scène de la fin, jamais sur le fil de jeu : la seule des huit qui va servir
		const UBSMatchFeed* Feed = LiveFeed();
		const FString MapId = Feed != nullptr && Feed->HasRun() && !Feed->GetRun().MapId.IsEmpty() ? Feed->GetRun().MapId : (GetLaunch().Map.IsEmpty() ? Catalog.DefaultMap : GetLaunch().Map);
		Textures->LoadAhead(BSMenuDraw::PlaceArt(*BSMenuEndModel::PlaceFile(Catalog, MapId, bEndWon)));
	}
}

void UBSMenuSubsystem::SetBuild(int32 Level, const TArray<FBSMenuPicked>& Picked)
{
	Run.Level = Level;
	Run.Picked = Picked;
}

void UBSMenuSubsystem::Record(bool bWon, bool bAbandon)
{
	// Une partie ne se compte qu'une fois ; le hub et l'accueil n'en sont pas une
	if (bRecorded || LiveFeed() == nullptr || Run.Wave <= 0)
	{
		return;
	}
	bRecorded = true;
	if (LiveFeed()->HasRun())
	{
		Run.Level = FMath::Max(Run.Level, LiveFeed()->GetRun().Level);
	}
	++Profile.Games;
	Profile.Kills += KillCount;
	Profile.BestLevel = FMath::Max(Profile.BestLevel, Run.Level);
	if (bWon)
	{
		++Profile.Victories;
		// Un record par longueur : la partie courte ne bat jamais la complète
		float& Mine = GetLaunch().Mode == FString(TEXT("tranche")) || !IsFullGame() ? Profile.ShortTime : Profile.BestTime;
		Mine = Mine > 0.f ? FMath::Min(Mine, RunTime) : RunTime;
	}
	else if (bAbandon)
	{
		++Profile.Abandons;
	}
	else
	{
		++Profile.Defeats;
	}
	const int32 Seconds = FMath::FloorToInt(RunTime);
	const FBSMenuHero* Hero = EnsureReady() ? Catalog.Hero(HeroId()) : nullptr;
	const TCHAR* Outcome = bWon ? BS_N("Victoire") : (bAbandon ? BS_N("Abandon") : BS_N("Défaite"));
	// Gardé en français avec ses morceaux : l'écran le rend dans la langue du moment
	Profile.Recent.Insert(BS_PACK("%s  ·  %s  ·  %s", Outcome, Hero != nullptr ? Hero->Name : HeroId(), FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60)), 0);
	// De quoi rejouer exactement cette partie : la partie courte n'a pas de graine à donner
	FBSMenuLaunch Past = GetLaunch();
	Past.Hero = HeroId();
	Past.SeedText = FString();
	const ABSMatchGameMode* Match = GetWorld()->GetAuthGameMode<ABSMatchGameMode>();
	if (const ABSMatchDirector* Director = Match != nullptr ? Match->GetDirector() : nullptr)
	{
		Past.SeedText = BSMenuSeed::Encode(Director->Seed);
		Past.Map = Director->Map;
		Past.Mode = Director->Mode;
		Past.Difficulty = Director->Difficulty;
	}
	Profile.RecentRuns.Insert(Past, 0);
	if (Profile.Recent.Num() > BSMenuSubsystemDetail::KeptRuns)
	{
		Profile.Recent.SetNum(BSMenuSubsystemDetail::KeptRuns);
	}
	Profile.RecentRuns.SetNum(Profile.Recent.Num());
	BSMenuDataLoader::SaveProfile(Profile);
}

/** Fin mise en scène (UBSEndStage) ; renvoie l'attente avant l'écran de fin : le moment se regarde d'abord. */
float UBSMenuSubsystem::StageEnd()
{
	UWorld* World = GetWorld();
	UBSEndStage* Stage = World != nullptr ? World->GetSubsystem<UBSEndStage>() : nullptr;
	if (Stage == nullptr || !Stage->Begin(bEndWon))
	{
		return FMath::Max(Catalog.End.BeatS, 0.f);
	}
	ShowHud(false); // un plan de cinéma se regarde sans interface
	return FMath::Max(Stage->GetBeatS(), 0.f);
}

// --- Écrans --------------------------------------------------------------------------------------------------------

void UBSMenuSubsystem::OpenHome(EBSMenuHomePhase Phase)
{
	if (!EnsureReady())
	{
		return;
	}
	// Au salon, l'équipe joue avec toutes les arènes ; seul, le Foyer dit lesquelles sont rallumées
	Profile.bTeam = BSMenuSubsystemDetail::Session().Online.Stage == EBSMenuOnlineStage::Lobby;
	Profile.bOfferCaptions = Profile.Games == 0 && Profile.Suspended.IsEmpty();
	Profile.bCaptions = Settings.bCaptions;
	const TSharedPtr<FBSMenuHome> Home = MakeShared<FBSMenuHome>(Catalog, Profile, Phase);
	Home->bWardrobe = Hub.IsValid() && Phase == EBSMenuHomePhase::Hero;
	if (Phase == EBSMenuHomePhase::Main) { Home->StartOn(BSMenuSubsystemDetail::Session().HomeFocus); }
	Push(EBSMenuScreenKind::Home, Home);
	if (Phase == EBSMenuHomePhase::Main) { SayHomeNotice(); }
	const FBSMenuOnlineView& Online = BSMenuSubsystemDetail::Session().Online;
	const FBSMenuOnlineNotice& Read = BSMenuSubsystemDetail::Session().OnlineRead;
	const bool bNews = Online.Stage == EBSMenuOnlineStage::Offline && !Online.Notice.Key.IsEmpty() && !(Online.Notice.Serial == Read.Serial && Online.Notice.Key == Read.Key);
	if (Phase == EBSMenuHomePhase::Main && (Online.Stage == EBSMenuOnlineStage::Lobby || bNews))
	{
		OpenOnline(); // salon toujours ouvert : l'équipe s'y retrouve ; ou avis à lire (l'hôte est parti)
	}
}

void UBSMenuSubsystem::SayHomeNotice()
{
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	UBSProfileSubsystem* Kept = Session.HomeNotice.IsEmpty() ? nullptr : UBSProfileSubsystem::Get();
	if (Kept != nullptr) { Kept->GetNotice().Say(Session.HomeNotice); }
	Session.HomeNotice = FString();
	Session.HomeFocus = FString();
}

// --- Coop en ligne -------------------------------------------------------------------------------------------------

UBSMenuSubsystem::FOnOnlineRequest& UBSMenuSubsystem::OnOnlineRequest()
{
	static FOnOnlineRequest Request;
	return Request;
}

void UBSMenuSubsystem::SetOnlineView(const FBSMenuOnlineView& View)
{
	BSMenuSubsystemDetail::FSession& Kept = BSMenuSubsystemDetail::Session();
	const bool bLost = Kept.Online.Stage == EBSMenuOnlineStage::Playing && View.Stage == EBSMenuOnlineStage::Offline && !Kept.bLeaving;
	Kept.Online = View;
	Kept.bLeaving = Kept.bLeaving && View.Stage != EBSMenuOnlineStage::Offline;
	FBSMenuScreen* Screen = Shown(EBSMenuScreenKind::Online);
	if (View.Stage == EBSMenuOnlineStage::Offline)
	{
		if (Widget != nullptr) { Widget->HideBack(); } // la coupure ne s'est pas réparée : elle s'est terminée
		if (Shown(EBSMenuScreenKind::Reconnect) != nullptr)
		{
			EndReconnect(View.Notice);
			return;
		}
		if (FBSMenuScreen* const End = Shown(EBSMenuScreenKind::End))
		{
			static_cast<FBSMenuEnd*>(End)->GoOffline(); // le bilan se lit encore ; la raison attend à l'accueil
			return;
		}
		if (bLost && !UBSMenuTransit::IsLeaving(GetWorld()))
		{
			// L'hôte ferme en pleine partie, sans coupure avant : même écran, déjà fini
			SetReconnect(true);
			EndReconnect(View.Notice);
			return;
		}
	}
	if (View.Stage == EBSMenuOnlineStage::Playing)
	{
		// Ni salon ni accueil devant la partie ; la pause et les options, elles, restent
		bHomeWanted = false;
		if (Screen != nullptr || Shown(EBSMenuScreenKind::Home) != nullptr) { CloseAll(); }
		return;
	}
	if (Screen != nullptr) { static_cast<FBSMenuOnline*>(Screen)->SetView(View); }
}

void UBSMenuSubsystem::OpenOnline()
{
	if (Shown(EBSMenuScreenKind::Online) != nullptr || !EnsureReady())
	{
		return;
	}
	const FBSMenuOnlineView& View = BSMenuSubsystemDetail::Session().Online;
	const FBSMenuOnlineNotice& Read = BSMenuSubsystemDetail::Session().OnlineRead;
	const TSharedRef<FBSMenuOnline> Screen = MakeShared<FBSMenuOnline>(Catalog, View);
	Screen->SetHearth(Profile.Hearth);
	if (View.Notice.Serial == Read.Serial && View.Notice.Key == Read.Key) { Screen->MarkRead(); }
	Push(EBSMenuScreenKind::Online, Screen);
}

void UBSMenuSubsystem::SetReconnect(bool bLost, float Seconds)
{
	if (!bLost)
	{
		FBSMenuScreen* const Open = Shown(EBSMenuScreenKind::Reconnect);
		if (Open == nullptr || static_cast<FBSMenuReconnect*>(Open)->HasEnded()) { return; } // il dit pourquoi, puis ramène à l'accueil
		const EBSMenuOnlineStage Stage = BSMenuSubsystemDetail::Session().Online.Stage;
		if (Stage == EBSMenuOnlineStage::Offline)
		{
			EndReconnect(BSMenuSubsystemDetail::Session().Online.Notice);
			return;
		}
		Remove(EBSMenuScreenKind::Reconnect);
		if (Widget != nullptr) { Widget->ShowBack(Settings.bReduceMotion); }
		PlaySound(EBSMenuSound::Open);
		return;
	}
	if (Widget != nullptr) { Widget->HideBack(); }
	if (Shown(EBSMenuScreenKind::Reconnect) == nullptr)
	{
		if (!EnsureReady())
		{
			return;
		}
		Push(EBSMenuScreenKind::Reconnect, MakeShared<FBSMenuReconnect>(Catalog.Texts));
		// Ouvert sans geste du joueur : ses touches sont celles qu'il tenait en combat
		if (const ABSMatchPlayerController* MatchPC = Cast<ABSMatchPlayerController>(Player())) { Shown(EBSMenuScreenKind::Reconnect)->Env.bPad = MatchPC->IsOnGamepad(); }
	}
	static_cast<FBSMenuReconnect*>(Shown(EBSMenuScreenKind::Reconnect))->SetSeconds(Seconds);
}

void UBSMenuSubsystem::EndReconnect(const FBSMenuOnlineNotice& Notice)
{
	FBSMenuScreen* const Open = Shown(EBSMenuScreenKind::Reconnect);
	if (Open == nullptr) { return; }
	const FString Why = BSMenuOnline::NoticeText(Catalog.Texts, Notice);
	const FString Lost = BS_TR("La liaison avec l'hôte est perdue. Tes gains de cette partie sont gardés.");
	static_cast<FBSMenuReconnect*>(Open)->Fail(Why.IsEmpty() ? Lost : Why, Notice.Key == TEXT("notice.host_left"));
}

FBSMenuScreen* UBSMenuSubsystem::Shown(EBSMenuScreenKind Kind) const
{
	for (const FEntry& Entry : Stack)
	{
		if (Entry.Kind == Kind) { return Entry.Screen.Get(); }
	}
	return nullptr;
}

void UBSMenuSubsystem::Remove(EBSMenuScreenKind Kind)
{
	for (int32 I = Stack.Num() - 1; I >= 0; --I)
	{
		if (Stack[I].Kind != Kind) { continue; }
		if (Stack.Num() == 1)
		{
			CloseAll();
			return;
		}
		Stack.RemoveAt(I);
		Widget->SetScreen(Stack.Last().Screen);
	}
}

void UBSMenuSubsystem::ReplayRun(int32 Row)
{
	if (!EnsureReady() || !Profile.RecentRuns.IsValidIndex(Row))
	{
		return;
	}
	const FBSMenuLaunch& Past = Profile.RecentRuns[Row];
	FBSMenuProfile Filled = Profile;
	Filled.Last = Past;
	const TSharedPtr<FBSMenuHome> Home = MakeShared<FBSMenuHome>(Catalog, Filled, EBSMenuHomePhase::Setup);
	Home->PresetSeed(Past.SeedText);
	Push(EBSMenuScreenKind::Home, Home);
}

void UBSMenuSubsystem::WearHero(const FString& Id)
{
	BSMenuSubsystemDetail::Session().Launch.Hero = Id;
	Profile.Last.Hero = Id;
	BSMenuDataLoader::SaveProfile(Profile);
	CloseAll();
	ABSMenuHubGameMode* Mode = GetWorld()->GetAuthGameMode<ABSMenuHubGameMode>();
	if (Mode == nullptr || !Mode->WearHero(Id))
	{
		return;
	}
	// Un autre héros a d'autres enchaînements et d'autres dégâts : l'atelier et la mesure repartent
	bHudReady = false;
	bUltSeenFull = false;
	UltSpentAt = -1.f;
	Meter = FBSMenuDummyMeter();
	if (Overlay.IsValid())
	{
		Overlay->Workshop.Stop();
	}
	if (const APlayerController* PC = Player(); PC != nullptr && PC->GetPawn() != nullptr)
	{
		// Le nouveau héros fait son entrée, comme au début d'une partie : un appui d'attaque l'écourte
		UBSHeroEntranceComponent* Entrance = PC->GetPawn()->FindComponentByClass<UBSHeroEntranceComponent>();
		if (Entrance == nullptr || !Entrance->BeginEntrance())
		{
			UBSAudioSubsystem::Cue(this, FString(TEXT("transformation")), PC->GetPawn()->GetActorLocation());
		}
		else
		{
			UBSAudioSubsystem::Cue(this, FString(TEXT("hero.arrival")), PC->GetPawn()->GetActorLocation(), Id);
		}
	}
}

bool UBSMenuSubsystem::OpenGuest(const TSharedPtr<FBSMenuScreen>& Screen, TFunction<void(const FBSMenuEvent&)> Handler)
{
	if (!Screen.IsValid() || Stack.Num() > 0 || !EnsureReady())
	{
		return false;
	}
	Push(EBSMenuScreenKind::Guest, Screen);
	Stack.Last().Handler = MoveTemp(Handler);
	return true;
}

UBSMenuTextures* UBSMenuSubsystem::Pictures()
{
	if (Textures == nullptr) { Textures = NewObject<UBSMenuTextures>(this); }
	return Textures;
}

UBSMenuTextures* UBSMenuSubsystem::PicturesFor(AActor& Owner)
{
	UBSMenuSubsystem* Menus = Owner.GetWorld() != nullptr ? Owner.GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	return Menus != nullptr ? Menus->Pictures() : NewObject<UBSMenuTextures>(&Owner);
}

void UBSMenuSubsystem::Preload(const FString& Image)
{
	if (EnsureReady())
	{
		Textures->LoadAhead(Image);
	}
}

bool UBSMenuSubsystem::HasScreen(const FBSMenuScreen* Screen) const
{
	for (const FEntry& Entry : Stack)
	{
		if (Entry.Screen.Get() == Screen)
		{
			return true;
		}
	}
	return false;
}

void UBSMenuSubsystem::OpenPause()
{
	if (EnsureReady()) { Push(EBSMenuScreenKind::Pause, MakeShared<FBSMenuPause>(Catalog, PauseFacts())); }
}

FBSMenuRun UBSMenuSubsystem::PauseFacts()
{
	FBSMenuRun Now = Run;
	Now.Hero = HeroId();
	Now.Time = RunTime;
	Now.bHub = !Hub.IsValid();
	Now.bTraining = Hub.IsValid();
	if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			Now.AttackKey[Slot] = Mine->KeyLabel(TEXT("attack"), Slot == 1);
			Now.JumpKey[Slot] = Mine->KeyLabel(TEXT("jump"), Slot == 1);
		}
	}
	if (HeroCombat.IsValid())
	{
		Now.Health = HeroCombat->GetHealth();
		Now.MaxHealth = HeroCombat->GetMaxHealth();
	}
	if (const UBSMatchFeed* Feed = LiveFeed())
	{
		Now.Wave = Feed->GetWave();
		Now.FinalWave = Feed->GetFinalWave();
		Now.Kills = KillCount;
		TakeFeedDamage();
		Now.Dealt = Dealt;
		if (Feed->HasRun())
		{
			const FBSMatchFeedRun& Facts = Feed->GetRun();
			Now.Level = Facts.Level;
			Now.Health = Facts.Health;
			Now.MaxHealth = Facts.MaxHealth;
			Now.Gold = Facts.Gold;
			Now.Taken = Facts.Taken;
		}
	}
	if (const ABSMatchDirector* Match = MatchDirector())
	{
		Now.bSuspendExists = Match->IsSuspendable();
		Now.bSuspendNow = Match->CanSuspend();
		if (Now.bSuspendNow)
		{
			const FBSMatchRun& Live = Match->GetRun();
			Now.SuspendLoss = BSMatchPlay::SuspendLoss(Live.GetEvents().IsActive() ? Live.GetEvents().Active().Label : FString(),
				Live.GetRift().IsAccepted() ? BS_TR("Faille acceptée") : Live.GetRift().IsPortalOpen() ? BS_TR("Portail de la Faille") : FString());
		}
		Now.SuspendWhy = BSMatchPlay::SuspendText(Match->SuspendBar());
	}
	const FBSMenuOnlineView& Net = BSMenuSubsystemDetail::Session().Online;
	Now.bOnline = Net.Stage == EBSMenuOnlineStage::Playing || Net.Stage == EBSMenuOnlineStage::Loading;
	Now.bHost = Net.bHost;
	BSMenuSubsystemDetail::Word(Now.Picked);
	if (DescribeBuild) { DescribeBuild(Now); }
	Now.Away = AwayWhy;
	return Now;
}

void UBSMenuSubsystem::Reword()
{
	if (!bCatalogTried || CatalogLangue == BSLangue::Revision()) { return; }
	bCatalogTried = false;
	if (!EnsureReady()) { return; }
	const bool bTeam = Profile.bTeam;
	Profile = BSMenuDataLoader::LoadProfile();
	Profile.bTeam = bTeam;
	for (FEntry& Entry : Stack)
	{
		// Les autres écrans se relisent seuls (FBSMenuScreen::Resize) ; ces deux-là gardent des phrases reçues à l'ouverture
		if (Entry.Kind == EBSMenuScreenKind::Home) { static_cast<FBSMenuHome&>(*Entry.Screen).Reread(Profile); }
		else if (Entry.Kind == EBSMenuScreenKind::Pause)
		{
			const TSharedPtr<FBSMenuScreen> Fresh = MakeShared<FBSMenuPause>(Catalog, PauseFacts());
			Fresh->Env = Entry.Screen->Env;
			Entry.Screen = Fresh;
		}
	}
}

bool UBSMenuSubsystem::IsOnline()
{
	const EBSMenuOnlineStage Stage = BSMenuSubsystemDetail::Session().Online.Stage;
	return Stage == EBSMenuOnlineStage::Loading || Stage == EBSMenuOnlineStage::Playing;
}

bool UBSMenuSubsystem::CanPauseAway() const
{
	const UBSMatchFeed* Feed = LiveFeed();
	return BSMenuSubsystemDetail::AutoMenus() && !Hub.IsValid() && !bHomeWanted && Stack.Num() == 0 && EndWait < 0.f && (Feed == nullptr || !Feed->IsOver());
}

void UBSMenuSubsystem::PauseAway(const FString& Why)
{
	if (!CanPauseAway()) { return; }
	// Tutoriel et entraînement ont leur propre pause
	if (ABSTrainingController* Training = Cast<ABSTrainingController>(Player()))
	{
		Training->PauseAway(Why);
		return;
	}
	AwayWhy = Why;
	OpenPause();
	AwayWhy.Reset();
}

void UBSMenuSubsystem::ShowNote(const FString& Text)
{
	if (EnsureReady() && Widget != nullptr) { Widget->ShowNote(Text, Settings.bReduceMotion); }
}

void UBSMenuSubsystem::OpenPauseOverCards()
{
	const UBSMatchFeed* Feed = LiveFeed();
	const bool bHidden = UBSMenuTransit::IsHiding(GetWorld()) || UBSMenuTransit::IsLeaving(GetWorld());
	if ((!BSMenuSubsystemDetail::AutoMenus() && !Hub.IsValid()) || Stack.Num() > 0 || bHidden || EndWait >= 0.f || (Feed != nullptr && Feed->IsOver()))
	{
		return;
	}
	ClosingKey = FKey(); // un nouvel appui, pas la répétition de celui qui a fermé le menu d'avant
	OpenPause();
}

void UBSMenuSubsystem::OpenEnd(bool bWon, const FString& Cause)
{
	if (!EnsureReady())
	{
		return;
	}
	FBSMenuEndRun End;
	End.bWon = bWon;
	const UBSEndStage* Stage = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSEndStage>() : nullptr;
	End.bChimed = Stage != nullptr && Stage->IsActive();
	End.Cause = Cause;
	End.Boss = BS_N("Le Contremaître");
	End.Hero = HeroId();
	End.Map = GetLaunch().Map.IsEmpty() ? Catalog.DefaultMap : GetLaunch().Map;
	End.Level = Run.Level;
	if (const UBSMatchFeed* Feed = LiveFeed())
	{
		End.Wave = Feed->GetWave();
		End.FinalWave = Feed->GetFinalWave();
		TakeFeedDamage();
		if (Feed->HasRun())
		{
			const FBSMatchFeedRun& Facts = Feed->GetRun();
			End.Level = Facts.Level;
			End.Boss = Facts.BossName.IsEmpty() ? End.Boss : Facts.BossName;
			End.Map = Facts.MapId.IsEmpty() ? End.Map : Facts.MapId;
			End.Cause = End.Cause.IsEmpty() ? Facts.Cause : End.Cause;
			End.BossId = Facts.BossId;
			End.BossLeft = Facts.BossLeft;
		}
	}
	End.Time = RunTime;
	End.Kills = KillCount;
	End.Damage = Dealt;
	End.ByTag = ByTag;
	End.Picked = Run.Picked;
	BSMenuSubsystemDetail::Word(End.Picked);
	const FBSMenuOnlineView& Net = BSMenuSubsystemDetail::Session().Online;
	End.bOnline = Net.Stage != EBSMenuOnlineStage::Offline;
	End.bHost = Net.bHost;
	End.MySlot = Net.MySlot;
	if (UBSMatchFeed* Live = End.bOnline && LiveFeed() != nullptr ? UBSMatchFeed::Of(GetWorld()) : nullptr) { End.Team = Live->Team.Close(); }
	// La partie vient d'être comptée, à l'annonce de sa fin ; la partie d'essai (« mini »), elle, ne compte pas
	if (const UBSProfileSubsystem* Mine = UBSProfileSubsystem::Get(); Mine != nullptr && IsFullGame()) { End.Mastery = BSCoreMenuBridge::ToMenu(Mine->GetStore().GetLastReport(), Mine->GetStore().HearthData()); End.FoeId = bWon ? FString() : FString(UTF8_TO_TCHAR(Mine->GetStore().LastFoe().c_str())); }
	bFreshGain = End.Mastery.Hearth.bKnown;
	Push(EBSMenuScreenKind::End, MakeShared<FBSMenuEnd>(Catalog, End));
}

/** Le directeur compte les coups des quatre héros : son relevé remplace celui du seul Fantassin. */
void UBSMenuSubsystem::TakeFeedDamage()
{
	const UBSMatchFeed* Feed = LiveFeed();
	if (Feed == nullptr || Feed->GetDealt().Num() == 0)
	{
		return;
	}
	Dealt = 0;
	ByTag.Reset();
	for (const TPair<FString, int64>& Entry : Feed->GetDealt())
	{
		FBSMenuTagDamage Row;
		Row.Tag = Entry.Key;
		Row.Damage = Entry.Value;
		ByTag.Add(Row);
		Dealt += Entry.Value;
	}
}

void UBSMenuSubsystem::Open(EBSMenuScreenKind Kind)
{
	if (!EnsureReady())
	{
		return;
	}
	switch (Kind)
	{
	case EBSMenuScreenKind::Home: OpenHome(); break;
	case EBSMenuScreenKind::Pause: OpenPause(); break;
	case EBSMenuScreenKind::End: OpenEnd(bEndWon); break;
	case EBSMenuScreenKind::Options:
	{
		// Relus à chaque ouverture : Alt+Entrée a pu changer la fenêtre depuis
		Settings = BSCoreMenuBridge::LoadSettings();
		const TSharedRef<FBSMenuOptionsScreen> Screen = MakeShared<FBSMenuOptionsScreen>(Catalog.Texts, Settings, true, Stack.Num() == 0 || Stack[0].Kind != EBSMenuScreenKind::Home);
		if (UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
		{
			const TWeakObjectPtr<UBSSettingsSubsystem> Weak(Mine);
			Screen->Keys = std::make_unique<FBSMenuKeyEditor>(Mine->GetStore(), [Weak]() { return Weak.IsValid() ? Weak->GetLayout() : FBSKeyLayout(); });
			Screen->SetMachine(BSCoreMenuBridge::MachineFor(*Mine));
		}
		Push(Kind, Screen);
		break;
	}
	case EBSMenuScreenKind::Credits: Push(Kind, MakeShared<FBSMenuCredits>(Catalog)); break;
	case EBSMenuScreenKind::Records:
		// Relu à chaque ouverture : une partie a pu accomplir un objectif ou gagner un titre depuis
		Profile = BSMenuDataLoader::LoadProfile();
		Push(Kind, MakeShared<FBSMenuRecords>(Catalog, Profile));
		break;
	case EBSMenuScreenKind::Hearth:
		Profile = BSMenuDataLoader::LoadProfile();
		if (Profile.Hearth.bOn) { Push(Kind, MakeShared<FBSMenuHearthScreen>(Catalog, Profile.Hearth)); }
		break;
	case EBSMenuScreenKind::Guide: Push(Kind, MakeShared<FBSMenuGuide>(Catalog, HeroId(), Overlay.IsValid() && Overlay->Workshop.IsOpen())); break;
	case EBSMenuScreenKind::Online: OpenOnline(); break;
	case EBSMenuScreenKind::Reconnect: SetReconnect(true, 30.f); break;
	case EBSMenuScreenKind::Guest: break; // seul son système sait le construire (OpenGuest)
	}
}

void UBSMenuSubsystem::Push(EBSMenuScreenKind Kind, const TSharedPtr<FBSMenuScreen>& Screen)
{
	if (Stack.Num() == 0)
	{
		TakeInput();
		Screen->Env.bPad = FBSHeroKeyWatch::IsOnPad(); // premier écran : le dernier appareil touché en jeu
	}
	else
	{
		Screen->Env.bPad = Stack.Last().Screen->Env.bPad;
	}
	Screen->Env.bReduceMotion = Settings.bReduceMotion;
	Screen->Env.bPhotosensitive = Settings.bPhotosensitive;
	const FBSKeyLayout Letters = BSKeyboardLayout::Current();
	Screen->Env.PrevTabKey = BSSaveJson::FromUtf8(Letters.ToShown("Q"));
	Screen->Env.NextTabKey = BSSaveJson::FromUtf8(Letters.ToShown("E"));
	if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			Screen->Env.AttackKey[Slot] = Mine->KeyLabel(TEXT("attack"), Slot == 1);
			Screen->Env.JumpKey[Slot] = Mine->KeyLabel(TEXT("jump"), Slot == 1);
		}
	}
	FEntry Entry;
	Entry.Kind = Kind;
	Entry.Screen = Screen;
	Stack.Add(Entry);
	// L'écran de fin laisse vivre le décor, une partie en ligne n'attend personne ; ailleurs, le menu fige la partie
	const EBSMenuOnlineStage Stage = BSMenuSubsystemDetail::Session().Online.Stage;
	const bool bRuns = Kind == EBSMenuScreenKind::End || Kind == EBSMenuScreenKind::Reconnect || Stage == EBSMenuOnlineStage::Loading || Stage == EBSMenuOnlineStage::Playing;
	if (!bRuns && !bPausedByMenu && !UGameplayStatics::IsGamePaused(this))
	{
		bPausedByMenu = UGameplayStatics::SetGamePaused(this, true);
	}
	Widget->SetScreen(Screen);
	if (Stack.Num() == 1)
	{
		if (APlayerController* PC = Player())
		{
			FInputModeUIOnly Mode;
			Mode.SetWidgetToFocus(Widget->TakeWidget());
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
			PC->SetInputMode(Mode);
		}
		PlaySound(EBSMenuSound::Open);
	}
}

void UBSMenuSubsystem::Pop()
{
	if (Stack.Num() <= 1)
	{
		CloseAll();
		return;
	}
	Stack.Pop();
	Widget->SetScreen(Stack.Last().Screen);
}

void UBSMenuSubsystem::CloseAll()
{
	if (Stack.Num() == 0)
	{
		return;
	}
	Stack.Reset();
	if (Widget != nullptr)
	{
		ClosingKey = Widget->GetHeldKey();
		ClosingAt = GetWorld() != nullptr ? GetWorld()->GetRealTimeSeconds() : 0.0;
		Widget->SetScreen(nullptr);
	}
	GiveInputBack();
}

void UBSMenuSubsystem::TakeInput()
{
	if (APlayerController* PC = Player())
	{
		bCursorBefore = PC->bShowMouseCursor;
		PC->bShowMouseCursor = true;
		// Une direction tenue à l'ouverture ne doit pas rester enfoncée pour le héros
		PC->FlushPressedKeys();
		// Ni une charge partir toute seule à la reprise
		UBSMatchHeroRig::ReleaseAttack(PC->GetPawn());
	}
	ShowHud(false);
}

void UBSMenuSubsystem::GiveInputBack()
{
	if (APlayerController* PC = Player())
	{
		// Même règle que l'écran des cartes (ABSCombatHud) : rendre exactement ce qu'on a pris
		PC->bShowMouseCursor = bCursorBefore;
		if (bCursorBefore)
		{
			PC->SetInputMode(FInputModeGameAndUI());
		}
		else
		{
			PC->SetInputMode(FInputModeGameOnly());
		}
		if (ABSMatchPlayerController* MatchPC = Cast<ABSMatchPlayerController>(PC)) { MatchPC->ResumeKeys(); }
		else if (ABSPlayerController* ShortPC = Cast<ABSPlayerController>(PC)) { ShortPC->ResumeKeys(); }
		// Des cartes étaient ouvertes dessous (liaison coupée pendant un choix) : elles reprennent la main
		if (ABSCombatHud* Hud = Cast<ABSCombatHud>(PC->GetHUD())) { Hud->HoldOfferInput(); }
	}
	if (bPausedByMenu)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByMenu = false;
	}
	ShowHud(true);
}

void UBSMenuSubsystem::TickClosingKey(const APlayerController& PC)
{
	// Plus long que le délai avant répétition : sans nouvelle d'elle, la touche a été relâchée dans l'écran
	const bool bLate = GetWorld()->GetRealTimeSeconds() - ClosingAt > 0.8 && !PC.IsInputKeyDown(ClosingKey);
	if (ClosingKey.IsValid() && (bLate || PC.WasInputKeyJustReleased(ClosingKey))) { ClosingKey = FKey(); }
}

bool UBSMenuSubsystem::IsHeldSinceClose(const TCHAR* Action) const { return ClosingKey.IsValid() && UBSInputBinder::IsKeyOf(ClosingKey, Action); }

void UBSMenuSubsystem::ShowHud(bool bShow)
{
	const APlayerController* PC = Player();
	if (ABSCombatHud* Hud = PC != nullptr ? Cast<ABSCombatHud>(PC->GetHUD()) : nullptr)
	{
		Hud->SetCombatHudVisible(bShow);
	}
}

// --- Demandes des écrans -------------------------------------------------------------------------------------------

void UBSMenuSubsystem::Dispatch()
{
	if (Stack.Num() == 0)
	{
		return;
	}
	// Copie : une demande peut fermer ou remplacer l'écran qui l'a émise
	const TSharedPtr<FBSMenuScreen> Screen = Stack.Last().Screen;
	const EBSMenuScreenKind Kind = Stack.Last().Kind;
	const TFunction<void(const FBSMenuEvent&)> Handler = Stack.Last().Handler;
	const TArray<EBSMenuSound> Sounds = Screen->Sounds;
	const TArray<FBSMenuEvent> Events = Screen->Events;
	Screen->Sounds.Reset();
	Screen->Events.Reset();
	if (UBSMenuTransit::IsLeaving(GetWorld()) || UBSMenuTransit::IsHiding(GetWorld()))
	{
		return; // l'écran s'éteint déjà : une seconde demande ne compte pas deux fois
	}
	for (const EBSMenuSound Sound : Sounds)
	{
		PlaySound(Sound);
	}
	for (const FBSMenuEvent& Event : Events)
	{
		if (Kind == EBSMenuScreenKind::Guest && Event.Id != TEXT("close"))
		{
			if (Handler) { Handler(Event); }
			continue;
		}
		OnMenuEvent(Kind, Event);
	}
}

bool UBSMenuSubsystem::PressLaunch()
{
	if (!IsHomeOnTop()) { return false; }
	FBSMenuEvent Event;
	Event.Id = TEXT("launch");
	OnMenuEvent(EBSMenuScreenKind::Home, Event);
	return true;
}

void UBSMenuSubsystem::OnMenuEvent(EBSMenuScreenKind Kind, const FBSMenuEvent& Event)
{
	const FString& Id = Event.Id;
	if (Id == TEXT("settings"))
	{
		if (Stack.Num() > 0 && Stack.Last().Kind == EBSMenuScreenKind::Options)
		{
			const FBSMenuSettings Before = Settings;
			Settings = static_cast<const FBSMenuOptionsScreen&>(*Stack.Last().Screen).GetSettings();
			for (FEntry& Entry : Stack)
			{
				Entry.Screen->Env.bReduceMotion = Settings.bReduceMotion;
				Entry.Screen->Env.bPhotosensitive = Settings.bPhotosensitive;
				if (Entry.Kind == EBSMenuScreenKind::Home) { static_cast<FBSMenuHome&>(*Entry.Screen).SetCaptions(Settings.bCaptions); }
			}
			ApplySettings();
			BSCoreMenuBridge::SaveSettings(Settings, Before);
			Reword();
		}
	}
	else if (Id == TEXT("captions"))
	{
		const FBSMenuSettings Before = Settings;
		Settings.bCaptions = Event.Arg == TEXT("1");
		BSCoreMenuBridge::SaveSettings(Settings, Before);
	}
	else if (Id == TEXT("measure"))
	{
		UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get();
		if (Mine != nullptr && Stack.Num() > 0 && Stack.Last().Kind == EBSMenuScreenKind::Options)
		{
			Mine->MeasureMachine();
			Settings = BSCoreMenuBridge::LoadSettings();
			FBSMenuOptionsScreen& Screen = static_cast<FBSMenuOptionsScreen&>(*Stack.Last().Screen);
			Screen.SetMachine(BSCoreMenuBridge::MachineFor(*Mine));
			Screen.SetSettings(Settings);
		}
	}
	else if (Id == TEXT("launch"))
	{
		if (Kind != EBSMenuScreenKind::Home || Stack.Num() == 0)
		{
			return;
		}
		// Salon ouvert : ces choix sont ceux du groupe. La partie solo suspendue reste où elle est
		const FBSMenuLaunch Chosen = static_cast<const FBSMenuHome&>(*Stack.Last().Screen).GetLaunch();
		if (UBSNetSubsystem* Net = UBSNetSubsystem::Of(this); Net && Net->HandleMenuLaunch(Chosen))
		{
			Profile.Last = Chosen;
			BSMenuDataLoader::SaveProfile(Profile);
			return;
		}
		if (UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get(); Kept != nullptr && Profile.Suspended.IsEmpty())
		{
			// Un autre jeu tenait le profil à l'ouverture de l'accueil : sa partie suspendue n'a pas été annoncée
			Kept->GetStore().TouchLock();
			if (Kept->GetStore().HasSuspend() && !Kept->GetStore().IsReadOnly() && !Kept->GetStore().IsSuspendOutdated() && !Kept->GetStore().IsSuspendDamaged())
			{
				Kept->GetNotice().Say(BS_TR("Une partie suspendue t'attend : reprends-la, ou lance-en une nouvelle."));
				RefreshHome();
				return;
			}
		}
		BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
		Session.Launch = Chosen;
		Profile.Last = Session.Launch;
		BSMenuDataLoader::SaveProfile(Profile);
		// L'accueil a prévenu le joueur : une nouvelle partie met fin à celle qui attendait
		if (UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get()) { Kept->AbandonSuspend(); }
		// Accueil ouvert au lancement, avant la première vague : la partie attend déjà derrière, il suffit de la libérer
		// (la partie courte seulement : la partie complète se recharge avec le héros et la carte choisis)
		const UBSMatchFeed* Feed = LiveFeed();
		const bool bFresh = !IsFullGame() && Feed != nullptr && Feed->GetPhase() == EBSMatchPhase::Prep && RunTime < 0.5f && !Hub.IsValid();
		if (bFresh)
		{
			Session.bSkipHome = true;
			CloseAll();
		}
		else
		{
			bShowLoading = true;
			Restart(false);
			bShowLoading = false;
		}
	}
	else if (Id == TEXT("tutorial") || Id == TEXT("practice"))
	{
		OpenTraining(Id == TEXT("practice"));
	}
	else if (Id == TEXT("court"))
	{
		OpenCourt();
	}
	else if (Id == TEXT("versus"))
	{
		OpenVersus();
	}
	else if (Id == TEXT("resume") && Kind == EBSMenuScreenKind::Home)
	{
		ResumeSuspended();
	}
	else if (Id == TEXT("suspend"))
	{
		SuspendMatch();
	}
	else if (Id == TEXT("resume") || Id == TEXT("close"))
	{
		if (Shown(EBSMenuScreenKind::Online) != nullptr) { BSMenuSubsystemDetail::Session().OnlineRead = BSMenuSubsystemDetail::Session().Online.Notice; }
		Pop();
	}
	else if (Id == TEXT("options"))
	{
		Open(EBSMenuScreenKind::Options);
	}
	else if (Id == TEXT("bug"))
	{
		// L'adresse porte la version du jeu, jamais rien du joueur
		if (!Catalog.BugUrl.IsEmpty()) { FPlatformProcess::LaunchURL(*Catalog.BugUrl, nullptr, nullptr); }
	}
	else if (Id == TEXT("credits"))
	{
		Open(EBSMenuScreenKind::Credits);
	}
	else if (Id == TEXT("wear_hero"))
	{
		WearHero(Event.Arg);
	}
	else if (Id == TEXT("replay_run"))
	{
		ReplayRun(FCString::Atoi(*Event.Arg));
	}
	else if (Id == TEXT("next_title"))
	{
		UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
		if (Kept != nullptr && Kind == EBSMenuScreenKind::Records && Stack.Num() > 0)
		{
			Kept->GetStore().EquipNextTitle();
			Profile = BSMenuDataLoader::LoadProfile();
			static_cast<FBSMenuRecords&>(*Stack.Last().Screen).SetProfile(Profile);
		}
	}
	else if ((Id == TEXT("stoke") || Id == TEXT("wear")) && Kind == EBSMenuScreenKind::Hearth && Stack.Num() > 0)
	{
		if (UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get())
		{
			const int32 Cut = Event.Arg.Find(TEXT(":"));
			if (Id == TEXT("stoke")) { Kept->GetStore().StokeHearth(BSSaveJson::ToUtf8(Event.Arg)); }
			else if (Cut > 0) { Kept->GetStore().WearHearth(BSSaveJson::ToUtf8(Event.Arg.Left(Cut)), BSSaveJson::ToUtf8(Event.Arg.Mid(Cut + 1))); }
			Profile = BSMenuDataLoader::LoadProfile();
			static_cast<FBSMenuHearthScreen&>(*Stack.Last().Screen).SetState(Profile.Hearth);
			if (Hub.IsValid()) { Hub->TintVeil(Profile.Hearth); }
			DressGlow();
		}
	}
	else if (Id == TEXT("copy_seed"))
	{
		const int32 Row = FCString::Atoi(*Event.Arg);
		if (Profile.RecentRuns.IsValidIndex(Row))
		{
			FPlatformApplicationMisc::ClipboardCopy(*Profile.RecentRuns[Row].SeedText);
		}
	}
	else if (Id == TEXT("online"))
	{
		OpenOnline();
	}
	else if (Id.StartsWith(BSMenuOnline::Prefix()))
	{
		const FString Asked = Id.RightChop(FCString::Strlen(BSMenuOnline::Prefix()));
		if (Asked == TEXT("leave") || Asked == TEXT("give_up")) { BSMenuSubsystemDetail::Session().bLeaving = true; }
		OnOnlineRequest().Broadcast(Id.RightChop(FCString::Strlen(BSMenuOnline::Prefix())), Event.Arg);
	}
	else if (Id == TEXT("paste"))
	{
		FString Pasted;
		FPlatformApplicationMisc::ClipboardPaste(Pasted);
		if (FBSMenuScreen* Screen = Shown(EBSMenuScreenKind::Online)) { Screen->Pasted(Pasted); }
	}
	else if (Id == TEXT("copy"))
	{
		FPlatformApplicationMisc::ClipboardCopy(*Event.Arg);
	}
	else if (Id == TEXT("workshop"))
	{
		CloseAll();
		if (Overlay.IsValid())
		{
			if (Overlay->Workshop.IsOpen()) { Overlay->Workshop.Stop(); }
			else { Overlay->Workshop.Start(HeroId()); }
			Moves = FBSHubMoves();
		}
	}
	else if (Id == TEXT("replay"))
	{
		Restart(false);
	}
	else if (Id == TEXT("home") && Kind == EBSMenuScreenKind::Reconnect)
	{
		// Partie perdue pour cet invité, comptée par le réseau : l'accueil s'ouvre sur la porte, avec la raison
		FBSMenuOnlineView& Net = BSMenuSubsystemDetail::Session().Online;
		const FBSMenuOnlineNotice& Read = BSMenuSubsystemDetail::Session().OnlineRead;
		if (Net.Stage != EBSMenuOnlineStage::Offline || Net.Notice.Key.IsEmpty() || (Net.Notice.Serial == Read.Serial && Net.Notice.Key == Read.Key))
		{
			// Le réseau n'a rien dit : l'écran, lui, sait que la liaison est perdue
			const int32 Serial = Net.Notice.Serial + 1;
			const FString Address = Net.Address;
			const FString Name = Net.Name;
			Net = FBSMenuOnlineView();
			Net.Address = Address;
			Net.Name = Name;
			Net.Notice.Key = TEXT("notice.connection_lost");
			Net.Notice.Serial = Serial;
		}
		bRecorded = true;
		Restart(true);
	}
	else if (Id == TEXT("abandon") || Id == TEXT("home"))
	{
		Record(false, true);
		Restart(true);
	}
	else if (Id == TEXT("hub"))
	{
		Record(false, true);
		GoToHub();
	}
	else if (Id == TEXT("quit"))
	{
		if (Kind == EBSMenuScreenKind::Pause)
		{
			Record(false, true);
		}
		UKismetSystemLibrary::QuitGame(this, Player(), EQuitPreference::Quit, false);
	}
	else
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Menus : demande « %s » sans destination dans la version Unreal."), *Id);
	}
}

void UBSMenuSubsystem::Restart(bool bToHome)
{
	// Partie en ligne : le réseau décide (salon, hôte, départ) avant toute relance. Sans session, il répond non
	if (UBSNetSubsystem* Net = UBSNetSubsystem::Of(this); Net && Net->HandleMenuRestart(bToHome)) { return; }
	BSMenuSubsystemDetail::Session().bSkipHome = !bToHome;
	BSMenuSubsystemDetail::Session().bOpenHome = bToHome;
	UWorld* World = GetWorld();
	if (IsFullGame())
	{
		if (bToHome)
		{
			BSMenuSubsystemDetail::Session().bFullGame = true;
			Leave(BSMenuLoading::ForPlace(TEXT("Best Slayer")), UGameplayStatics::GetCurrentLevelName(World, true), BSMenuTravel::WaitingOptions());
			return;
		}
		FBSMenuLaunch Launch = GetLaunch();
		if (Launch.Hero.IsEmpty())
		{
			// Partie lancée en ligne de commande : « Rejouer » garde son héros et son arène
			Launch.Hero = HeroId();
			Launch.Map = LiveFeed() != nullptr ? LiveFeed()->GetRun().MapId : FString();
		}
		Travel(Launch);
		return;
	}
	if (ABSGameMode* Mode = World->GetAuthGameMode<ABSGameMode>())
	{
		const TWeakObjectPtr<ABSGameMode> Weak = Mode;
		const FBSMenuLoadCard Card = bToHome ? BSMenuLoading::ForPlace(TEXT("Best Slayer")) : BSMenuLoading::ForLaunch(Catalog, GetLaunch(), HeroId());
		GoBehind(Card, [Weak]()
		{
			if (Weak.IsValid())
			{
				UGameplayStatics::SetGamePaused(Weak.Get(), false);
				Weak->BSRestart();
			}
		});
		return;
	}
	// Depuis le hub : la carte se recharge avec son mode de jeu d'origine
	Leave(bToHome ? BSMenuLoading::ForPlace(TEXT("Best Slayer")) : BSMenuLoading::ForLaunch(Catalog, GetLaunch(), GetLaunch().Hero),
		UGameplayStatics::GetCurrentLevelName(World, true), FString(TEXT("game=/Script/BestSlayer.BSGameMode")));
}

void UBSMenuSubsystem::Leave(const FBSMenuLoadCard& Card, const FString& Level, const FString& Options)
{
	const TWeakObjectPtr<UWorld> From = GetWorld();
	GoBehind(Card, [From, Level, Options]()
	{
		if (From.IsValid()) { UGameplayStatics::OpenLevel(From.Get(), FName(*Level), true, Options); }
	});
}

void UBSMenuSubsystem::GoBehind(const FBSMenuLoadCard& Card, TFunction<void()> OpenMap)
{
	EnsureReady(); // les textes de l'écran de chargement
	FBSMenuLoadCard Shown = Card;
	Shown.bShowNow = bShowLoading;
	if (const UBSProfileSubsystem* Mine = UBSProfileSubsystem::Get(); Mine != nullptr && Shown.bRun) { Shown.LastFoe = UTF8_TO_TCHAR(Mine->GetStore().LastFoe().c_str()); }
	Shown.bReduceMotion = Settings.bReduceMotion;
	UBSMenuTransit::Go(GetWorld(), Shown, Catalog.Texts, MoveTemp(OpenMap));
}

void UBSMenuSubsystem::GoHome(const FString& FocusId, const FString& Notice)
{
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	Session.HomeFocus = FocusId;
	Session.HomeNotice = Notice;
	Session.bSkipHome = false;
	Session.bOpenHome = true;
	Session.bFullGame = true;
	EnsureReady();
	Leave(BSMenuLoading::ForPlace(TEXT("Best Slayer")), UGameplayStatics::GetCurrentLevelName(GetWorld(), true), BSMenuTravel::WaitingOptions());
}

void UBSMenuSubsystem::LeaveMatch(const FBSMenuLaunch& Launch, bool bToHome, const FString& Level, const FString& Options)
{
	EnsureReady();
	Leave(bToHome ? BSMenuLoading::ForPlace(TEXT("Best Slayer")) : BSMenuLoading::ForLaunch(Catalog, Launch, Launch.Hero), Level, Options);
}

ABSMatchDirector* UBSMenuSubsystem::MatchDirector() const
{
	const ABSMatchGameMode* Mode = IsFullGame() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	return Mode != nullptr ? Mode->GetDirector() : nullptr;
}

void UBSMenuSubsystem::SuspendMatch()
{
	ABSMatchDirector* Match = MatchDirector();
	if (Match == nullptr || !Match->Suspend())
	{
		PlaySound(EBSMenuSound::Refuse); // la partie continue ; le profil affiche la raison
		return;
	}
	LeaveUnplayed();
}

void UBSMenuSubsystem::LeaveUnplayed()
{
	bRecorded = true; // ni abandon ni défaite : elle se comptera une fois finie
	Restart(true);
}

void UBSMenuSubsystem::RefreshHome()
{
	PlaySound(EBSMenuSound::Refuse);
	Profile = BSMenuDataLoader::LoadProfile();
	if (Stack.Num() > 0 && Widget != nullptr)
	{
		const TSharedPtr<FBSMenuScreen> Fresh = MakeShared<FBSMenuHome>(Catalog, Profile, EBSMenuHomePhase::Main);
		Fresh->Env = Stack.Last().Screen->Env;
		Stack.Last().Screen = Fresh;
		Widget->SetScreen(Fresh);
	}
}

void UBSMenuSubsystem::ResumeSuspended()
{
	UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	if (Kept == nullptr || !Kept->PrepareResume())
	{
		RefreshHome(); // injouable : l'accueil se redessine, le profil a dit pourquoi
		return;
	}
	const FBSRunSave& Save = *Kept->GetPrepared();
	FBSMenuLaunch Launch;
	Launch.Hero = BSSaveJson::FromUtf8(Save.Hero);
	Launch.Map = BSSaveJson::FromUtf8(Save.Map);
	Launch.Mode = BSSaveJson::FromUtf8(Save.Mode);
	Launch.Difficulty = BSSaveJson::FromUtf8(Save.Difficulty);
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	Session.Launch = Launch; // « Rejouer » relance les mêmes choix, avec une nouvelle graine
	Session.bSkipHome = true;
	Session.bOpenHome = false;
	bShowLoading = true;
	Travel(Launch, true);
	bShowLoading = false;
}

void UBSMenuSubsystem::Travel(const FBSMenuLaunch& Launch, bool bResume)
{
	UWorld* World = GetWorld();
	BSMenuSubsystemDetail::Session().bFullGame = BSMenuTravel::IsFullGame(Launch);
	// L'arène a sa carte ; si elle n'a pas encore été construite dans l'éditeur, le mode de jeu pose l'arène dans celle-ci
	const FString Level = BSArenaStage::LevelOf(Launch.Map);
	const bool bBuilt = !Level.IsEmpty() && FPackageName::DoesPackageExist(Level);
	const FString Target = bBuilt ? Level : UGameplayStatics::GetCurrentLevelName(World, true);
	Leave(BSMenuLoading::ForLaunch(Catalog, Launch, Launch.Hero), Target,
		bResume ? BSMenuTravel::ResumeOptions(Launch) : BSMenuTravel::Options(Launch));
}

void UBSMenuSubsystem::GoToHub()
{
	UWorld* World = GetWorld();
	BSMenuSubsystemDetail::Session().bFullGame = IsFullGame();
	BSMenuSubsystemDetail::Session().bSkipHome = true;
	Leave(BSMenuLoading::ForPlace(Catalog.Texts.Get(TEXT("menu.hub"))), UGameplayStatics::GetCurrentLevelName(World, true), FString(TEXT("game=/Script/BestSlayer.BSMenuHubGameMode")));
}

void UBSMenuSubsystem::OpenTraining(bool bPractice)
{
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	Session.bFullGame = true;
	Session.bSkipHome = true; // ces modes portent leurs propres écrans : l'accueil ne s'ouvre pas par-dessus
	const FString& Hero = Profile.Last.Hero;
	FString Options = ABSTutorialGameMode::Address(Hero);
	if (bPractice)
	{
		Options = FString(TEXT("game=/Script/BestSlayer.BSPracticeGameMode"));
		if (!Hero.IsEmpty()) { Options += FString(TEXT("?BSHero=")) + Hero; }
		if (!Profile.Last.Map.IsEmpty()) { Options += FString(TEXT("?BSMap=")) + Profile.Last.Map; }
	}
	Leave(BSMenuLoading::ForPlace(Catalog.Texts.Get(bPractice ? TEXT("menu.practice") : TEXT("menu.tutorial"))),
		UGameplayStatics::GetCurrentLevelName(GetWorld(), true), Options);
}

void UBSMenuSubsystem::OpenCourt()
{
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	Session.bFullGame = true;
	Session.bSkipHome = true;
	const FString Level = BSArenaStage::LevelOf(TEXT("astres_morts"));
	Leave(BSMenuLoading::ForPlace(Catalog.Texts.Get(TEXT("menu.court"))),
		FPackageName::DoesPackageExist(Level) ? Level : UGameplayStatics::GetCurrentLevelName(GetWorld(), true), BSMenuTravel::CourtOptions(Profile.Last.Hero));
}

void UBSMenuSubsystem::OpenVersus()
{
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	Session.bFullGame = true;
	Session.bSkipHome = true; // le mode ouvre son salon
	// Le mode pose sa propre cour, mais garde le ciel et les lampes de la carte : toujours ceux de La Fonderie si elle est construite
	const FString Forge = BSArenaStage::LevelOf(TEXT("fonderie"));
	Leave(BSMenuLoading::ForPlace(Catalog.Texts.Get(TEXT("menu.debordement"))),
		FPackageName::DoesPackageExist(Forge) ? Forge : UGameplayStatics::GetCurrentLevelName(GetWorld(), true), BSMenuTravel::VersusOptions());
}

void UBSMenuSubsystem::WantHome()
{
	BSMenuSubsystemDetail::FSession& Session = BSMenuSubsystemDetail::Session();
	Session.bFullGame = true;
	Session.bSkipHome = false;
	Session.bOpenHome = true;
}

void UBSMenuSubsystem::ReturnHome()
{
	WantHome();
	Leave(BSMenuLoading::ForPlace(TEXT("Best Slayer")), UGameplayStatics::GetCurrentLevelName(GetWorld(), true), BSMenuTravel::WaitingOptions());
}

void UBSMenuSubsystem::PlaySound(EBSMenuSound Sound)
{
	const TCHAR* Name = TEXT("ui.card_hover");
	switch (Sound)
	{
	case EBSMenuSound::Focus: break;
	case EBSMenuSound::Accept: Name = TEXT("ui.card_pick"); break;
	case EBSMenuSound::Back: Name = TEXT("ui.back"); break;
	case EBSMenuSound::Refuse: Name = TEXT("ui.refuse"); break;   // « non » distinct de la validation (audio_cues.json)
	case EBSMenuSound::Open: Name = TEXT("ui.offer_open"); break;
	case EBSMenuSound::HeroFocus: Name = TEXT("hero_hover"); break;
	case EBSMenuSound::HeroLock: Name = TEXT("hero_lock"); break;
	case EBSMenuSound::Mode: Name = TEXT("menu_mode_pick"); break;
	case EBSMenuSound::Victory: Name = TEXT("victory"); break;
	case EBSMenuSound::Kindle: Name = TEXT("foyer.palier"); break;
	}
	UBSAudioSubsystem::Cue(this, FString(Name), FVector::ZeroVector, FString(), false, false);
}

void UBSMenuSubsystem::ApplyVolumes(float Share)
{
	VolumeShare = Share;
	if (UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		Mine->SetSoundShare(*GetWorld(), Share);
	}
}

void UBSMenuSubsystem::ApplySettings()
{
	// Son et image : UBSSettingsSubsystem les applique dès que SaveSettings les lui donne ; ici, la seule part du voile
	ApplyVolumes(1.f - UBSMenuTransit::Cover(GetWorld()));
	APlayerController* PC = Player();
	if (ABSMatchPlayerController* MatchPC = Cast<ABSMatchPlayerController>(PC))
	{
		MatchPC->SetLookOptions(Settings.MouseSensitivity, Settings.PadSensitivity, Settings.bInvertY);
	}
	if (UBSMatchHeroRig* Rig = PC != nullptr ? UBSMatchHeroRig::Of(PC->GetPawn()) : nullptr)
	{
		Rig->SetReduceMotion(Settings.bReduceMotion);
	}
	ABSVfxWorld::SetPhotosensitive(this, Settings.bPhotosensitive);
	if (const ABSCombatHud* Hud = PC != nullptr ? Cast<ABSCombatHud>(PC->GetHUD()) : nullptr)
	{
		if (UBSCombatHudWidget* Combat = Hud->GetCombatHud())
		{
			Combat->SetHudScale(Settings.HudScale);
			Combat->SetHudOpacity(Settings.HudOpacity);
			Combat->SetColorblindMode(Settings.Colorblind);
			Combat->SetReduceMotion(Settings.bReduceMotion);
		}
		if (UBSOfferScreenWidget* Offers = Hud->GetOfferScreen())
		{
			Offers->bReduceMotion = Settings.bReduceMotion;
		}
	}
}

// --- Hub -----------------------------------------------------------------------------------------------------------

FBSUltimateGauge* UBSMenuSubsystem::Ultimate() const
{
	const APlayerController* PC = Player();
	const APawn* Pawn = PC != nullptr ? PC->GetPawn() : nullptr;
	if (Pawn == nullptr)
	{
		return nullptr;
	}
	if (UBSSevereKitComponent* S = Pawn->FindComponentByClass<UBSSevereKitComponent>()) { return &S->MutableKit().GetGauge(); }
	if (UBSDemain9KitComponent* D = Pawn->FindComponentByClass<UBSDemain9KitComponent>()) { return &D->MutableKit().GetGauge(); }
	if (UBSBrecheComponent* B = Pawn->FindComponentByClass<UBSBrecheComponent>()) { return &B->MutableKit().GetGauge(); }
	UBSHeroCombatComponent* F = Pawn->FindComponentByClass<UBSHeroCombatComponent>();
	return F != nullptr ? &F->MutableKit().GetGauge() : nullptr;
}

void UBSMenuSubsystem::HandleDummyHit(int32 Damage, const FString& Tag)
{
	if (!Overlay.IsValid())
	{
		return;
	}
	FString Named = Tag;
	bool bNew = Overlay->Workshop.Hit(Tag, Overlay->Time);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const UBSHeroCombatComponent* Combat = PC != nullptr && PC->GetPawn() != nullptr ? PC->GetPawn()->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
	if (Combat != nullptr && HeroId() == TEXT("fantassin"))
	{
		for (const FString& Goal : Moves.Read(Tag, Combat->GetCombat().IsReturnCutActive(), Overlay->Time))
		{
			bNew = Overlay->Workshop.Hit(Goal, Overlay->Time) || bNew;
			// Un enchaînement porte son propre nom ; le rappel de lame, lu en premier, l'emporte (training_dummy.gd > _move_name)
			if (Named == Tag) { Named = Goal; }
		}
	}
	Meter.Hit(Overlay->Time, Damage, BSMenuHub::MoveName(Catalog.Texts, Named));
	if (bNew)
	{
		PlaySound(Overlay->Workshop.IsComplete() ? EBSMenuSound::Victory : EBSMenuSound::Mode);
	}
}

void UBSMenuSubsystem::HandlePractice(FBSHubPractice::EBeat Beat)
{
	if (!Overlay.IsValid())
	{
		return;
	}
	if (Beat == FBSHubPractice::EBeat::None || Beat == FBSHubPractice::EBeat::Missed)
	{
		Overlay->EndCue(); // élan abandonné ou onde encaissée : plus rien à parer, et aucun reproche (hub.gd)
		return;
	}
	const bool bWindup = Beat == FBSHubPractice::EBeat::Windup;
	const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get();
	const FString Skill = Mine != nullptr ? Mine->KeyLabel(TEXT("skill"), Overlay->Env.bPad) : FString(Overlay->Env.bPad ? TEXT("LT") : TEXT("Clic droit"));
	const FString Text = Catalog.T(bWindup ? TEXT("hub.onde_d_entrainement_pour") : TEXT("hub.onde_bloquee_pour_relancer")).Replace(TEXT("%s"), *BSKeyGlyph::Spoken(Skill, Overlay->Env.bPad ? BSKeyGlyph::EPad::Yes : BSKeyGlyph::EPad::No));
	Overlay->ShowCue(Text, bWindup ? BSMenuTint::SteelLight : BSMenuTint::Gold, bWindup ? FBSHubPractice::WindupS : 1.1f);
	PlaySound(bWindup ? EBSMenuSound::Mode : EBSMenuSound::Accept);
}

void UBSMenuSubsystem::HandleComboCue(const FString& Kind)
{
	if (!Overlay.IsValid() || Stack.Num() > 0)
	{
		return;
	}
	const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get();
	const FString Attack = Mine != nullptr ? Mine->KeyLabel(TEXT("attack"), Overlay->Env.bPad) : FString(Overlay->Env.bPad ? TEXT("RT") : TEXT("Clic gauche"));
	const FString Text = BSTutorial::ComboTextFor(Catalog.Texts, Kind, BSKeyGlyph::Spoken(Attack, Overlay->Env.bPad ? BSKeyGlyph::EPad::Yes : BSKeyGlyph::EPad::No));
	if (Text.IsEmpty())
	{
		return;
	}
	const bool bSpent = Kind == TEXT("return_cut_spent") || Kind == TEXT("rebound_lost") || Kind == TEXT("rush_tired");
	// hub.gd > _show_combo_cue : la lame rattrapée se joue aussitôt, sa consigne ne traîne pas
	Overlay->ShowCue(Text, bSpent ? BSMenuTint::Dim : BSMenuTint::Gold, Kind == TEXT("return_cut_ready") || Kind == TEXT("echo_ripe") ? 0.5f : 1.f);
}

void UBSMenuSubsystem::TickHub()
{
	APlayerController* PC = Player();
	const APawn* Pawn = PC != nullptr ? PC->GetPawn() : nullptr;
	if (!Hub.IsValid() || !Overlay.IsValid() || Pawn == nullptr || Widget == nullptr)
	{
		return;
	}
	if (ComboCue == nullptr)
	{
		ComboCue = NewObject<UBSHubComboCue>(this);
		ComboCue->OnCue.BindUObject(this, &UBSMenuSubsystem::HandleComboCue);
	}
	ComboCue->Follow(Pawn);
	Meter.Tick(Overlay->Time);
	Overlay->Workshop.Tick(Overlay->Time);
	if (ABSMenuHubDummy* Dummy = Hub->GetDummy())
	{
		Dummy->SetPractice(Overlay->Workshop.IsOpen() && Stack.Num() == 0);
	}
	// Dès l'arrivée, après un échange de héros et après chaque ultime : au hub on s'entraîne (hero_ultimate.gd > hub_mode)
	if (FBSUltimateGauge* Gauge = Ultimate())
	{
		if (Gauge->IsFull()) { bUltSeenFull = true; UltSpentAt = -1.f; }
		else if (bUltSeenFull && UltSpentAt < 0.f) { UltSpentAt = Overlay->Time; }
		else if (!bUltSeenFull || Overlay->Time - UltSpentAt > UltRefillS) { Gauge->SetCharge(UltFull); }
	}
	Overlay->Env.bReduceMotion = Settings.bReduceMotion;
	Overlay->Env.bPad = FBSHeroKeyWatch::IsOnPad();
	if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		Overlay->InteractKey = Mine->KeyLabel(TEXT("interact"), Overlay->Env.bPad);
		Overlay->AttackKey = Mine->KeyLabel(TEXT("attack"), Overlay->Env.bPad);
		Overlay->JumpKey = Mine->KeyLabel(TEXT("jump"), Overlay->Env.bPad);
	}

	const TArray<FBSMenuStation> Stations = BSMenuHub::Stations(Catalog, HeroId());
	const FVector2D At = Hub->WorldToPlan(Pawn->GetActorLocation());
	const int32 Near = Stack.Num() == 0 ? BSMenuHub::Nearest(Stations, static_cast<float>(At.X), static_cast<float>(At.Y)) : -1;
	int32 ViewW = 0;
	int32 ViewH = 0;
	PC->GetViewportSize(ViewW, ViewH);
	const double ToBase = ViewH > 0 ? 1080.0 / static_cast<double>(ViewH) : 1.0;
	FVector Eye = FVector::ZeroVector;
	FRotator EyeTurn = FRotator::ZeroRotator;
	PC->GetPlayerViewPoint(Eye, EyeTurn);
	const FVector Ahead = EyeTurn.Vector();
	auto Project = [this, PC, ToBase, ViewW, ViewH, &At, &Eye, &Ahead](FBSMenuHubLabel& Label, float X, float Y, float Z)
	{
		FVector2D Screen;
		const FVector Point = Hub->PointToWorld(X, Y, Z);
		Label.bInFront = PC->ProjectWorldLocationToScreen(Point, Screen, true);
		Label.bOffScreen = Screen.X < 0.0 || Screen.X > ViewW || Screen.Y < 0.0 || Screen.Y > ViewH;
		Label.Depth = static_cast<float>(FVector::DotProduct(Point - Eye, Ahead) / 100.0);
		Label.Anchor = FBSMenuPoint{static_cast<float>(Screen.X * ToBase), static_cast<float>(Screen.Y * ToBase)};
		Label.Distance = static_cast<float>(FVector2D::Distance(At, FVector2D(X, Z)));
	};
	Overlay->Labels.Reset();
	for (int32 I = 0; I < Stations.Num(); ++I)
	{
		FBSMenuHubLabel Label;
		Label.Text = Stations[I].Title;
		Label.Tint = Stations[I].Color;
		Label.bInside = I == Near;
		if (Label.bInside && Stations[I].Id == TEXT("foyer")) { Label.Sub = BSMenuHub::HearthLine(Profile.Hearth); }
		Project(Label, Stations[I].X, BSMenuHub::LabelHeight, Stations[I].Z);
		Overlay->Labels.Add(Label);
	}
	FBSMenuHubLabel Target;
	Target.Text = BS_TR("Mannequin");
	Target.bTarget = true;
	Target.Sub = Meter.Line(Overlay->Time);
	Project(Target, BSMenuHub::DummyX, BSMenuHub::DummyLabelHeight, BSMenuHub::DummyZ);
	Overlay->Labels.Add(Target);
	// La Veilleuse parle une fois l'image revenue ; ensuite, chaque vasque et chaque socle dit ce qu'il garde
	if (!bVeiled && !bHubGreeted && Stack.Num() == 0)
	{
		bHubGreeted = true;
		// Ce que la partie a rallumé d'abord, une seule fois ; la phrase vient après
		const UBSProfileSubsystem* Mine = UBSProfileSubsystem::Get();
		const FBSMenuHearthGain Gain = Mine != nullptr && bFreshGain ? BSCoreMenuBridge::ToMenu(Mine->GetStore().GetLastReport(), Mine->GetStore().HearthData()).Hearth : FBSMenuHearthGain();
		bFreshGain = false;
		const bool bLit = Gain.bKnown && Gain.Lit.Num() > 0;
		if (bLit)
		{
			Overlay->Kindle(Gain);
			Hub->Flare(Gain.LitGenres);
			PlaySound(EBSMenuSound::Kindle);
		}
		Overlay->Say(Profile.Hearth.Line, Profile.Hearth.Flame, 8.f, bLit ? FBSMenuHubOverlay::KindleS : 0.f);
		Overlay->Reply(BSMenuHub::SmithLine(Profile.LastResult, Profile.LastSeconds, Profile.LastKills, Profile.Games));
	}
	const int32 Sight = Near < 0 && Stack.Num() == 0 ? BSMenuHubLayout::SightAt(static_cast<float>(At.X), static_cast<float>(At.Y)) : -1;
	Overlay->SetSight(BSMenuHubLayout::SightText(Sight, Profile.Hearth), BSMenuHubLayout::SightTint(Sight, Profile.Hearth));
	Overlay->Settle(GetWorld()->GetDeltaSeconds());

	if (Near < 0 || bVeiled || !UBSInputBinder::WasJustPressed(*PC, TEXT("interact")) || UBSInputBinder::IsKeyOf(ClosingKey, TEXT("interact")))
	{
		return;
	}
	const FString& Id = Stations[Near].Id;
	if (Id == TEXT("arena_door"))
	{
		OpenHome(EBSMenuHomePhase::Setup);
	}
	else if (Id == TEXT("wardrobe"))
	{
		OpenHome(EBSMenuHomePhase::Hero);
	}
	else if (Id == TEXT("records"))
	{
		Open(EBSMenuScreenKind::Records);
	}
	else if (Id == TEXT("foyer"))
	{
		Open(EBSMenuScreenKind::Hearth);
	}
	else if (Id == TEXT("combos"))
	{
		Open(EBSMenuScreenKind::Guide);
	}
	// La touche qui ouvre une station la referme ; la Porte garde sa saisie de graine et son retour par étapes
	if (Stack.Num() == 1 && Id != TEXT("arena_door")) { Stack[0].Screen->bInteractCloses = true; }
}

// --- Boucle et console ---------------------------------------------------------------------------------------------

void UBSMenuSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	APlayerController* PC = Player();
	// Le son s'éteint et revient avec l'image
	const float Heard = 1.f - UBSMenuTransit::Cover(World);
	if (World != nullptr && !FMath::IsNearlyEqual(Heard, VolumeShare, 0.001f))
	{
		ApplyVolumes(Heard);
	}
	if (World == nullptr || PC == nullptr)
	{
		return;
	}
	if (PC->GetPawn() == nullptr)
	{
		Dispatch(); // liaison coupée, héros parti : les écrans répondent quand même
		return;
	}
	BindWorld();
	Dispatch();
	const bool bHidden = UBSMenuTransit::IsHiding(World) || UBSMenuTransit::IsLeaving(World);
	if (bHidden != bVeiled)
	{
		bVeiled = bHidden;
		// Rien ne se joue sans être vu : le héros n'obéit qu'une fois l'image revenue
		if (bHidden)
		{
			// Une touche tenue à cet instant ne doit pas continuer sous le voile
			PC->FlushPressedKeys();
			if (ABSMatchPlayerController* MatchPC = Cast<ABSMatchPlayerController>(PC)) { MatchPC->ReleaseHero(); }
			PC->DisableInput(PC);
		}
		else
		{
			PC->EnableInput(PC);
			if (ABSMatchPlayerController* MatchPC = Cast<ABSMatchPlayerController>(PC)) { MatchPC->ResumeKeys(); }
			else if (ABSPlayerController* ShortPC = Cast<ABSPlayerController>(PC)) { ShortPC->ResumeKeys(); }
			// Un clic sur le voile a pu prendre le clavier et la manette au menu
			if (Stack.Num() > 0 && Widget != nullptr) { Widget->SetKeyboardFocus(); }
		}
	}
	const bool bPaused = UGameplayStatics::IsGamePaused(this);
	const UBSMatchFeed* Feed = LiveFeed();
	const bool bOver = Feed != nullptr && Feed->IsOver();
	// Boss à terre : le temps de la partie est arrêté, même si la victoire s'annonce après sa chute
	const ABSMatchGameMode* Match = World->GetAuthGameMode<ABSMatchGameMode>();
	const bool bFalling = Match != nullptr && Match->GetDirector() != nullptr && Match->GetDirector()->IsBossFalling();
	if (!bPaused && !bOver && !bFalling && Feed != nullptr)
	{
		RunTime += DeltaTime;
	}
	if (EndWait >= 0.f && !bPaused)
	{
		EndWait -= DeltaTime;
		const UBSEndStage* Stage = World->GetSubsystem<UBSEndStage>();
		if (Stage != nullptr && Stage->CanSkip()
			&& (BSMenuSubsystemDetail::JustPressed(PC, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom) || BSMenuSubsystemDetail::JustPressed(PC, EKeys::Escape, EKeys::Gamepad_Special_Right)))
		{
			EndWait = -1.f;
		}
		if (EndWait < 0.f)
		{
			OpenEnd(bEndWon);
		}
	}
	TickClosingKey(*PC);
	TickHub();
	const bool bAuto = BSMenuSubsystemDetail::AutoMenus();
	const EBSMenuOnlineStage Stage = BSMenuSubsystemDetail::Session().Online.Stage;
	if (Stage == EBSMenuOnlineStage::Loading || Stage == EBSMenuOnlineStage::Playing) { bHomeWanted = false; } // carte ouverte pour une partie en ligne
	// La partie complète attend le choix du joueur : rien n'y est encore publié
	if (bHomeWanted && (Feed != nullptr || IsFullGame()))
	{
		bHomeWanted = false;
		OpenHome();
		return;
	}
	if ((bAuto || Hub.IsValid()) && Stack.Num() == 0 && !bPaused && !bOver && !bHidden
		&& ClosingKey != EKeys::Escape && ClosingKey != EKeys::Gamepad_Special_Right
		&& BSMenuSubsystemDetail::JustPressed(PC, EKeys::Escape, EKeys::Gamepad_Special_Right))
	{
		OpenPause();
	}
}

void UBSMenuSubsystem::RunCommand(const FString& Name)
{
	BindWorld();
	CloseAll();
	EndWait = -1.f;
	if (UBSEndStage* Stage = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSEndStage>() : nullptr; Stage != nullptr && Stage->IsActive())
	{
		Stage->Stop(); // revoir l'autre fin, ou rendre la caméra de jeu
		ShowHud(true);
	}
	if (Name == TEXT("accueil"))
	{
		OpenHome();
	}
	else if (Name == TEXT("heros"))
	{
		OpenHome(EBSMenuHomePhase::Hero);
	}
	else if (Name == TEXT("pause"))
	{
		OpenPause();
	}
	else if (Name == TEXT("victoire") || Name == TEXT("defaite"))
	{
		bEndWon = Name == TEXT("victoire");
		EndWait = StageEnd();
	}
	else if (Name == TEXT("options"))
	{
		Open(EBSMenuScreenKind::Options);
	}
	else if (Name == TEXT("credits"))
	{
		Open(EBSMenuScreenKind::Credits);
	}
	else if (Name == TEXT("records"))
	{
		Open(EBSMenuScreenKind::Records);
	}
	else if (Name == TEXT("foyer"))
	{
		Open(EBSMenuScreenKind::Hearth);
	}
	else if (Name == TEXT("guide"))
	{
		Open(EBSMenuScreenKind::Guide);
	}
	else if (Name == TEXT("coop"))
	{
		OpenOnline();
	}
	else if (Name == TEXT("reconnexion"))
	{
		SetReconnect(true, 30.f);
	}
	else if (Name == TEXT("hub"))
	{
		GoToHub();
	}
}
