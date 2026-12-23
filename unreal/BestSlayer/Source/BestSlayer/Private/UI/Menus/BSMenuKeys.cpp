#include "UI/Menus/BSMenuKeys.h"

TArray<FBSMenuKeyRow> FBSMenuKeyEditor::Rows() const
{
	const FBSKeyLayout Now = Layout();
	const FBSBindings Start = BSSettingsModel::DefaultBindings();
	TArray<FBSMenuKeyRow> Out;
	for (const FBSInputActionDef& Def : BSSettingsModel::Actions())
	{
		if (!Def.bWired) { continue; }
		FBSMenuKeyRow Row;
		Row.Id = BSSaveJson::FromUtf8(Def.Id);
		Row.Group = Def.Group;
		Row.Label = Def.Label;
		for (int32 I = 0; I < 2; ++I)
		{
			const EBSBindSlot Place = I == 0 ? EBSBindSlot::Keyboard : EBSBindSlot::Gamepad;
			const std::string Key = Store.GetBindings().Get(Def.Id, Place);
			Row.Keys[I] = BSSettingsModel::LabelOf(Key, Now);
			Row.bLost[I] = Key.empty() && !Start.Get(Def.Id, Place).empty();
		}
		Out.Add(Row);
	}
	return Out;
}

void FBSMenuKeyEditor::Begin(const FString& Id, bool bPad)
{
	Session.Begin(BSSaveJson::ToUtf8(Id), bPad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard);
}

void FBSMenuKeyEditor::Press(const FString& KeyName)
{
	Session.Press(BSSaveJson::ToUtf8(KeyName), Layout());
}

FString FBSMenuKeyEditor::ActionLabel() const
{
	const FBSInputActionDef* const Def = BSSettingsModel::FindAction(Session.GetAction());
	return Def != nullptr ? FString(Def->Label) : FString();
}
