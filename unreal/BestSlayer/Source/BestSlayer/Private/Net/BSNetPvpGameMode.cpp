#include "Net/BSNetPvpGameMode.h"

#include "Net/BSNetPvpGuestDirector.h"
#include "Net/BSNetSubsystem.h"
#include "PvP/BSPvpHudActor.h"
#include "PvP/BSPvpKeyTaker.h"

namespace BSNetPvpGameModeImpl
{
	/** « Rejouer » et « Salon » ramènent au salon du groupe, « Menu » quitte la session : comme en coop. */
	bool Leave(const UObject* Here, bool bToHome)
	{
		UBSNetSubsystem* Net = UBSNetSubsystem::Of(Here);
		return Net && Net->HandleMenuRestart(bToHome);
	}
}

// --- Hôte ----------------------------------------------------------------------------------------------------------------

void ABSNetPvpHostGameMode::Tick(float DeltaSeconds)
{
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	// Personne ne prend d'avance pendant qu'un invité charge ; session fermée : l'hôte joue sans attendre
	if (ABSPvpDirector* Lead = GetDirector()) { Lead->SetHold(Net && Net->GetState() == EBSNetState::Loading); }
	Super::Tick(DeltaSeconds);
}

bool ABSNetPvpHostGameMode::TakeLeave(bool bToHome) { return BSNetPvpGameModeImpl::Leave(this, bToHome); }

// --- Invité --------------------------------------------------------------------------------------------------------------

ABSNetPvpGuestGameMode::ABSNetPvpGuestGameMode()
{
	PlayerControllerClass = ABSNetPvpGuestController::StaticClass();
}

TSubclassOf<ABSPvpDirector> ABSNetPvpGuestGameMode::LeadClass() const { return ABSNetPvpGuestDirector::StaticClass(); }

bool ABSNetPvpGuestGameMode::TakeLeave(bool bToHome) { return BSNetPvpGameModeImpl::Leave(this, bToHome); }

void ABSNetPvpGuestController::BeginPlay()
{
	Super::BeginPlay();
	// Inscrit après le guet des touches du parent, qui doit les voir toutes
	Taker = MakeShared<FBSPvpKeyTaker>(this, true);
	if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().RegisterInputPreProcessor(Taker); }
}

void ABSNetPvpGuestController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Taker.IsValid() && FSlateApplication::IsInitialized()) { FSlateApplication::Get().UnregisterInputPreProcessor(Taker); }
	Taker.Reset();
	Super::EndPlay(EndPlayReason);
}

bool ABSNetPvpGuestController::MayPlay() const
{
	const ABSPvpHud* Screen = GetHUD<ABSPvpHud>();
	return Super::MayPlay() && !(Screen && Screen->IsEndOpen());
}
