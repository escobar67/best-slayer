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
	static constexpr double MouseMinPx = 8.0;
	/** Une souris rapide envoie mille petits pas par seconde : ils s'additionnent sur cette durée (s). */
	static constexpr double MouseWindowS = 0.4;

	bool IsPad() const { return bPad; }
	/** Touche enfoncée, en nom de FKey. */
	void NoteKey(const std::string& Key) 
	{
		bPad = BSSettingsModel::SlotOf(Key) == EBSBindSlot::Gamepad;
		Forget();
	}
	void NoteAxis(const std::string& Key, float Value)
	{
		if (BSSettingsModel::SlotOf(Key) == EBSBindSlot::Gamepad && std::abs(Value) > StickMin)
		{
			bPad = true;
			Forget();
		}
	}
	/** Déplacement depuis le dernier événement, à l'instant Now (s) ; un aller-retour s'annule. */
	void NoteMouse(double X, double Y, double Now)
	{
		if (Now - Since > MouseWindowS || Now < Since)
		{
			Since = Now;
			MovedX = MovedY = 0.0;
		}
		MovedX += X;
		MovedY += Y;
		if (MovedX * MovedX + MovedY * MovedY > MouseMinPx * MouseMinPx) { bPad = false; }
	}

private:
	void Forget() { MovedX = MovedY = 0.0; }

	double MovedX = 0.0;
	double MovedY = 0.0;
	double Since = -1.0;
	bool bPad = false;
};
