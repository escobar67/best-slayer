#include "UI/Hud/BSRunHudWidget.h"
#include "Core/BSLangue.h"

#include "Core/BSHearth.h"
#include "Core/BSInputBinder.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSettingsSubsystem.h"
#include "../Menus/BSMenuSlateCanvas.h"
#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hub/BSForgeSubsystem.h"
#include "InputCoreTypes.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPlayerController.h"
#include "Net/BSNetSubsystem.h"
#include "Progression/BSProgressionSubsystem.h"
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

namespace BSRunHudWidgetDetail
{
	/** Barres de vie : au-delà, un ennemi ordinaire n'est plus une menace à lire (m). */
	constexpr float FoeFarM = 32.f;
	/** Distance où la barre a sa pleine taille (m), et plus petite échelle. */
	constexpr float FoeNearM = 9.f;
	constexpr float FoeSmallest = 0.6f;
	/** Écart entre la tête et la barre (cm). */
	constexpr float FoeLiftCm = 28.f;
	/** On voit le héros tomber avant que ses offres s'ouvrent (s). */
	constexpr float DownBeforeOffersS = 0.8f;
	constexpr float SheetFadeS = 0.12f;
	constexpr float SheetRefreshS = 0.2f;

	FBSMenuColor Tint(const FLinearColor& C)
	{
		const FColor S = C.ToFColorSRGB();
		return FBSMenuColor{static_cast<float>(S.R) / 255.f, static_cast<float>(S.G) / 255.f, static_cast<float>(S.B) / 255.f, 1.f};
	}
}

void UBSRunHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSRunHudWidget::Setup(UBSMatchHudWidget* InMain, UBSOfferScreenWidget* InOffer, UBSMenuTextures* InTextures)
{
	Main = InMain;
	Offer = InOffer;
	Textures = InTextures;
	LoadData();
	if (InOffer)
	{
		InOffer->ShareTextures(InTextures);
		const TWeakObjectPtr<UBSRunHudWidget> Self(this);
		InOffer->DescribeCards = [Self](TArray<FBSRunOfferExtra>& OutExtras, int32& OutRerolls)
		{
			if (UBSRunHudWidget* W = Self.Get()) { W->DescribeCards(OutExtras, OutRerolls); }
		};
		InOffer->AskReroll = [Self]()
		{
			UBSRunHudWidget* W = Self.Get();
			UBSProgressionSubsystem* P = W ? W->Heard.Get() : nullptr;
			return P && P->RerollShownOffer();
		};
	}
}

void UBSRunHudWidget::LoadData()
{
	TArray<FString> Errors;
	BSMenuDataLoader::LoadFiles(Files, Errors);
	BSMenuCatalog::Build(Files, FBSMenuAvailability(), Catalog, Errors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), CardArt, Errors);
	if (BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors)) { Forms.Load(Loot, Errors); }
	FBSFlatJson Rules;
	BSFlatJsonLoader::LoadDataFile(TEXT("progression.json"), Rules, Errors);
	FBSFlatJson Feel;
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feel, Errors);
	for (const FString& E : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("HUD de progression : %s"), *E); }
	if (Textures)
	{
		// Le tableau des joueurs s'ouvre en plein combat : ses images se lisent dès maintenant, hors du fil de jeu
		for (const TCHAR* Stone : {TEXT("pierre"), TEXT("fissures")}) { Textures->LoadAhead(FString(TEXT("../../unreal/BestSlayer/Data/forge/")) + Stone + TEXT(".png")); }
		for (const auto& Known : Catalog.Heroes) { Textures->LoadAhead(Known.Art); Textures->LoadAhead(Known.Cut); }
		Textures->LoadAhead(BSMenuDraw::MatterFiles());
	}

	FBSRunHudTuning T;
	T.FeedMax = Files.Hud.IntOr(TEXT("pickup_feed.max_lines"), T.FeedMax);
	T.FeedLifeS = Files.Hud.NumberOr(TEXT("pickup_feed.life_s"), T.FeedLifeS);
	T.FeedFadeS = Files.Hud.NumberOr(TEXT("pickup_feed.fade_s"), T.FeedFadeS);
	const bool bClear = Feel.BoolOr(TEXT("hero_readability.enabled"), true);
	T.HeroMarginPx = Feel.NumberOr(TEXT("hero_readability.bars.hero_margin_px"), T.HeroMarginPx);
	T.FoeFaded = bClear ? Feel.NumberOr(TEXT("hero_readability.bars.faded_alpha"), T.FoeFaded) : 1.f;
	T.FoeFadePerS = Feel.NumberOr(TEXT("hero_readability.bars.fade_per_s"), T.FoeFadePerS);
	HeroTallM = Feel.NumberOr(TEXT("hero_readability.hero.height_m"), HeroTallM);
	HeroWideM = Feel.NumberOr(TEXT("hero_readability.hero.width_m"), HeroWideM);
	T.InsistFrom = Rules.IntOr(TEXT("offer_band.insistent_from"), T.InsistFrom);
	T.InsistEveryS = Rules.NumberOr(TEXT("offer_band.insistent_pulse_every"), T.InsistEveryS);
	if (const UBSMatchHudWidget* M = Main.Get())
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
	// Aide des touches des premières parties ; le tutoriel ne compte pas
	if (Known.Games < Files.Hud.IntOr(TEXT("controls_hint.max_matches"), 3)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("tutorial.json"), Lessons, Errors))
	{
		Board.ShowKeys(Files.Hud.NumberOr(TEXT("controls_hint.show_s"), 25.f), Files.Hud.NumberOr(TEXT("controls_hint.fade_s"), 0.6f), Files.Hud.NumberOr(TEXT("controls_hint.top_px"), 96.f));
	}
}

void UBSRunHudWidget::Listen(UBSProgressionSubsystem& Progress)
{
	if (Heard.Get() == &Progress)
	{
		return;
	}
	Heard = &Progress;
	Progress.OnItemTaken.AddUObject(this, &UBSRunHudWidget::HandleItemTaken);
	Progress.OnResourceGained.AddUObject(this, &UBSRunHudWidget::HandleResourceGained);
	if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
	{
		const TWeakObjectPtr<UBSRunHudWidget> Self(this);
		Menus->DescribeBuild = [Self](FBSMenuRun& Out)
		{
			if (UBSRunHudWidget* W = Self.Get()) { W->DescribeBuild(Out); }
		};
	}
	if (Textures)
	{
		// Icônes de ressources lues maintenant : la première ramassée ne coûte rien en plein combat
		for (const FBSResourceDef& R : Progress.GetData().Wallet.Resources)
		{
			if (!R.Icon.IsEmpty()) { Textures->Find(FString(TEXT("astral/")) + R.Icon + TEXT(".png")); }
		}
	}
}

void UBSRunHudWidget::HandleItemTaken(int32 PlayerSlot, const FBSItemDef& Item)
{
	if (const UBSProgressionSubsystem* P = Heard.Get(); P && PlayerSlot == P->LocalSlot && !P->IsReplaying()) { Board.PushItem(BSRunHudFill::Item(Item, 1, CardArt)); }
}

void UBSRunHudWidget::HandleResourceGained(int32 PlayerSlot, const TArray<FBSResourceAmount>& Gains, int32 OverflowXp)
{
	if (const UBSProgressionSubsystem* P = Heard.Get(); P && PlayerSlot == P->LocalSlot && OverflowXp > 0) { Board.PushOverflow(OverflowXp); }
}

const FBSRunHudStatBook& UBSRunHudWidget::BookOf(const FString& HeroId, const UBSProgressionSubsystem& Progress)
{
	const int32 At = BSMenuCatalog::HeroIds().Find(HeroId);
	const bool bOtherLangue = BookLangue != BSLangue::Revision();
	if (bOtherLangue)
	{
		// Langue changée en pause : noms du catalogue et libellés de la fiche se relisent
		BookLangue = BSLangue::Revision();
		TArray<FString> Unused;
		BSMenuCatalog::Build(Files, FBSMenuAvailability(), Catalog, Unused);
	}
	if ((bOtherLangue || Book.HeroId() != HeroId) && Files.Heroes.IsValidIndex(At))
	{
		Book.Load(HeroId, Files.Heroes[At], Progress.GetData().Stats, Progress.GetData().Xp.PickupRadiusM, Catalog.Texts);
		// Les cartes que ce héros peut recevoir ici, et rien d'autre, avant la première offre
		if (Textures)
		{
			Textures->LoadAhead(BSRunHudArt::AllEmblems(CardArt, &Loot, BSRunHudArt::EFor::Run, HeroId));
			for (const FBSRunHudMutator& Rule : BSRunHudFill::Active(Progress.GetRun()->Mutators(), CardArt)) { Textures->LoadAhead(Rule.Emblem); }
		}
	}
	return Book;
}

void UBSRunHudWidget::DescribeCards(TArray<FBSRunOfferExtra>& Out, int32& OutRerolls)
{
	const UBSProgressionSubsystem* P = GetWorld() ? GetWorld()->GetSubsystem<UBSProgressionSubsystem>() : nullptr;
	const FBSPlayerProgress* Player = P && P->GetRun() ? P->GetRun()->Player(P->LocalSlot) : nullptr;
	if (!Player)
	{
		return;
	}
	OutRerolls = P->ShownRerolls();
	const FBSRunHudStatBook& Now = BookOf(Player->HeroId, *P);
	UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	const bool bHidden = P->GetRun()->Mutators().HasHook(TEXT("offer_face_down"));
	for (int32 I = 0; const FBSItemDef* Def = P->ShownCard(I); ++I)
	{
		Out.Add(BSRunHudFill::Extra(*Player, *Def, CardArt, Now, P->GetData().Stats, Forms, P->StatsOf(P->LocalSlot)));
		Out.Last().bNew = Kept && BSHearth::IsNew("carte", BSSaveJson::ToUtf8(Def->Id), Kept->GetStore().Get());
		if (Kept) { Kept->GetStore().KeepPromise(BSSaveJson::ToUtf8(Def->Id)); } // montrée : la Veilleuse ne la doit plus
		Out.Last().bFaceDown = bHidden && I > 0; // la première se montre toujours : un choix, pas une loterie
	}
}

void UBSRunHudWidget::DescribeBuild(FBSMenuRun& Out)
{
	const UBSProgressionSubsystem* P = Heard.Get();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	const FBSPlayerProgress* Player = Run ? Run->Player(P->LocalSlot) : nullptr;
	const FBSHeroStats* Stats = Player ? P->StatsOf(P->LocalSlot) : nullptr;
	if (!Stats)
	{
		return;
	}
	const TArray<FBSRunHudStatRow> Rows = BookOf(Player->HeroId, *P).Rows(*Stats, BSRunHudFill::Sources(Player->Picked, Run->Mutators(), Forms), Player->Specials.Count(TEXT("twin_boomerang")));
	BSRunHudFill::Pause(Out, Rows, FormsOf(*Stats, P->GetData().Stats), BSRunHudFill::Active(Run->Mutators(), CardArt));
	BSRunHudFill::MarkPause(Out, UBSForgeSubsystem::StateIn(GetWorld()));
}

TArray<FBSRunHudMutator> UBSRunHudWidget::FormsOf(const FBSHeroStats& HeroStats, const FBSFlatJson& StatsJson) const
{
	TArray<FBSRunHudMutator> Out = BSRunHudFill::Gained(HeroStats, StatsJson, Forms);
	BSRunHudFill::AddForge(Out, UBSForgeSubsystem::NotesIn(GetWorld()));
	return Out;
}

void UBSRunHudWidget::WatchReserve(const ABSMatchDirector& D, const ABSMatchPlayerController& PC, UBSProgressionSubsystem& Progress, float Dt)
{
	const UBSMatchHudWidget* M = Main.Get();
	// Le pilote de contrôle n'a pas de touche : ses cartes s'ouvrent d'elles-mêmes
	Progress.SetOfferReserve(M && M->WantsOfferReserve() && !PC.IsPiloted());
	DownFor = D.IsHeroDown() ? DownFor + Dt : 0.f;
	if (Progress.PendingCount() <= 0) { bOpenOwed = false; }
	else if (D.IsHeroDown()) { bOpenOwed = true; }
	if (D.IsOver() || GetWorld()->IsPaused())
	{
		return;
	}
	const bool bAsked = UBSInputBinder::WasJustPressed(PC, TEXT("open_offer"));
	// À terre, rien d'autre à faire : c'est le bon moment pour choisir. Tombé avec un boss, l'ouverture attend la fin de sa chute
	const bool bAfterFall = bOpenOwed && (DownFor > BSRunHudWidgetDetail::DownBeforeOffersS || !D.IsHeroDown());
	const EBSMatchStage Stage = D.GetRun().GetState().GetStage();
	const bool bCalm = (Stage == EBSMatchStage::Prep || Stage == EBSMatchStage::Break) && !D.IsHeroDown() && !Progress.bHoldLevelOffers;
	const FBSRunFirstOffers::EBeat Beat = PC.IsPiloted() || !M || !M->WantsOfferReserve() ? FBSRunFirstOffers::EBeat::None
		: First.Tick(Dt, Progress.PendingCount(), Offer.IsValid() && Offer->IsOfferOpen(), bCalm);
	if ((bAsked || bAfterFall || Beat == FBSRunFirstOffers::EBeat::Open) && Progress.OpenReserve()) { bOpenOwed = false; }
	if (Beat == FBSRunFirstOffers::EBeat::Explain)
	{
		if (ABSMatchDirector* Teller = PC.FindDirector()) { Teller->Announce(BS_N("Ta réserve"), BSTutorial::ReservePhrase(PC.IsOnGamepad()), FLinearColor(0.83f, 0.7f, 0.42f)); }
		if (UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get()) { Kept->GetStore().MarkGuideSeen("cartes"); }
	}
}

void UBSRunHudWidget::FillAllies(const UBSProgressionSubsystem& Progress)
{
	View.Allies.Reset();
	const FBSRunProgression* Run = Progress.GetRun();
	constexpr int32 LastSlot = 10;
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	const ABSMatchDirector* D = PC ? PC->FindDirector() : nullptr;
	const FBSMatchState* State = D && D->IsRunning() ? &D->GetRun().GetState() : nullptr;
	for (int32 PlayerSlot = 1; PlayerSlot <= LastSlot && Run->PlayerCount() > 1; ++PlayerSlot)
	{
		const FBSPlayerProgress* P = PlayerSlot != Progress.LocalSlot ? Run->Player(PlayerSlot) : nullptr;
		if (!P)
		{
			continue;
		}
		FBSRunHudAlly A;
		A.Slot = PlayerSlot;
		if (Net) { A.Name = Net->ChosenNameOf(PlayerSlot); }
		A.Level = P->Level;
		A.Color = BSRunHudFill::Hex(Files.Waves.TextOr(FBSFlatJson::Key(TEXT("revive.marker_colors"), (PlayerSlot - 1) % 4), TEXT("#eeeae0")));
		if (const FBSMenuHero* H = Catalog.Hero(P->HeroId))
		{
			A.Hero = H->Name;
			A.Art = H->Art;
			A.FaceUv = H->FaceUv;
			A.Ground = H->Ground;
		}
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Progress.HeroOf(PlayerSlot));
		const bool bAway = Net && Net->IsAway(PlayerSlot);
		if (!P->bAlive && State)
		{
			A.Seconds = FMath::Max(State->SecondsToRespawn(PlayerSlot), 0.f);
			A.Revive = FMath::Max(State->ReviveRatio(PlayerSlot), 0.f);
		}
		A.State = bAway ? EBSRunHudAlly::Away : !P->bAlive ? (A.Revive > 0.f ? EBSRunHudAlly::Reviving : EBSRunHudAlly::Down) : (Rig ? EBSRunHudAlly::Up : EBSRunHudAlly::Away);
		A.Health = Rig && P->bAlive ? Rig->GetHealth() / FMath::Max(Rig->GetMaxHealth(), 1.f) : 0.f;
		A.Offers = Run->Offers().OpenCount(PlayerSlot);
		View.Allies.Add(A);
	}
}

void UBSRunHudWidget::FillFoes(const ABSMatchDirector& D, const ABSMatchPlayerController& PC)
{
	using namespace BSRunHudWidgetDetail;
	View.Foes.Reset();
	View.Hero = FBSMenuRect{};
	View.bFight = false;
	for (const TWeakObjectPtr<ABSEnemyBase>& Weak : D.GetEnemies())
	{
		const ABSEnemyBase* Foe = Weak.Get();
		View.bFight = View.bFight || (Foe && !Foe->IsDead());
	}
	const APlayerCameraManager* Camera = PC.PlayerCameraManager;
	if (!Camera || D.IsOver())
	{
		return;
	}
	const FVector From = Camera->GetCameraLocation();
	const FRotator Look = Camera->GetCameraRotation();
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	const float Aspect = BaseWidth / IBSMenuCanvas::Height;
	if (const ACharacter* Me = Cast<ACharacter>(PC.GetPawn()); Me && !D.IsHeroDown())
	{
		// Des pieds à la tête, à la profondeur du héros (hero_readability.gd > hero_screen_rect)
		const FVector Mid = Look.UnrotateVector(Me->GetActorLocation() + FVector(0.f, 0.f, HeroTallM * 50.f - Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) - From);
		if (Mid.X > 50.0)
		{
			const float PerCm = BaseWidth * 0.5f / (static_cast<float>(Mid.X) * TanHalf);
			const float HeroW = HeroWideM * 100.f * PerCm;
			const float HeroH = HeroTallM * 100.f * PerCm;
			View.Hero = FBSMenuRect{BaseWidth * 0.5f + static_cast<float>(Mid.Y) * PerCm - HeroW * 0.5f, IBSMenuCanvas::Height * 0.5f - static_cast<float>(Mid.Z) * PerCm - HeroH * 0.5f, HeroW, HeroH};
		}
	}
	for (const TWeakObjectPtr<ABSEnemyBase>& Weak : D.GetEnemies())
	{
		const ABSEnemyBase* Foe = Weak.Get();
		// Hors d'atteinte (Fissureur sous terre, apparition) : une barre trahirait sa place
		if (!Foe || Foe->IsDead() || Foe->GetMaxHealth() <= 0.f || !Foe->CanReceiveHeroHit())
		{
			continue;
		}
		const UBSEliteComponent* Elite = Foe->FindComponentByClass<UBSEliteComponent>();
		const bool bElite = Elite && Elite->IsPromoted();
		if (bElite)
		{
			// Son étiquette passe dans le HUD : jamais cachée par le décor, toujours à la bonne taille
			if (UTextRenderComponent* Old = Foe->FindComponentByClass<UTextRenderComponent>(); Old && Old->IsVisible()) { Old->SetVisibility(false); }
		}
		else if (Foe->GetHealth() >= Foe->GetMaxHealth() - 0.5f)
		{
			continue;
		}
		const FVector Head = Foe->GetActorLocation() + FVector(0.f, 0.f, Foe->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + FoeLiftCm);
		const FVector Local = Look.UnrotateVector(Head - From);
		const float FarM = static_cast<float>(Local.Size()) / 100.f;
		if (Local.X < 50.0 || (!bElite && FarM > FoeFarM))
		{
			continue;
		}
		const float Deep = static_cast<float>(Local.X) * TanHalf;
		const float X = 0.5f + 0.5f * static_cast<float>(Local.Y) / Deep;
		const float Y = 0.5f - 0.5f * static_cast<float>(Local.Z) * Aspect / Deep;
		if (X < 0.f || X > 1.f || Y < 0.f || Y > 1.f)
		{
			continue;
		}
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

void UBSRunHudWidget::FillView(const ABSMatchDirector& D, const ABSMatchPlayerController& PC, const UBSProgressionSubsystem& Progress)
{
	const FBSPlayerProgress* Player = Progress.GetRun()->Player(Progress.LocalSlot);
	if (!Player)
	{
		return;
	}
	BookOf(Player->HeroId, Progress); // le héros connu, ses cartes se lisent avant la première offre
	if (Player->Picked.Num() < SeenPicked) { Board.Restart(); } // nouvelle partie sur la même carte
	if (Player->Picked.Num() != SeenPicked)
	{
		SeenPicked = Player->Picked.Num();
		View.Items = BSRunHudFill::Items(Player->Picked, CardArt);
	}
	BSRunHudFill::MarkForge(View, UBSForgeSubsystem::StateIn(GetWorld()));
	int32 Gold = 0;
	D.GetProgress(View.Level, Gold, View.XpShare);
	View.Resources = BSRunHudFill::Resources(Player->Wallet, Progress.GetData().Wallet, {TEXT("gold")}, false);
	View.Offers = Progress.PendingCount();
	View.OfferKey = UBSSettingsSubsystem::Get() != nullptr ? UBSSettingsSubsystem::Get()->KeyLabel(TEXT("open_offer"), PC.IsOnGamepad()) : FString();
	View.BossOffers = Progress.PendingBossCount();
	View.Rerolls = Progress.RerollsLeft();
	View.Keys.Reset();
	if (Board.KeysShown() > 0.f)
	{
		const bool bPad = PC.IsOnGamepad();
		View.Keys = BSRunHudFill::KeyRows(Lessons, Catalog.Texts, [bPad](const TArray<FString>& Actions) { return BSTutorial::KeyNames(Actions, bPad); });
	}
	View.bQuiet = D.GetHudStall() != nullptr;
	if (const UBSMatchHudWidget* M = Main.Get())
	{
		const FBSRunHudGaugeLayout L = M->GaugeLayout();
		View.bReduceMotion = L.bReduceMotion;
		View.bPhotosensitive = L.bPhotosensitive;
	}
	FillAllies(Progress);
	FillFoes(D, PC);
}

void UBSRunHudWidget::FillSheet(const ABSMatchDirector& D, const UBSProgressionSubsystem& Progress)
{
	const FBSRunProgression* Run = Progress.GetRun();
	const FBSPlayerProgress* Player = Run->Player(Progress.LocalSlot);
	if (!Player)
	{
		return;
	}
	Sheet = FBSRunHudSheetView();
	if (const FBSMenuHero* H = Catalog.Hero(Player->HeroId))
	{
		Sheet.HeroName = H->Name;
		Sheet.Role = H->Role;
		Sheet.Art = H->Art;
		Sheet.Cut = H->Cut;
		Sheet.FaceUv = H->FaceUv;
		Sheet.Ground = H->Ground;
		Sheet.Color = H->Color;
	}
	Sheet.Level = Player->Level;
	Sheet.Xp = Player->Xp;
	Sheet.XpNeeded = Run->XpNeeded(Progress.LocalSlot);
	if (const UBSMatchHeroRig* Rig = D.GetRig())
	{
		Sheet.Health = Rig->GetHealth();
		Sheet.MaxHealth = Rig->GetMaxHealth();
	}
	Sheet.Resources = BSRunHudFill::Resources(Player->Wallet, Progress.GetData().Wallet, TArray<FString>(), true);
	Sheet.Mutators = BSRunHudFill::Active(Run->Mutators(), CardArt);
	Sheet.Rerolls = Progress.RerollsLeft();
	Sheet.Seed = BSMenuSeed::Encode(D.Seed);
	Sheet.Items = View.Items;
	if (const FBSHeroStats* Stats = Progress.StatsOf(Progress.LocalSlot))
	{
		Sheet.Forms = FormsOf(*Stats, Progress.GetData().Stats);
		Sheet.Stats = BookOf(Player->HeroId, Progress).Rows(*Stats, BSRunHudFill::Sources(Player->Picked, Run->Mutators(), Forms), Player->Specials.Count(TEXT("twin_boomerang")));
	}
}

void UBSRunHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2f Size(MyGeometry.GetLocalSize());
	if (Size.Y > 1.f) { BaseWidth = Size.X / Size.Y * IBSMenuCanvas::Height; }
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	const ABSMatchDirector* D = PC ? PC->FindDirector() : nullptr;
	UBSProgressionSubsystem* Progress = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	UBSMatchHudWidget* M = Main.Get();
	bLive = M && D && D->IsRunning() && Progress && Progress->IsRunning() && Progress->GetRun() && !PC->IsAtStart();
	if (!bLive)
	{
		SheetShown = 0.f;
		if (M) { M->SetCovered(0.f); }
		return;
	}
	const bool bPaused = GetWorld()->IsPaused();
	Listen(*Progress);
	WatchReserve(*D, *PC, *Progress, bPaused ? 0.f : InDeltaTime);
	FillView(*D, *PC, *Progress);
	Board.Update(View, bPaused ? 0.f : InDeltaTime);
	M->SetFeedBox(Board.FeedBox(BaseWidth, M->GetHudScale()));

	if (bPaused || D->IsOver()) { SheetKey.Close(); }
	const bool bHeld = SheetKey.Read(UBSInputBinder::IsDown(*PC, TEXT("sheet")), UBSSettingsSubsystem::Current().bHoldToggle);
	const bool bSheet = bHeld && !bPaused && !D->IsOver() && !(Offer.IsValid() && Offer->IsOfferOpen());
	const float Was = SheetShown;
	SheetShown = FMath::FInterpConstantTo(SheetShown, bSheet ? 1.f : 0.f, InDeltaTime, 1.f / BSRunHudWidgetDetail::SheetFadeS);
	SheetWait -= InDeltaTime;
	if (SheetShown > 0.f && (Was <= 0.f || SheetWait <= 0.f))
	{
		SheetWait = BSRunHudWidgetDetail::SheetRefreshS;
		FillSheet(*D, *Progress);
		Sheet.Key = UBSSettingsSubsystem::Get() != nullptr ? UBSSettingsSubsystem::Get()->KeyLabel(TEXT("sheet"), PC->IsOnGamepad()) : FString();
	}
	M->SetCovered(SheetShown);
	Board.SetCalm(M->CalmAlpha(), M->StillAlpha());
}

int32 UBSRunHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UBSMatchHudWidget* M = Main.Get();
	if (!bLive || !M || !Textures)
	{
		return Base;
	}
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
