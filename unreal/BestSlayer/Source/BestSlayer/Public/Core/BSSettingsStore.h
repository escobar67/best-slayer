#pragma once

#include "CoreMinimal.h"
#include "Core/BSSaveDisk.h"
#include "Core/BSSettingsModel.h"
#include <functional>

/** Ce qui vient de changer, pour ne réappliquer que cela. Camera : le champ de vision, qui ne touche ni à la fenêtre ni à la qualité. */
enum class EBSSettingsPart : uint8 { None = 0, Video = 1, Audio = 2, Gameplay = 4, Bindings = 8, Camera = 16, All = 31 };
constexpr EBSSettingsPart operator|(EBSSettingsPart A, EBSSettingsPart B) { return static_cast<EBSSettingsPart>(static_cast<uint8>(A) | static_cast<uint8>(B)); }
constexpr bool BSHasPart(EBSSettingsPart All, EBSSettingsPart One) { return (static_cast<uint8>(All) & static_cast<uint8>(One)) != 0; }

/**
 * Réglages du joueur gardés sur disque (settings_service.gd) : settings.json, écrit d'un bloc. Un changement est annoncé
 * aussitôt ; l'écriture attend la fermeture de l'écran des options (BeginEdit, EndEdit), sinon elle suit chaque changement.
 */
class BESTSLAYER_API FBSSettingsStore
{
public:
	/** Le disque doit vivre plus longtemps que les réglages. */
	explicit FBSSettingsStore(IBSSaveDisk& InDisk) : Disk(InDisk) {}

	std::function<void(EBSSettingsPart)> OnChanged;
	std::function<void(const FString&)> OnSaveFailed;

	/** Lit le fichier ; abîmé, il est mis de côté et tout repart des valeurs de départ. Faux s'il n'y avait aucun fichier. */
	bool Load();
	/** Vrai après Load si le fichier présent était illisible. */
	bool WasDamaged() const { return bDamaged; }
	/** Vrai si le fichier existe mais n'a pas pu être lu (tenu par un autre programme) : relu et complété dès qu'il est libre, jamais écrasé. */
	bool IsLocked() const { return bLocked; }
	bool Save();
	void BeginEdit();
	void EndEdit();
	int32 GetWriteCount() const { return WriteCount; }

	const FBSGameSettings& Get() const { return Settings; }
	/** Remplace les réglages (bornés) ; annonce et garde seulement ce qui a changé. */
	void Change(const FBSGameSettings& New);
	/** Clé « section/nom », par exemple Set("video/fov", 90.0). Faux si la clé ou le type est inconnu. */
	bool Set(const std::string& Key, const FBSSaveValue& Value);
	FBSSaveValue Get(const std::string& Key) const { return BSSettingsModel::Get(Settings, Key); }
	/** Remet une partie à ses valeurs de départ. */
	void Reset(EBSSettingsPart Parts);

	const FBSBindings& GetBindings() const { return Bindings; }
	/** Touche en position QWERTY. Rend les actions échangées. */
	std::vector<std::string> Rebind(const std::string& Action, const std::string& Key);
	/** Vide un emplacement ; gardé vide au prochain lancement. Faux si l'action est inconnue ou l'emplacement déjà vide. */
	bool Clear(const std::string& Action, EBSBindSlot Slot);

private:
	IBSSaveDisk& Disk;
	FBSGameSettings Settings;
	FBSBindings Bindings = BSSettingsModel::DefaultBindings();
	/** Fichier lu, clés inconnues comprises. */
	FBSSaveValue Root = FBSSaveValue::Object();
	bool bHold = false;
	bool bDirty = false;
	bool bDamaged = false;
	bool bLocked = false;
	int32 WriteCount = 0;

	void Changed(EBSSettingsPart Part);
	/** Fichier tenu au lancement et libre maintenant : le relit, en gardant ce que le joueur a changé entre-temps. */
	void Reclaim();
};

/**
 * Capture d'une touche dans l'écran des options (options_menu.gd) : attend une touche du bon emplacement ; déjà prise, elle
 * propose l'échange et prévient si une action y perd sa seule touche. Échap annule, Start aussi à la manette. Aucun dessin : l'écran lit State et Message.
 */
class BESTSLAYER_API FBSRebindSession
{
public:
	enum class EState : uint8 { Idle, Waiting, AskSwap, Done, Cancelled };
	/** Sans touche pendant ce temps (s), la capture s'arrête. */
	static constexpr float TimeoutS = 8.f;

	explicit FBSRebindSession(FBSSettingsStore& InStore) : Store(InStore) {}

	bool Begin(const std::string& InAction, EBSBindSlot InSlot);
	/** Touche enfoncée, en nom de FKey tel qu'Unreal l'annonce. Vrai si la touche est consommée. */
	bool Press(const std::string& ShownKey, const FBSKeyLayout& Layout);
	/** Réponse à la proposition d'échange. */
	void Answer(bool bSwap);
	void Cancel();
	void Tick(float Dt);

	EState GetState() const { return State; }
	bool IsActive() const { return State == EState::Waiting || State == EState::AskSwap; }
	const std::string& GetAction() const { return Action; }
	EBSBindSlot GetSlot() const { return Slot; }
	float GetTimeLeft() const { return Left; }
	/** Phrase à montrer sous la liste ; vide : rien à dire. */
	const FString& GetMessage() const { return Message; }

private:
	FBSSettingsStore& Store;
	EState State = EState::Idle;
	std::string Action;
	std::string Pending;
	EBSBindSlot Slot = EBSBindSlot::Keyboard;
	float Left = 0.f;
	FString Message;
};
