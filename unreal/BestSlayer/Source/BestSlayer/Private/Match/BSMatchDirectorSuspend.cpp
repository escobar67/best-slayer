// ABSMatchDirector, troisième partie : suspendre la partie entre deux vagues, et la reprendre plus tard.

#include "BestSlayer.h"
#include "Bosses/BSBossObserver.h"
#include "Core/BSCoreWorldLink.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSRunSave.h"
#include "Engine/World.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Progression/BSProgressionSubsystem.h"
#include "UI/Menus/BSMenuSubsystem.h"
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
	// En réseau, la partie appartient à plusieurs joueurs
	return IsRunning() && !bFinished && GetWorld()->GetNetMode() == NM_Standalone && Profile && !Profile->GetStore().IsReadOnly();
}

bool ABSMatchDirector::CanSuspend() const
{
	const UBSProgressionSubsystem* P = Progress.Get();
	return IsSuspendable() && !bHeroDown && Rig.IsValid() && !Rig->IsDead() && Run->CanSuspend() && P && P->IsRunning() && !P->HasShownOffer();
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
	for (const FString& MinRarity : HeldOffers)
	{
		FBSRunOfferSave Offer;
		Offer.MinRarity = MinRarity;
		Save.Offers.Add(Offer);
	}
	Save.Offers.Append(KeptOffers);
	P->FillSave(Save);
	const FBSMatchVitals Vitals = Rig->GetVitals();
	Save.Player.Health = static_cast<double>(Vitals.Health);
	Save.Player.Ultimate = static_cast<double>(Vitals.Ultimate);
	Save.Player.SkillCooldown = static_cast<double>(Vitals.SkillCooldown);
	Save.Player.BreathKillsLeft = Vitals.BreathKillsLeft;
	Save.Player.GuardArmor = static_cast<double>(Vitals.GuardArmor);
	Save.DamageTaken = FMath::Max<int64>(Facts.Taken, 0);
	if (const UBSBossObserver* Observer = UBSBossObserver::Of(this)) { Save.Habits = Observer->MakeSave(); }
	if (const UBSMatchFeed* Feed = UBSMatchFeed::Of(this))
	{
		for (const TPair<FString, int64>& Entry : Feed->GetDealt()) { Save.DamageSources[BSSaveJson::ToUtf8(Entry.Key)] = static_cast<double>(Entry.Value); }
	}
	if (!Profile->SuspendRun(Save))
	{
		if (!P->bHoldLevelOffers) { P->OpenPending(); } // les niveaux gagnés avec ce butin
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
	// Une copie : l'original reste au profil tant que la partie n'est pas lancée
	Suspended = MakeUnique<FBSRunSave>(*Found);
	Mode = BSSaveJson::FromUtf8(Suspended->Mode);
	Map = BSSaveJson::FromUtf8(Suspended->Map);
	Difficulty = BSSaveJson::FromUtf8(Suspended->Difficulty);
	FinalBoss = BSSaveJson::FromUtf8(Suspended->FinalBoss);
	Seed = static_cast<int32>(static_cast<uint32>(Suspended->Seed));
	Mutators.Reset(); // ceux de la partie viennent avec la progression
	return true;
}

void ABSMatchDirector::ResumeProgress()
{
	UBSProgressionSubsystem* P = Progress.Get();
	if (!Suspended.IsValid() || !P)
	{
		return;
	}
	bReplaying = true;
	const bool bOk = P->Resume(*Suspended);
	bReplaying = false;
	if (!bOk) { UE_LOG(LogBestSlayer, Error, TEXT("Partie reprise : progression non rendue")); }
	KeptOffers = Suspended->Offers;
	ReopenIn = MatchReopenAfterS;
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
	// Lancée : le profil n'a plus à la rendre. Une coupure la comptera comme un abandon, sans la rejouer sans fin
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get()) { Profile->TakePrepared(); }
	if (Save->Waves.Wave > 0)
	{
		Say(TEXT("Partie reprise"), FString(TEXT("Vague ")) + FString::FromInt(Save->Waves.Wave) + TEXT(" passée"), MatchResumeColor, true);
	}
	UE_LOG(LogBestSlayer, Log, TEXT("Partie reprise après la vague %d"), Save->Waves.Wave);
}

void ABSMatchDirector::TickResume(float Dt)
{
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
