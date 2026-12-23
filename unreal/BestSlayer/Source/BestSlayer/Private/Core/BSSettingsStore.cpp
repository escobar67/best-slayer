#include "Core/BSSettingsStore.h"

#include <algorithm>

namespace BSSettingsStoreDetail
{
	const char* const File = "settings.json";

	/** Sections dont le contenu écrit diffère. */
	EBSSettingsPart Differences(const FBSGameSettings& A, const FBSGameSettings& B)
	{
		FBSSaveValue First = FBSSaveValue::Object();
		FBSSaveValue Second = FBSSaveValue::Object();
		BSSettingsModel::Write(A, First);
		BSSettingsModel::Write(B, Second);
		EBSSettingsPart Out = EBSSettingsPart::None;
		if (First["video"] != Second["video"]) { Out = Out | EBSSettingsPart::Video; }
		if (First["audio"] != Second["audio"]) { Out = Out | EBSSettingsPart::Audio; }
		if (First["gameplay"] != Second["gameplay"]) { Out = Out | EBSSettingsPart::Gameplay; }
		return Out;
	}

	/** Recopie une section entière d'un jeu de réglages dans un autre. */
	void CopySection(const FBSGameSettings& From, const char* Section, FBSGameSettings& To)
	{
		FBSSaveValue Source = FBSSaveValue::Object();
		FBSSaveValue Target = FBSSaveValue::Object();
		BSSettingsModel::Write(From, Source);
		BSSettingsModel::Write(To, Target);
		Target.Set(Section, Source[Section]);
		To = BSSettingsModel::Read(Target);
	}
}

bool FBSSettingsStore::Load()
{
	using BSSettingsStoreDetail::File;
	BSSaveFile::RecoverTemp(Disk, File, false);
	Root = FBSSaveValue::Object();
	bDamaged = false;
	bDirty = false;
	std::string Bytes;
	const bool bRead = Disk.Read(File, Bytes);
	if (bRead)
	{
		FBSSaveValue Loaded;
		bDamaged = !BSSaveJson::Parse(Bytes, Loaded) || !Loaded.IsObject();
		if (bDamaged)
		{
			Disk.Copy(File, "settings.corrupt.json");
		}
		else
		{
			Root = Loaded;
		}
	}
	Settings = BSSettingsModel::Read(Root);
	Bindings = BSSettingsModel::ReadBindings(Root["bindings"]);
	return bRead;
}

bool FBSSettingsStore::Save()
{
	bDirty = false;
	++WriteCount;
	Root.Set("version", std::max<int64>(Root["version"].AsInt(), BSSettingsModel::FileVersion));
	BSSettingsModel::Write(Settings, Root);
	FBSSaveValue& Lines = Root.Edit("bindings");
	const FBSSaveValue Written = BSSettingsModel::WriteBindings(Bindings);
	for (int32 I = 0; I < Written.Num(); ++I)
	{
		Lines.Set(Written.KeyAt(I), Written.At(I));
	}
	if (!BSSaveFile::WriteAtomic(Disk, BSSettingsStoreDetail::File, BSSaveJson::Write(Root, true)))
	{
		if (OnSaveFailed)
		{
			OnSaveFailed(TEXT("Impossible d'enregistrer les options"));
		}
		return false;
	}
	return true;
}

void FBSSettingsStore::EndEdit()
{
	bHold = false;
	if (bDirty)
	{
		Save();
	}
}

void FBSSettingsStore::Changed(EBSSettingsPart Part)
{
	if (bHold)
	{
		bDirty = true;
	}
	else
	{
		Save();
	}
	if (OnChanged)
	{
		OnChanged(Part);
	}
}

void FBSSettingsStore::Change(const FBSGameSettings& New)
{
	FBSSaveValue Bounded = FBSSaveValue::Object();
	BSSettingsModel::Write(New, Bounded);
	const FBSGameSettings Clean = BSSettingsModel::Read(Bounded);
	const EBSSettingsPart Part = BSSettingsStoreDetail::Differences(Settings, Clean);
	Settings = Clean;
	if (Part != EBSSettingsPart::None)
	{
		Changed(Part);
	}
}

bool FBSSettingsStore::Set(const std::string& Key, const FBSSaveValue& Value)
{
	FBSGameSettings New = Settings;
	if (!BSSettingsModel::Set(New, Key, Value))
	{
		return false;
	}
	Change(New);
	return true;
}

void FBSSettingsStore::Reset(EBSSettingsPart Parts)
{
	const FBSGameSettings Start;
	FBSGameSettings New = Settings;
	if (BSHasPart(Parts, EBSSettingsPart::Video)) { BSSettingsStoreDetail::CopySection(Start, "video", New); }
	if (BSHasPart(Parts, EBSSettingsPart::Audio)) { BSSettingsStoreDetail::CopySection(Start, "audio", New); }
	if (BSHasPart(Parts, EBSSettingsPart::Gameplay)) { BSSettingsStoreDetail::CopySection(Start, "gameplay", New); }
	EBSSettingsPart Part = BSSettingsStoreDetail::Differences(Settings, New);
	Settings = New;
	const FBSBindings Keys = BSSettingsModel::DefaultBindings();
	if (BSHasPart(Parts, EBSSettingsPart::Bindings) && !(Bindings == Keys))
	{
		Bindings = Keys;
		Part = Part | EBSSettingsPart::Bindings;
	}
	if (Part != EBSSettingsPart::None)
	{
		Changed(Part);
	}
}

std::vector<std::string> FBSSettingsStore::Rebind(const std::string& Action, const std::string& Key)
{
	const FBSBindings Before = Bindings;
	const std::vector<std::string> Swapped = BSSettingsModel::Assign(Bindings, Action, Key);
	if (!(Before == Bindings))
	{
		Changed(EBSSettingsPart::Bindings);
	}
	return Swapped;
}

// --- Capture -----------------------------------------------------------------------------------------------------------

bool FBSRebindSession::Begin(const std::string& InAction, EBSBindSlot InSlot)
{
	if (BSSettingsModel::FindAction(InAction) == nullptr)
	{
		return false;
	}
	Action = InAction;
	Slot = InSlot;
	Pending.clear();
	State = EState::Waiting;
	Left = TimeoutS;
	Message = Slot == EBSBindSlot::Gamepad ? TEXT("Appuie sur un bouton de la manette. Échap pour annuler.")
		: TEXT("Appuie sur une touche ou un bouton de la souris. Échap pour annuler.");
	return true;
}

bool FBSRebindSession::Press(const std::string& ShownKey, const FBSKeyLayout& Layout)
{
	if (!IsActive())
	{
		return false;
	}
	if (ShownKey == "Escape")
	{
		Cancel();
		return true;
	}
	if (State == EState::AskSwap)
	{
		return false;   // l'écran pose la question : ses propres touches répondent
	}
	const std::string Key = BSSettingsModel::Canonical(Layout.ToPhysical(ShownKey));
	if (BSSettingsModel::SlotOf(Key) != Slot)
	{
		return true;
	}
	if (!BSSettingsModel::IsBindable(Key))
	{
		Message = TEXT("Cette touche est réservée au jeu. Choisis-en une autre.");
		Left = TimeoutS;
		return true;
	}
	Pending = Key;
	const std::string Other = BSSettingsModel::FindConflict(Store.GetBindings(), Action, Key);
	if (Other.empty())
	{
		Answer(true);
		return true;
	}
	State = EState::AskSwap;
	Message = BSSettingsModel::LabelOf(Key, Layout) + FString(TEXT(" sert déjà à : ")) + FString(BSSettingsModel::FindAction(Other)->Label)
		+ FString(TEXT(". Échanger les deux touches ?"));
	return true;
}

void FBSRebindSession::Answer(bool bSwap)
{
	if (!IsActive())
	{
		return;
	}
	if (!bSwap || Pending.empty())
	{
		Cancel();
		return;
	}
	State = EState::Done;
	Message = FString();
	Store.Rebind(Action, Pending);
}

void FBSRebindSession::Cancel()
{
	if (IsActive())
	{
		State = EState::Cancelled;
		Message = FString();
	}
}

void FBSRebindSession::Tick(float Dt)
{
	if (State == EState::Waiting)
	{
		Left -= Dt;
		if (Left <= 0.f)
		{
			Cancel();
		}
	}
}
