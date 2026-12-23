#pragma once

#include "CoreMinimal.h"
#include "Core/BSSettingsModel.h"
#include <cmath>
#include <string>

/** Clavier-souris ou manette : le dernier appareil dont le joueur s'est servi. N'importe quelle touche compte. Logique pure. */
class FBSLastDevice
{
public:
	/** Poussée d'un stick et déplacement de souris au-dessous desquels rien ne change : stick usé, table bousculée. */
	static constexpr float StickMin = 0.3f;
	static constexpr double MouseMinPx = 3.0;

	bool IsPad() const { return bPad; }
	/** Touche enfoncée, en nom de FKey. */
	void NoteKey(const std::string& Key) { bPad = BSSettingsModel::SlotOf(Key) == EBSBindSlot::Gamepad; }
	void NoteAxis(const std::string& Key, float Value)
	{
		if (BSSettingsModel::SlotOf(Key) == EBSBindSlot::Gamepad && std::abs(Value) > StickMin) { bPad = true; }
	}
	void NoteMouse(double X, double Y)
	{
		if (X * X + Y * Y > MouseMinPx * MouseMinPx) { bPad = false; }
	}

private:
	bool bPad = false;
};
