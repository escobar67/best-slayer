#include "Core/BSCoreWorldLink.h"

#include "Core/BSProfileSubsystem.h"
#include "Core/BSSaveNoticeWidget.h"
#include "Core/BSSettingsSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/BSNetSubsystem.h"
#include "Progression/BSProgressionSubsystem.h"
#include "TimerManager.h"
#include "Waves/BSMatchFeed.h"

namespace BSCoreWorldLinkDetail
{
	/** Joueur local d'une partie solo. */
	constexpr int32 LocalSlot = 1;
	constexpr float SampleEveryS = 1.f;
	/** Au-dessus du HUD, des cartes et des menus. */
	constexpr int32 NoticeZ = 1100;
}

bool UBSCoreWorldLink::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBSCoreWorldLink::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get())
	{
		Settings->HandleWorldReady(InWorld);
	}
	UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	UBSMatchFeed* Feed = InWorld.GetSubsystem<UBSMatchFeed>();
	if (Profile == nullptr || Feed == nullptr || FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlay")))
	{
		return;
	}
	ShowNotices(InWorld);
	Feed->OnPhase.AddUObject(this, &UBSCoreWorldLink::HandlePhase);
	// À la fermeture du jeu, le profil peut partir avant le monde
	ClosingHandle = Profile->OnClosing.AddUObject(this, &UBSCoreWorldLink::Leave);
}

void UBSCoreWorldLink::ShowNotices(UWorld& World)
{
	// Un widget par monde : Unreal vide l'écran à chaque changement de carte, les messages en attente restent dans le profil
	APlayerController* Player = World.GetFirstPlayerController();
	if (Player != nullptr && Player->IsLocalController())
	{
		NoticeWidget = CreateWidget<UBSSaveNoticeWidget>(Player, UBSSaveNoticeWidget::StaticClass());
		if (NoticeWidget != nullptr)
		{
			NoticeWidget->AddToViewport(BSCoreWorldLinkDetail::NoticeZ);
		}
	}
}

void UBSCoreWorldLink::Deinitialize()
{
	Leave();
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get())
	{
		Profile->OnClosing.Remove(ClosingHandle);
	}
	Super::Deinitialize();
}

void UBSCoreWorldLink::HandlePhase(EBSMatchPhase Phase, int32 Wave)
{
	if (Phase == EBSMatchPhase::Victory || Phase == EBSMatchPhase::Defeat)
	{
		Sample();
		Finish(Phase == EBSMatchPhase::Victory ? EBSMatchResult::Won : EBSMatchResult::Lost);
		return;
	}
	if (Phase == EBSMatchPhase::Prep && Wave <= 0)
	{
		// Partie relancée sans changer de monde : l'ancienne se compte, puis la nouvelle s'ouvre
		Leave();
	}
	UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	if (bLive || Profile == nullptr)
	{
		return;
	}
	for (TActorIterator<ABSMatchDirector> It(GetWorld()); It; ++It)
	{
		Director = *It;
	}
	if (!Director.IsValid() || !Director->IsRunning())
	{
		return;
	}
	bLive = true;
	bWon = false;
	Last = FBSMatchMeasures();
	Sample();
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	OnlineId = Net != nullptr ? Net->GetHostedRunId() : FString();
	OnlineRun = FBSNetRun();
	if (!OnlineId.IsEmpty()) { Career.Begin(Profile->GetStore(), OnlineId, FString(Last.Hero.c_str())); }
	else { Profile->GetStore().BeginMatch(Last.Seed, "arena_solo_" + BSSaveJson::ToUtf8(Director->GetRun().GetChoice().Mode), Last.Hero); }
	GetWorld()->GetTimerManager().SetTimer(SampleTimer, this, &UBSCoreWorldLink::Sample, BSCoreWorldLinkDetail::SampleEveryS, true);
}

void UBSCoreWorldLink::Sample()
{
	const ABSMatchDirector* Match = Director.Get();
	if (!bLive || Match == nullptr || !Match->IsRunning())
	{
		return;
	}
	const FBSMatchState& State = Match->GetRun().GetState();
	const FBSMatchRunStats& Stats = State.GetRunStats();
	if (const UBSMatchFeed* Feed = UBSMatchFeed::Of(this); Feed != nullptr && Feed->HasRun())
	{
		Last.Hero = BSSaveJson::ToUtf8(Feed->GetRun().HeroId);
	}
	Last.Seed = Match->Seed;
	Last.Duration = State.Clock();
	Last.Pace = Match->GetRun().GetSlowestPace();
	Last.Kills = State.GetKills();
	Last.DamageDealt = State.GetDamageDealt();
	Last.Wave = Stats.Wave;
	Last.MaxStreak = Stats.MaxStreak;
	Last.BossesKilled = Stats.BossesKilled;
	Last.BestBossTime = Stats.BestBossTime;
	Last.RespawnsUsed = State.GetRespawnsUsed();
	const UBSProgressionSubsystem* Progress = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	const FBSRunProgression* Run = Progress != nullptr ? Progress->GetRun() : nullptr;
	if (const FBSPlayerProgress* Player = Run != nullptr ? Run->Player(BSCoreWorldLinkDetail::LocalSlot) : nullptr)
	{
		Last.Level = Player->Level;
		Last.GoldEarned = Player->Wallet.Earned(TEXT("gold"));
		Last.Mutators.clear();
		Last.Tried = "arene:" + BSSaveJson::ToUtf8(Match->GetRun().GetChoice().Map);
		for (const FBSItemDef& Card : Player->Picked) { Last.Tried += ",carte:" + BSSaveJson::ToUtf8(Card.Id); }
		for (const FBSMutatorDef& Def : Run->Mutators().Active())
		{
			Last.Mutators.push_back(BSSaveJson::ToUtf8(Def.Id));
			Last.Tried += ",mutateur:" + Last.Mutators.back();
		}
		Last.Stamps = Run->Mutators().Stamps();
		const UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
		const FBSItemDef* Stake = Kept != nullptr ? BSNemesis::PickCard(Player->Picked, Kept->GetStore().HearthData()[BSNemesis::Key]) : nullptr;
		Last.Stake = Stake != nullptr ? BSSaveJson::ToUtf8(Stake->Id) : std::string();
		Last.StakeName = Stake != nullptr ? BSSaveJson::ToUtf8(Stake->Name) : std::string();
		Last.StakeRarity = Stake != nullptr ? BSSaveJson::ToUtf8(Stake->Rarity) : std::string();
	}
	Last.Killer = BSSaveJson::ToUtf8(Match->GetStriker());
	// Seule une vraie chute en solo donne une carte au bourreau : ni temps écoulé, ni partie coupée, ni équipe, ni graine saisie
	Last.bByNemesis = Match->WasStruckByNemesis();
	Last.bOffBook = !State.IsSolo() || State.GetReason() != TEXT("no_lives") || Match->GetRun().GetFlow().GetNemesis().bOffBook;
	Last.Bosses.clear();
	for (const FString& Id : Match->GetFallenBosses()) { Last.Bosses += (Last.Bosses.empty() ? "" : ",") + BSSaveJson::ToUtf8(Id); }
	bWon = Match->IsVictory();
	const UBSNetSubsystem* Net = OnlineId.IsEmpty() ? nullptr : UBSNetSubsystem::Of(this);
	FBSNetRun Mine;
	if (Net != nullptr && Net->ReadHostedRun(Mine))
	{
		// En ligne, l'hôte se mesure comme ses invités : ses éliminations à lui, pas celles de l'équipe
		OnlineRun = Mine;
		if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get())
		{
			Profile->DuringPlay([this](FBSProfileStore& Store) { Career.Note(Store, OnlineRun); });
		}
	}
}

void UBSCoreWorldLink::LetGo()
{
	bLive = false;
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(SampleTimer);
	}
}

void UBSCoreWorldLink::Leave()
{
	Sample();
	Finish(bWon ? EBSMatchResult::Won : EBSMatchResult::Abandoned);
}

void UBSCoreWorldLink::Finish(EBSMatchResult Result)
{
	if (!bLive)
	{
		return;
	}
	bLive = false;
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(SampleTimer);
	}
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get())
	{
		if (OnlineId.IsEmpty()) { Profile->RecordMatch(Result, Last); }
		else if (Career.Finish(Profile->GetStore(), Result, OnlineRun)) { Profile->OnMatchRecorded.Broadcast(Profile->GetStore().GetLastReport()); }
	}
}
