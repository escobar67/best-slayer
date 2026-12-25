// ABSMatchDirector : « Ton bourreau », ton dernier tueur, qui revient avec une de tes cartes (règle : Core/BSNemesis.h).

#include "BestSlayer.h"
#include "Game/BSAutoPilot.h"
#include "Core/BSProfileSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSNemesisFx.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Enemies/BSNemesisLines.h"
#include "Engine/World.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Progression/BSLootOffer.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSWaveWorld.h"

namespace BSMatchNemesisDetail
{
	const FName Overlay(TEXT("bourreau"));
	constexpr int32 LocalSlot = 1;
	/** Le temps de lire son nom et celui de la carte (s). */
	constexpr double ArriveS = 3.2;
	// Cuivre du danger, or de la récompense : jamais les couleurs des attaques
	const FLinearColor Threat = FLinearColor(FColor(200, 145, 90));
	const FLinearColor Reward = FLinearColor(FColor(255, 201, 60));

	/** Hauteur du corps au-dessus des pieds (cm), grandi par l'Élite ; sans modèle, celle de la capsule. */
	double TallOf(const ABSEnemyBase& Enemy)
	{
		const UBSEliteComponent* Elite = Enemy.FindComponentByClass<UBSEliteComponent>();
		const double Model = static_cast<double>(Enemy.GetModelTopCm() * (Elite ? Elite->GetBodyScale() : 1.f));
		return FMath::Max(Model, 2.0 * static_cast<double>(Enemy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}

	/** D'où compter la hauteur de la carte : au-dessus des trophées et de l'étiquette d'un Élite. */
	FVector CardFrom(const ABSEnemyBase& Enemy)
	{
		const UBSEliteComponent* Elite = Enemy.FindComponentByClass<UBSEliteComponent>();
		return Enemy.GetFeet() + FVector(0.0, 0.0, FMath::Max(TallOf(Enemy), Elite ? Elite->GetCardFromCm() : 0.0));
	}
}

FLinearColor ABSMatchDirector::NemesisCardTint() const
{
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FString Rarity = Run->GetFlow().GetNemesis().Rarity;
	const FBSRarityDef* Def = P ? P->GetData().Items.Rarities.FindByPredicate([&Rarity](const FBSRarityDef& One) { return One.Id == Rarity; }) : nullptr;
	return Def ? FLinearColor::FromSRGBColor(FColor::FromHex(Def->Color)) : BSNemesisFx::PlainTint();
}

void ABSMatchDirector::StartNemesis()
{
	// Seul, hors essais du bot : à plusieurs, personne n'a le même bourreau
	const UBSProfileSubsystem* Profile = !bTeamPlay && !ABSAutoPilot::Requested() ? UBSProfileSubsystem::Get() : nullptr;
	if (bResume || Profile == nullptr) { return; }
	FBSNemesisPlan Plan;
	if (bSeedAsked)
	{
		// Graine saisie : la partie reste celle qu'on partage, et y mourir ne change rien
		Plan.bOffBook = true;
		Run->SetNemesis(Plan);
		return;
	}
	Plan = Profile->GetStore().NemesisPlan();
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	if (Plan.IsWaiting() && P && P->GetData().Items.Find(Plan.Card) && BSWaveWorld::SpawnableTypes().Contains(Plan.TypeId)) { Run->SetNemesis(Plan); }
}

void ABSMatchDirector::MeetNemesis(ABSEnemyBase& Enemy)
{
	const FBSNemesisPlan& Plan = Run->GetFlow().GetNemesis();
	Say(BSNemesisLines::ArrivesTitle(), BSNemesisLines::Arrives(Plan), BSMatchNemesisDetail::Threat, true, EBSAnnounce::Event, BSMatchNemesisDetail::ArriveS);
	Sound(TEXT("bourreau.arrive"), Enemy.GetActorLocation());
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	if (!Vfx) { return; }
	Vfx->SetOverlay(BSMatchNemesisDetail::Overlay, [WeakEnemy = TWeakObjectPtr<ABSEnemyBase>(&Enemy), Tint = NemesisCardTint(), Ref = Vfx->GetEnergyRef()](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		// Sous terre, parti ou mort : la carte ne flotte pas toute seule
		const ABSEnemyBase* Self = WeakEnemy.Get();
		if (!Self || Self->IsDead() || Self->HasLeft() || Self->IsInvulnerableNow()) { return; }
		const BSEnemyFx::FView View{Camera, static_cast<float>(Self->GetWorld()->GetTimeSeconds()), Ref};
		const FVector Feet = Self->GetFeet();
		const double Tall = BSMatchNemesisDetail::TallOf(*Self);
		const FVector At = BSNemesisFx::Aloft(BSMatchNemesisDetail::CardFrom(*Self), Self->GetVelocity(), View.TimeS);
		BSNemesisFx::Held(Glow, Dust, At, Feet + FVector(0.0, 0.0, Tall * 0.72) + Self->GetActorRightVector() * 28.0, Tint, View);
	});
}

void ABSMatchDirector::AvengeOnNemesis(const ABSEnemyBase& Enemy)
{
	const FBSNemesisPlan Plan = Run->GetFlow().GetNemesis();
	if (!Run->AvengeNemesis()) { return; }
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get()) { Profile->DuringPlay([&Plan](FBSProfileStore& Store) { Store.AvengeNemesis(Plan); }); }
	const FBSRunProgression* P = Progress.IsValid() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Mine = P ? P->Player(BSMatchNemesisDetail::LocalSlot) : nullptr;
	const FBSItemDef* Card = P ? P->GetData().Items.Find(Plan.Card) : nullptr;
	const bool bMaxed = Mine && Card && BSLootOffer::IsMaxed(*Card, Mine->Inventory);
	Say(BSNemesisLines::AvengedTitle(), BSNemesisLines::Avenged(Plan, bMaxed), BSMatchNemesisDetail::Reward, true, EBSAnnounce::Event, BSMatchNemesisDetail::ArriveS);
	Sound(TEXT("bourreau.revanche"), Enemy.GetActorLocation());
	NemesisOffer.Card = Plan.Card;
	NemesisOffer.MinRarity = Plan.Rarity;
	NemesisIn = BSNemesisFx::FlightS;
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	const AActor* Hero = Rig.IsValid() ? Rig->GetOwner() : nullptr;
	if (!Vfx || !Hero) { return; }
	const FVector From = BSMatchNemesisDetail::CardFrom(Enemy) + FVector(0.0, 0.0, static_cast<double>(BSNemesisFx::LiftCm));
	Vfx->SetOverlay(BSMatchNemesisDetail::Overlay, [WeakHero = TWeakObjectPtr<const AActor>(Hero), From, Tint = NemesisCardTint(), Ref = Vfx->GetEnergyRef(), Born = GetWorld()->GetTimeSeconds()](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		const AActor* To = WeakHero.Get();
		if (!To) { return; }
		const double Now = To->GetWorld()->GetTimeSeconds();
		BSNemesisFx::Freed(Glow, Dust, From, To->GetActorLocation() + FVector(0.0, 0.0, 25.0), static_cast<float>(Now - Born), Tint, BSEnemyFx::FView{Camera, static_cast<float>(Now), Ref});
	});
}

void ABSMatchDirector::LoseNemesis(const ABSEnemyBase& Enemy)
{
	const FBSNemesisPlan& Plan = Run->GetFlow().GetNemesis();
	if (Plan.Stage != EBSNemesisStage::Out) { return; }
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this)) { Vfx->SetOverlay(BSMatchNemesisDetail::Overlay, nullptr); }
	Say(BSNemesisLines::ArrivesTitle(), BSNemesisLines::Escapes(Plan), BSMatchNemesisDetail::Threat, true, EBSAnnounce::Event, BSMatchNemesisDetail::ArriveS);
	Sound(TEXT("bourreau.fuite"), Enemy.GetActorLocation());
}

void ABSMatchDirector::TickNemesis(float DeltaSeconds)
{
	if (NemesisOffer.Card.IsEmpty()) { return; }
	NemesisIn -= DeltaSeconds;
	// La carte touche le héros, puis l'offre s'ouvre ; un boss qui entre ou qui tombe garde l'écran pour lui
	if (NemesisIn > 0.f || HeldOffers.Num() > 0 || bEntrance) { return; }
	const FBSRunOfferSave Due = NemesisOffer;
	NemesisOffer = FBSRunOfferSave();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this)) { Vfx->SetOverlay(BSMatchNemesisDetail::Overlay, nullptr); }
	if (UBSProgressionSubsystem* P = Progress.Get()) { P->OpenReward(BSMatchNemesisDetail::LocalSlot, Due.MinRarity, Due.Card); }
}

bool ABSMatchDirector::WasStruckByNemesis() const
{
	return Rig.IsValid() && Rig->WasStruckByNemesis() && IsRunning() && Run->GetFlow().GetNemesis().Stage == EBSNemesisStage::Out;
}
