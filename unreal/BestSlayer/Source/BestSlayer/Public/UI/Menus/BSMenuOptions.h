#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuPage.h"

/** Réglages du joueur (options_menu.gd). Les bornes viennent de BSMenuOptions::Clamp. */
struct FBSMenuSettings
{
	float Master = 1.f;
	float Music = 0.8f;
	float Effects = 1.f;
	float Ambience = 0.9f;
	float Voices = 1.f;
	float Interface = 0.9f;
	/** 0 plein écran, 1 plein écran fenêtré, 2 fenêtré (EWindowMode). */
	int32 WindowMode = 1;
	bool bVSync = true;
	/** 0 : illimité. */
	int32 FpsLimit = 0;
	/** Échelle de rendu 3D, 0,5 à 1. */
	float RenderScale = 1.f;
	/** 0 basse … 3 très haute (sg.* d'Unreal). */
	int32 Quality = 3;
	float HudScale = 1.f;
	float HudOpacity = 1.f;
	/** 0 aucun, 1 protanopie, 2 deutéranopie, 3 tritanopie. */
	int32 Colorblind = 0;
	/** Plans cinématiques (arrivée, mort, fin) : 0 complets, 1 réduits (plan fixe), 2 désactivés. */
	int32 Cinematic = 0;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
	float MouseSensitivity = 1.f;
	float PadSensitivity = 1.f;
	bool bInvertY = false;
};

namespace BSMenuOptions
{
	/** Plans cinématiques à appliquer : « réduire les animations » impose au moins le plan fixe. */
	BESTSLAYER_API int32 CinematicOf(const FBSMenuSettings& S);
	/** Ramène chaque réglage dans ses bornes (fichier de réglages abîmé ou d'une autre version). */
	BESTSLAYER_API FBSMenuSettings Clamp(const FBSMenuSettings& In);
	/** Volume effectif d'un bus : général × bus. */
	BESTSLAYER_API float BusVolume(const FBSMenuSettings& S, float Bus);
}

/** Options à onglets. Événements : « settings » (lire GetSettings, à appliquer aussitôt), « close ». */
class BESTSLAYER_API FBSMenuOptionsScreen : public FBSMenuScreen
{
public:
	/** bAimWired : la sensibilité est branchée sur la caméra du héros ; sinon ses lignes ne s'affichent pas. */
	FBSMenuOptionsScreen(const FBSMenuTexts& InTexts, const FBSMenuSettings& InSettings, bool bInAimWired, bool bInOverGame)
		: FBSMenuScreen(InTexts), Settings(BSMenuOptions::Clamp(InSettings)), bAimWired(bInAimWired), bOverGame(bInOverGame) {}
	const FBSMenuSettings& GetSettings() const { return Settings; }
	int32 GetTab() const { return Tab; }

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnAdjust(const FBSMenuItem& Item, int32 Step) override;
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnSlide(const FBSMenuItem& Item, float Ratio) override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	FBSMenuSettings Settings;
	bool bAimWired;
	/** Ouvert depuis la pause : le jeu reste visible derrière. */
	bool bOverGame;
	int32 Tab = 0;

	FBSMenuRect Frame() const { return FBSMenuRect{Width * 0.5f - 620.f, 70.f, 1240.f, 940.f}; }
	void SetTab(int32 Next);
	void Changed(bool bSound);
	float* SliderOf(const FString& Id, float& Lo, float& Hi, float& Step);
};
