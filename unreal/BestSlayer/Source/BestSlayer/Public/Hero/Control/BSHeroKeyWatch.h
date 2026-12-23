#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "Hero/Control/BSHeroKeyGate.h"
#include "InputCoreTypes.h"

/**
 * Suit l'état réel des touches du héros sous les menus et sous FlushPressedKeys, que le contrôleur ne voit plus.
 * N'intercepte rien : chaque touche continue son chemin.
 *
 * Exemple (contrôleur) :
 *   Keys = FBSHeroKeyWatch::Start();              // BeginPlay
 *   Keys->Gate.Resume();                          // à côté de chaque FlushPressedKeys qui rend le jeu
 *   if (!Keys->Gate.Allows(BSHeroButton::Attack)) { return; }   // OnAttack, OnAttackHold ; de même Jump
 *   FBSHeroKeyWatch::Stop(Keys);                  // EndPlay
 */
class BESTSLAYER_API FBSHeroKeyWatch : public IInputProcessor
{
public:
	FBSHeroKeyGate Gate;

	/** Commence à écouter ; jamais nul, muet sans Slate (serveur, tests). */
	static TSharedPtr<FBSHeroKeyWatch> Start();
	static void Stop(TSharedPtr<FBSHeroKeyWatch>& Watch);

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;

private:
	/** Bouton du héros d'une touche, 0 si elle ne le concerne pas (mêmes touches que BSMatchPlayerController). */
	static uint32 ButtonOf(const FKey& Key);
};
