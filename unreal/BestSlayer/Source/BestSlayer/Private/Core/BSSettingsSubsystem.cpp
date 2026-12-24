#include "Core/BSSettingsSubsystem.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Combat/BSFeedbackModels.h"
#include "Core/BSCoreMenuBridge.h"
#include "Core/BSKeyboardLayout.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

namespace BSSettingsSubsystemDetail
{
	/** Niveau Unreal d'un choix « Basse, Moyenne, Haute » ; −1 : celui de la qualité d'ensemble. */
	int32 LevelOf(int32 Choice, int32 Quality)
	{
		constexpr int32 Levels[] = {0, 1, 3};
		return Choice < 0 ? Quality : Levels[FMath::Min(Choice, 2)];
	}

	/** Silence après lequel un changement part sur le disque (s). */
	constexpr float WriteDelayS = 0.5f;
	constexpr float LayoutCheckS = 1.f;

	TWeakObjectPtr<UBSSettingsSubsystem> ActiveSettings;

	void SetVariable(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value);
		}
	}

	EWindowMode::Type ToWindowMode(int32 Setting)
	{
		return Setting == 0 ? EWindowMode::Fullscreen : (Setting == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	}
}

UBSSettingsSubsystem* UBSSettingsSubsystem::Get() { return BSSettingsSubsystemDetail::ActiveSettings.Get(); }

const FBSGameSettings& UBSSettingsSubsystem::Current()
{
	static const FBSGameSettings Start;
	const UBSSettingsSubsystem* Active = Get();
	return Active != nullptr && Active->Store.IsValid() ? Active->Store->Get() : Start;
}

bool UBSSettingsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningCommandlet() && Super::ShouldCreateSubsystem(Outer);
}

void UBSSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Disk = MakeUnique<FBSEngineDisk>(FBSEngineDisk::PlayerFolder());
	Store = MakeUnique<FBSSettingsStore>(*Disk);
	Store->OnSaveFailed = [this](const FString& Message)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s"), *Message);
		OnSaveFailed.Broadcast(Message);
	};
	const bool bFound = Store->Load();
	if (Store->WasDamaged())
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Réglages illisibles : fichier mis de côté, valeurs de départ reprises."));
	}
	if (!bFound)
	{
		// Premier lancement avec ce fichier : reprend ce que l'écran des options gardait dans GameUserSettings.ini
		FBSGameSettings Imported = Store->Get();
		if (BSCoreMenuBridge::ReadOldSettings(Imported))
		{
			Store->Change(Imported);
		}
	}
	// Premier lancement ou fichier perdu : la fenêtre et la qualité gardées par Unreal ne sont plus celles des options
	bVideoPending = !bFound || Store->WasDamaged();
	Shown = Store->Get();
	FBSHitstopModel::bAllowed = Shown.bHitstop;
	KnownLayout = GetLayout();
	RefreshKeys();
	LayoutTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSSettingsSubsystem::HandleLayout),
		BSSettingsSubsystemDetail::LayoutCheckS);
	Store->OnChanged = [this](EBSSettingsPart Part) { HandleChanged(Part); };
	BSSettingsSubsystemDetail::ActiveSettings = this;
}

void UBSSettingsSubsystem::Deinitialize()
{
	if (bWindowBound)
	{
		FViewport::ViewportResizedEvent.Remove(ResizeHandle);
		if (GEngine != nullptr && GEngine->GameViewport != nullptr)
		{
			GEngine->GameViewport->OnToggleFullscreen().Remove(FullscreenHandle);
		}
		bWindowBound = false;
	}
	FTSTicker::GetCoreTicker().RemoveTicker(WriteTicker);
	FTSTicker::GetCoreTicker().RemoveTicker(LayoutTicker);
	if (Store.IsValid())
	{
		// Un écran d'options encore ouvert à la fermeture du jeu : ses changements sont gardés
		Store->EndEdit();
	}
	if (Get() == this)
	{
		BSSettingsSubsystemDetail::ActiveSettings.Reset();
	}
	Super::Deinitialize();
}

void UBSSettingsSubsystem::ChangeSoon(const FBSGameSettings& New)
{
	Store->BeginEdit();
	Store->Change(New);
	FTSTicker::GetCoreTicker().RemoveTicker(WriteTicker);
	WriteTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSSettingsSubsystem::HandleWrite),
		BSSettingsSubsystemDetail::WriteDelayS);
}

bool UBSSettingsSubsystem::HandleWrite(float /*DeltaTime*/)
{
	Store->EndEdit();
	return false;
}

bool UBSSettingsSubsystem::HandleLayout(float /*DeltaTime*/)
{
	if (const FBSKeyLayout Now = GetLayout(); !(Now == KnownLayout))
	{
		KnownLayout = Now;
		RefreshKeys();
		OnChanged.Broadcast(EBSSettingsPart::Bindings);
	}
	return true;
}

// --- Commandes ------------------------------------------------------------------------------------------------------

FBSKeyLayout UBSSettingsSubsystem::GetLayout() const { return BSKeyboardLayout::Current(); }

TArray<FBSControlLine> UBSSettingsSubsystem::GetControls() const
{
	const FBSKeyLayout Layout = GetLayout();
	TArray<FBSControlLine> Out;
	for (const FBSInputActionDef& Def : BSSettingsModel::Actions())
	{
		if (!Def.bWired)
		{
			continue;
		}
		FBSControlLine Line;
		Line.Id = BSSaveJson::FromUtf8(Def.Id);
		Line.Label = Def.Label;
		Line.Group = Def.Group;
		Line.Keyboard = BSSettingsModel::LabelOf(Store->GetBindings().Get(Def.Id, EBSBindSlot::Keyboard), Layout);
		Line.Gamepad = BSSettingsModel::LabelOf(Store->GetBindings().Get(Def.Id, EBSBindSlot::Gamepad), Layout);
		Out.Add(MoveTemp(Line));
	}
	return Out;
}

FString UBSSettingsSubsystem::KeyLabel(const FString& Action, bool bGamepad) const
{
	TMap<FString, FString>& Labels = bGamepad ? GamepadLabels : KeyboardLabels;
	if (const FString* Known = Labels.Find(Action))
	{
		return *Known;
	}
	const EBSBindSlot Slot = bGamepad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard;
	const FString Label = BSSettingsModel::LabelOf(Store->GetBindings().Get(BSSaveJson::ToUtf8(Action), Slot), KnownLayout);
	Labels.Add(Action, Label);
	return Label;
}

void UBSSettingsSubsystem::RefreshKeys()
{
	MappedKeys = BSSettingsModel::Resolve(Store->GetBindings(), KnownLayout);
	KeyboardLabels.Reset();
	GamepadLabels.Reset();
}

// --- Application ----------------------------------------------------------------------------------------------------

void UBSSettingsSubsystem::HandleChanged(EBSSettingsPart Part)
{
	if (BSHasPart(Part, EBSSettingsPart::Audio) && GetWorld() != nullptr)
	{
		ApplyAudio(*GetWorld());
	}
	if (BSHasPart(Part, EBSSettingsPart::Bindings))
	{
		RefreshKeys();
	}
	const FBSGameSettings Before = Shown;
	const FBSGameSettings& Now = Store->Get();
	Shown = Now;
	FBSHitstopModel::bAllowed = Now.bHitstop;
	if (BSHasPart(Part, EBSSettingsPart::Video) && !bApplying)
	{
		if (Before.WindowMode != Now.WindowMode || Before.bVSync != Now.bVSync || Before.FpsCap != Now.FpsCap || Before.Quality != Now.Quality
			|| Before.Shadows != Now.Shadows || Before.Effects != Now.Effects)
		{
			ApplyVideo();
			ApplyRendering();
		}
		else if (Before.bTemporalAA != Now.bTemporalAA || Before.bGlow != Now.bGlow || Before.bAmbientOcclusion != Now.bAmbientOcclusion)
		{
			ApplyRendering();
		}
		// Le curseur d'échelle passe par ici à chaque cran : lui seul bouge, sans refaire la qualité ni écrire de fichier
		HandleResized(nullptr, 0);
	}
	OnChanged.Broadcast(Part);
}

void UBSSettingsSubsystem::ApplyAudio(const UWorld& World) const
{
	UBSAudioSubsystem* Audio = World.GetSubsystem<UBSAudioSubsystem>();
	if (Audio == nullptr)
	{
		return;
	}
	const FBSGameSettings& S = Store->Get();
	const auto Bus = [Audio](const TCHAR* Name, double Volume) { Audio->SetBusVolume(Name, static_cast<float>(Volume)); };
	const double General = S.Master * SoundShare;
	Bus(TEXT("Musique"), General * S.Music);
	Bus(TEXT("Effets"), General * S.Sfx);
	// L'Ambiance passe par les Effets (UBSAudioSubsystem::BusLinear) : le volume général y est déjà
	Bus(TEXT("Ambiance"), S.Ambience);
	Bus(TEXT("Voix"), General * S.Voices);
	Bus(TEXT("Interface"), General * S.Interface);
}

void UBSSettingsSubsystem::SetSoundShare(const UWorld& World, float Share)
{
	SoundShare = FMath::Clamp(Share, 0.f, 1.f);
	ApplyAudio(World);
}

void UBSSettingsSubsystem::HandleWorldReady(const UWorld& World)
{
	ApplyAudio(World);
	if (!OwnsWindow())
	{
		return;
	}
	if (!bWindowBound && GEngine != nullptr && GEngine->GameViewport != nullptr)
	{
		bWindowBound = true;
		ResizeHandle = FViewport::ViewportResizedEvent.AddUObject(this, &UBSSettingsSubsystem::HandleResized);
		FullscreenHandle = GEngine->GameViewport->OnToggleFullscreen().AddUObject(this, &UBSSettingsSubsystem::HandleFullscreen);
		ApplyRendering();
		// Unreal garde aussi ces choix, mais les siens peuvent différer (Alt+Entrée, fichier effacé) : l'écran des options a raison
		if (bVideoPending || !IsVideoApplied())
		{
			bVideoPending = false;
			ApplyVideo();
		}
		else
		{
			HandleResized(nullptr, 0);
		}
	}
}

bool UBSSettingsSubsystem::IsVideoApplied() const
{
	const UGameUserSettings* Video = UGameUserSettings::GetGameUserSettings();
	if (Video == nullptr)
	{
		return true;
	}
	const FBSGameSettings& S = Store->Get();
	return Video->GetFullscreenMode() == BSSettingsSubsystemDetail::ToWindowMode(S.WindowMode) && Video->IsVSyncEnabled() == S.bVSync
		&& FMath::IsNearlyEqual(Video->GetFrameRateLimit(), static_cast<float>(S.FpsCap), 0.5f) && Video->GetTextureQuality() == S.Quality
		&& Video->GetShadowQuality() == BSSettingsSubsystemDetail::LevelOf(S.Shadows, S.Quality)
		&& Video->GetVisualEffectQuality() == BSSettingsSubsystemDetail::LevelOf(S.Effects, S.Quality);
}

bool UBSSettingsSubsystem::OwnsWindow()
{
	// Les parties et le tour de contrôle gardent la fenêtre de leur ligne de commande : leurs mesures se comparent d'un jour à l'autre
	const TCHAR* const Line = FCommandLine::Get();
	return !GIsEditor && FApp::CanEverRender() && !FParse::Param(Line, TEXT("BSAutoPlay")) && !FParse::Param(Line, TEXT("BSHubTour"));
}

FIntPoint UBSSettingsSubsystem::WindowSize()
{
	const UGameViewportClient* Client = GEngine != nullptr ? GEngine->GameViewport.Get() : nullptr;
	return Client != nullptr && Client->Viewport != nullptr ? Client->Viewport->GetSizeXY() : FIntPoint(0, 0);
}

FString UBSSettingsSubsystem::GetLanguage() const
{
	return BSSaveJson::FromUtf8(BSSettingsModel::LanguageOf(Store->Get().Language, BSSaveJson::ToUtf8(FPlatformMisc::GetDefaultLocale())));
}

void UBSSettingsSubsystem::ApplyVideo()
{
	UGameUserSettings* Video = OwnsWindow() ? UGameUserSettings::GetGameUserSettings() : nullptr;
	if (Video == nullptr)
	{
		return;
	}
	const TGuardValue<bool> Guard(bApplying, true);
	const FBSGameSettings& S = Store->Get();
	const EWindowMode::Type Mode = BSSettingsSubsystemDetail::ToWindowMode(S.WindowMode);
	int32 Height = WindowSize().Y;
	if (Video->GetFullscreenMode() != Mode || Height <= 0)
	{
		// Plein écran : taille du bureau. Fenêtre : les trois quarts, pour que ses bords restent attrapables.
		const FIntPoint Desktop = Video->GetDesktopResolution();
		if (Desktop.X > 0 && Desktop.Y > 0)
		{
			const FIntPoint Size = Mode == EWindowMode::Windowed ? FIntPoint(Desktop.X * 3 / 4, Desktop.Y * 3 / 4) : Desktop;
			Video->SetScreenResolution(Size);
			Height = Size.Y;
		}
		Video->SetFullscreenMode(Mode);
	}
	Video->SetVSyncEnabled(S.bVSync);
	Video->SetFrameRateLimit(static_cast<float>(S.FpsCap));
	// La qualité d'ensemble règle aussi les ombres, les effets et l'échelle de rendu : les choix du joueur passent après
	Video->SetOverallScalabilityLevel(S.Quality);
	Video->SetShadowQuality(BSSettingsSubsystemDetail::LevelOf(S.Shadows, S.Quality));
	Video->SetVisualEffectQuality(BSSettingsSubsystemDetail::LevelOf(S.Effects, S.Quality));
	AppliedScale = BSSettingsModel::EffectiveRenderScale(Height, S.RenderScale, S.bNativeResolution);
	Video->SetResolutionScaleValueEx(static_cast<float>(AppliedScale * 100.0));
	Video->ApplySettings(false);
}

void UBSSettingsSubsystem::ApplyRendering() const
{
	if (!OwnsWindow())
	{
		return;
	}
	using BSSettingsSubsystemDetail::SetVariable;
	const FBSGameSettings& S = Store->Get();
	// TSR ou FXAA ; lueur et ombres de contact au niveau de la qualité choisie
	SetVariable(TEXT("r.AntiAliasingMethod"), S.bTemporalAA ? 4 : 1);
	SetVariable(TEXT("r.BloomQuality"), S.bGlow ? (S.Quality >= 2 ? 5 : 4) : 0);
	SetVariable(TEXT("r.AmbientOcclusionLevels"), S.bAmbientOcclusion ? FMath::Clamp(S.Quality, 1, 3) : 0);
	// Avec Lumen, les ombres de contact viennent de son propre calcul de proximité et non du précédent
	SetVariable(TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO"), S.bAmbientOcclusion ? 1 : 0);
}

void UBSSettingsSubsystem::HandleResized(FViewport* /*Viewport*/, uint32 /*Unused*/)
{
	// La 3D est plafonnée en hauteur : une fenêtre agrandie change donc l'échelle à appliquer
	const int32 Height = WindowSize().Y;
	UGameUserSettings* Video = OwnsWindow() ? UGameUserSettings::GetGameUserSettings() : nullptr;
	if (bApplying || Video == nullptr || Height <= 0)
	{
		return;
	}
	const FBSGameSettings& S = Store->Get();
	const double Scale = BSSettingsModel::EffectiveRenderScale(Height, S.RenderScale, S.bNativeResolution);
	if (FMath::IsNearlyEqual(Scale, AppliedScale, 0.001))
	{
		return;
	}
	const TGuardValue<bool> Guard(bApplying, true);
	AppliedScale = Scale;
	Video->SetResolutionScaleValueEx(static_cast<float>(Scale * 100.0));
	Video->ApplyNonResolutionSettings();   // sans écrire GameUserSettings.ini : l'échelle est reposée à chaque lancement
}

void UBSSettingsSubsystem::HandleFullscreen(bool bFullscreen)
{
	// Alt+Entrée ou F11 : Unreal a déjà changé la fenêtre, l'écran des options doit seulement le savoir
	if (bApplying)
	{
		return;
	}
	const TGuardValue<bool> Guard(bApplying, true);
	FBSGameSettings S = Store->Get();
	if (bFullscreen == (S.WindowMode != 2))
	{
		return;
	}
	// Unreal passe en plein écran dans le mode de cette variable (0 exclusif, 1 fenêtré)
	const IConsoleVariable* Kind = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FullScreenMode"));
	S.WindowMode = !bFullscreen ? 2 : (Kind != nullptr && Kind->GetInt() == 0 ? 0 : 1);
	Store->Change(S);
}
