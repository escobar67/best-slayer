#include "Core/BSSettingsSubsystem.h"
#include "Core/BSLangueLoader.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Combat/BSFeedbackModels.h"
#include "Core/BSCoreMenuBridge.h"
#include "Core/BSKeyboardLayout.h"
#include "Core/BSScreenRate.h"
#include "CoreGlobals.h"
#include "Data/BSGamePaths.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHIGlobals.h"
#include "Scalability.h"
#include "Slate/SceneViewport.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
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

	/** Image de l'éditeur, gardée pendant que le Play porte celle du joueur, et rendue à la fin du dernier. */
	struct FEditorImage
	{
		int32 Plays = 0;
		TMap<FString, FString> Variables;
		Scalability::FQualityLevels Levels;
		float MaxFps = 0.f;
		float Unfocused = 0.f;
	};
	FEditorImage EditorImage;

	template <typename T>
	void SetVariable(const TCHAR* Name, T Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (GIsEditor && !EditorImage.Variables.Contains(FString(Name))) { EditorImage.Variables.Add(FString(Name), Variable->GetString()); }
			// Réécrire la même valeur peut suffire à recréer la scène des rayons : un cran de luminosité ne doit pas coûter une saccade
			if (Variable->GetFloat() != static_cast<float>(Value)) { Variable->Set(Value); }
		}
	}

	void BorrowEditorImage()
	{
		if (GEngine == nullptr || EditorImage.Plays++ > 0) { return; }
		EditorImage.Variables.Reset();
		EditorImage.Levels = Scalability::GetQualityLevels();
		EditorImage.MaxFps = GEngine->GetMaxFPS();
		EditorImage.Unfocused = FApp::GetUnfocusedVolumeMultiplier();
		// Sinon l'éditeur impose sa propre finesse au Play, et celle du joueur ne se voit pas
		SetVariable(TEXT("r.Editor.Viewport.OverridePIEScreenPercentage"), 0);
	}

	void ReturnEditorImage()
	{
		if (GEngine == nullptr || EditorImage.Plays <= 0 || --EditorImage.Plays > 0) { return; }
		Scalability::SetQualityLevels(EditorImage.Levels, true);
		for (const TPair<FString, FString>& Kept : EditorImage.Variables)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Kept.Key)) { Variable->Set(*Kept.Value); }
		}
		GEngine->SetMaxFPS(EditorImage.MaxFps);
		FApp::SetUnfocusedVolumeMultiplier(EditorImage.Unfocused);
	}

	/** Ce qu'Unreal règle par paliers sg.* : à refaire en entier quand l'un d'eux change. */
	bool SameLevels(const FBSGameSettings& A, const FBSGameSettings& B)
	{
		return A.WindowMode == B.WindowMode && A.bVSync == B.bVSync && A.FpsCap == B.FpsCap && A.Quality == B.Quality && A.Shadows == B.Shadows
			&& A.Effects == B.Effects && A.WindowLines == B.WindowLines && A.Textures == B.Textures && A.ViewDistance == B.ViewDistance
			&& A.Reflections == B.Reflections && A.GlobalLight == B.GlobalLight;
	}

	/** Réglages sans effet sur la cadence : le gardien n'a pas à tout rejuger. */
	bool SameLook(const FBSGameSettings& A, const FBSGameSettings& B)
	{
		return A.Brightness == B.Brightness && A.Sharpness == B.Sharpness && A.bShowFps == B.bShowFps;
	}

	void ApplyFocusSound(const FBSGameSettings& Now) { FApp::SetUnfocusedVolumeMultiplier(Now.bBackgroundSound ? 1.f : 0.f); }

	/** Gamma d'écran d'Unreal pour une luminosité de 1. */
	constexpr float BaseGamma = 2.2f;
	/** Travail demandé au banc d'essai : la valeur d'Epic. */
	constexpr int32 BenchWork = 10;
	/** Au plancher de finesse sans tenir la cadence aussi longtemps : la qualité elle-même est trop haute (s). */
	constexpr float TooHeavyS = 15.f;

	/** Confort de lecture : menus, HUD et JcJ le lisent au moment de dessiner, l'effet se voit donc dès l'option changée. */
	void ApplyComfort(const FBSGameSettings& Now)
	{
		FBSComfort Out = BSComfort::Get();
		Out.TextScale = Now.TextScale;
		Out.HudScale = static_cast<float>(Now.HudScale);
		Out.HudOpacity = static_cast<float>(Now.HudOpacity);
		Out.bContrast = Now.bHighContrast;
		Out.KeyArt = static_cast<EBSKeyArt>(FMath::Clamp(Now.KeyArt, 0, 3));
		Out.bHoldToggle = Now.bHoldToggle;
		static const float LatchS = []
		{
			FBSFlatJson Json;
			TArray<FString> Errors;
			const bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Json, Errors); // erreurs déjà au journal (HUD)
			return bRead ? Json.NumberOr(TEXT("comfort.hold_latch_s"), 0.3f) : 0.3f;
		}();
		Out.HoldLatchS = LatchS;
		BSComfort::Set(Out);
	}

	/** Famille de la dernière manette touchée. Une manette Sony vue par Windows comme une Xbox ne se trahit pas : l'option choisit alors. */
	void WatchPadFamily()
	{
		const UInputDeviceSubsystem* Devices = GEngine != nullptr ? GEngine->GetEngineSubsystem<UInputDeviceSubsystem>() : nullptr;
		if (Devices == nullptr) { return; }
		const FHardwareDeviceIdentifier Last = Devices->GetMostRecentlyUsedHardwareDevice(FPlatformMisc::GetPlatformUserForUserIndex(0));
		const FString Name = Last.InputClassName.ToString() + TEXT(" ") + Last.HardwareDeviceIdentifier.ToString();
		if (Name.Contains(TEXT("Keyboard")) || Name.Contains(TEXT("Mouse"))) { return; } // la manette posée garde ses dessins
		FBSComfort Out = BSComfort::Get();
		const bool bSony = BSComfort::IsSonyName(Name);
		const bool bSwitch = BSComfort::IsSwitchName(Name);
		if (Out.bSonyPad == bSony && Out.bSwitchPad == bSwitch) { return; }
		Out.bSonyPad = bSony;
		Out.bSwitchPad = bSwitch;
		BSComfort::Set(Out);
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
	// « Preparing Shaders » et les avis du moteur ne se posent jamais sur l'image du joueur
	if (GEngine != nullptr) { GEngine->Exec(nullptr, TEXT("DisableAllScreenMessages")); }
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
		if (!BSCoreMenuBridge::ReadOldSettings(Imported)) { Imported.Profile = EBSImageProfile::Machine; }
		Store->Change(Imported);
	}
	else if (Store->WasDamaged())
	{
		FBSGameSettings Again = Store->Get();
		Again.Profile = EBSImageProfile::Machine;
		Store->Change(Again);
	}
	FBSFlatJson Profiles;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/profils_machine.json")), Profiles, Errors))
	{
		MachineRules.Load(Profiles, Errors);
		FrameGuard.Tuning.Load(Profiles);
	}
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Image selon le PC : %s"), *Error); }
	if (OwnsImage())
	{
		if (GIsEditor) { BSSettingsSubsystemDetail::BorrowEditorImage(); }
		BSSettingsSubsystemDetail::ApplyFocusSound(Store->Get());
		GuardTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSSettingsSubsystem::HandleGuard), 0.f);
	}
	// Premier lancement ou fichier perdu : la fenêtre et la qualité gardées par Unreal ne sont plus celles des options
	bVideoPending = !bFound || Store->WasDamaged();
	Shown = Store->Get();
	BSLangueLoader::Apply(GetLanguage()); // avant le premier écran : jamais une image dans l'autre langue
	FBSHitstopModel::bAllowed = Shown.bHitstop;
	BSSettingsSubsystemDetail::ApplyComfort(Shown);
	KnownLayout = GetLayout();
	RefreshKeys();
	LayoutTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSSettingsSubsystem::HandleLayout),
		BSSettingsSubsystemDetail::LayoutCheckS);
	Store->OnChanged = [this](EBSSettingsPart Part) { HandleChanged(Part); };
	BSSettingsSubsystemDetail::ActiveSettings = this;
}

void UBSSettingsSubsystem::Deinitialize()
{
	if (GEngine != nullptr && GIsEditor) { GEngine->Exec(nullptr, TEXT("EnableAllScreenMessages")); } // l'éditeur retrouve ses avis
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
	FTSTicker::GetCoreTicker().RemoveTicker(GuardTicker);
	if (OwnsImage() && GIsEditor) { BSSettingsSubsystemDetail::ReturnEditorImage(); }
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
	BSSettingsSubsystemDetail::WatchPadFamily();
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
	if (BSHasPart(Part, EBSSettingsPart::Audio))
	{
		if (GetWorld() != nullptr) { ApplyAudio(*GetWorld()); }
		if (OwnsImage()) { BSSettingsSubsystemDetail::ApplyFocusSound(Store->Get()); }
	}
	if (BSHasPart(Part, EBSSettingsPart::Bindings))
	{
		RefreshKeys();
	}
	const FBSGameSettings Before = Shown;
	const FBSGameSettings& Now = Store->Get();
	Shown = Now;
	BSLangueLoader::Apply(GetLanguage());
	FBSHitstopModel::bAllowed = Now.bHitstop;
	BSSettingsSubsystemDetail::ApplyComfort(Now);
	if (Before.bReduceMotion != Now.bReduceMotion) { ApplyRendering(); } // « moins d'animation » coupe le flou
	if (BSHasPart(Part, EBSSettingsPart::Video) && !bApplying)
	{
		if (!BSSettingsSubsystemDetail::SameLevels(Before, Now))
		{
			ApplyVideo();
			ApplyRendering();
		}
		else if (Before.bTemporalAA != Now.bTemporalAA || Before.bGlow != Now.bGlow || Before.bAmbientOcclusion != Now.bAmbientOcclusion
			|| Before.bHardwareRays != Now.bHardwareRays || Before.Brightness != Now.Brightness || Before.Sharpness != Now.Sharpness
			|| Before.bMotionBlur != Now.bMotionBlur)
		{
			ApplyRendering();
		}
		// Un choix du joueur repart d'une image pleine : le gardien juge la nouvelle, pas l'ancienne
		if (BSSettingsSubsystemDetail::SameLook(Before, Now))
		{
			FrameGuard.Reset();
			ApplyShare();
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
	Audio->SetListening(S.bMono, S.bNight);
}

void UBSSettingsSubsystem::SetSoundShare(const UWorld& World, float Share)
{
	SoundShare = FMath::Clamp(Share, 0.f, 1.f);
	ApplyAudio(World);
}

void UBSSettingsSubsystem::HandleWorldReady(const UWorld& World)
{
	ApplyAudio(World);
	if (!OwnsImage())
	{
		return;
	}
	if (!bWindowBound && GEngine != nullptr && GEngine->GameViewport != nullptr)
	{
		bWindowBound = true;
		ResizeHandle = FViewport::ViewportResizedEvent.AddUObject(this, &UBSSettingsSubsystem::HandleResized);
		if (OwnsWindow()) { FullscreenHandle = GEngine->GameViewport->OnToggleFullscreen().AddUObject(this, &UBSSettingsSubsystem::HandleFullscreen); }
		// Premier lancement, ou carte graphique changée : c'est la mesure qui choisit l'image. Dans l'éditeur, seulement si on la demande : elle fige tout
		const FBSGameSettings& S = Store->Get();
		if (OwnsWindow() && S.Profile == EBSImageProfile::Machine && (S.BenchGpu < 0.0 || S.BenchCard != CardId())) { MeasureMachine(); }
		ApplyRendering();
		// Unreal garde aussi ces choix, mais les siens peuvent différer (Alt+Entrée, fichier effacé) : l'écran des options a raison
		if (bVideoPending || !OwnsWindow() || !IsVideoApplied())
		{
			bVideoPending = false;
			ApplyVideo();
		}
		else
		{
			HandleResized(nullptr, 0);
		}
	}
	ScreenHz = BSScreenRate::Read(ScreenHz);
	// Nouvelle carte, écran encore voilé : le moment d'alléger ce que la partie d'avant n'a pas tenu
	if (bTooHeavy)
	{
		bTooHeavy = false;
		FBSGameSettings Lighter = Store->Get();
		if (Lighter.Profile == EBSImageProfile::Machine && MachineRules.StepDown(Lighter)) { Store->Change(Lighter); }
	}
}

FBSMachineReading UBSSettingsSubsystem::GetMachine() const
{
	const FBSGameSettings& S = Store->Get();
	const UGameUserSettings* Video = UGameUserSettings::GetGameUserSettings();
	FBSMachineReading Out;
	Out.Gpu = static_cast<float>(S.BenchGpu);
	Out.Cpu = static_cast<float>(S.BenchCpu);
	Out.ScreenLines = Video != nullptr ? Video->GetDesktopResolution().Y : 0;
	Out.bRays = GRHISupportsRayTracing;
	return Out;
}

int32 UBSSettingsSubsystem::CardId()
{
	return static_cast<int32>(GetTypeHash(FPlatformMisc::GetPrimaryGPUBrand()) & 0x7fffffffu);
}

void UBSSettingsSubsystem::MeasureMachine()
{
	UGameUserSettings* Video = OwnsImage() ? UGameUserSettings::GetGameUserSettings() : nullptr;
	if (Video == nullptr || MachineRules.Tiers.Num() == 0) { return; }
	Video->RunHardwareBenchmark(BSSettingsSubsystemDetail::BenchWork, 1.f, 1.f);
	FBSGameSettings S = Store->Get();
	S.BenchGpu = Video->GetLastGPUBenchmarkResult();
	S.BenchCpu = Video->GetLastCPUBenchmarkResult();
	S.BenchCard = CardId();
	FBSMachineReading Machine = GetMachine();
	Machine.Gpu = static_cast<float>(S.BenchGpu);
	Machine.Cpu = static_cast<float>(S.BenchCpu);
	MachineRules.Apply(S, EBSImageProfile::Machine, Machine);
	const FBSMachineRules::FTier* Tier = MachineRules.TierOf(Machine);
	UE_LOG(LogBestSlayer, Log, TEXT("Image selon le PC : carte %.0f, processeur %.0f, rayons %s, palier %s (qualité %d, 3D en %d lignes à %.0f %%)"),
		Machine.Gpu, Machine.Cpu, Machine.bRays ? TEXT("oui") : TEXT("non"), Tier != nullptr ? *Tier->Id : TEXT("aucun"), S.Quality, S.RenderLines, S.RenderScale * 100.0);
	Store->Change(S);
}

// --- Gardien de la cadence --------------------------------------------------------------------------------------------

bool UBSSettingsSubsystem::IsPlayFrame() const
{
	const UWorld* World = GetWorld();
	const UGameViewportClient* Client = GEngine != nullptr ? GEngine->GameViewport.Get() : nullptr;
	if (World == nullptr || !World->HasBegunPlay() || World->IsPaused() || Client == nullptr || Client->Viewport == nullptr || !Client->Viewport->IsForegroundWindow()) { return false; }
	const UBSMenuSubsystem* Menus = World->GetSubsystem<UBSMenuSubsystem>();
	return !UBSMenuTransit::IsHiding(World) && (Menus == nullptr || !Menus->IsMenuOpen());
}

bool UBSSettingsSubsystem::HandleGuard(float /*DeltaTime*/)
{
	const double Now = FPlatformTime::Seconds();
	const float Real = static_cast<float>(Now - LastFrameAt); // le temps du jeu est borné, celui-ci dit la vérité
	LastFrameAt = Now;
	// Fenêtre revenue devant : l'écran a pu changer de fréquence, ou la fenêtre d'écran
	const UGameViewportClient* Client = GEngine != nullptr ? GEngine->GameViewport.Get() : nullptr;
	const bool bFront = Client != nullptr && Client->Viewport != nullptr && Client->Viewport->IsForegroundWindow();
	if (bFront && !bWasFront) { ScreenHz = BSScreenRate::Read(ScreenHz); }
	bWasFront = bFront;
	const FBSGameSettings& S = Store->Get();
	if (!S.bAdaptive) { return true; }
	// Au-dessus de 60 images/s, l'image reste aussi belle que le joueur l'a voulue
	const float Target = BSMachine::TargetFps(S.FpsCap, S.bVSync, ScreenHz);
	const float Before = FrameGuard.GetShare();
	const bool bCpuBefore = FrameGuard.IsCpuBound();
	const bool bPlay = IsPlayFrame();
	const float Share = FrameGuard.Update(Real, 1.f / Target, bPlay);
	if (bPlay && Real < 0.25f) { JudgedS += Real; }
	if (Share != Before)
	{
		ApplyShare();
		UE_LOG(LogBestSlayer, Verbose, TEXT("Gardien de cadence : finesse %.0f %%"), Share * 100.f);
	}
	if (FrameGuard.IsCpuBound() && !bCpuBefore) { UE_LOG(LogBestSlayer, Log, TEXT("Gardien de cadence : le processeur fait la cadence, finesse rendue")); }
	if (!bTooHeavy && S.Profile == EBSImageProfile::Machine && FrameGuard.GetFloorS() > BSSettingsSubsystemDetail::TooHeavyS)
	{
		bTooHeavy = true;
		UE_LOG(LogBestSlayer, Log, TEXT("Gardien de cadence : qualité trop haute pour ce PC, un cran de moins à la prochaine carte"));
	}
	return true;
}

void UBSSettingsSubsystem::ApplyShare() const
{
	IConsoleVariable* Percent = OwnsImage() ? IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")) : nullptr;
	const float Share = Store->Get().bAdaptive ? FrameGuard.GetShare() : 1.f;
	// Même rang que la qualité d'Unreal : une console de développement garde la main
	if (Percent != nullptr && AppliedScale > 0.0) { Percent->Set(static_cast<float>(FMath::Max(AppliedScale * Share * 100.0, 25.0)), ECVF_SetByScalability); }
}

bool UBSSettingsSubsystem::IsVideoApplied() const
{
	const UGameUserSettings* Video = UGameUserSettings::GetGameUserSettings();
	if (Video == nullptr)
	{
		return true;
	}
	const FBSGameSettings& S = Store->Get();
	if (S.WindowLines > 0 && S.WindowMode != 1 && Video->GetScreenResolution().Y != S.WindowLines) { return false; }
	return Video->GetFullscreenMode() == BSSettingsSubsystemDetail::ToWindowMode(S.WindowMode) && Video->IsVSyncEnabled() == S.bVSync
		&& FMath::IsNearlyEqual(Video->GetFrameRateLimit(), static_cast<float>(S.FpsCap), 0.5f) && Video->GetTextureQuality() == BSSettingsSubsystemDetail::LevelOf(S.Textures, S.Quality)
		&& Video->GetShadowQuality() == BSSettingsSubsystemDetail::LevelOf(S.Shadows, S.Quality)
		&& Video->GetVisualEffectQuality() == BSSettingsSubsystemDetail::LevelOf(S.Effects, S.Quality)
		&& Video->GetViewDistanceQuality() == BSSettingsSubsystemDetail::LevelOf(S.ViewDistance, S.Quality)
		&& Video->GetReflectionQuality() == BSSettingsSubsystemDetail::LevelOf(S.Reflections, S.Quality)
		&& Video->GetGlobalIlluminationQuality() == BSSettingsSubsystemDetail::LevelOf(S.GlobalLight, S.Quality);
}

bool UBSSettingsSubsystem::OwnsWindow() { return !GIsEditor && OwnsImage(); }

bool UBSSettingsSubsystem::OwnsImage()
{
	// Les parties et le tour de contrôle gardent la fenêtre de leur ligne de commande : leurs mesures se comparent d'un jour à l'autre
	const TCHAR* const Line = FCommandLine::Get();
	return FApp::CanEverRender() && !FParse::Param(Line, TEXT("BSAutoPlay")) && !FParse::Param(Line, TEXT("BSHubTour"));
}

FIntPoint UBSSettingsSubsystem::WindowSize()
{
	const UGameViewportClient* Client = GEngine != nullptr ? GEngine->GameViewport.Get() : nullptr;
	return Client != nullptr && Client->Viewport != nullptr ? Client->Viewport->GetSizeXY() : FIntPoint(0, 0);
}

FString UBSSettingsSubsystem::GetLanguage() const
{
	return BSSaveJson::FromUtf8(BSSettingsModel::LanguageOf(Store->Get().Language, BSSaveJson::ToUtf8(BSLangueLoader::OfThisPc())));
}

void UBSSettingsSubsystem::ApplyVideo()
{
	using BSSettingsSubsystemDetail::LevelOf;
	UGameUserSettings* Video = OwnsWindow() ? UGameUserSettings::GetGameUserSettings() : nullptr;
	const FBSGameSettings& S = Store->Get();
	if (OwnsImage() && !OwnsWindow() && GEngine != nullptr)
	{
		// Play de l'éditeur : mêmes paliers, sans toucher à sa fenêtre ni à GameUserSettings.ini
		const TGuardValue<bool> Guard(bApplying, true);
		AppliedScale = BSSettingsModel::EffectiveRenderScale(WindowSize().Y, S.RenderScale, S.bNativeResolution, S.RenderLines);
		Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		Levels.SetFromSingleQualityLevel(S.Quality);
		Levels.TextureQuality = LevelOf(S.Textures, S.Quality);
		Levels.ShadowQuality = LevelOf(S.Shadows, S.Quality);
		Levels.EffectsQuality = LevelOf(S.Effects, S.Quality);
		Levels.ViewDistanceQuality = LevelOf(S.ViewDistance, S.Quality);
		Levels.ReflectionQuality = LevelOf(S.Reflections, S.Quality);
		Levels.GlobalIlluminationQuality = LevelOf(S.GlobalLight, S.Quality);
		Levels.ResolutionQuality = static_cast<float>(AppliedScale * 100.0);
		Scalability::SetQualityLevels(Levels);
		BSSettingsSubsystemDetail::SetVariable(TEXT("r.VSync"), S.bVSync ? 1 : 0);
		BSSettingsSubsystemDetail::SetVariable(TEXT("r.VSyncEditor"), S.bVSync ? 1 : 0);
		GEngine->SetMaxFPS(static_cast<float>(S.FpsCap));
		ScreenHz = BSScreenRate::Read(ScreenHz);
		ApplyShare();
		return;
	}
	if (Video == nullptr)
	{
		return;
	}
	const TGuardValue<bool> Guard(bApplying, true);
	const EWindowMode::Type Mode = BSSettingsSubsystemDetail::ToWindowMode(S.WindowMode);
	int32 Height = WindowSize().Y;
	const bool bSized = S.WindowLines > 0 && Mode != EWindowMode::WindowedFullscreen;
	const bool bResize = Mode != EWindowMode::WindowedFullscreen && (bSized ? Video->GetScreenResolution().Y != S.WindowLines : AppliedLines > 0);
	AppliedLines = bSized ? S.WindowLines : 0;
	if (Video->GetFullscreenMode() != Mode || Height <= 0 || bResize)
	{
		// Plein écran : taille du bureau. Fenêtre : les trois quarts, pour que ses bords restent attrapables.
		const FIntPoint Desktop = Video->GetDesktopResolution();
		if (Desktop.X > 0 && Desktop.Y > 0)
		{
			const FIntPoint Size = bSized ? FIntPoint(BSMachine::WidthFor(S.WindowLines, Desktop.X, Desktop.Y), S.WindowLines)
				: (Mode == EWindowMode::Windowed ? FIntPoint(Desktop.X * 3 / 4, Desktop.Y * 3 / 4) : Desktop);
			Video->SetScreenResolution(Size);
			Height = Size.Y;
		}
		Video->SetFullscreenMode(Mode);
	}
	Video->SetVSyncEnabled(S.bVSync);
	Video->SetFrameRateLimit(static_cast<float>(S.FpsCap));
	// La qualité d'ensemble règle aussi les ombres, les effets et l'échelle de rendu : les choix du joueur passent après
	Video->SetOverallScalabilityLevel(S.Quality);
	Video->SetTextureQuality(LevelOf(S.Textures, S.Quality));
	Video->SetShadowQuality(LevelOf(S.Shadows, S.Quality));
	Video->SetVisualEffectQuality(LevelOf(S.Effects, S.Quality));
	Video->SetViewDistanceQuality(LevelOf(S.ViewDistance, S.Quality));
	Video->SetReflectionQuality(LevelOf(S.Reflections, S.Quality));
	Video->SetGlobalIlluminationQuality(LevelOf(S.GlobalLight, S.Quality));
	AppliedScale = BSSettingsModel::EffectiveRenderScale(Height, S.RenderScale, S.bNativeResolution, S.RenderLines);
	Video->SetResolutionScaleValueEx(static_cast<float>(AppliedScale * 100.0));
	Video->ApplySettings(false);
	ScreenHz = BSScreenRate::Read(ScreenHz);
	ApplyShare();
}

void UBSSettingsSubsystem::ApplyRendering() const
{
	if (!OwnsImage())
	{
		return;
	}
	using BSSettingsSubsystemDetail::SetVariable;
	const FBSGameSettings& S = Store->Get();
	// TSR ou FXAA ; lueur et ombres de contact au niveau de la qualité choisie
	SetVariable(TEXT("r.AntiAliasingMethod"), S.bTemporalAA ? 4 : 1);
	SetVariable(TEXT("r.BloomQuality"), S.bGlow ? (S.Quality >= 2 ? 5 : 4) : 0);
	SetVariable(TEXT("r.MaterialQualityLevel"), BSSettingsModel::MaterialQualityLevel(S.Quality));
	SetVariable(TEXT("r.AmbientOcclusionLevels"), S.bAmbientOcclusion ? FMath::Clamp(S.Quality, 1, 3) : 0);
	// Avec Lumen, les ombres de contact viennent de son propre calcul de proximité et non du précédent
	SetVariable(TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO"), S.bAmbientOcclusion ? 1 : 0);
	// Sans rayons matériels, Lumen passe par ses champs de distance ; MegaLights, qui les exige, rend la main aux lampes ordinaires
	const int32 Rays = S.bHardwareRays && GRHISupportsRayTracing ? 1 : 0;
	SetVariable(TEXT("r.Lumen.HardwareRayTracing"), Rays);
	SetVariable(TEXT("r.MegaLights.Allowed"), Rays);
	// Ne plus tenir à jour la scène des rayons quand personne ne les lit
	SetVariable(TEXT("r.RayTracing.Enable"), Rays);
	SetVariable(TEXT("r.Tonemapper.Sharpen"), static_cast<float>(S.Sharpness));
	// Le projet le coupe (DefaultEngine.ini) ; les paliers de qualité en règlent la finesse, d'où les deux
	const bool bBlur = S.bMotionBlur && !S.bReduceMotion;
	SetVariable(TEXT("r.DefaultFeature.MotionBlur"), bBlur ? 1 : 0);
	SetVariable(TEXT("r.MotionBlurQuality"), bBlur ? (S.Quality >= 2 ? 4 : 3) : 0);
	// Gamma de la vue du jeu, et non du moteur : la 3D seule s'éclaire, les menus et l'éditeur gardent leurs teintes
	UGameViewportClient* const View = GetGameInstance() != nullptr ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (FSceneViewport* Scene = View != nullptr ? View->GetGameViewport() : nullptr)
	{
		Scene->SetGammaOverride(BSSettingsSubsystemDetail::BaseGamma * static_cast<float>(S.Brightness));
	}
}

void UBSSettingsSubsystem::HandleResized(FViewport* /*Viewport*/, uint32 /*Unused*/)
{
	// La 3D est plafonnée en hauteur : une fenêtre agrandie change donc l'échelle à appliquer
	const int32 Height = WindowSize().Y;
	if (!bApplying && OwnsImage()) { ScreenHz = BSScreenRate::Read(ScreenHz); }
	if (bApplying || !OwnsImage() || Height <= 0)
	{
		return;
	}
	const FBSGameSettings& S = Store->Get();
	const double Scale = BSSettingsModel::EffectiveRenderScale(Height, S.RenderScale, S.bNativeResolution, S.RenderLines);
	if (FMath::IsNearlyEqual(Scale, AppliedScale, 0.001))
	{
		return;
	}
	const TGuardValue<bool> Guard(bApplying, true);
	AppliedScale = Scale;
	ApplyScale();
	ApplyShare();
}

void UBSSettingsSubsystem::ApplyScale() const
{
	const float Percent = static_cast<float>(AppliedScale * 100.0);
	if (!OwnsWindow())
	{
		Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		Levels.ResolutionQuality = Percent;
		Scalability::SetQualityLevels(Levels);
		return;
	}
	if (UGameUserSettings* Video = UGameUserSettings::GetGameUserSettings())
	{
		Video->SetResolutionScaleValueEx(Percent);
		Video->ApplyNonResolutionSettings();   // sans écrire GameUserSettings.ini : l'échelle est reposée à chaque lancement
	}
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
