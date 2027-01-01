#include "UI/Menus/BSMenuKeys.h"
#include "Core/BSLangue.h"
#include "UI/Menus/BSKeyGlyph.h"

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
		Row.Group = BSLangue::Tr(FString(Def.Group));
		Row.Label = BSLangue::Tr(FString(Def.Label));
		for (int32 I = 0; I < 2; ++I)
		{
			const EBSBindSlot Place = I == 0 ? EBSBindSlot::Keyboard : EBSBindSlot::Gamepad;
			const std::string Key = Store.GetBindings().Get(Def.Id, Place);
			Row.Keys[I] = BSSettingsModel::LabelOf(Key, Now);
			// Une touche fixe en plus (B pour le dash) peut encore répondre
			for (const std::string& Extra : BSSettingsModel::EffectiveExtras(Store.GetBindings(), Def.Id))
			{
				if (BSSettingsModel::SlotOf(Extra) != Place) { continue; }
				Row.Also[I] = Row.Also[I] + (Row.Also[I].IsEmpty() ? FString() : FString(TEXT(", "))) + BSSettingsModel::LabelOf(Extra, Now);
			}
			Row.bLost[I] = Key.empty() && Row.Also[I].IsEmpty() && !Start.Get(Def.Id, Place).empty();
			if (Key.empty() && !Row.Also[I].IsEmpty())
			{
				Row.Keys[I] = Row.Also[I];
				Row.Also[I] = FString();
			}
		}
		Out.Add(Row);
	}
	return Out;
}

void FBSMenuKeyEditor::Begin(const FString& Id, bool bPad)
{
	Note = FString();
	Session.Begin(BSSaveJson::ToUtf8(Id), bPad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard);
}

bool FBSMenuKeyEditor::Restore(const FString& Id, bool bPad)
{
	const std::string Action = BSSaveJson::ToUtf8(Id);
	const EBSBindSlot Place = bPad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard;
	const std::string Key = BSSettingsModel::DefaultBindings().Get(Action, Place);
	if (Key.empty() || Key == Store.GetBindings().Get(Action, Place)) { return false; }
	Begin(Id, bPad);
	PressPhysical(Key, FBSKeyLayout());
	return true;
}

bool FBSMenuKeyEditor::Clear(const FString& Id, bool bPad)
{
	return Store.Clear(BSSaveJson::ToUtf8(Id), bPad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard);
}

FString FBSMenuKeyEditor::ClearLoss(const FString& Id, bool bPad) const
{
	const std::string Name = BSSaveJson::ToUtf8(Id);
	const EBSBindSlot Place = bPad ? EBSBindSlot::Gamepad : EBSBindSlot::Keyboard;
	const FBSInputActionDef* const Def = BSSettingsModel::FindAction(Name);
	static const char* const Vital[] = {"attack", "jump", "dash", "move_forward", "move_back", "move_left", "move_right", "interact"};
	bool bVital = false;
	for (const char* const One : Vital) { bVital = bVital || Name == One; }
	if (!bVital || Def == nullptr || Store.GetBindings().Get(Name, Place).empty()) { return FString(); }
	for (const std::string& Extra : BSSettingsModel::EffectiveExtras(Store.GetBindings(), Name))
	{
		if (BSSettingsModel::SlotOf(Extra) == Place) { return FString(); } // B fait toujours le dash
	}
	return BSLangue::Fill(bPad ? BS_TR("%s n'aura plus de bouton à la manette.") : BS_TR("%s n'aura plus de touche au clavier ni à la souris."), {BSLangue::Tr(FString(Def->Label))});
}

void FBSMenuKeyEditor::Press(const FString& KeyName)
{
	const FBSKeyLayout Now = Layout();
	const std::string Key = BSSaveJson::ToUtf8(KeyName);
	if (Key == "Escape" || Key == "Gamepad_Special_Right" || (!IsForPad() && Key == "Gamepad_FaceButton_Right"))
	{
		Session.Cancel();   // B annule aussi quand la case attend le clavier : la manette n'y sert à rien d'autre
		return;
	}
	if (BSSettingsModel::SlotOf(BSSettingsModel::Canonical(Now.ToPhysical(Key))) != Session.GetSlot())
	{
		Session.Begin(Session.GetAction(), Session.GetSlot());   // le temps repart : il faut lire puis changer d'appareil
		Note = IsForPad() ? BS_TR("Cette case attend un bouton de la manette.") : BS_TR("Cette case attend une touche du clavier ou un bouton de la souris.");
		return;
	}
	PressPhysical(Key, Now);
}

void FBSMenuKeyEditor::PressPhysical(const std::string& Shown, const FBSKeyLayout& Now)
{
	const std::string Key = BSSettingsModel::Canonical(Now.ToPhysical(Shown));
	bLossy = !BSSettingsModel::LeftWithout(Store.GetBindings(), Session.GetAction(), Key).empty();
	Note = FString();
	Session.Press(Shown, Now);
	if (IsAsking())
	{
		Note = Outcome(Key);
	}
	else if (IsWaiting())
	{
		const FString Refusal = Session.GetMessage();
		Session.Begin(Session.GetAction(), Session.GetSlot());
		Note = Refusal;
	}
}

FString FBSMenuKeyEditor::Outcome(const std::string& Key) const
{
	const FBSKeyLayout Now = Layout();
	const EBSBindSlot Place = Session.GetSlot();
	const FBSBindings& Before = Store.GetBindings();
	FBSBindings After = Before;
	BSSettingsModel::Assign(After, Session.GetAction(), Key);
	FString Out = BS_SAY("%s prendra %s.", ActionLabel(), BSKeyGlyph::Spoken(BSSettingsModel::LabelOf(Key, Now)));
	for (const FBSInputActionDef& Def : BSSettingsModel::Actions())
	{
		if (!Def.bWired || Session.GetAction() == Def.Id || After.Get(Def.Id, Place) == Before.Get(Def.Id, Place)) { continue; }
		std::string Next = After.Get(Def.Id, Place);
		const bool bKeeps = Next.empty();
		for (const std::string& Extra : BSSettingsModel::EffectiveExtras(After, Def.Id))
		{
			if (Next.empty() && BSSettingsModel::SlotOf(Extra) == Place) { Next = Extra; }
		}
		const FString Name = BSLangue::Tr(FString(Def.Label));
		if (Next.empty()) { Out = Out + FString(TEXT(" ")) + BSLangue::Fill(Place == EBSBindSlot::Gamepad ? BS_TR("%s n'aura plus de bouton.") : BS_TR("%s n'aura plus de touche."), {Name}); }
		else { Out = Out + FString(TEXT(" ")) + BSLangue::Fill(bKeeps ? BS_TR("%s gardera %s.") : BS_TR("%s prendra %s."), {Name, BSKeyGlyph::Spoken(BSSettingsModel::LabelOf(Next, Now))}); }
	}
	return Out;
}

FString FBSMenuKeyEditor::ActionLabel() const
{
	const FBSInputActionDef* const Def = BSSettingsModel::FindAction(Session.GetAction());
	return Def != nullptr ? BSLangue::Tr(FString(Def->Label)) : FString();
}

FString FBSMenuKeyEditor::CurrentLabel() const
{
	return BSSettingsModel::LabelOf(Store.GetBindings().Get(Session.GetAction(), Session.GetSlot()), Layout());
}

FString FBSMenuKeyEditor::PadCancelLabel() const
{
	return BSSettingsModel::LabelOf("Gamepad_Special_Right", Layout());
}
