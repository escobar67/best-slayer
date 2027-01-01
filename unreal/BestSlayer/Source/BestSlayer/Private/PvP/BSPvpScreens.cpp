#include "PvP/BSPvpScreens.h"

#include "Audio/BSAudioSubsystem.h"
#include "BSPvpSlateCanvas.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSCoreMenuBridge.h"
#include "Core/BSInputBinder.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "InputCoreTypes.h"
#include "UI/BSHudReading.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Progression/BSRunProgression.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpEndStage.h"
#include "PvP/BSPvpFanalActor.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpMatchConfig.h"
#include "UI/BSHudDataLoader.h"
#include "UI/Hud/BSFoeBarsSight.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuTransit.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSWaveWorld.h"
#include "Core/BSLangue.h"

namespace BSPvpScreensImpl
{
	constexpr float FadeS = 0.25f;
	/** Monstres : hauteur de la barre au-dessus du corps (cm), distance de pleine taille et distance maximale (m). */
	/** Flèches de danger : au plus quatre (hud_danger.gd), pour ce qui sort de 95 % de l'image. */
	constexpr int32 MaxThreats = 4;
	constexpr float ThreatSafe = 0.95f;
	/** Marge de portée du viseur (m), celle du HUD de la partie solo. */
	constexpr float AimMarginM = 0.5f;
	/** Hauteur visible des murs du Débordement : leur collision monte bien plus haut. */
	constexpr double SeenWallCm = 140.0;
	const TCHAR* const GuideSection = TEXT("BestSlayer.Profil");
	const TCHAR* const GuideKey = TEXT("PvpConsignesVues");
	/** Bourse du HUD : ce que la forge accepte ; la sève, rare, seulement si le joueur en a. */
	const TCHAR* const PurseKinds[4][2] = {{TEXT("gold"), TEXT("astral/res_or.png")}, {TEXT("ferrite"), TEXT("astral/res_ferrite.png")},
		{TEXT("sap"), TEXT("astral/res_seve.png")}, {TEXT("bones"), TEXT("astral/res_os.png")}};
	const TCHAR* const AbilityIds[3] = {TEXT("dash"), TEXT("skill"), TEXT("ult")};

	/** Rangée des chiffres : 0 à 8, −1 sinon. En AZERTY, sans Maj, ces touches portent le nom du signe qu'elles écrivent. */
	int32 DigitOf(const FKey& Key)
	{
		const FKey Plain[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		const FKey Pad[] = {EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix,
			EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
		const FKey French[] = {EKeys::Ampersand, EKeys::E_AccentAigu, EKeys::Quote, EKeys::Apostrophe, EKeys::LeftParantheses, EKeys::Hyphen,
			EKeys::E_AccentGrave, EKeys::Underscore, EKeys::C_Cedille};
		for (int32 I = 0; I < 9; ++I)
		{
			if (Key == Plain[I] || Key == Pad[I] || Key == French[I]) { return I; }
		}
		return -1;
	}
	/** Taille du héros à l'écran, comme en solo (m). */
	constexpr float HeroTallM = 1.9f;
	constexpr float HeroWideM = 0.9f;
	/** Durée d'un clic de stick volontaire (s). */
	constexpr float SendsHoldS = 0.3f;
	bool IsStickClick(const FKey& Key) { return Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Gamepad_RightThumbstick; }
	/** Ouvre la réserve, puis prend la carte choisie (action `open_offer`). */
	bool IsOffer(const FKey& Key) { return UBSInputBinder::IsKeyOf(Key, TEXT("open_offer")); }
	bool IsReroll(const FKey& Key) { return UBSInputBinder::IsKeyOf(Key, TEXT("offer_reroll")); }
	/** Nom affiché de la touche choisie par le joueur ; Start sans réglages (essai hors du jeu). */
	FString KeyName(const TCHAR* Action, bool bPad, const TCHAR* Start)
	{
		const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get();
		return Mine ? Mine->KeyLabel(Action, bPad) : FString(Start);
	}
	bool IsAccept(const FKey& Key) { return Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom; }
	bool IsBack(const FKey& Key) { return Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right; }
	constexpr float EscapeGraceS = 0.5f;
	/** B : touche fixe du dash à la manette (BSMatchPlayerController). */
	bool IsDash(const FKey& Key) { return Key == EKeys::Gamepad_FaceButton_Right || UBSInputBinder::IsKeyOf(Key, TEXT("dash")); }
	/** Réglages du joueur ; touches de départ hors du jeu. */
	const std::vector<FBSMappedKey>& MappedKeys()
	{
		static const std::vector<FBSMappedKey> Start = BSSettingsModel::Resolve(BSSettingsModel::DefaultBindings(), FBSKeyLayout());
		const UBSSettingsSubsystem* Settings = UBSSettingsSubsystem::Get();
		return Settings ? Settings->GetMappedKeys() : Start;
	}
	/** Valide un envoi pendant le combat : à la manette A, au clavier une touche que le joueur n'a pas réglée sur son héros. */
	bool IsSend(const FKey& Key)
	{
		const std::string Mine = BSPvpForgeRules::AcceptKey(MappedKeys());
		return Key == EKeys::Gamepad_FaceButton_Bottom || (!Mine.empty() && UBSInputBinder::NameOf(Key) == Mine);
	}
	/** Touche réglée sur un déplacement, un coup ou la caméra. */
	bool IsHeroKey(const FKey& Key)
	{
		return BSPvpForgeRules::IsHeroKey(UBSInputBinder::NameOf(Key), MappedKeys());
	}
	/** Chiffre I (0 à 8) de la rangée du haut, QWERTY ou AZERTY, réglé sur le héros. */
	bool IsDigitTaken(int32 I)
	{
		const FKey Plain[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		const FKey French[] = {EKeys::Ampersand, EKeys::E_AccentAigu, EKeys::Quote, EKeys::Apostrophe, EKeys::LeftParantheses, EKeys::Hyphen,
			EKeys::E_AccentGrave, EKeys::Underscore, EKeys::C_Cedille};
		return IsHeroKey(Plain[I]) || IsHeroKey(French[I]);
	}
	bool IsLeft(const FKey& Key) { return Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left; }
	bool IsRight(const FKey& Key) { return Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right; }
	bool IsUp(const FKey& Key) { return Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up; }
	bool IsDown(const FKey& Key) { return Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down; }
}

// --- Données --------------------------------------------------------------------------------------------------------

TSharedRef<FBSPvpScreenData> FBSPvpScreenData::Read()
{
	using namespace BSPvpScreensImpl;
	TSharedRef<FBSPvpScreenData> D = MakeShared<FBSPvpScreenData>();
	TArray<FString> Errors;
	const FString Dir = UBSGameDataSubsystem::ResolveDataDirectory();
	const auto From = [&Dir, &Errors](const TCHAR* File) { return FBSPvpJsonNumbers::FromFile(FPaths::Combine(Dir, File), Errors); };
	const FBSPvpJsonNumbers HudJson = From(TEXT("hud.json"));
	const FBSPvpJsonNumbers Foes = From(TEXT("enemies.json"));
	const FBSPvpMatchConfig Match = BSPvpMatchConfig::Load(From(TEXT("pvp.json")), From(TEXT("arena_waves.json")), Foes);
	FBSHudDataLoader::Load(Dir, D->Tuning, Errors);
	D->Options = BSMenuDataLoader::LoadSettings();
	D->Ally = BSPvpDraw::Hex(Match.AllyColor, D->Ally);
	D->Enemy = BSPvpDraw::Hex(Match.EnemyColor, D->Enemy);
	D->Hud = FBSPvpHudConfig::Load(HudJson);
	D->Vitals = FBSPvpVitalsConfig::Load(HudJson, D->Tuning);
	D->Vitals.bSentTeamColor = Match.bBarSentTeamColor;
	D->Lobby = FBSPvpLobbyConfig::Load(HudJson);
	D->End = FBSPvpEndConfig::Load(HudJson);
	D->End.Ally = D->Ally;
	D->End.Enemy = D->Enemy;
	D->Band = FBSPvpBandConfig::Load(From(TEXT("progression.json")), D->Tuning);
	for (const FString& Id : BSMenuCatalog::HeroIds())
	{
		for (const TCHAR* Ability : AbilityIds) { D->Icons.Add(FBSPvpVitalsConfig::IconOf(HudJson, Id, Ability)); }
	}
	for (const FString& Id : Foes.Children(TEXT("elite.affixes")))
	{
		FString Label;
		if (Foes.Text(TEXT("elite.affixes.") + Id + TEXT(".label"), Label)) { D->Affixes.Add({Id, BSLangue::Tr(Label)}); }
	}
	FBSMenuFiles Files;
	BSMenuDataLoader::LoadFiles(Files, Errors);
	BSMenuCatalog::Build(Files, BSMenuCatalog::FullGame(TArray<FString>()), D->Catalog, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Écrans du PvP : %s"), *Error); }
	return D;
}

FString FBSPvpScreenData::HeroName(const FString& HeroId) const
{
	const FBSMenuHero* Hero = Catalog.Hero(HeroId);
	return Hero ? Hero->Name : HeroId;
}

// --- HUD de la partie -----------------------------------------------------------------------------------------------

void UBSPvpHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSPvpHudWidget::Setup(const TSharedRef<FBSPvpScreenData>& InData, UBSMenuTextures* InTextures, ABSPvpDirector* InDirector)
{
	Data = InData;
	Textures = InTextures;
	Director = InDirector;
	TArray<FString> Seen;
	FString Kept;
	if (GConfig && GConfig->GetString(BSPvpScreensImpl::GuideSection, BSPvpScreensImpl::GuideKey, Kept, GGameUserSettingsIni)) { Kept.ParseIntoArray(Seen, TEXT(",")); }
	Hud = MakeUnique<FBSPvpHud>(Data->Hud, Data->Catalog.Texts, Data->Ally, Data->Enemy, Seen);
	Vitals = MakeUnique<FBSPvpVitals>(Data->Vitals, Data->Catalog.Texts, Data->Ally, Data->Enemy);
	Vitals->SetComfort(Data->Options.bReduceMotion, Data->Options.bPhotosensitive);
	FBSFlatJson HudFile;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), HudFile, Errors)) { Vitals->Captions.Load(HudFile); }
	if (UBSAudioSubsystem* Audio = GetWorld() ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr)
	{
		Audio->OnCueHeard.RemoveAll(this);
		Audio->OnCueHeard.AddWeakLambda(this, [this](const FString& CueName, const FVector& At, bool bPlace, const FString& Who)
		{
			if (Vitals && Data.IsValid() && Data->Options.bCaptions) { Vitals->Captions.Hear(CueName, At, bPlace, Who); }
		});
	}
	Band = MakeUnique<FBSPvpOfferBand>(Data->Band, Data->Catalog.Texts);
	Band->SetComfort(Data->Options.bReduceMotion);
	Smithy = MakeUnique<FBSPvpForgeBand>(Data->Catalog.Texts, InDirector ? InDirector->Desk().ForgeConfig().AgainS : 0.3f);
	Smithy->SetComfort(Data->Options.bReduceMotion);
}

void UBSPvpHudWidget::NativeDestruct()
{
	if (UBSMatchHeroRig* Rig = HurtRig.Get()) { Rig->OnHurt.RemoveAll(this); }
	if (ABSBossBase* Boss = SeenBoss.Get())
	{
		Boss->OnStaggerChanged.RemoveDynamic(this, &UBSPvpHudWidget::HandleStagger);
		Boss->OnStaggered.RemoveDynamic(this, &UBSPvpHudWidget::HandleStaggered);
	}
	Super::NativeDestruct();
}

bool UBSPvpHudWidget::ArePadKeys() const
{
	const ABSMatchPlayerController* Hand = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	return Hand && Hand->IsOnGamepad();
}

void UBSPvpHudWidget::ApplyOptions()
{
	ABSMatchPlayerController* Hand = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	APawn* Body = Hand ? Hand->GetPawn() : nullptr;
	if (!Data.IsValid() || !Body)
	{
		return;
	}
	const FBSMenuSettings& O = Data->Options;
	Hand->SetLookOptions(BSCoreMenuBridge::LookOf(O));
	if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Body))
	{
		Rig->SetReduceMotion(O.bReduceMotion);
		Rig->SetAimAssist(O.bAimAssist);
	}
	if (UBSHeroViewComponent* Look = Body->FindComponentByClass<UBSHeroViewComponent>()) { Look->bAimAssist = O.bAimAssist; }
	if (UBSHeroLensComponent* Lens = Body->FindComponentByClass<UBSHeroLensComponent>()) { Lens->Shots = static_cast<EBSHeroShotChoice>(FMath::Clamp(O.Cinematic, 0, 2)); }
	ABSVfxWorld::SetPhotosensitive(this, O.bPhotosensitive);
	bOptionsDue = false;
}

bool UBSPvpHudWidget::TakeKey(const FKey& Key, bool bRepeat)
{
	using namespace BSPvpScreensImpl;
	ABSPvpDirector* D = Director.Get();
	FBSPvpMatch* Match = D ? D->GetMatch() : nullptr;
	if (!Hud || !Match || Match->IsFinished())
	{
		return false;
	}
	if (bQuitAsk)
	{
		if (IsLeft(Key) || IsRight(Key)) { bQuitYes = !bQuitYes; return true; }
		if (IsBack(Key) || Key == EKeys::Gamepad_Special_Right || (IsAccept(Key) && !bQuitYes))
		{
			if (!bRepeat) { AskQuit(false); }
			return true;
		}
		if (IsAccept(Key) && !bRepeat) { Leave(); }
		return IsAccept(Key);
	}
	const bool bListing = Hud->IsListing(); // la liste des objets adverses cache le menu : il ne prend plus rien
	if (IsSend(Key) && !bListing && Hud->IsAskedByAlly(*Match))
	{
		// Un allié attend l'accord quelques secondes : répond aussi menu fermé (GDD D5)
		if (!bRepeat) { Hud->SendSelected(*Match); }
		return true;
	}
	if (UBSInputBinder::IsKeyOf(Key, TEXT("pvp_sends")))
	{
		if (bListing) { return true; }
		// Un clic de stick part tout seul en plein combat : pour ouvrir, il se tient ; pour fermer, un appui suffit
		if (BSPvpScreensImpl::IsStickClick(Key) && !Hud->IsMenuOpen())
		{
			if (!bRepeat) { SendsHeldS = 0.f; }
		}
		else if (!bRepeat)
		{
			// Le menu et la bande occupent la même place : l'un chasse l'autre
			CloseBand();
			CloseForge();
			Hud->OpenMenu(!Hud->IsMenuOpen());
		}
		return true;
	}
	if (Band->IsOpen() && TakeBandKey(Key, bRepeat))
	{
		return true;
	}
	if (Smithy->IsOpen() && TakeForgeKey(Key, bRepeat))
	{
		return true;
	}
	if (IsOffer(Key))
	{
		if (!bRepeat) { OpenBand(false); }
		return true;
	}
	if (UBSInputBinder::IsKeyOf(Key, TEXT("interact")))
	{
		if (!bRepeat) { OpenForge(); }
		return true;
	}
	if (Hud->IsMenuOpen() && bListing && IsBack(Key))
	{
		if (!bRepeat) { Hud->OpenMenu(false); }
		return !IsDash(Key);
	}
	if (Hud->IsMenuOpen() && !bListing)
	{
		if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown) { Hud->MoveCursor(Key == EKeys::MouseScrollUp ? -1 : 1); return true; }
		// Les flèches et chiffres réglés sur le héros lui restent ; la molette et son clic les remplacent dans le menu
		// À la manette, la croix sert le menu tant qu'il est ouvert : rien d'autre ne pourrait l'y remplacer
		const bool bMine = Key.IsGamepadKey() || !IsHeroKey(Key);
		if (bMine && Key == EKeys::MiddleMouseButton) { if (!bRepeat) { Hud->CycleAffix(1); } return true; }
		const int32 Digit = bMine ? DigitOf(Key) : -1;
		if (Digit >= 0) { if (!bRepeat) { Hud->PressDigit(*Match, Digit); } return true; }
		if (Key.IsGamepadKey() && Hud->Families.Num() > 0)
		{
			// La croix désigne : une direction par famille, puis par envoi
			const int32 Way = IsLeft(Key) ? 0 : (IsUp(Key) ? 1 : (IsRight(Key) ? 2 : (IsDown(Key) ? 3 : -1)));
			if (Way >= 0) { if (!bRepeat) { Hud->PressWay(*Match, Way); } return true; }
		}
		if (bMine && IsLeft(Key)) { Hud->MoveCursor(-1); return true; }
		if (bMine && IsRight(Key)) { Hud->MoveCursor(1); return true; }
		if (bMine && IsUp(Key)) { Hud->CycleAffix(-1); return true; }
		if (bMine && IsDown(Key)) { Hud->CycleAffix(1); return true; }
		if (IsSend(Key)) { if (!bRepeat) { Hud->SendSelected(*Match); } return true; }
		if (IsBack(Key)) { if (!bRepeat && !Hud->StepBack()) { Hud->OpenMenu(false); } return !IsDash(Key); }
	}
	if (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_Special_Right)
	{
		if (!bRepeat && EscapeIn <= 0.f)
		{
			CloseForge();
			AskQuit(true);
			Hud->OpenMenu(false);
		}
		return true;
	}
	return false;
}

// --- Forge ----------------------------------------------------------------------------------------------------------

void UBSPvpHudWidget::HoldStick(bool bHeld)
{
	if (ABSMatchPlayerController* Hand = Cast<ABSMatchPlayerController>(GetOwningPlayer())) { Hand->bStickLookOff = bHeld; }
}

void UBSPvpHudWidget::SayRefusal(const FString& Key)
{
	Hud->Feed.RemoveKind(TEXT("refusal")); // la file n'en garde qu'une : la nouvelle prend la place
	Hud->Feed.Push(TEXT("refusal"), Hud->Tr(Key));
}

void UBSPvpHudWidget::OpenForge()
{
	IBSPvpDesk& Desk = Director->Desk();
	if (!Desk.ForgeAccess().IsOpen())
	{
		const FString Why = Desk.WhyForgeShut();
		if (!Why.IsEmpty())
		{
			SayRefusal(Why);
			UBSAudioSubsystem::Cue(this, TEXT("ui.refuse"), FVector::ZeroVector, FString(), false, false);
		}
		return;
	}
	FBSForgeSheet Sheet;
	if (!Desk.ForgeSheet(Sheet))
	{
		SayRefusal(TEXT("pvp.forge.nothing"));
		return;
	}
	CloseBand();
	Hud->OpenMenu(false);
	Smithy->SetAgain(Desk.ForgeConfig().AgainS);
	Smithy->Open(Sheet);
	ForgeStamp = Desk.ForgeStamp();
}

void UBSPvpHudWidget::CloseForge()
{
	if (!Smithy->IsOpen())
	{
		return;
	}
	Smithy->Close();
	EscapeIn = BSPvpScreensImpl::EscapeGraceS;
}

bool UBSPvpHudWidget::TakeForgeKey(const FKey& Key, bool bRepeat)
{
	using namespace BSPvpScreensImpl;
	const auto Give = [this, bRepeat](EBSPvpForgeKey What)
	{
		if (!bRepeat) { Smithy->Press(What); }
		return true;
	};
	if (Key == EKeys::Gamepad_Special_Right)
	{
		if (!bRepeat) { CloseForge(); } // fermer au calme, sans dépenser l'esquive de B
		return true;
	}
	// La molette choisit toujours : elle ne se relâche jamais, l'appui tenu achèterait seul
	const bool bWheel = Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown;
	// Avant la fermeture : réglé sur B, Interagir achète quand même (Start ferme toujours)
	if (!bWheel && UBSInputBinder::IsKeyOf(Key, TEXT("interact"))) { return Give(EBSPvpForgeKey::HoldDown); }
	if (IsBack(Key))
	{
		if (!bRepeat) { CloseForge(); }
		return !IsDash(Key) && !IsHeroKey(Key); // une esquive reste une esquive
	}
	if (!bWheel && IsHeroKey(Key)) { return false; } // flèches pour marcher, 1 pour une compétence : elles restent au héros
	if (IsUp(Key) || Key == EKeys::MouseScrollUp) { return Give(EBSPvpForgeKey::Prev); }
	if (IsDown(Key) || Key == EKeys::MouseScrollDown) { return Give(EBSPvpForgeKey::Next); }
	if (IsLeft(Key)) { return Give(EBSPvpForgeKey::PrevPage); }
	if (IsRight(Key)) { return Give(EBSPvpForgeKey::NextPage); }
	const int32 Digit = DigitOf(Key);
	if (Digit >= 0 && Digit < 3) { return Give(static_cast<EBSPvpForgeKey>(static_cast<int32>(EBSPvpForgeKey::PickFirst) + Digit)); }
	return false;
}

void UBSPvpHudWidget::TickForge(float Dt)
{
	IBSPvpDesk& Desk = Director->Desk();
	const FBSPvpForgeConfig& Cfg = Desk.ForgeConfig();
	// Un achat vient de passer à portée : un son discret, jamais en rafale quand le héros passe d'une moitié à l'autre
	ChimeIn -= Dt;
	EscapeIn = FMath::Max(EscapeIn - Dt, 0.f);
	const bool bWorth = Desk.IsForgeWorthOpening();
	if (bWorth && !bWasWorth && ChimeIn <= 0.f)
	{
		ChimeIn = Cfg.ChimeEveryS;
		UBSAudioSubsystem::Cue(this, TEXT("forge.ready"), FVector::ZeroVector, FString(), false, false);
	}
	bWasWorth = bWorth;
	const int32 Stamp = Desk.ForgeStamp();
	FBSForgeSheet Sheet;
	ArtIn -= Dt;
	if (ArtIn <= 0.f && ArtStamp != Stamp && Textures && Desk.ForgeSheet(Sheet))
	{
		// Les images se lisent avant l'ouverture, même sans rien pouvoir payer ; une fiche par seconde au plus, quand l'or pleut
		ArtStamp = Stamp;
		ArtIn = 1.f;
		for (const FString& Art : FBSPvpForgeBand::ArtOf(Sheet)) { Textures->LoadAhead(Art); }
	}
	const auto Settle = [this](EBSPvpAnswer Answer)
	{
		bBuyWaits = Answer == EBSPvpAnswer::Waiting;
		if (!Smithy->IsOpen()) { return; }
		if (Answer == EBSPvpAnswer::Done) { Smithy->NoteBought(); }
		else if (Answer == EBSPvpAnswer::Denied) { Smithy->NoteDenied(); }
	};
	if (const EBSPvpAnswer Back = Desk.TakeBuyAnswer(); Back != EBSPvpAnswer::None) { Settle(Back); }
	if (Smithy->IsOpen())
	{
		if (!Desk.ForgeAccess().IsOpen())
		{
			const FString Why = Desk.WhyForgeShut();
			if (!Why.IsEmpty()) { SayRefusal(Why); }
			CloseForge();
		}
		else
		{
			Smithy->Tick(Dt);
			const FString Want = Smithy->TakeAsk();
			if (!Want.IsEmpty() && !bBuyWaits) { Settle(Desk.Buy(Want)); }
			if (ForgeStamp != Desk.ForgeStamp() && Desk.ForgeSheet(Sheet))
			{
				ForgeStamp = Desk.ForgeStamp();
				Smithy->Refresh(Sheet);
			}
		}
	}
	for (const FString& Id : Smithy->TakeSounds()) { UBSAudioSubsystem::Cue(this, Id, FVector::ZeroVector, FString(), false, false); }
}

// --- Bande de cartes ------------------------------------------------------------------------------------------------

void UBSPvpHudWidget::OpenBand(bool bContinuing)
{
	IBSPvpDesk& Desk = Director->Desk();
	const int32 First = Desk.NextOffer();
	FBSPvpBandOffer Next;
	if (First == 0 || !ReadOffer || !ReadOffer(First, Next) || Next.Cards.Num() == 0)
	{
		CloseBand();
		return;
	}
	Hud->OpenMenu(false);
	CloseForge();
	Band->Open(Next, bContinuing);
	Band->SetWaiting(FMath::Max(Desk.OfferCount() - 1, 0));
	HoldStick(true);
}

void UBSPvpHudWidget::CloseBand()
{
	if (Band->IsOpen()) { EscapeIn = BSPvpScreensImpl::EscapeGraceS; }
	Band->Close();
	HoldStick(false);
}

bool UBSPvpHudWidget::TakeBandKey(const FKey& Key, bool bRepeat)
{
	using namespace BSPvpScreensImpl;
	const auto Give = [this, bRepeat](EBSPvpBandKey What)
	{
		if (!bRepeat) { Band->Press(What); }
		return true;
	};
	if (IsBack(Key))
	{
		if (!bRepeat) { CloseBand(); } // plus tard : l'offre garde ses cartes
		return !IsDash(Key);
	}
	if (IsOffer(Key) || (Key == EKeys::MiddleMouseButton && !IsHeroKey(Key))) { return Give(EBSPvpBandKey::Take); }
	const bool bWheel = Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown;
	if (!bWheel && !IsReroll(Key) && IsHeroKey(Key)) { return false; } // flèches pour marcher : elles restent au héros, la molette choisit
	if (IsLeft(Key) || Key == EKeys::MouseScrollUp) { return Give(EBSPvpBandKey::Prev); }
	if (IsRight(Key) || Key == EKeys::MouseScrollDown) { return Give(EBSPvpBandKey::Next); }
	if (IsReroll(Key)) { return Give(EBSPvpBandKey::RerollDown); }
	const int32 Digit = DigitOf(Key);
	if (Digit >= 0 && Digit < 3) { return Give(static_cast<EBSPvpBandKey>(static_cast<int32>(EBSPvpBandKey::TakeFirst) + Digit)); }
	return false;
}

void UBSPvpHudWidget::ReleaseKey(const FKey& Key)
{
	if (Smithy && Smithy->IsOpen() && UBSInputBinder::IsKeyOf(Key, TEXT("interact"))) { Smithy->Press(Key.IsGamepadKey() ? EBSPvpForgeKey::HoldUp : EBSPvpForgeKey::HoldUpClose); }
	if (BSPvpScreensImpl::IsStickClick(Key)) { SendsHeldS = -1.f; }
	if (Band && BSPvpScreensImpl::IsReroll(Key)) { Band->Press(EBSPvpBandKey::RerollUp); }
}

void UBSPvpHudWidget::TickBand(const FBSPvpFighter& Me, float Dt)
{
	IBSPvpDesk& Desk = Director->Desk();
	const int32 Count = Desk.OfferCount();
	DownFor = Me.bDown ? DownFor + Dt : 0.f;
	bDownOpened = bDownOpened && Me.bDown;
	if (Me.bDown && !bDownOpened && DownFor >= Data->Band.DownOpenS && !bQuitAsk)
	{
		// À terre, choisir ne coûte rien : la réserve s'ouvre seule, une fois par chute (règle 4)
		bDownOpened = true;
		if (Count > 0 && !Band->IsOpen()) { OpenBand(false); }
	}
	if (AskedOffer != 0)
	{
		if (const EBSPvpAnswer Back = Desk.TakeOfferAnswer(); Back != EBSPvpAnswer::None) { SettleOffer(Back); }
	}
	else if (Band->IsOpen() && !Desk.HasOffer(Band->GetOffer().Id)) { OpenBand(true); } // reprise d'une liaison : elle a pu partir entre-temps
	if (Band->IsOpen())
	{
		const APlayerController* PC = GetOwningPlayer();
		Band->SetWaiting(FMath::Max(Count - 1, 0));
		Band->Tick(Dt, PC ? PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX) : 0.f, bQuitAsk || AskedOffer != 0);
		const FBSPvpOfferBand::FAsk Asked = Band->TakeAsk();
		const int32 Id = Band->GetOffer().Id;
		if (AskedOffer == 0 && (Asked.Take >= 0 || Asked.bReroll))
		{
			AskedOffer = Id;
			bAskedReroll = Asked.Take < 0;
			SettleOffer(bAskedReroll ? Desk.Reroll(Id) : Desk.Choose(Id, Asked.Take));
		}
	}
	for (const FString& Id : Band->TakeSounds()) { UBSAudioSubsystem::Cue(this, Id, FVector::ZeroVector, FString(), false, false); }
}

void UBSPvpHudWidget::SettleOffer(EBSPvpAnswer Answer)
{
	if (Answer == EBSPvpAnswer::Waiting) { return; }
	const int32 Id = AskedOffer;
	AskedOffer = 0;
	if (!Band->IsOpen() || Band->GetOffer().Id != Id) { return; } // refermée ou passée à la suite pendant l'attente
	FBSPvpBandOffer Fresh;
	if (!bAskedReroll) { OpenBand(true); }
	else if (Answer == EBSPvpAnswer::Done && ReadOffer && ReadOffer(Id, Fresh)) { Band->Replace(Fresh); }
	else { Band->DenyReroll(); }
}

// --- Question d'abandon ---------------------------------------------------------------------------------------------

void UBSPvpHudWidget::AskQuit(bool bAsk)
{
	if (bQuitAsk == bAsk)
	{
		return;
	}
	bQuitAsk = bAsk;
	bQuitYes = false;
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}
	PC->bShowMouseCursor = bAsk;
	if (bAsk)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		return;
	}
	PC->SetInputMode(FInputModeGameOnly());
}

void UBSPvpHudWidget::Leave()
{
	AskQuit(false);
	if (ABSPvpDirector* D = Director.Get()) { D->Abandon(); }
}

bool UBSPvpHudWidget::TakeMouse(const FVector2D& ScreenAt, bool bClick)
{
	if (!bQuitAsk)
	{
		return false;
	}
	const FGeometry& Geo = GetCachedGeometry();
	const FVector2f Size(Geo.GetLocalSize());
	const FVector2f At(Geo.AbsoluteToLocal(ScreenAt));
	const float K = IBSPvpCanvas::Height / FMath::Max(Size.Y, 1.f);
	for (int32 I = 0; I < 2; ++I)
	{
		const FBSMenuRect R = FBSPvpVitals::QuitButton(BaseWidth, I);
		const float X = At.X * K;
		const float Y = At.Y * K;
		if (X < R.X || X > R.Right() || Y < R.Y || Y > R.Bottom()) { continue; }
		bQuitYes = I == 1;
		if (!bClick) { break; }
		if (I == 1) { Leave(); }
		else { AskQuit(false); }
		break;
	}
	return true; // ni regard ni frappe tant que la question est posée
}

bool UBSPvpHudWidget::Project(const FVector& World, FBSMenuPoint& Out, float& OutFarM) const
{
	const APlayerController* PC = GetOwningPlayer();
	const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!Camera)
	{
		return false;
	}
	const FVector Local = Camera->GetCameraRotation().UnrotateVector(World - Camera->GetCameraLocation());
	OutFarM = static_cast<float>(Local.Size()) / 100.f;
	const float Deep = FMath::Max(static_cast<float>(Local.X), 1.f) * FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	Out.X = (0.5f + 0.5f * static_cast<float>(Local.Y) / Deep) * BaseWidth;
	Out.Y = 0.5f * IBSPvpCanvas::Height - 0.5f * static_cast<float>(Local.Z) / Deep * BaseWidth;
	return Local.X > 50.0;
}

bool UBSPvpHudWidget::IsClearTo(const FVector& World, const AActor* Skip) const
{
	const APlayerController* PC = GetOwningPlayer();
	const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!Camera)
	{
		return false;
	}
	FCollisionQueryParams Without;
	Without.AddIgnoredActor(Skip);
	Without.AddIgnoredActor(PC->GetPawn());
	FHitResult Hit;
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Camera->GetCameraLocation(), World, FCollisionObjectQueryParams(ECC_WorldStatic), Without);
	for (const FHitResult& Block : Hits)
	{
		// Un mur du Débordement arrête les corps jusqu'à 6 m mais se voit à 1,4 m : au-dessus, l'œil passe comme la caméra
		const UPrimitiveComponent* Part = Block.GetComponent();
		const bool bUnseen = Part && Part->GetCollisionResponseToChannel(ECC_Camera) == ECR_Ignore
			&& (Block.bStartPenetrating || Block.ImpactPoint.Z > Director->GetActorLocation().Z + BSPvpScreensImpl::SeenWallCm);
		if (!bUnseen) { return false; }
	}
	for (TActorIterator<ABSPvpFanal> It(GetWorld()); It; ++It)
	{
		if (It->ActorLineTraceSingle(Hit, Camera->GetCameraLocation(), World, ECC_WorldDynamic, Without)) { return false; }
	}
	return true;
}

bool UBSPvpHudWidget::IsFoeAimed(const UBSMatchHeroRig& Rig) const
{
	const APlayerController* PC = GetOwningPlayer();
	const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	const AActor* Hero = Rig.GetOwner();
	if (!Camera || !Hero)
	{
		return false;
	}
	// Même départ que la visée des coups (SolveAim) : à hauteur du héros, jamais derrière le mur où passe la caméra
	const FVector Lens = Camera->GetCameraLocation();
	const FVector Axis = UBSHeroViewComponent::AimAxis(*PC);
	const FVector From = Lens + Axis * FMath::Max(FVector::DotProduct(Hero->GetActorLocation() - Lens, Axis), 0.0);
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Without;
	Without.AddIgnoredActor(Hero);
	FHitResult Hit;
	const FVector End = From + Axis * Data->Vitals.Aim.TargetRangeM * 100.f;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, From, End, Solid, Without);
	const float ReachCm = (Rig.GetReachM() + BSPvpScreensImpl::AimMarginM) * 100.f;
	// Les murs d'un Fanal ne sont ni du décor fixe ni un corps : ils cachent ce qui est derrière, et seul l'adverse se vise
	for (TActorIterator<ABSPvpFanal> It(GetWorld()); It; ++It)
	{
		FHitResult Wall;
		if (It->ActorLineTraceSingle(Wall, From, End, ECC_WorldDynamic, Without) && (!bHit || Wall.Distance < Hit.Distance))
		{
			return It->CanReceiveHitFrom(*Hero) && FVector::Dist(Hero->GetActorLocation(), Wall.ImpactPoint) <= ReachCm;
		}
	}
	if (!bHit)
	{
		return false;
	}
	const AActor* Struck = Hit.GetActor();
	const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Struck);
	const ABSBossBase* Big = Cast<ABSBossBase>(Struck);
	const UBSPvpHeroTag* Rival = UBSPvpHeroTag::Of(Struck);
	const UBSPvpHeroTag* Mine = UBSPvpHeroTag::Of(Hero);
	const bool bFoe = (Foe && !Foe->IsDead()) || (Big && !Big->IsDead()) || (Rival && Mine && Rival->Team != Mine->Team && Rival->CanBeHit());
	return bFoe && FVector::Dist(Hero->GetActorLocation(), Hit.ImpactPoint) <= ReachCm;
}

void UBSPvpHudWidget::ReadVitals(const FBSPvpFighter& Me, FBSPvpVitalsFrame& Out)
{
	const ABSPvpDirector* D = Director.Get();
	const FBSPvpMatch& Match = *D->GetMatch();
	const bool bPad = ArePadKeys();
	Out.bDown = Me.bDown;
	Out.BackS = Me.bDown ? FMath::Max(Me.BackAt - Match.Clock(), 0.f) : 0.f;
	if (const UBSMatchHeroRig* Rig = Me.Rig.Get())
	{
		Out.Health = Rig->GetHealth();
		Out.MaxHealth = Rig->GetMaxHealth();
		const auto Ready = [](float Cooldown) { return Cooldown < 0.f ? -1.f : 1.f - Cooldown; };
		const int32 Hero = FMath::Max(BSMenuCatalog::HeroIds().Find(Me.HeroId), 0);
		const auto Icon = [this, Hero](int32 I) { return Data->Icons.IsValidIndex(Hero * 3 + I) ? Data->Icons[Hero * 3 + I] : FString(); };
		Out.Abilities[0] = FBSPvpAbility{Ready(Rig->GetDashCooldown()), Icon(0), BSPvpScreensImpl::KeyName(TEXT("dash"), bPad, bPad ? TEXT("RB") : TEXT("MAJ")), false};
		Out.Abilities[1] = FBSPvpAbility{Ready(Rig->GetSkillCooldown()), Icon(1), BSPvpScreensImpl::KeyName(TEXT("skill"), bPad, bPad ? TEXT("LT") : TEXT("CLIC D")), false};
		Out.Abilities[2] = FBSPvpAbility{Rig->GetUltimate(), Icon(2), BSPvpScreensImpl::KeyName(TEXT("ultimate"), bPad, bPad ? TEXT("Y") : TEXT("E")), true};
		Out.SinceAttackS = Rig->SinceAttack();
		if (const AActor* Fighter = Rig->GetOwner()) { Out.Beat = FBSHudReading::BeatOf(*Fighter); }
		Out.bAimed = !Me.bDown && IsFoeAimed(*Rig);
	}
	IBSPvpDesk& Desk = Director->Desk();
	if (const FBSPlayerProgress* P = Desk.Player())
	{
		Out.Level = P->Level;
		Out.XpShare = FMath::Clamp(static_cast<float>(P->Xp) / static_cast<float>(FMath::Max(Desk.XpNeeded(), 1)), 0.f, 1.f);
		for (const auto& Kind : BSPvpScreensImpl::PurseKinds)
		{
			if (Smithy->IsOpen()) { break; }   // la bande porte déjà la bourse
			const int32 Held = P->Wallet.Amount(Kind[0]);
			if (Held > 0 || FCString::Strcmp(Kind[0], TEXT("sap")) != 0) { Out.Purse.Add(FBSPvpPurse{Kind[1], Held}); }
		}
	}
	Out.Offers = Band->IsOpen() ? 0 : Desk.OfferCount();
	Out.OfferKey = BSPvpScreensImpl::KeyName(TEXT("open_offer"), bPad, bPad ? TEXT("LB") : TEXT("C"));
	Band->TakeKey = Out.OfferKey;
	Out.bForge = Desk.IsForgeWorthOpening() && !Band->IsOpen() && !Smithy->IsOpen();
	Out.bForgeOpen = Smithy->IsOpen();
	Out.bForgeShut = !Desk.ForgeAccess().IsOpen();
	Out.ForgeKey = BSPvpScreensImpl::KeyName(TEXT("interact"), bPad, bPad ? TEXT("X") : TEXT("F"));
	Smithy->BuyKey = Out.ForgeKey;
	Smithy->bPageKeys = !BSPvpScreensImpl::IsHeroKey(bPad ? EKeys::Gamepad_DPad_Left : EKeys::Left) && !BSPvpScreensImpl::IsHeroKey(bPad ? EKeys::Gamepad_DPad_Right : EKeys::Right);
	Hud->bAffixKeys = bPad || (!BSPvpScreensImpl::IsHeroKey(EKeys::Up) && !BSPvpScreensImpl::IsHeroKey(EKeys::Down));
	Hud->bAffixClick = !BSPvpScreensImpl::IsHeroKey(EKeys::MiddleMouseButton);
	for (int32 I = 0; I < 9; ++I)
	{
		const bool bFree = !BSPvpScreensImpl::IsDigitTaken(I);
		Hud->bPickKeys[I] = bFree;
		if (I < 3) { Smithy->bPickKeys[I] = Band->bPickKeys[I] = bFree; }
	}
	Band->RerollKey = BSPvpScreensImpl::KeyName(TEXT("offer_reroll"), bPad, bPad ? TEXT("CROIX HAUT") : TEXT("R"));
	if (const ABSBossBase* Boss = SeenBoss.Get(); Boss && !Boss->IsDead())
	{
		Out.bBoss = true;
		Out.BossHealth = Boss->GetHealth();
		Out.BossMaxHealth = Boss->GetMaxHealth();
		Out.BossName = BSLangue::ShowKept(Boss->GetBossData().Name);
	}
	Out.bBandOpen = Band->IsOpen();
	Out.bSendsOpen = Hud->IsMenuOpen();
	Out.bAsked = Hud->IsAskedByAlly(Match);
	Out.HurtAgeS = HurtAge;
	const APlayerController* PC = GetOwningPlayer();
	if (const APawn* Body = PC ? PC->GetPawn() : nullptr)
	{
		FVector From = HurtFrom;
		Director->HurtOrigin(HurtAge, From);
		const FVector To = From - Body->GetActorLocation();
		if (To.Size2D() > 1.0) { Out.HurtRad = FMath::DegreesToRadians(static_cast<float>(FRotator::NormalizeAxis(To.Rotation().Yaw - PC->GetControlRotation().Yaw))); }
		else { Out.HurtAgeS = 100.f; }
	}
	Out.bCaptions = Data->Options.bCaptions;
	if (const APawn* Listener = PC ? PC->GetPawn() : nullptr)
	{
		Out.Ear = Listener->GetActorLocation();
		Out.EarYaw = static_cast<float>(PC->GetControlRotation().Yaw);
	}
	Out.bQuitAsk = bQuitAsk;
	Out.bQuitYes = bQuitYes;
	Out.bHosts = Director->Witness != nullptr;
	Out.bPad = bPad;
	Out.bAim = !Match.IsFinished();
	Out.AimDrop = UBSHeroViewComponent::AimScreenDrop(GetOwningPlayer());
	Out.Lock = FBSHudReading::LockOf(GetOwningPlayer());
	Out.bAimed = Out.bAimed && !Out.Lock.bOn; // une seule forme sur la cible
}

void UBSPvpHudWidget::ReadMonsters(FBSPvpVitalsFrame& Out, float Dt)
{
	using namespace BSPvpScreensImpl;
	const ABSPvpDirector* D = Director.Get();
	const APawn* Me = GetOwningPlayerPawn();
	if (!Me)
	{
		return;
	}
	BarWait -= Dt;
	const bool bLook = BarWait <= 0.f;
	if (bLook)
	{
		BarWait = Data->Hud.Markers.RefreshS;
		HiddenBars.Reset();
	}
	const FBSFoeBarsSight Sight(GetOwningPlayer(), BaseWidth);
	if (!Sight.IsValid()) { return; }
	Out.Reticle = Sight.Reticle();
	Out.ScreenW = BaseWidth;
	if (const ACharacter* Body = Cast<ACharacter>(Me); Body && !Out.bDown) { Out.Hero = Sight.Hero(*Body, HeroTallM, HeroWideM); }
	// Seulement la moitié où se tient le héros : les vies de l'autre côté du mur se liraient à travers lui
	const double Side = BSWaveWorld::ToArena(Me->GetActorLocation(), D->GetActorLocation()).X;
	for (const ABSPvpDirector::FBody& B : D->GetBodies())
	{
		ABSEnemyBase* Foe = B.Enemy.Get();
		const FBSPvpMonster* M = Foe ? D->GetMatch()->FindMonster(B.Id) : nullptr;
		if (!M || Side * static_cast<double>(BSDebordementRules::Side(M->Zone)) <= 0.0)
		{
			continue;
		}
		FBSRunHudFoe Bar;
		// Élite : ses affixes s'écrivent, comme en solo ; un mini-boss ou un Champion sans affixe garde sa barre large
		if (!Sight.Read(*Foe, Bar)) { continue; }
		Bar.bElite = Bar.bElite || M->Entry.bElite || M->bMiniboss;
		if (bLook && !IsClearTo(FBSFoeBarsSight::Above(*Foe), Foe)) { HiddenBars.Add(B.Id); }
		if (HiddenBars.Contains(B.Id)) { continue; }
		Bar.bSent = M->bSent && Data->Vitals.bSentTeamColor;
		if (Bar.bSent) { Bar.Tint = Vitals->SentTint(M->Sender == D->LocalTeam()); }
		Out.Monsters.Add(Bar);
	}
}

void UBSPvpHudWidget::ReadThreats(const FBSPvpFighter& Me, FBSPvpVitalsFrame& Out) const
{
	const ABSPvpDirector* D = Director.Get();
	const APlayerController* PC = GetOwningPlayer();
	const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	const AActor* Hero = Me.Body.Get();
	if (!Hero || !Camera || Me.bDown || D->GetMatch()->IsFinished())
	{
		return;
	}
	const FVector Here = Hero->GetActorLocation();
	const FVector Lens = Camera->GetCameraLocation();
	const FRotator View = Camera->GetCameraRotation();
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	const auto Look = [&](const FVector& At, FBSMatchThreat::EKind Kind)
	{
		FBSMatchThreat T;
		T.Kind = Kind;
		T.DistM = static_cast<float>(FVector::Dist(Here, At)) / 100.f;
		if (T.DistM > BSMatchPlay::ThreatFarM) { return; }
		T.Way = BSMatchPlay::EdgeWay(View.UnrotateVector(At - Lens), TanHalf, BaseWidth / IBSPvpCanvas::Height, BSPvpScreensImpl::ThreatSafe);
		if (T.Way.SizeSquared() > 0.5) { Out.Threats.Add(T); }
	};
	if (const ABSBossBase* Big = SeenBoss.Get(); Big && !Big->IsDead()) { Look(Big->GetActorLocation(), FBSMatchThreat::EKind::Boss); }
	// De l'autre côté du mur, un monstre ne peut rien au héros : il ne se signale pas
	const auto SideOf = [D](const FVector& At) { return BSWaveWorld::ToArena(At, D->GetActorLocation()).X; };
	const double Mine = SideOf(Here);
	for (const ABSPvpDirector::FBody& B : D->GetBodies())
	{
		const ABSEnemyBase* Foe = B.Enemy.Get();
		if (Foe && !Foe->IsDead() && Mine * SideOf(Foe->GetActorLocation()) > 0.0)
		{
			Look(Foe->GetActorLocation(), Foe->IsWindingUp() ? FBSMatchThreat::EKind::Windup : FBSMatchThreat::EKind::Foe);
		}
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		if (!It->IsReflected() && Mine * SideOf(At) > 0.0 && FVector::DotProduct(It->GetDirection(), Here - At) > 0.0) { Look(At, FBSMatchThreat::EKind::Shot); }
	}
	BSMatchPlay::PickThreats(Out.Threats, BSPvpScreensImpl::MaxThreats);
}

void UBSPvpHudWidget::ReadPlayers(FBSPvpHudFrame& Out, float Dt)
{
	const ABSPvpDirector* D = Director.Get();
	LookWait -= Dt;
	const bool bLook = LookWait <= 0.f;
	if (bLook)
	{
		LookWait = Data->Hud.Markers.RefreshS;
		HiddenSlots.Reset();
	}
	for (const FBSPvpFighter& F : D->GetFighters())
	{
		FBSPvpHudFrame::FPlayer& P = Out.Players.AddDefaulted_GetRef();
		P.Slot = F.Slot;
		P.Name = Data->HeroName(F.HeroId);
		const ACharacter* Body = F.Body.Get();
		if (!Body || F.bDown || F.Slot == D->LocalSlot) { continue; }
		const FVector Feet = Body->GetActorLocation() - FVector(0.f, 0.f, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FVector Tag = Feet + FVector(0.f, 0.f, Data->Hud.Markers.HeightM * 100.f);
		// Un allié reste repéré à travers le décor, comme dans Godot : seul l'adversaire se cache
		if (bLook && F.Team != D->LocalTeam() && !IsClearTo(Tag, Body)) { HiddenSlots.Add(F.Slot); }
		float FarM = 0.f;
		P.bOnScreen = Project(Tag, P.Screen, FarM) && !HiddenSlots.Contains(F.Slot) && P.Screen.X >= 0.f && P.Screen.X <= BaseWidth && P.Screen.Y <= IBSPvpCanvas::Height;
	}
}

void UBSPvpHudWidget::WatchBoss()
{
	ABSBossBase* Now = Director->GetBoss();
	ABSBossBase* Before = SeenBoss.Get();
	if (Now == Before)
	{
		return;
	}
	if (Before)
	{
		Before->OnStaggerChanged.RemoveDynamic(this, &UBSPvpHudWidget::HandleStagger);
		Before->OnStaggered.RemoveDynamic(this, &UBSPvpHudWidget::HandleStaggered);
	}
	SeenBoss = Now;
	if (Now)
	{
		const FBSBossData Sheet = Now->GetBossData();
		Vitals->StartBoss(Sheet.PhaseThresholds, Sheet.IntroTime);
		Now->OnStaggerChanged.AddUniqueDynamic(this, &UBSPvpHudWidget::HandleStagger);
		Now->OnStaggered.AddUniqueDynamic(this, &UBSPvpHudWidget::HandleStaggered);
	}
}

void UBSPvpHudWidget::WatchRig(UBSMatchHeroRig* Rig)
{
	if (HurtRig.Get() == Rig)
	{
		return;
	}
	if (UBSMatchHeroRig* Before = HurtRig.Get()) { Before->OnHurt.RemoveAll(this); }
	HurtRig = Rig;
	if (Rig) { Rig->OnHurt.AddUObject(this, &UBSPvpHudWidget::HandleHurt); }
	bOptionsDue = true;
}

void UBSPvpHudWidget::HandleHurt(const FVector& From)
{
	HurtFrom = From;
	HurtAge = 0.f;
}

void UBSPvpHudWidget::HandleStagger(float Value, float Maximum) { Vitals->Boss.SetStagger(Value, Maximum); }
void UBSPvpHudWidget::HandleStaggered() { Vitals->Boss.SetStunned(); }

void UBSPvpHudWidget::PlaySounds()
{
	UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>();
	for (const FString& Id : Hud->TakeSounds())
	{
		if (Audio) { Audio->PlayEvent(Id, FVector::ZeroVector, false); }
	}
}

void UBSPvpHudWidget::KeepGuides()
{
	const TArray<FString> Fresh = Hud->TakeSeenGuides();
	if (Fresh.Num() == 0 || !GConfig)
	{
		return;
	}
	FString Kept;
	GConfig->GetString(BSPvpScreensImpl::GuideSection, BSPvpScreensImpl::GuideKey, Kept, GGameUserSettingsIni);
	for (const FString& Flag : Fresh) { Kept += (Kept.IsEmpty() ? FString() : FString(TEXT(","))) + Flag; }
	GConfig->SetString(BSPvpScreensImpl::GuideSection, BSPvpScreensImpl::GuideKey, *Kept, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UBSPvpHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2f Size(MyGeometry.GetLocalSize());
	if (Size.Y > 1.f) { BaseWidth = Size.X / Size.Y * IBSPvpCanvas::Height; }
	ABSPvpDirector* D = Director.Get();
	const FBSPvpMatch* Match = D ? D->GetMatch() : nullptr;
	const FBSPvpFighter* Me = Match ? D->Local() : nullptr;
	// Une image longue ne fait pas sauter une animation
	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	const bool bPlaying = Me && !Match->IsFinished();
	ShownK = FMath::FInterpConstantTo(ShownK, bPlaying && bShown ? 1.f : 0.f, Dt, 1.f / BSPvpScreensImpl::FadeS);
	VerdictK = FMath::FInterpConstantTo(VerdictK, Me && bShown ? 1.f : 0.f, Dt, 1.f / BSPvpScreensImpl::FadeS);
	if (!Me)
	{
		return;
	}
	HurtAge += Dt;
	WatchRig(Me->Rig.Get());
	WatchBoss();
	if (bOptionsDue) { ApplyOptions(); }
	if (!bPlaying)
	{
		AskQuit(false);
		CloseBand();
		CloseForge();
		SendsHeldS = -1.f;
		Hud->OpenMenu(false);
	}
	else
	{
		if (SendsHeldS >= 0.f && (SendsHeldS += InDeltaTime) >= BSPvpScreensImpl::SendsHoldS)
		{
			SendsHeldS = -1.f;
			CloseBand();
			CloseForge();
			Hud->OpenMenu(true);
		}
		TickBand(*Me, Dt);
		TickForge(Dt);
	}
	FBSPvpVitalsFrame Life;
	ReadVitals(*Me, Life);
	ReadMonsters(Life, Dt);
	ReadThreats(*Me, Life);
	Vitals->Update(Dt, Life);
	const APlayerController* Viewer = GetOwningPlayer();
	FBSPvpHudFrame Frame;
	Frame.LocalSlot = D->LocalSlot;
	ReadPlayers(Frame, Dt);
	Frame.bPad = ArePadKeys();
	Frame.MenuKey = BSPvpScreensImpl::KeyName(TEXT("pvp_sends"), Frame.bPad, Frame.bPad ? TEXT("L3") : TEXT("B"));
	if (Frame.bPad && (Frame.MenuKey == TEXT("L3") || Frame.MenuKey == TEXT("R3"))) { Frame.MenuKey = Hud->TrF(TEXT("pvp.forge.held"), {{TEXT("key"), Frame.MenuKey}}); }
	if (const std::string Send = BSPvpForgeRules::AcceptKey(BSPvpScreensImpl::MappedKeys()); !Frame.bPad && Send != "Enter") { Frame.SendKey = BSSettingsModel::LabelOf(Send); }
	Frame.AffixLabels = Data->Affixes;
	if (const FBSProgressionData* Sheet = D->Desk().Data()) { Frame.Cards = &Sheet->Duel; }
	Frame.bFoeItems = bPlaying && !bQuitAsk && !Band->IsOpen() && !Smithy->IsOpen() && Viewer && UBSInputBinder::IsDown(*Viewer, TEXT("sheet"));
	Frame.FoeItemsKey = BSPvpScreensImpl::KeyName(TEXT("sheet"), Frame.bPad, Frame.bPad ? TEXT("Vue") : TEXT("Tab"));
	if (const ABSBossBase* Boss = SeenBoss.Get()) { Frame.BossName = BSLangue::ShowKept(Boss->GetBossData().Name); }
	const ABSPvpFanal* Home = D->GetFanal(D->LocalTeam());
	if (Viewer && Viewer->PlayerCameraManager && Home)
	{
		const FVector Way = Home->GetFlamePoint() - Viewer->PlayerCameraManager->GetCameraLocation();
		Frame.bFanalWay = Way.Size2D() > 1.0;
		Frame.FanalRad = FMath::DegreesToRadians(static_cast<float>(FRotator::NormalizeAxis(Way.Rotation().Yaw - Viewer->PlayerCameraManager->GetCameraRotation().Yaw)));
	}
	Hud->bReduceMotion = Data->Options.bReduceMotion;
	Hud->FeedBottom = Smithy->IsOpen() ? FBSPvpForgeBand::Bounds(BaseWidth).Y : 0.f;
	Hud->BandTop = Band->IsOpen() ? FBSPvpOfferBand::Bounds(BaseWidth).Y : 0.f;
	Frame.bForge = Life.bForge && !Life.bForgeShut;
	Frame.ForgeKey = Life.ForgeKey;
	const TArray<FBSPvpEvent> News = D->TakeHudEvents();
	Hud->Update(Dt, *Match, News, Frame);
	for (const FBSTransformationDef& Form : D->TakeForms())
	{
		Hud->Feed.Push(TEXT("form"), Hud->TrF(Form.bAwakening ? TEXT("pvp.msg.awakening") : TEXT("pvp.msg.form"), {{TEXT("name"), BSLangue::Tr(Form.Name)}}), BSLangue::Tr(Form.Sub));
	}
	PlaySounds();
	KeepGuides();
}

int32 UBSPvpHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!Hud || !Vitals || FMath::Max(ShownK, VerdictK) <= 0.01f)
	{
		return Base;
	}
	FBSPvpSlateCanvas Slate(OutDrawElements, Base, AllottedGeometry, Textures);
	FBSPvpFitCanvas C(Slate);
	BSKeyGlyph::SetPadShown(ArePadKeys());
	if (ShownK > 0.01f)
	{
		C.SetMaster(ShownK);
		Vitals->DrawWorld(C);
		BSPvpHudView::Draw(C, *Hud);
		Band->Draw(C, Data->Hud.Pal, ArePadKeys());
		Smithy->Draw(C, Data->Hud.Pal, ArePadKeys());
		Vitals->DrawScreen(C);
		C.Flush();
	}
	C.SetMaster(VerdictK);
	BSPvpHudView::DrawVerdict(C, *Hud);
	C.Finish();
	return Slate.LastLayer();
}

// --- Écrans pleins --------------------------------------------------------------------------------------------------

void UBSPvpPageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
}

bool UBSPvpPageWidget::IsVeiled() const { return UBSMenuTransit::IsHiding(GetWorld()) || UBSMenuTransit::IsLeaving(GetWorld()); }

void UBSPvpPageWidget::PlaySound(const FString& EventId) const
{
	UBSAudioSubsystem* Audio = GetWorld() ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio && !EventId.IsEmpty()) { Audio->PlayEvent(EventId, FVector::ZeroVector, false); }
}

void UBSPvpPageWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!HasPage() || UBSMenuTransit::IsHiding(GetWorld()))
	{
		return; // l'entrée de l'écran se joue une fois le voile levé
	}
	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	TickStick(Dt);
	PageTick(Dt);
}

int32 UBSPvpPageWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!HasPage())
	{
		return Base;
	}
	FBSPvpSlateCanvas Slate(OutDrawElements, Base, AllottedGeometry, Textures);
	FBSPvpFitCanvas C(Slate);
	PageDraw(C);
	C.Finish();
	return Slate.LastLayer();
}

FReply UBSPvpPageWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	using namespace BSPvpScreensImpl;
	if (!HasPage())
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (IsVeiled())
	{
		return FReply::Handled();
	}
	const FKey Key = InKeyEvent.GetKey();
	PagePad(Key.IsGamepadKey());
	if (IsUp(Key)) { PageMove(EMove::Up, InKeyEvent.IsRepeat()); }
	else if (IsDown(Key)) { PageMove(EMove::Down, InKeyEvent.IsRepeat()); }
	else if (IsLeft(Key)) { PageMove(EMove::Left, InKeyEvent.IsRepeat()); }
	else if (IsRight(Key)) { PageMove(EMove::Right, InKeyEvent.IsRepeat()); }
	else if (InKeyEvent.IsRepeat()) { return FReply::Handled(); } // seule la navigation se répète
	else if (IsAccept(Key) || Key == EKeys::SpaceBar) { PageAccept(true, false); }
	else if (Key == EKeys::Gamepad_Special_Right) { PageAccept(true, true); }
	else if (IsBack(Key)) { PageCancel(); }
	else { return Super::NativeOnKeyDown(InGeometry, InKeyEvent); }
	return FReply::Handled();
}

FReply UBSPvpPageWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (HasPage() && (BSPvpScreensImpl::IsAccept(Key) || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_Special_Right))
	{
		PageAccept(false, Key == EKeys::Gamepad_Special_Right);
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

FReply UBSPvpPageWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey Key = InAnalogEvent.GetKey();
	if (HasPage() && (Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY))
	{
		(Key == EKeys::Gamepad_LeftX ? Stick.X : Stick.Y) = InAnalogEvent.GetAnalogValue();
		return FReply::Handled();
	}
	return Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}

void UBSPvpPageWidget::TickStick(float Dt)
{
	static_assert(static_cast<int32>(EMove::Up) == FBSPvpStick::Up && static_cast<int32>(EMove::Right) == FBSPvpStick::Right, "mêmes directions");
	const FBSPvpStick::EStep Did = Stick.Step(Dt);
	if (Did == FBSPvpStick::EStep::None || IsVeiled()) { return; }
	PagePad(true);
	PageMove(static_cast<EMove>(Stick.Way()), Did == FBSPvpStick::EStep::Repeat);
}

FBSMenuPoint UBSPvpPageWidget::ToBase(const FGeometry& Geo, const FPointerEvent& Event) const
{
	const FVector2f Local = Geo.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const float K = IBSPvpCanvas::Height / FMath::Max(static_cast<float>(Geo.GetLocalSize().Y), 1.f);
	return FBSMenuPoint{Local.X * K, Local.Y * K};
}

FReply UBSPvpPageWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!HasPage())
	{
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}
	if (!InMouseEvent.GetCursorDelta().IsNearlyZero() && !IsVeiled())
	{
		PagePad(false);
		PageHover(FBSPvpMeasureCanvas(InGeometry), ToBase(InGeometry, InMouseEvent));
	}
	return FReply::Handled();
}

FReply UBSPvpPageWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!HasPage())
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	if (!IsVeiled())
	{
		PagePad(false);
		if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton) { PageClick(FBSPvpMeasureCanvas(InGeometry), ToBase(InGeometry, InMouseEvent), true); }
	}
	// Un clic dans le vide ne fait pas perdre le clavier à l'écran
	SetKeyboardFocus();
	// Relâcher hors de la fenêtre compte aussi
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UBSPvpPageWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!HasPage())
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton) { PageClick(FBSPvpMeasureCanvas(InGeometry), ToBase(InGeometry, InMouseEvent), false); }
	return FReply::Handled().ReleaseMouseCapture();
}

void UBSPvpPageWidget::NativeOnFocusLost(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnFocusLost(InFocusEvent);
	if (HasPage()) { PageAccept(false, false); }
}

void UBSPvpPageWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
	if (HasPage()) { PageAccept(false, false); }
}

// --- Salon ----------------------------------------------------------------------------------------------------------

void UBSPvpLobbyWidget::Setup(const TSharedRef<FBSPvpScreenData>& InData, UBSMenuTextures* InTextures, const FString& LocalHero, int64 InSeed, const TArray<FString>& Choices)
{
	Data = InData;
	Textures = InTextures;
	TArray<FBSPvpHeroCard> Cards;
	for (const FBSMenuHero& Hero : Data->Catalog.Heroes)
	{
		FBSPvpHeroCard& Card = Cards.AddDefaulted_GetRef();
		Card.Id = Hero.Id;
		Card.Name = Hero.Name;
		Card.Role = Hero.Role;
		Card.Art = Hero.Art;
		Card.Bust = Hero.FaceUv;
		Card.Cut = Hero.Cut;
		if (const FSlateBrush* Brush = Textures != nullptr ? Textures->Drawn(Hero.Cut, 1e9f) : nullptr; Brush != nullptr && Brush->ImageSize.Y > 0.f) { Card.CutRatio = static_cast<float>(Brush->ImageSize.X / Brush->ImageSize.Y); }
		Card.bPlayable = !Hero.bLocked;
	}
	Lobby = MakeUnique<FBSPvpLobby>(Data->Lobby, Data->Catalog.Texts, Cards, LocalHero, InSeed, Choices);
	Lobby->SetComfort(Data->Options.Cinematic < 2 && !Data->Options.bReduceMotion, Data->Options.bPhotosensitive);
}

void UBSPvpLobbyWidget::PageTick(float Dt)
{
	Lobby->Update(Dt);
	for (const FString& Id : Lobby->TakeSounds()) { PlaySound(Id); }
}

void UBSPvpLobbyWidget::PageDraw(IBSPvpCanvas& C) const { Lobby->Draw(C); }
void UBSPvpLobbyWidget::PageAccept(bool bPressed, bool bStart) { Lobby->Accept(bPressed, bStart); }
void UBSPvpLobbyWidget::PageCancel() { Lobby->Cancel(); }
void UBSPvpLobbyWidget::PagePad(bool bPad) { Lobby->SetPad(bPad); }
void UBSPvpLobbyWidget::PageHover(const IBSPvpCanvas& C, const FBSMenuPoint& P) { Lobby->Hover(Lobby->ItemAt(C, P)); }
void UBSPvpLobbyWidget::PageClick(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed) { Lobby->Click(C, P, bPressed); }

void UBSPvpLobbyWidget::PageMove(EMove Way, bool bRepeat)
{
	if (Way == EMove::Up || Way == EMove::Down) { Lobby->MoveFocus(Way == EMove::Up ? -1 : 1); }
	else { Lobby->Side(Way == EMove::Left ? -1 : 1); }
}

// --- Fin de partie --------------------------------------------------------------------------------------------------

void UBSPvpEndWidget::Setup(const TSharedRef<FBSPvpScreenData>& InData, UBSMenuTextures* InTextures, const ABSPvpDirector& Director, ABSPvpEndStage* InStage)
{
	Data = InData;
	Textures = InTextures;
	TArray<FBSPvpEndPlayer> Players;
	for (const FBSPvpFighter& F : Director.GetFighters())
	{
		FBSPvpEndPlayer& P = Players.AddDefaulted_GetRef();
		P.Slot = F.Slot;
		P.Name = Data->HeroName(F.HeroId);
		P.bLocal = F.Slot == Director.LocalSlot;
		P.bBot = F.IsDriven();
		P.Values[static_cast<int32>(EBSPvpEndColumn::Kills)] = F.Kills;
	}
	Screen = MakeUnique<FBSPvpEndScreen>(Data->End, Data->Catalog.Texts, BSPvpEndModel::Gather(*Director.GetMatch(), Players, Director.LocalSlot));
	Stage = InStage;
	Screen->OpenNow(); // le HUD a déjà attendu la chute du Fanal
	Screen->SetStaged(InStage != nullptr);
	if (InStage)
	{
		Screen->HoldTable(InStage->GetTableDelay());
		Screen->HoldTitle(InStage->GetTitleDelay());
	}
}

void UBSPvpEndWidget::PageTick(float Dt)
{
	Screen->Update(Dt);
	if (ABSPvpEndStage* Scene = Stage.Get())
	{
		Scene->RaiseFor(Screen->TableK() > 0.f);
		TArray<FBSPvpEndName> Names = Scene->GetNames();
		for (FBSPvpEndName& N : Names) { N.Name = Data->HeroName(N.Name); }
		Screen->SetNames(Names);
	}
	PlaySound(Screen->TakeSound());
}

void UBSPvpEndWidget::PageDraw(IBSPvpCanvas& C) const { Screen->Draw(C); }
void UBSPvpEndWidget::PageMove(EMove Way, bool bRepeat)
{
	if (bRepeat) { return; } // trois boutons : une direction tenue ne presse ni le tableau ni le choix
	Screen->Move(Way == EMove::Up || Way == EMove::Left ? -1 : 1);
	Screen->AnyPress();
}
void UBSPvpEndWidget::PagePad(bool bPad) { Screen->SetPad(bPad); }
void UBSPvpEndWidget::PageHover(const IBSPvpCanvas& C, const FBSMenuPoint& P) { Screen->Hover(Screen->ButtonAt(C, P)); }

void UBSPvpEndWidget::PageAccept(bool bPressed, bool bStart)
{
	if (bPressed)
	{
		// Encore verrouillé : l'appui compte pour le calme demandé, pas pour un choix
		if (Screen->IsUnlocked()) { Screen->Confirm(); }
		Screen->AnyPress();
	}
}

void UBSPvpEndWidget::PageCancel()
{
	if (Screen->IsUnlocked()) { Screen->Cancel(); }
	Screen->AnyPress();
}

void UBSPvpEndWidget::PageClick(const IBSPvpCanvas& C, const FBSMenuPoint& P, bool bPressed)
{
	if (!bPressed) { return; }
	const int32 Button = Screen->ButtonAt(C, P);
	if (Button >= 0) { Screen->Choose(Button); }
	Screen->AnyPress();
}
