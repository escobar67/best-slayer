#pragma once

#include "Containers/Ticker.h"
#include "Core/BSFrameGuard.h"
#include "Core/BSMachineProfile.h"
#include "Core/BSSaveDiskEngine.h"
#include "Core/BSSettingsStore.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/UniquePtr.h"
#include "BSSettingsSubsystem.generated.h"

class FViewport;
class UWorld;

DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnSettingsChanged, EBSSettingsPart /*Part*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSOnSettingsFailed, const FString& /*Message*/);

/** Une ligne de la page des commandes : ce que fait l'action et ses touches du moment. */
struct FBSControlLine
{
	FString Id;
	FString Label;
	FString Group;
	/** « — » sans touche. */
	FString Keyboard;
	FString Gamepad;
};

/**
 * Réglages du joueur dans le moteur : lit settings.json au lancement, applique lui-même le son (dans chaque monde, hub
 * compris) et l'image, et prévient les autres (OnChanged). Les règles sont dans FBSSettingsStore.
 *
 *   const FBSGameSettings& S = UBSSettingsSubsystem::Current();              // lecture, jamais nulle
 *   Settings->GetStore().Set("video/fov", 90.0);                            // écrit, applique, prévient
 *   Settings->OnChanged.AddUObject(this, &UMonObjet::HandleSettings);
 */
UCLASS()
class BESTSLAYER_API UBSSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Les réglages du jeu ouvert ; nul dans un commandlet ou avant le lancement. */
	static UBSSettingsSubsystem* Get();
	/** Valeurs du moment, ou celles de départ sans jeu ouvert. */
	static const FBSGameSettings& Current();

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Lecture et changement des réglages et des touches ; BeginEdit et EndEdit pour un écran d'options. */
	FBSSettingsStore& GetStore() { return *Store; }
	const FBSSettingsStore& GetStore() const { return *Store; }
	/** Applique aussitôt, écrit une seule fois quand le joueur a fini de bouger son curseur. */
	void ChangeSoon(const FBSGameSettings& New);

	FBSOnSettingsChanged OnChanged;
	/** Écriture impossible, en mots pour le joueur. */
	FBSOnSettingsFailed OnSaveFailed;

	// --- Commandes ------------------------------------------------------------------------------------------------------
	/** Les actions que le jeu lit aujourd'hui, avec leurs touches du moment, dans l'ordre de l'écran des options. */
	TArray<FBSControlLine> GetControls() const;
	/** Touche d'une action, prête à afficher (« Clic gauche », « RT ») ; « — » sans touche. */
	FString KeyLabel(const FString& Action, bool bGamepad) const;
	/** Toutes les touches du moment, dans la disposition du joueur ; gardées d'une image à l'autre. */
	const std::vector<FBSMappedKey>& GetMappedKeys() const { return MappedKeys; }
	/** Disposition relevée il y a moins d'une seconde : sans coût, pour ce qui s'affiche à chaque image. */
	const FBSKeyLayout& GetKnownLayout() const { return KnownLayout; }
	/** Disposition du clavier, relue à chaque appel : le joueur peut en changer en cours de partie. */
	FBSKeyLayout GetLayout() const;

	/** Volumes du joueur sur les sons de ce monde. */
	void ApplyAudio(const UWorld& World) const;
	/** « fr » ou « en ». */
	FString GetLanguage() const;

	/** Appelé par UBSCoreWorldLink quand un monde de jeu s'ouvre. */
	void HandleWorldReady(const UWorld& World);
	/** Part des volumes du joueur que l'on entend, de 0 (muet) à 1 : le voile entre deux cartes baisse le son. */
	void SetSoundShare(const UWorld& World, float Share);

	// --- Image selon le PC ------------------------------------------------------------------------------------------------
	/** Ce PC : banc d'essai gardé dans settings.json, écran, rayons. */
	FBSMachineReading GetMachine() const;
	/** Règles de Data/profils_machine.json ; sans palier si le fichier manque. */
	const FBSMachineRules& GetMachineRules() const { return MachineRules; }
	/** Passe le banc d'essai d'Unreal (l'image se fige quelques secondes), le garde et pose le profil « Ce PC ». */
	void MeasureMachine();
	/** Part de finesse laissée par le gardien de cadence (1 : rien n'est retenu). */
	float GetFrameShare() const { return FrameGuard.GetShare(); }
	/** Secondes de partie que le gardien a regardées depuis l'ouverture du jeu. */
	float GetJudgedSeconds() const { return JudgedS; }
	int32 GetScreenHz() const { return ScreenHz; }

private:
	FBSMachineRules MachineRules;
	FBSFrameGuard FrameGuard;
	/** Cette partie a montré que la qualité posée par la mesure est trop haute : un cran de moins à la prochaine carte. */
	bool bTooHeavy = false;
	double LastFrameAt = 0.0;
	float JudgedS = 0.f;
	/** Fréquence de l'écran qui montre la fenêtre ; 0 : inconnue. Relue quand la fenêtre change ou revient devant, jamais à chaque image. */
	int32 ScreenHz = 0;
	bool bWasFront = false;
	FTSTicker::FDelegateHandle GuardTicker;
	bool HandleGuard(float DeltaTime);
	/** Une image de jeu devant le joueur : ni menu, ni voile, ni fenêtre en arrière-plan. */
	bool IsPlayFrame() const;
	/** Échelle des réglages, retenue par le gardien : posée sans refaire toute la qualité. */
	void ApplyShare() const;
	static int32 CardId();

	float SoundShare = 1.f;
	TUniquePtr<FBSEngineDisk> Disk;
	TUniquePtr<FBSSettingsStore> Store;
	/** Premier lancement : l'image attend que la fenêtre existe. */
	bool bVideoPending = false;
	bool bWindowBound = false;
	bool bApplying = false;
	double AppliedScale = 0.0;
	/** Hauteur de fenêtre choisie par le joueur et posée ; 0 : celle du jeu. */
	int32 AppliedLines = 0;
	FTSTicker::FDelegateHandle WriteTicker;
	FTSTicker::FDelegateHandle LayoutTicker;
	FBSKeyLayout KnownLayout;
	std::vector<FBSMappedKey> MappedKeys;
	mutable TMap<FString, FString> KeyboardLabels;
	mutable TMap<FString, FString> GamepadLabels;
	/** Derniers réglages d'image appliqués : seul ce qui a changé est refait. */
	FBSGameSettings Shown;
	FDelegateHandle ResizeHandle;
	FDelegateHandle FullscreenHandle;

	bool HandleWrite(float DeltaTime);
	/** Clavier changé dans Windows (Maj+Alt) : les touches se reposent toutes seules. */
	bool HandleLayout(float DeltaTime);
	void HandleChanged(EBSSettingsPart Part);
	void HandleResized(FViewport* Viewport, uint32 Unused);
	void HandleFullscreen(bool bFullscreen);
	/** Le jeu tient son image : ni serveur, ni partie automatique. Vrai aussi dans le Play de l'éditeur, qui retrouve la sienne à l'arrêt. */
	static bool OwnsImage();
	/** Le jeu tient en plus sa fenêtre et GameUserSettings.ini : jamais dans l'éditeur. */
	static bool OwnsWindow();
	/** Pose AppliedScale, sans refaire le reste de la qualité ni écrire de fichier. */
	void ApplyScale() const;
	static FIntPoint WindowSize();
	/** Touches ou clavier changés : ce qui en est gardé est refait. */
	void RefreshKeys();
	void ApplyVideo();
	/** Les options vidéo du joueur sont déjà celles d'Unreal. */
	bool IsVideoApplied() const;
	/** Réglages d'image qu'Unreal ne garde pas : lissage, lueur, ombres de contact, luminosité, netteté, flou. */
	void ApplyRendering() const;
};
