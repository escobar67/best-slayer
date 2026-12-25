#include "Core/BSSettingsStore.h"
#include "Core/BSLangue.h"

#include <algorithm>

namespace BSSettingsStoreDetail
{
	const char* const File = "settings.json";
	const char* const Temp = "settings.json.tmp";
	/** Dernière bonne version, le temps d'une écriture qui part d'un fichier définitif absent. */
	const char* const Spare = "settings.json.prev";

	bool ReadWhole(const IBSSaveDisk& Disk, const char* Name, FBSSaveValue& Out)
	{
		std::string Bytes;
		return Disk.Read(Name, Bytes) && BSSaveJson::Parse(Bytes, Out) && Out.IsObject();
	}

	/**
	 * Remplacement resté à moitié fait (renommage refusé) : la copie d'attente est la seule bonne, et la prochaine écriture
	 * commence par l'écraser. La remet en place, ou la double. Faux : ni l'un ni l'autre, ne rien écrire.
	 */
	bool SaveTempCopy(IBSSaveDisk& Disk)
	{
		FBSSaveValue Kept;
		FBSSaveValue Copied;
		if (Disk.Exists(File) || !ReadWhole(Disk, Temp, Kept) || BSSaveFile::RecoverTemp(Disk, File, false))
		{
			return true;
		}
		return Disk.Copy(Temp, Spare) && ReadWhole(Disk, Spare, Copied) && Copied == Kept;
	}

	/** Sections dont le contenu écrit diffère. */
	EBSSettingsPart Differences(const FBSGameSettings& A, const FBSGameSettings& B)
	{
		FBSSaveValue First = FBSSaveValue::Object();
		FBSSaveValue Second = FBSSaveValue::Object();
		BSSettingsModel::Write(A, First);
		BSSettingsModel::Write(B, Second);
		EBSSettingsPart Out = EBSSettingsPart::None;
		if (A.Fov != B.Fov) { Out = Out | EBSSettingsPart::Camera; }
		Second.Edit("video").Set("fov", First["video"]["fov"]);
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
	bLocked = !bRead && Disk.Exists(File);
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
	FBSSaveValue Other;
	const bool bOther = !bLocked && (!bRead || bDamaged)
		&& (BSSettingsStoreDetail::ReadWhole(Disk, BSSettingsStoreDetail::Temp, Other) || BSSettingsStoreDetail::ReadWhole(Disk, BSSettingsStoreDetail::Spare, Other));
	if (bOther)
	{
		Root = Other;
	}
	Settings = BSSettingsModel::Read(Root);
	Bindings = BSSettingsModel::ReadBindings(Root["bindings"]);
	return bRead || bLocked || bOther;
}

void FBSSettingsStore::Reclaim()
{
	std::string Bytes;
	FBSSaveValue OnDisk;
	if (!bLocked || !Disk.Read(BSSettingsStoreDetail::File, Bytes) || !BSSaveJson::Parse(Bytes, OnDisk) || !OnDisk.IsObject())
	{
		return;
	}
	// Seul ce que le joueur a changé depuis le lancement, donc par rapport aux valeurs de départ, passe devant le fichier
	bLocked = false;
	FBSSaveValue Start = FBSSaveValue::Object();
	FBSSaveValue Mine = FBSSaveValue::Object();
	BSSettingsModel::Write(FBSGameSettings(), Start);
	BSSettingsModel::Write(Settings, Mine);
	Root = OnDisk;
	for (int32 I = 0; I < Mine.Num(); ++I)
	{
		const std::string Section = Mine.KeyAt(I);
		for (int32 K = 0; K < Mine.At(I).Num(); ++K)
		{
			const std::string& Key = Mine.At(I).KeyAt(K);
			if (Mine.At(I).At(K) != Start[Section][Key])
			{
				Root.Edit(Section).Set(Key, Mine.At(I).At(K));
			}
		}
	}
	Settings = BSSettingsModel::Read(Root);
	if (Bindings == BSSettingsModel::DefaultBindings())
	{
		Bindings = BSSettingsModel::ReadBindings(Root["bindings"]);
	}
	if (OnChanged)
	{
		OnChanged(EBSSettingsPart::All);
	}
}

void FBSSettingsStore::BeginEdit()
{
	bHold = true;
	Reclaim();
}

bool FBSSettingsStore::Save()
{
	Reclaim();
	bDirty = bLocked;   // tenu : EndEdit réessaie
	if (bLocked)
	{
		// Ce sont les valeurs de départ qui partiraient à la place des choix du joueur
		if (OnSaveFailed)
		{
			OnSaveFailed(BS_TR("Tes options sont tenues par un autre programme : le jeu réessaiera à la fermeture."));
		}
		return false;
	}
	++WriteCount;
	Root.Set("version", std::max<int64>(Root["version"].AsInt(), BSSettingsModel::FileVersion));
	BSSettingsModel::Write(Settings, Root);
	FBSSaveValue& Lines = Root.Edit("bindings");
	const FBSSaveValue Written = BSSettingsModel::WriteBindings(Bindings);
	for (int32 I = 0; I < Written.Num(); ++I)
	{
		Lines.Set(Written.KeyAt(I), Written.At(I));
	}
	if (!BSSettingsStoreDetail::SaveTempCopy(Disk) || !BSSaveFile::WriteAtomic(Disk, BSSettingsStoreDetail::File, BSSaveJson::Write(Root, true)))
	{
		if (OnSaveFailed)
		{
			OnSaveFailed(BS_TR("Tes options n'ont pas pu être enregistrées. Le jeu réessaiera à la fermeture."));
		}
		bDirty = true;   // EndEdit, à la fermeture, réessaie
		return false;
	}
	if (Disk.Exists(BSSettingsStoreDetail::Spare))
	{
		Disk.Remove(BSSettingsStoreDetail::Spare);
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

bool FBSSettingsStore::Clear(const std::string& Action, EBSBindSlot Slot)
{
	if (BSSettingsModel::FindAction(Action) == nullptr || Bindings.Get(Action, Slot).empty())
	{
		return false;
	}
	Bindings.Keys[Action].Of(Slot).clear();
	Changed(EBSSettingsPart::Bindings);
	return true;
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
	Message = Slot == EBSBindSlot::Gamepad ? BS_TR("Appuie sur un bouton de la manette. Start ou Échap pour annuler.")
		: BS_TR("Appuie sur une touche ou un bouton de la souris. Échap pour annuler.");
	return true;
}

bool FBSRebindSession::Press(const std::string& ShownKey, const FBSKeyLayout& Layout)
{
	if (!IsActive())
	{
		return false;
	}
	if (ShownKey == "Escape" || ShownKey == "Gamepad_Special_Right")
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
		Message = BS_TR("Cette touche ne peut pas être choisie. Essaie-en une autre.");
		return true;
	}
	if (!BSSettingsModel::CanServe(Action, Key))
	{
		Message = BS_TR("La molette ne se maintient pas. Choisis une autre touche.");
		return true;
	}
	Pending = Key;
	const FBSBindings& Now = Store.GetBindings();
	FString Others;
	for (const FBSInputActionDef& Def : BSSettingsModel::Actions())
	{
		// Une action que le jeu ne lit pas encore échange sans bruit : le joueur ne la voit nulle part
		if (Def.bWired && Action != Def.Id && !BSSettingsModel::CanShare(Action, Def.Id) && Now.Get(Def.Id, Slot) == Key)
		{
			Others = Others + (Others.IsEmpty() ? FString() : FString(TEXT(", "))) + BSLangue::Tr(FString(Def.Label));
		}
	}
	if (Others.IsEmpty())
	{
		Answer(true);
		return true;
	}
	State = EState::AskSwap;
	const FString Taken = BSLangue::Tr(BSSettingsModel::LabelOf(Key, Layout));
	FString Bare;
	for (const std::string& Lost : BSSettingsModel::LeftWithout(Now, Action, Key))
	{
		Bare = Bare + (Bare.IsEmpty() ? FString() : FString(TEXT(", "))) + BSLangue::Tr(FString(BSSettingsModel::FindAction(Lost)->Label));
	}
	Message = Bare.IsEmpty() ? BS_SAY("%s sert déjà à : %s. Échanger ?", Taken, Others)
		: BSLangue::Fill(Slot == EBSBindSlot::Gamepad ? BS_TR("%s sert déjà à : %s. Plus aucun bouton pour : %s. Continuer ?") : BS_TR("%s sert déjà à : %s. Plus aucune touche pour : %s. Continuer ?"), {Taken, Others, Bare});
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
