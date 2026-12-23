#pragma once

// Avis « Forge ouverte entre les vagues », SANS moteur : plaque de fer en haut à droite, sous l'horloge et la série, avec la
// touche qui ouvre le Forgeron. Le moteur (UBSForgeNoticeWidget) lui dit quand se montrer.

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuTexts.h"

class BESTSLAYER_API FBSForgeNotice
{
public:
	/** La forge accepte des achats et rien ne couvre l'écran. */
	bool bWanted = false;
	/** Un service au moins est payable : l'avis le dit et sa braise s'avive. */
	bool bCanPay = false;
	/** La touche Interagir sert déjà à autre chose (événement, portail au contact) : l'avis ne la promet pas. */
	bool bKeyTaken = false;
	bool bPad = false;
	/** Touche Interagir du joueur ; vide : celle de départ. */
	FString KeyName;
	bool bReduceMotion = false;

	void Tick(float Dt);
	void Paint(IBSMenuCanvas& C, const FBSMenuTexts& Texts) const;
	bool IsShown() const { return Shown > 0.f; }
	/** Place occupée une fois posé : jamais sur l'horloge ni sur la série du HUD (qui finit à 130 px). */
	FBSMenuRect Rect(const IBSMenuCanvas& C, const FBSMenuTexts& Texts) const;

	static constexpr float Top = 150.f;
	static constexpr float RightPad = 40.f;

private:
	/** 0 : absent ; 1 : posé. */
	float Shown = 0.f;
	/** Depuis l'ouverture : une seule lueur parcourt la plaque, puis elle se tait. */
	float Age = 0.f;
	FString KeyLine() const { return !KeyName.IsEmpty() ? KeyName : FString(bPad ? TEXT("X") : TEXT("F")); }
	FString SubLine(const FBSMenuTexts& Texts) const;
};
