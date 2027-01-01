#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/Menus/BSMenuKeys.h"
#include "UI/Menus/BSMenuPage.h"
#include <memory>

/** Réglages du joueur (options_menu.gd). Les bornes viennent de BSMenuOptions::Clamp. */
struct FBSMenuSettings
{
	float Master = 1.f;
	float Music = 0.7f;
	float Effects = 1.f;
	float Ambience = 0.9f;
	float Voices = 1.f;
	float Interface = 0.8f;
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
	/** Vitesse verticale de la caméra, 0,3 à 2 fois l'horizontale. */
	float VerticalLook = 1.f;
	bool bInvertY = false;
	bool bInvertX = false;
	/** Course d'un stick sans effet, 0,05 à 0,5. */
	float StickDeadZone = 0.2f;
	/** Champ de vision vertical, en degrés. */
	float Fov = 70.f;
	/** 3D à la taille de l'écran : l'échelle de rendu n'est plus plafonnée en 1080p. */
	bool bNativeResolution = false;
	/** Hauteur au plus de la 3D sans résolution native (px). */
	int32 RenderLines = 1080;
	/** Finesse de la 3D baissée quand la cadence chute. */
	bool bAdaptive = true;
	bool bHardwareRays = true;
	/** 0,7 à 1,4. */
	float Brightness = 1.f;
	/** Hauteur de la fenêtre (px) ; 0 : choisie par le jeu. */
	int32 WindowLines = 0;
	/** 0 selon ce PC, 1 60 images/s, 2 belle image, 3 personnalisée. */
	int32 Profile = 3;
	bool bTemporalAA = true;
	bool bGlow = true;
	bool bAmbientOcclusion = true;
	/** −1 suit la qualité graphique, puis 0 à 2. */
	int32 Shadows = -1;
	int32 EffectsQuality = -1;
	int32 Textures = -1;
	int32 ViewDistance = -1;
	int32 Reflections = -1;
	int32 GlobalLight = -1;
	/** Accentuation des contours, 0 à 1. */
	float Sharpness = 0.f;
	bool bMotionBlur = false;
	bool bShowFps = false;
	/** Taille de tous les textes, 1 à 1,5. */
	float TextScale = 1.f;
	bool bHighContrast = false;
	/** Dessin des boutons : 0 selon la manette, 1 Xbox, 2 PlayStation, 3 Switch (EBSKeyArt). */
	int32 KeyArt = 0;
	/** 0 celle du système, 1 français, 2 anglais. */
	int32 Language = 0;
	/** Touches à maintenir (attaque, fiche) : un appui les garde tenues, le suivant les relâche. */
	bool bHoldToggle = false;
	/** Sons du monde pareils aux deux oreilles ; mode nuit : le fort baisse, le faible monte. */
	bool bMono = false;
	bool bNight = false;
	/** Le son continue quand une autre fenêtre est devant. */
	bool bBackgroundSound = false;
	/** Sons importants écrits, avec leur direction. */
	bool bCaptions = false;
	/** Vitesse du jeu en solo, 0,8 à 1. */
	float GameSpeed = 1.f;
	float ScreenShake = 1.f;
	float Vibration = 1.f;
	bool bAimAssist = true;
	/** Verrouillage de cible : 0 appuyer, 1 tenir, 2 jamais ; bLockNext : la suivante est prise à la mort de la cible. */
	int32 LockMode = 0;
	bool bLockNext = true;
	/** Caméra qui recule et se relève devant un boss géant. */
	bool bBossFraming = true;
	/** Niveaux et récompenses en réserve : les cartes attendent la touche au lieu de couper le combat. */
	bool bOfferReserve = true;
	/** Viseur au centre de l'écran. */
	bool bAimCursor = true;
	/** Bref arrêt de l'image aux impacts. */
	bool bHitstop = true;
	/** Taille des chiffres de dégâts, 0,5 à 2. */
	float NumberSize = 1.f;
};

/** Bornes du HUD (hud.json > hud_scale_*, hud_opacity_*). */
struct FBSMenuHudBounds
{
	float ScaleMin = 0.75f;
	float ScaleMax = 1.25f;
	float OpacityMin = 0.5f;
	float OpacityMax = 1.f;
};

namespace BSMenuOptions
{
	/** Plans cinématiques à appliquer : « réduire les animations » impose au moins le plan fixe. */
	BESTSLAYER_API int32 CinematicOf(const FBSMenuSettings& S);
	/** Ramène chaque réglage dans ses bornes (fichier de réglages abîmé ou d'une autre version). */
	BESTSLAYER_API FBSMenuSettings Clamp(const FBSMenuSettings& In);
	/** Bornes en vigueur : celles de hud.json une fois SetHudBounds appelé (BSMenuDataLoader::LoadFiles). */
	BESTSLAYER_API const FBSMenuHudBounds& HudBounds();
	BESTSLAYER_API void SetHudBounds(const FBSFlatJson& Hud);
	/** Une ligne en clair sous le réglage choisi ; vide : son nom suffit. */
	BESTSLAYER_API FString HelpOf(const FString& Id);
	/** Volume effectif d'un bus : général × bus. */
	BESTSLAYER_API float BusVolume(const FBSMenuSettings& S, float Bus);
}

/** Ligne de la page des commandes. */
struct FBSMenuCommand
{
	FString Action;
	FString Keys;
	FString Pad;
};

/** Ce que la page vidéo sait du PC (UBSSettingsSubsystem) ; vide : rien n'est masqué. */
struct FBSMenuMachine
{
	/** Hauteurs de fenêtre proposées, 0 d'abord. */
	TArray<int32> WindowLines = {0, 720, 900, 1080, 1440};
	bool bRays = true;
	/** Faux dans l'éditeur : la fenêtre est la sienne, ni mode ni taille à choisir. */
	bool bWindow = true;
	/** Ce qu'a donné la mesure, en une ligne ; vide : ce PC n'a pas été mesuré. */
	FString Bench;
	/** Réglages d'un profil sur ce PC ; absent : pas de profil proposé. */
	TFunction<FBSMenuSettings(const FBSMenuSettings&, int32)> ForProfile;
};

/** Options à onglets. Événements : « settings » (lire GetSettings, à appliquer aussitôt), « measure » (mesurer ce PC), « close ». */
class BESTSLAYER_API FBSMenuOptionsScreen : public FBSMenuScreen
{
public:
	/** bAimWired : la sensibilité est branchée sur la caméra du héros ; sinon ses lignes ne s'affichent pas. */
	FBSMenuOptionsScreen(const FBSMenuTexts& InTexts, const FBSMenuSettings& InSettings, bool bInAimWired, bool bInOverGame)
		: FBSMenuScreen(InTexts), Settings(BSMenuOptions::Clamp(InSettings)), bAimWired(bInAimWired), bOverGame(bInOverGame) {}
	const FBSMenuSettings& GetSettings() const { return Settings; }
	/** À poser avant le premier dessin, et après une mesure. */
	void SetMachine(const FBSMenuMachine& InMachine) { Machine = InMachine; Rebuild(); }
	void SetSettings(const FBSMenuSettings& New) { Settings = BSMenuOptions::Clamp(New); Rebuild(); }
	/** 0 jeu, 1 écran, 2 graphismes, 3 audio, 4 confort, 5 commandes. */
	int32 GetTab() const { return Tab; }
	/** Touches du joueur, à poser avant le premier dessin ; nul : la page montre celles de départ, sans les changer. */
	std::unique_ptr<FBSMenuKeyEditor> Keys;
	virtual bool WantsKey() const override { return Keys && Keys->IsWaiting(); }
	virtual void KeyPressed(const FString& KeyName) override;

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnAdjust(const FBSMenuItem& Item, int32 Step) override;
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnSlide(const FBSMenuItem& Item, float Ratio) override;
	virtual EBSMatter Stuff() const override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;
	virtual void OnTick(float Dt) override;
	virtual bool AcceptsInput() const override { return !WantsKey(); }

private:
	FBSMenuSettings Settings;
	bool bAimWired;
	/** Ouvert depuis la pause : le jeu reste visible derrière. */
	bool bOverGame;
	int32 Tab = 0;
	/** Voile posé sur le jeu ; il s'éclaircit sur les pages d'image, où l'effet du réglage doit se voir. */
	float Veil = 0.72f;
	float VeilWanted() const;
	/** La page ouverte reprend ses valeurs de départ ; les autres onglets et la langue restent. */
	void RestoreTab();
	/** Témoins de luminosité, sous le curseur. */
	FBSMenuRect Gauge;
	void PaintGauge(IBSMenuCanvas& C) const;

	/** Page des commandes : lignes et titres de groupe, sur deux colonnes. */
	struct FKeyLine
	{
		FBSMenuKeyRow Row;
		FBSMenuRect Rect;
	};
	struct FKeyGroup
	{
		FString Title;
		float X = 0.f;
		float Y = 0.f;
	};
	TArray<FKeyLine> KeyLines;
	TArray<FKeyGroup> KeyGroups;
	/** Depuis quand la fenêtre de choix est ouverte (s). */
	float CaptureTime = 0.f;
	/** Touches qui viennent de changer, et depuis quand (s). */
	TArray<FString> Fresh;
	float FreshAge = 100.f;
	/** Mot affiché un moment à la place de l'aide (« Aucun appui… »). */
	FString Notice;
	/** Textes agrandis : page de touches montrée, et leur nombre. */
	int32 KeyPage = 0;
	int32 KeyPages = 1;
	void LayKeys(TArray<FBSMenuItem>& Out);
	/** bAnswered : la confirmation a déjà sonné. */
	void AfterKey(bool bAnswered);
	/** Fenêtre d'échange, fin ou refus, selon l'état de la capture. */
	void FollowKey();
	void PaintKeys(IBSMenuCanvas& C) const;
	void PaintCapture(IBSMenuCanvas& C) const;

	/** Sur la partie, la plaque se range à gauche : un tiers du jeu reste visible pour juger luminosité et qualité. */
	FBSMenuRect Frame() const { return FBSMenuRect{bOverGame ? FMath::Min(48.f, Width * 0.5f - 620.f) : Width * 0.5f - 620.f, 50.f, 1240.f, 980.f}; }
	FBSMenuMachine Machine;
	/** Pages en deux colonnes : titres au-dessus des lignes. */
	TArray<FKeyGroup> Heads;
	void SetTab(int32 Next);
	/** Un réglage d'image touché à la main : le profil devient « Personnalisée ». */
	void Touched(const FString& Id);
	/** Pages en deux colonnes : haut et bas suivent l'ordre de lecture. */
	bool HasColumns() const { return Tab != 3 && Tab != 5; }
	void PickProfile(int32 Profile);
	void Changed(bool bSound);
	float* SliderOf(const FString& Id, float& Lo, float& Hi, float& Step);
};
