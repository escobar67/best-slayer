#pragma once

// Dessins partagés par le tutoriel et l'Entraînement, SANS moteur : viseur, noms dans le monde, touches, héros en bref.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Tutorial/BSTutorialModel.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuHub.h"

/** Viseur fixe au centre (hud.json > aim_cursor). */
struct FBSTrainingAim
{
	bool bOn = true;
	FBSMenuColor Color{0.96f, 0.93f, 0.86f, 1.f};
	float Size = 1.3f;
	float Alpha = 0.7f;
	float Dot = 1.5f;
	float Tick = 6.f;
	float Gap = 4.f;
	float Wide = 1.5f;
	float Outline = 0.75f;
	float OutlineAlpha = 0.45f;
	float Spread = 7.f;
	void Read(const FBSFlatJson& Hud);
};

/** Ce que l'écran montre du héros, relevé à chaque image. */
struct FBSTrainingHero
{
	FString Id;
	FString Name;
	FBSMenuColor Color;
	int32 Level = 0;
	float Health = 0.f;
	float MaxHealth = 0.f;
	/** Part de recharge restante (1 : vient de partir, 0 : prêt) ; négatif : capacité absente. */
	float Dash = 0.f;
	float Skill = 0.f;
	/** Jauge d'ultime (0..1) ; négatif : absent. */
	float Ultimate = 0.f;
	/** Écart du viseur pendant l'attaque (0..1). */
	float Spread = 0.f;
};

/** Affichage par-dessus le jeu, sans focus : le widget lui donne le temps et le dessine. */
class BESTSLAYER_API IBSTrainingOverlay
{
public:
	virtual ~IBSTrainingOverlay() = default;
	FBSMenuEnv Env;
	FBSTrainingAim Aim;
	FBSTrainingHero Hero;
	/** Option « Opacité du HUD » du joueur ; les alertes de danger ne s'effacent pas avec elle. */
	float Opacity = 1.f;
	float Time = 0.f;
	void Tick(float Dt) { Time += Dt; OnTick(Dt); }
	virtual void Paint(IBSMenuCanvas& C) const = 0;

protected:
	virtual void OnTick(float) {}
};

namespace BSTrainingDraw
{
	BESTSLAYER_API void Crosshair(IBSMenuCanvas& C, const FBSTrainingAim& Aim, float Spread);
	/** Noms posés dans le monde ; la station à portée montre sa touche. Même rendu que le hub, touche « X » à la manette. */
	BESTSLAYER_API void Labels(IBSMenuCanvas& C, const TArray<FBSMenuHubLabel>& List, bool bPad, float MarginPx);
	/** Suite de pastilles de touches ; renvoie le bord droit. */
	BESTSLAYER_API float Keys(IBSMenuCanvas& C, float X, float BaselineY, const TArray<FString>& Names);
	BESTSLAYER_API float KeysWidth(const IBSMenuCanvas& C, const TArray<FString>& Names);
	/** Texte centré sur un voile sombre qui s'éteint aux deux bouts, filet teinté dessous. */
	BESTSLAYER_API void Ribbon(IBSMenuCanvas& C, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, const FBSMenuColor& Tint);
	/** Vie, dash, compétence et ultime, en bas au centre des Room premiers pixels (un panneau ouvert prend le reste). */
	BESTSLAYER_API void Vitals(IBSMenuCanvas& C, const FBSTrainingHero& Hero, bool bPad, bool bShield, float Room);
	/** Image d'assets/ui d'une pièce du kit (« skill », « ultimate », « dash »). */
	BESTSLAYER_API FString KitIcon(const FString& HeroId, const FString& Piece);
	/** Voile et panneau titré ; K : avancée de l'entrée (0..1). */
	BESTSLAYER_API void Shell(IBSMenuCanvas& C, const FBSMenuRect& R, float K, const FString& Title, const FBSMenuColor& Accent);
}
