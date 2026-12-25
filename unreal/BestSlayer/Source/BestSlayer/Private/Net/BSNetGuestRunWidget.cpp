#include "Net/BSNetGuestRunWidget.h"

#include "../UI/Menus/BSMenuSlateCanvas.h"
#include "BSNetOfferCards.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/BSHearth.h"
#include "Core/BSInputBinder.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hub/BSForgeSubsystem.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetGuestGameMode.h"
#include "Net/BSNetGuestHud.h"
#include "Net/BSNetGuestWorld.h"
#include "Net/BSNetSubsystem.h"
#include "Tutorial/BSTutorialKeys.h"
#include "Tutorial/BSTutorialModel.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Hud/BSRunHudFill.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuSeed.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuWidget.h"
#include "Core/BSLangue.h"

namespace BSNetGuestRunImpl
{
	/** Mêmes repères que le HUD de la partie seule (BSRunHudWidget.cpp). */
	constexpr float FoeFarM = 32.f;
	constexpr float FoeNearM = 9.f;
	constexpr float FoeSmallest = 0.6f;
	constexpr float FoeLiftCm = 28.f;
	constexpr float DownBeforeOffersS = 0.8f;
	constexpr float SheetFadeS = 0.12f;
	constexpr float SheetRefreshS = 0.2f;

	FBSMenuColor Tint(const FLinearColor& C)
	{
		const FColor S = C.ToFColorSRGB();
		return FBSMenuColor{static_cast<float>(S.R) / 255.f, static_cast<float>(S.G) / 255.f, static_cast<float>(S.B) / 255.f, 1.f};
	}

	FString KeyOf(const TCHAR* Action, bool bPad)
	{
		const UBSSettingsSubsystem* Keys = UBSSettingsSubsystem::Get();
		return Keys != nullptr ? Keys->KeyLabel(Action, bPad) : FString();
	}
}

void UBSNetGuestRunWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

FBSNetGuestWorld* UBSNetGuestRunWidget::Guest() const
{
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	FBSNetGuestWorld* World = Net ? Net->GetGuestWorld() : nullptr;
	return World && World->IsAttached() ? World : nullptr;
}

void UBSNetGuestRunWidget::Setup(UBSNetGuestHudWidget* InMain, UBSOfferScreenWidget* InOffer, UBSMenuTextures* InTextures)
{
	Main = InMain;
	Offer = InOffer;
	Textures = InTextures;
	LoadData();
	const TWeakObjectPtr<UBSNetGuestRunWidget> Self(this);
	if (InOffer)
	{
		InOffer->ShareTextures(InTextures);
		InOffer->OnCardsNeeded.AddUObject(this, &UBSNetGuestRunWidget::HandleCardsNeeded);
		InOffer->OnCardChosen.AddDynamic(this, &UBSNetGuestRunWidget::HandleChosen);
		InOffer->OnOpenChanged.AddDynamic(this, &UBSNetGuestRunWidget::HandleOpen);
		InOffer->DescribeCards = [Self](TArray<FBSRunOfferExtra>& OutExtras, int32& OutRerolls)
		{
			if (UBSNetGuestRunWidget* W = Self.Get()) { W->DescribeCards(OutExtras, OutRerolls); }
		};
		InOffer->AskReroll = [Self]()
		{
			const UBSNetGuestRunWidget* W = Self.Get();
			FBSNetGuestWorld* World = W ? W->Guest() : nullptr;
			const FBSNetSlotState* State = World ? World->GetSlotState() : nullptr;
			if (!State || RerollsFor(*World) <= 0 || World->IsAsking()) { return false; }
			World->AskReroll(); // les nouvelles cartes arrivent avec la réponse de l'hôte
			return true;
		};
	}
	if (UBSMenuSubsystem* Menus = GetWorld() ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr)
	{
		Menus->DescribeBuild = [Self](FBSMenuRun& Out)
		{
			if (UBSNetGuestRunWidget* W = Self.Get()) { W->DescribeBuild(Out); }
		};
	}
}

void UBSNetGuestRunWidget::LoadData()
{
	TArray<FString> Errors;
	BSMenuDataLoader::LoadFiles(Files, Errors);
	BSMenuCatalog::Build(Files, FBSMenuAvailability(), Catalog, Errors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), CardArt, Errors);
	if (BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors)) { Forms.Load(Loot, Errors); }
	FBSFlatJson Rules;
	BSFlatJsonLoader::LoadDataFile(TEXT("progression.json"), Rules, Errors);
	for (const FString& E : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("HUD de l'invité : %s"), *E); }
	if (Textures)
	{
		// Le tableau des joueurs s'ouvre en plein combat : ses images se lisent dès maintenant, hors du fil de jeu
		for (const auto& Known : Catalog.Heroes) { Textures->LoadAhead(Known.Art); Textures->LoadAhead(Known.Cut); }
		Textures->LoadAhead(BSMenuDraw::MatterFiles());
	}
	FBSRunHudTuning T;
	T.FeedMax = Files.Hud.IntOr(TEXT("pickup_feed.max_lines"), T.FeedMax);
	T.FeedLifeS = Files.Hud.NumberOr(TEXT("pickup_feed.life_s"), T.FeedLifeS);
	T.FeedFadeS = Files.Hud.NumberOr(TEXT("pickup_feed.fade_s"), T.FeedFadeS);
	T.InsistFrom = Rules.IntOr(TEXT("offer_band.insistent_from"), T.InsistFrom);
	T.InsistEveryS = Rules.NumberOr(TEXT("offer_band.insistent_pulse_every"), T.InsistEveryS);
	if (const UBSNetGuestHudWidget* M = Main.Get())
	{
		const FBSRunHudGaugeLayout L = M->GaugeLayout();
		T.Left = L.Left;
		T.BarW = L.BarW;
		T.BarTop = L.BarTop;
	}
	Board.Configure(T, Catalog.Texts);
	BSTutorial::SetKeySource([](const FString& Action, bool bPad)
	{
		const UBSSettingsSubsystem* Kept = UBSSettingsSubsystem::Get();
		return Kept != nullptr ? BSTutorialKeys::Label(Kept->GetStore().GetBindings(), Kept->GetKnownLayout(), Action, bPad) : FString();
	});
	const FBSMenuProfile Known = BSMenuDataLoader::LoadProfile();
	const UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	if (Known.Games < Files.Hud.IntOr(TEXT("first_offers.max_matches"), 0) && Kept != nullptr && !Kept->GetStore().IsGuideSeen("cartes"))
	{
		First.Openings = Files.Hud.IntOr(TEXT("first_offers.openings"), 0);
		First.CalmS = Files.Hud.NumberOr(TEXT("first_offers.calm_s"), First.CalmS);
	}
	// Aide des touches des premières parties, comme chez l'hôte
	if (Known.Games < Files.Hud.IntOr(TEXT("controls_hint.max_matches"), 3)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("tutorial.json"), Lessons, Errors))
	{
		Board.ShowKeys(Files.Hud.NumberOr(TEXT("controls_hint.show_s"), 25.f), Files.Hud.NumberOr(TEXT("controls_hint.fade_s"), 0.6f), Files.Hud.NumberOr(TEXT("controls_hint.top_px"), 96.f));
	}
}

const FBSRunHudStatBook& UBSNetGuestRunWidget::BookOf(FBSNetGuestWorld& World)
{
	const FString& Hero = World.GetMine().HeroId;
	const int32 At = BSMenuCatalog::HeroIds().Find(Hero);
	const FBSProgressionData* Data = World.GetProgression();
	const bool bOtherLangue = BookLangue != BSLangue::Revision();
	if (bOtherLangue)
	{
		BookLangue = BSLangue::Revision();
		TArray<FString> Unused;
		BSMenuCatalog::Build(Files, FBSMenuAvailability(), Catalog, Unused);
	}
	if (Data && (bOtherLangue || Book.HeroId() != Hero) && Files.Heroes.IsValidIndex(At))
	{
		Book.Load(Hero, Files.Heroes[At], Data->Stats, Data->Xp.PickupRadiusM, Catalog.Texts);
		if (Textures) { Textures->LoadAhead(BSRunHudArt::AllEmblems(CardArt, &Loot, BSRunHudArt::EFor::Run, Hero)); }
	}
	// L'hôte peut envoyer ses mutateurs après le héros, ou en changer d'une partie à l'autre
	if (Textures && BSRunHudFill::RulesMoved(World.GetMutators(), SeenRules))
	{
		for (const FBSRunHudMutator& Rule : BSRunHudFill::Active(World.GetMutators(), CardArt)) { Textures->LoadAhead(Rule.Emblem); }
	}
	return Book;
}

// --- Cartes --------------------------------------------------------------------------------------------------------------

void UBSNetGuestRunWidget::HandleCardsNeeded(EBSOfferKind Kind, int32 Level)
{
	bCardsWanted = true;
	ShownOffer.Clear();
	// L'écran vient d'ouvrir ce rang : plus rien ne passe devant. Avant, un boss passe devant, dans sa file comme ici
	FBSNetGuestWorld* World = Guest();
	if (!World) { return; }
	const int32 Next = BSNetGuestScreens::NextOffer(World->GetBoard().Offers, World->GetAskedOffer());
	World->PinOffer(Next);
	// Une carte refusée revient en fin de file ici, mais en tête chez l'hôte : le titre suit l'offre montrée, pas la file
	const FBSNetOffer* Shows = World->GetBoard().Offers.FindByPredicate([Next](const FBSNetOffer& O) { return O.Id == Next; });
	if (Shows && Offer.IsValid()) { Offer->Retitle(Shows->bBoss, Shows->Level); }
}

void UBSNetGuestRunWidget::HandleOpen(bool bOpen)
{
	if (bOpen) { return; }
	const bool bTell = ShownOffer.Close();
	if (FBSNetGuestWorld* World = Guest())
	{
		if (bTell) { World->TellOfferShown(false); }
		World->PinOffer(0);
	}
	Queued.Reset();
	bCardsWanted = false;
	Shown.Reset();
	if (ABSNetGuestController* PC = Cast<ABSNetGuestController>(GetOwningPlayer())) { PC->ResumeGuestKeys(); }
}

void UBSNetGuestRunWidget::HandleChosen(const FString& CardId, int32 Index)
{
	Queued.Remove(ShownOffer.GetId()); // refusée, elle reviendra
	FBSNetGuestWorld* World = Guest();
	// L'offre de tête a pu changer depuis l'affichage : ne jamais prendre une carte que le joueur n'a pas vue
	const TArray<FBSNetOffer>* Offers = World ? &World->GetBoard().Offers : nullptr;
	if (Offers && Offers->Num() > 0 && (*Offers)[0].Id == ShownOffer.GetId() && (*Offers)[0].Cards.IsValidIndex(Index) && (*Offers)[0].Cards[Index].Id == CardId)
	{
		World->ChooseCard(Index);
	}
	if (World) { World->PinOffer(0); } // la suivante se range quand l'écran l'ouvre (HandleCardsNeeded)
	ShownOffer.Clear();
}

void UBSNetGuestRunWidget::ShowCards(FBSNetGuestWorld& World)
{
	const FBSNetOffer& Oldest = World.GetBoard().Offers[0];
	const bool bNew = ShownOffer.Show(Oldest.Id);
	bCardsWanted = false;
	Shown.Reset();
	TArray<FBSOfferCard> Cards;
	for (const FBSNetCard& Card : Oldest.Cards)
	{
		Shown.Add(World.ItemOf(Card));
		Cards.Add(BSNetOfferCards::CardOf(Shown.Last(), World.GetMine()));
	}
	Offer->Retitle(Oldest.bBoss, Oldest.Level);
	Offer->SetCards(Cards);
	if (bNew) { World.TellOfferShown(true); }
}

void UBSNetGuestRunWidget::WatchOffers(FBSNetGuestWorld& World, const ABSNetGuestController& PC, float Dt)
{
	UBSOfferScreenWidget* Cards = Offer.Get();
	if (!Cards) { return; }
	const FBSNetGuestBoard& Now = World.GetBoard();
	const UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>();
	const UBSMatchHeroRig* Rig = World.GetRig();
	const bool bDown = Rig && Rig->IsDead();
	DownFor = bDown ? DownFor + Dt : 0.f;
	if (Now.bEnded)
	{
		if (Cards->IsOfferOpen()) { Cards->ClearOffers(); }
		return;
	}
	const int32 Waiting = Now.Offers.Num() - (World.IsAsking() ? 1 : 0);
	if (Waiting <= 0) { bOpenOwed = false; }
	else if (bDown) { bOpenOwed = true; }
	if (Cards->IsOfferOpen())
	{
		if (bCardsWanted)
		{
			// L'hôte répond au choix précédent avant de montrer le suivant ; plus rien à montrer : la main revient au jeu
			if (Waiting > 0 && !World.IsAsking()) { ShowCards(World); }
			else if (Now.Offers.Num() == 0) { Queued.Reset(); bCardsWanted = false; Cards->SkipOffer(); }
		}
		else if (ShownOffer.GetId() != 0 && SeenStamp != Now.OffersStamp)
		{
			if (Now.Offers.Num() == 0) { Cards->ClearOffers(); }
			else if (Now.Offers[0].Id != ShownOffer.GetId()) { ShowCards(World); }
			else
			{
				// Relance : mêmes offre et rang, autres cartes
				bool bSame = Now.Offers[0].Cards.Num() == Shown.Num();
				for (int32 I = 0; bSame && I < Shown.Num(); ++I) { bSame = Now.Offers[0].Cards[I].Id == Shown[I].Id; }
				if (!bSame) { ShowCards(World); }
			}
		}
		SeenStamp = Now.OffersStamp;
	}
	else { SeenStamp = Now.OffersStamp; }
	const int32 Asked = World.GetAskedOffer();
	const bool bFresh = Now.Offers.ContainsByPredicate([this, Asked](const FBSNetOffer& O) { return O.Id != Asked && !Queued.Contains(O.Id); });
	const bool bReserve = Main.IsValid() && Main->WantsOfferReserve();
	const bool bCalm = (Now.Phase == EBSMatchPhase::Prep || Now.Phase == EBSMatchPhase::Break) && !bDown && !(Menus && Menus->IsMenuOpen());
	const FBSRunFirstOffers::EBeat Beat = bReserve ? First.Tick(Dt, Waiting, Cards->IsOfferOpen(), bCalm) : FBSRunFirstOffers::EBeat::None;
	if (Beat == FBSRunFirstOffers::EBeat::Explain)
	{
		World.TellPlayer(BS_N("Ta réserve"), BSTutorial::ReservePhrase(PC.IsOnGamepad()));
		if (UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get()) { Kept->GetStore().MarkGuideSeen("cartes"); }
	}
	if (!bFresh || (Menus && Menus->IsMenuOpen())) { return; }
	const bool bAsked = UBSInputBinder::WasJustPressed(PC, TEXT("open_offer"));
	const bool bAfterFall = bOpenOwed && (DownFor > BSNetGuestRunImpl::DownBeforeOffersS || !bDown);
	if (bReserve && !bAsked && !bAfterFall && Beat != FBSRunFirstOffers::EBeat::Open && !Cards->IsOfferOpen()) { return; }
	const ABSBossBase* Entering = World.GetBoss();
	if (Entering && Entering->GetBossState() == EBSBossState::Intro && !bAsked && !Cards->IsOfferOpen()) { return; } // comme chez l'hôte : aucune carte sur l'entrée du boss
	bOpenOwed = false;
	if (!Cards->IsOfferOpen()) { World.PinOffer(BSNetGuestScreens::NextOffer(Now.Offers, Asked)); }
	for (int32 I = 0; I < Now.Offers.Num(); ++I)
	{
		const FBSNetOffer& O = Now.Offers[I];
		if (O.Id == Asked || Queued.Contains(O.Id)) { continue; }
		Queued.Add(O.Id);
		if (O.bBoss) { Cards->EnqueueBossOffer(); }
		else { Cards->EnqueueLevelOffer(O.Level); }
	}
}

int32 UBSNetGuestRunWidget::RerollsFor(const FBSNetGuestWorld& World)
{
	const FBSNetSlotState* State = World.GetSlotState();
	const TArray<FBSNetOffer>& Offers = World.GetBoard().Offers;
	if (!State) { return 0; }
	return Offers.Num() > 0 && Offers[0].bBoss ? State->BossRerolls : State->RerollsLeft; // les bonus ne relancent pas un boss
}

void UBSNetGuestRunWidget::DescribeCards(TArray<FBSRunOfferExtra>& Out, int32& OutRerolls)
{
	FBSNetGuestWorld* World = Guest();
	const FBSProgressionData* Data = World ? World->GetProgression() : nullptr;
	if (!Data) { return; }
	if (World->GetSlotState()) { OutRerolls = RerollsFor(*World); }
	const FBSRunHudStatBook& Now = BookOf(*World);
	UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	const bool bHidden = World->GetMutators().HasHook(TEXT("offer_face_down"));
	for (const FBSItemDef& Def : Shown)
	{
		Out.Add(BSRunHudFill::Extra(World->GetMine(), Def, CardArt, Now, Data->Stats, Forms, World->GetMine().Stats));
		Out.Last().bNew = Kept && BSHearth::IsNew("carte", BSSaveJson::ToUtf8(Def.Id), Kept->GetStore().Get());
		if (Kept) { Kept->GetStore().KeepPromise(BSSaveJson::ToUtf8(Def.Id)); } // montrée : la Veilleuse ne la doit plus
		Out.Last().bFaceDown = bHidden && Out.Num() > 1; // comme chez l'hôte : la première se montre toujours
	}
}

// --- Vues ----------------------------------------------------------------------------------------------------------------

void UBSNetGuestRunWidget::DescribeBuild(FBSMenuRun& Out)
{
	FBSNetGuestWorld* World = Guest();
	const FBSProgressionData* Data = World ? World->GetProgression() : nullptr;
	const FBSPlayerProgress* Mine = Data ? &World->GetMine() : nullptr;
	if (!Mine || !Mine->Stats) { return; }
	const TArray<FBSRunHudStatRow> Rows = BookOf(*World).Rows(*Mine->Stats, BSRunHudFill::Sources(Mine->Picked, World->GetMutators(), Forms), Mine->Specials.Count(TEXT("twin_boomerang")));
	TArray<FBSRunHudMutator> Built = BSRunHudFill::Gained(*Mine->Stats, Data->Stats, Forms);
	BSRunHudFill::AddForge(Built, UBSForgeSubsystem::NotesIn(GetWorld()));
	BSRunHudFill::Pause(Out, Rows, Built, BSRunHudFill::Active(World->GetMutators(), CardArt));
	BSRunHudFill::MarkPause(Out, UBSForgeSubsystem::StateIn(GetWorld()));
}

void UBSNetGuestRunWidget::FillFoes(const FBSNetGuestWorld& World, const ABSNetGuestController& PC)
{
	using namespace BSNetGuestRunImpl;
	View.Foes.Reset();
	View.bFight = false;
	const APlayerCameraManager* Camera = PC.PlayerCameraManager;
	const FVector From = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
	const FRotator Facing = Camera ? Camera->GetCameraRotation() : FRotator::ZeroRotator;
	const float TanHalf = Camera ? FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f)) : 1.f;
	const float Aspect = BaseWidth / IBSMenuCanvas::Height;
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		ABSEnemyBase* Foe = *It;
		if (Foe->IsDead()) { continue; }
		View.bFight = true;
		if (!Camera || World.GetBoard().bEnded || Foe->GetMaxHealth() <= 0.f || !Foe->CanReceiveHeroHit()) { continue; }
		const UBSEliteComponent* Elite = Foe->FindComponentByClass<UBSEliteComponent>();
		const bool bElite = Elite && Elite->IsPromoted();
		if (bElite)
		{
			if (UTextRenderComponent* Old = Foe->FindComponentByClass<UTextRenderComponent>(); Old && Old->IsVisible()) { Old->SetVisibility(false); }
		}
		else if (Foe->GetHealth() >= Foe->GetMaxHealth() - 0.5f) { continue; }
		const FVector Head = Foe->GetActorLocation() + FVector(0.f, 0.f, Foe->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + FoeLiftCm);
		const FVector Seen = Facing.UnrotateVector(Head - From);
		const float FarM = static_cast<float>(Seen.Size()) / 100.f;
		if (Seen.X < 50.0 || (!bElite && FarM > FoeFarM)) { continue; }
		const float Deep = static_cast<float>(Seen.X) * TanHalf;
		const float X = 0.5f + 0.5f * static_cast<float>(Seen.Y) / Deep;
		const float Y = 0.5f - 0.5f * static_cast<float>(Seen.Z) * Aspect / Deep;
		if (X < 0.f || X > 1.f || Y < 0.f || Y > 1.f) { continue; }
		FBSRunHudFoe F;
		F.Key = Foe->GetUniqueID();
		F.X = X * BaseWidth;
		F.Y = Y * IBSMenuCanvas::Height;
		F.Health = FMath::Clamp(Foe->GetHealth() / Foe->GetMaxHealth(), 0.f, 1.f);
		F.Near = FMath::Clamp(FoeNearM / FMath::Max(FarM, 0.1f), FoeSmallest, 1.f);
		F.bElite = bElite;
		if (bElite)
		{
			F.Title = Elite->GetLabel();
			F.Tint = Tint(Elite->GetAffixColor());
		}
		View.Foes.Add(F);
	}
}

void UBSNetGuestRunWidget::FillView(FBSNetGuestWorld& World, const ABSNetGuestController& PC)
{
	const FBSPlayerProgress& Mine = World.GetMine();
	const FBSNetGuestBoard& Now = World.GetBoard();
	const FBSProgressionData* Data = World.GetProgression();
	const FBSNetSlotState* State = World.GetSlotState();
	BookOf(World); // le héros connu, ses cartes se lisent avant la première offre
	if (Mine.Picked.Num() < SeenPicked) { Board.Restart(); }
	if (Mine.Picked.Num() != SeenPicked)
	{
		for (int32 I = FMath::Max(SeenPicked, 0); SeenPicked >= 0 && I < Mine.Picked.Num(); ++I) { Board.PushItem(BSRunHudFill::Item(Mine.Picked[I], 1, CardArt)); }
		SeenPicked = Mine.Picked.Num();
		View.Items = BSRunHudFill::Items(Mine.Picked, CardArt);
	}
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
	{
		// L'invité aussi retrouve ses cartes en pause et au bilan
		const uint32 Sign = BSRunHudFill::SignOf(Mine.Picked);
		if (Sign != SentSign || Mine.Level != SentLevel)
		{
			SentSign = Sign;
			SentLevel = Mine.Level;
			Menus->SetBuild(Mine.Level, BSRunHudFill::Cards(Mine.Picked, CardArt));
		}
	}
	BSRunHudFill::MarkForge(View, UBSForgeSubsystem::StateIn(GetWorld()));
	View.Level = Mine.Level;
	View.XpShare = State && State->XpNeeded > 0 ? FMath::Clamp(static_cast<float>(State->Xp) / static_cast<float>(State->XpNeeded), 0.f, 1.f) : 0.f;
	if (Data) { View.Resources = BSRunHudFill::Resources(Mine.Wallet, Data->Wallet, {TEXT("gold")}, false); }
	View.Offers = Now.Offers.Num() - (World.IsAsking() ? 1 : 0);
	View.OfferKey = BSNetGuestRunImpl::KeyOf(TEXT("open_offer"), PC.IsOnGamepad());
	View.BossOffers = 0;
	for (int32 I = World.IsAsking() ? 1 : 0; I < Now.Offers.Num(); ++I) { View.BossOffers += Now.Offers[I].bBoss ? 1 : 0; }
	View.Rerolls = State ? State->RerollsLeft : -1;
	if (Now.OverflowXp > SeenOverflow) { Board.PushOverflow(Now.OverflowXp - SeenOverflow); }
	SeenOverflow = Now.OverflowXp;
	View.Keys.Reset();
	if (Now.bResumed) { Board.ShowKeys(0.f, 0.f, 0.f); } // revenu en plein combat : il connaît ses touches
	if (Board.KeysShown() > 0.f)
	{
		const bool bPad = PC.IsOnGamepad();
		View.Keys = BSRunHudFill::KeyRows(Lessons, Catalog.Texts, [bPad](const TArray<FString>& Actions) { return BSTutorial::KeyNames(Actions, bPad); });
	}
	View.bQuiet = Now.Shop.bOpen;
	if (const UBSNetGuestHudWidget* M = Main.Get())
	{
		const FBSRunHudGaugeLayout L = M->GaugeLayout();
		View.bReduceMotion = L.bReduceMotion;
		View.bPhotosensitive = L.bPhotosensitive;
	}
	View.Allies.Reset();
	for (const FBSNetMate& M : Now.Mates)
	{
		if (M.Slot == World.GetSetup().MySlot) { continue; }
		FBSRunHudAlly A;
		A.Slot = M.Slot;
		if (const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this)) { A.Name = Net->ChosenNameOf(M.Slot); }
		A.Level = FMath::Max(M.Level, 1);
		A.Offers = M.Offers;
		A.Color = BSRunHudFill::Hex(Files.Waves.TextOr(FBSFlatJson::Key(TEXT("revive.marker_colors"), (M.Slot - 1) % 4), TEXT("#eeeae0")));
		if (const FBSMenuHero* H = Catalog.Hero(M.HeroId))
		{
			A.Hero = H->Name;
			A.Art = H->Art;
			A.FaceUv = H->FaceUv;
			A.Ground = H->Ground;
		}
		A.State = M.bAway ? EBSRunHudAlly::Away : (!M.bDown ? EBSRunHudAlly::Up : (M.Revive > 0.f ? EBSRunHudAlly::Reviving : EBSRunHudAlly::Down));
		A.Health = M.bDown || M.MaxHealth <= 0.f ? 0.f : FMath::Clamp(M.Health / M.MaxHealth, 0.f, 1.f);
		A.Seconds = FMath::Max(M.Seconds, 0.f);
		A.Revive = M.Revive;
		View.Allies.Add(A);
	}
	FillFoes(World, PC);
}

void UBSNetGuestRunWidget::FillSheet(FBSNetGuestWorld& World, const ABSNetGuestController& PC)
{
	const FBSPlayerProgress& Mine = World.GetMine();
	const FBSProgressionData* Data = World.GetProgression();
	Sheet = FBSRunHudSheetView();
	if (const FBSMenuHero* H = Catalog.Hero(Mine.HeroId))
	{
		Sheet.HeroName = H->Name;
		Sheet.Role = H->Role;
		Sheet.Art = H->Art;
		Sheet.Cut = H->Cut;
		Sheet.FaceUv = H->FaceUv;
		Sheet.Ground = H->Ground;
		Sheet.Color = H->Color;
	}
	Sheet.Level = Mine.Level;
	Sheet.Xp = Mine.Xp;
	if (const FBSNetSlotState* State = World.GetSlotState())
	{
		Sheet.XpNeeded = State->XpNeeded;
		Sheet.Rerolls = State->RerollsLeft;
	}
	if (const UBSMatchHeroRig* Rig = World.GetRig())
	{
		Sheet.Health = Rig->GetHealth();
		Sheet.MaxHealth = Rig->GetMaxHealth();
	}
	Sheet.Mutators = BSRunHudFill::Active(World.GetMutators(), CardArt);
	Sheet.Seed = BSMenuSeed::Encode(World.GetSetup().Seed);
	Sheet.Items = View.Items;
	Sheet.Key = BSNetGuestRunImpl::KeyOf(TEXT("sheet"), PC.IsOnGamepad());
	if (Data && Mine.Stats)
	{
		Sheet.Resources = BSRunHudFill::Resources(Mine.Wallet, Data->Wallet, TArray<FString>(), true);
		Sheet.Forms = BSRunHudFill::Gained(*Mine.Stats, Data->Stats, Forms);
		BSRunHudFill::AddForge(Sheet.Forms, UBSForgeSubsystem::NotesIn(GetWorld()));
		Sheet.Stats = BookOf(World).Rows(*Mine.Stats, BSRunHudFill::Sources(Mine.Picked, World.GetMutators(), Forms), Mine.Specials.Count(TEXT("twin_boomerang")));
	}
}

void UBSNetGuestRunWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2f Size(MyGeometry.GetLocalSize());
	if (Size.Y > 1.f) { BaseWidth = Size.X / Size.Y * IBSMenuCanvas::Height; }
	const ABSNetGuestController* PC = Cast<ABSNetGuestController>(GetOwningPlayer());
	FBSNetGuestWorld* World = Guest();
	UBSNetGuestHudWidget* M = Main.Get();
	bLive = M && PC && World && World->GetBoard().bRunning;
	if (!bLive)
	{
		SheetShown = 0.f;
		if (M) { M->SetCovered(0.f); }
		if (Offer.IsValid() && Offer->IsOfferOpen()) { Offer->ClearOffers(); } // session perdue pendant un choix
		return;
	}
	const FBSProgressionData* Data = bIconsRead ? nullptr : World->GetProgression();
	if (Data && Textures)
	{
		// Icônes de ressources lues au départ : la première ramassée ne coûte rien en plein combat
		bIconsRead = true;
		for (const FBSResourceDef& R : Data->Wallet.Resources)
		{
			if (!R.Icon.IsEmpty()) { Textures->Find(FString(TEXT("astral/")) + R.Icon + TEXT(".png")); }
		}
	}
	WatchOffers(*World, *PC, InDeltaTime);
	FillView(*World, *PC);
	Board.Update(View, InDeltaTime);
	if (World->GetBoard().bEnded || M->RunAlpha() <= 0.f) { SheetKey.Close(); }
	const bool bSheet = SheetKey.Read(UBSInputBinder::IsDown(*PC, TEXT("sheet")), UBSSettingsSubsystem::Current().bHoldToggle) && !World->GetBoard().bEnded && M->RunAlpha() > 0.f && !(Offer.IsValid() && Offer->IsOfferOpen());
	const float Was = SheetShown;
	SheetShown = FMath::FInterpConstantTo(SheetShown, bSheet ? 1.f : 0.f, InDeltaTime, 1.f / BSNetGuestRunImpl::SheetFadeS);
	SheetWait -= InDeltaTime;
	if (SheetShown > 0.f && (Was <= 0.f || SheetWait <= 0.f))
	{
		SheetWait = BSNetGuestRunImpl::SheetRefreshS;
		FillSheet(*World, *PC);
	}
	M->SetCovered(SheetShown);
	Board.SetCalm(M->CalmAlpha(), M->StillAlpha());
}

int32 UBSNetGuestRunWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UBSNetGuestHudWidget* M = Main.Get();
	if (!bLive || !M || !Textures) { return Base; }
	FBSMenuSlateCanvas Canvas(OutDrawElements, Base, AllottedGeometry, Textures);
	const FBSComfort Comfort = BSComfort::Get();
	if (const float Alpha = M->RunAlpha(); Alpha > 0.01f)
	{
		Board.PaintFoes(Canvas, Alpha);
		FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, BoardFit, [&](IBSMenuCanvas& C) { Board.Paint(C, Alpha, M->GetHudScale()); });
	}
	if (SheetShown > 0.01f)
	{
		FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, SheetFit, [&](IBSMenuCanvas& C) { BSRunHudSheet::Paint(C, Sheet, SheetShown, View.bReduceMotion); });
	}
	return Canvas.LastLayer();
}
