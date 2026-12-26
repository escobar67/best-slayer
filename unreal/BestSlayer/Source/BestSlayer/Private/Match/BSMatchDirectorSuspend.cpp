// ABSMatchDirector, troisième partie : suspendre la partie entre deux vagues, et la reprendre plus tard.

#include "BestSlayer.h"
#include "Core/BSLangue.h"
#include "Bosses/BSBossObserver.h"
#include "Core/BSCoreWorldLink.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSRunSave.h"
#include "Engine/World.h"
#include "Match/BSArenaShiftStage.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Progression/BSProgressionSubsystem.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "Waves/BSMatchFeed.h"

namespace
{
	/** L'arrivée du héros se voit avant que ses cartes en attente ne s'ouvrent (s). */
	constexpr float MatchReopenAfterS = 1.2f;
	const FLinearColor MatchResumeColor = FLinearColor(FColor(158, 198, 206));
}

bool ABSMatchDirector::IsSuspendable() const
{
	const UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	// En réseau, la partie appartient à plusieurs joueurs ; Net/ a sa propre liaison, le moteur se croit donc seul
	return IsRunning() && !bFinished && !bTeamPlay && GetWorld()->GetNetMode() == NM_Standalone && Profile;
}

EBSSuspendBar ABSMatchDirector::SuspendBar() const
{
	const UBSProgressionSubsystem* P = Progress.Get();
	if (!IsSuspendable() || !P || !P->IsRunning() || !Rig.IsValid())
	{
		return EBSSuspendBar::Never;
	}
	if (UBSProfileSubsystem::Get()->GetStore().IsReadOnly())
	{
		return EBSSuspendBar::Locked;
	}
	const EBSSuspendBar Bar = Run->SuspendBar();
	if (Bar != EBSSuspendBar::None)
	{
		return Bar;
	}
	if (bHeroDown || Rig->IsDead())
	{
		return EBSSuspendBar::HeroDown;
	}
	return P->HasShownOffer() ? EBSSuspendBar::Offer : EBSSuspendBar::None;
}

bool ABSMatchDirector::Suspend()
{
	UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	UBSProgressionSubsystem* P = Progress.Get();
	if (!CanSuspend() || !Profile || !P)
	{
		return false;
	}
	// Le butin encore au sol revient au joueur : la partie reprise n'en aura plus trace
	P->CollectAll();
	FBSRunSave Save;
	Run->FillSave(Save);
	for (const FBSMatchHeldOffer& Held : HeldOffers)
	{
		FBSRunOfferSave Offer;
		Offer.MinRarity = Held.MinRarity; // suspendre n'existe qu'en solo : un seul joueur
		Save.Offers.Add(Offer);
	}
	Save.Offers.Append(KeptOffers);
	P->FillSave(Save);
	if (const ABSArenaShift* Traps = Shift.Get()) { Save.Traps = BSSaveJson::ToUtf8(Traps->GetRules().Pack()); }
	const FBSMatchVitals Vitals = Rig->GetVitals();
	Save.Player.Health = static_cast<double>(Vitals.Health);
	Save.Player.Ultimate = static_cast<double>(Vitals.Ultimate);
	Save.Player.SkillCooldown = static_cast<double>(Vitals.SkillCooldown);
	Save.Player.BreathKillsLeft = Vitals.BreathKillsLeft;
	Save.Player.DebtsUsed = Vitals.DebtsUsed;
	Save.Player.GuardArmor = static_cast<double>(Vitals.GuardArmor);
	Save.DamageTaken = FMath::Max<int64>(Facts.Taken, 0);
	if (const UBSBossObserver* Observer = UBSBossObserver::Of(this)) { Save.Habits = Observer->MakeSave(); }
	if (const UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		for (const TPair<FString, int64>& Entry : Feed->GetDealt()) { Save.DamageSources[BSSaveJson::ToUtf8(Entry.Key)] = static_cast<double>(Entry.Value); }
	}
	Profile->OnRunSuspending.Broadcast(GetWorld(), Save);
	if (!Profile->SuspendRun(Save))
	{
		bReopenLoot = true; // les niveaux gagnés avec ce butin s'ouvriront une fois la pause fermée
		return false;
	}
	if (UBSCoreWorldLink* Link = GetWorld()->GetSubsystem<UBSCoreWorldLink>()) { Link->LetGo(); }
	UE_LOG(LogBestSlayer, Log, TEXT("Partie suspendue : vague %d, %d objets, %d offres en attente"), Save.Waves.Wave, Save.Player.Items.Num(), Save.Offers.Num());
	return true;
}

// --- Reprise --------------------------------------------------------------------------------------------------------

bool ABSMatchDirector::ReadSuspended()
{
	const UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	const FBSRunSave* Found = Profile ? Profile->GetPrepared() : nullptr;
	if (!Found)
	{
		return false;
	}
	// Une copie : le profil garde la sienne tant que la partie n'est pas lancée
	Suspended = MakeUnique<FBSRunSave>(*Found);
	Mode = BSSaveJson::FromUtf8(Suspended->Mode);
	Map = BSSaveJson::FromUtf8(Suspended->Map);
	Difficulty = BSSaveJson::FromUtf8(Suspended->Difficulty);
	FinalBoss = BSSaveJson::FromUtf8(Suspended->FinalBoss);
	Seed = static_cast<int32>(static_cast<uint32>(Suspended->Seed));
	Mutators.Reset(); // ceux de la partie viennent avec la progression
	return true;
}

bool ABSMatchDirector::ResumeProgress()
{
	UBSProgressionSubsystem* P = Progress.Get();
	if (!Suspended.IsValid() || !P)
	{
		return !bResume;
	}
	bReplaying = true;
	const bool bOk = P->Resume(*Suspended);
	bReplaying = false;
	if (!bOk)
	{
		return false;
	}
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get()) { Profile->OnRunResuming.Broadcast(GetWorld(), *Suspended); }
	KeptOffers = Suspended->Offers;
	ReopenIn = MatchReopenAfterS;
	return true;
}

void ABSMatchDirector::CancelResume()
{
	UE_LOG(LogBestSlayer, Error, TEXT("Partie reprise : non lancée, elle reste sur le disque"));
	if (UBSProgressionSubsystem* P = Progress.Get())
	{
		P->OnItemTaken.Remove(ItemHandle);
		P->EndRun();
	}
	Suspended.Reset();
	Run.Reset();
	bFailed = true;
	Failure = BS_TR("la partie suspendue n'a pas pu être rendue");
}

void ABSMatchDirector::LeaveFailedResume()
{
	if (bResumeLeft || UBSMenuTransit::IsHiding(GetWorld()))
	{
		return; // sous le voile, un second voyage effacerait le premier
	}
	bResumeLeft = true;
	bResumeTaken = true;
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get()) { Profile->ReturnPrepared(); }
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>()) { Menus->LeaveUnplayed(); }
}

void ABSMatchDirector::ResumeMatch()
{
	if (!Suspended.IsValid())
	{
		return;
	}
	const TUniquePtr<FBSRunSave> Save = MoveTemp(Suspended);
	Run->Resume(*Save);
	if (UBSMatchHeroRig* R = Rig.Get())
	{
		FBSMatchVitals Vitals;
		Vitals.Health = static_cast<float>(Save->Player.Health);
		Vitals.Ultimate = static_cast<float>(Save->Player.Ultimate);
		Vitals.SkillCooldown = static_cast<float>(Save->Player.SkillCooldown);
		Vitals.BreathKillsLeft = Save->Player.BreathKillsLeft;
		Vitals.DebtsUsed = Save->Player.DebtsUsed;
		Vitals.GuardArmor = static_cast<float>(Save->Player.GuardArmor);
		R->RestoreVitals(Vitals);
	}
	if (UBSBossObserver* Observer = UBSBossObserver::Of(this)) { Observer->Restore(Save->Habits); }
	Facts.Taken = Save->DamageTaken;
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		for (const auto& Entry : Save->DamageSources)
		{
			const double Dealt = FMath::Clamp(Entry.second, 0.0, 2147483647.0);
			Feed->NoteDealt(BSSaveJson::FromUtf8(Entry.first), static_cast<int32>(Dealt));
		}
	}
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>()) { Menus->ResumeRun(Save->Kills, static_cast<float>(Run->GetState().Clock())); }
	Say(BS_N("Partie reprise"), Save->Waves.Wave > 0 ? BS_PACK("Vague %d passée", Save->Waves.Wave) : FString(BS_N("Avant la première vague")), MatchResumeColor, true);
	UE_LOG(LogBestSlayer, Log, TEXT("Partie reprise après la vague %d"), Save->Waves.Wave);
}

void ABSMatchDirector::TickResume(float Dt)
{
	const UBSMenuSubsystem* Menus = bReopenLoot ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (bReopenLoot && !bFinished && (!Menus || !Menus->IsMenuOpen()))
	{
		bReopenLoot = false;
		if (UBSProgressionSubsystem* P = Progress.Get(); P && !P->bHoldLevelOffers) { P->OpenPending(); }
	}
	if (ReopenIn < 0.f || bFinished)
	{
		return;
	}
	ReopenIn -= Dt;
	if (ReopenIn >= 0.f)
	{
		return;
	}
	ReopenIn = -1.f;
	const TArray<FBSRunOfferSave> Due = MoveTemp(KeptOffers);
	KeptOffers.Reset();
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->ReopenOffers(Due); }
}
