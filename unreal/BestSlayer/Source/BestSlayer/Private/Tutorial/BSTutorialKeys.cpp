#include "Tutorial/BSTutorialKeys.h"

namespace BSTutorialKeysDetail
{
	/** Touche choisie, sinon la première touche fixe de l'action ; vide sans touche. */
	static std::string KeyOf(const FBSBindings& B, const FString& Action, bool bPad)
	{
		const std::string Id = BSSaveJson::ToUtf8(Action);
		const EBSBindSlot Slot = bPad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard;
		const std::string Chosen = B.Get(Id, Slot);
		if (!Chosen.empty())
		{
			return Chosen;
		}
		for (const std::string& Extra : BSSettingsModel::EffectiveExtras(B, Id))
		{
			if (BSSettingsModel::SlotOf(Extra) == Slot) { return Extra; }
		}
		return std::string();
	}
}

bool BSTutorialKeys::Keyless(const FBSBindings& B, const FString& Action, bool bPad) { return BSTutorialKeysDetail::KeyOf(B, Action, bPad).empty(); }

FString BSTutorialKeys::Label(const FBSBindings& B, const FBSKeyLayout& Layout, const FString& Action, bool bPad)
{
	const std::string Key = BSTutorialKeysDetail::KeyOf(B, Action, bPad);
	if (Key.empty())
	{
		return Action == FString(TEXT("interact")) ? FString(bPad ? TEXT("X") : TEXT("F")) : FString(TEXT("à régler"));
	}
	if (bPad && Action.StartsWith(TEXT("move_")))
	{
		// Un stick se nomme une fois, pas dans ses quatre directions
		if (Key.rfind("Gamepad_LeftStick_", 0) == 0) { return FString(TEXT("Stick G")); }
		if (Key.rfind("Gamepad_RightStick_", 0) == 0) { return FString(TEXT("Stick D")); }
	}
	return BSSettingsModel::LabelOf(Key, Layout);
}
