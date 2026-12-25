#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Barres de vie au-dessus des ennemis, SANS moteur : les mêmes en solo, en coop et en PvP. Dans une foule, seules les
 * barres utiles se montrent (ennemi visé, Élites, coup qui se charge, derniers frappés), larges comme l'ennemi, et deux
 * barres ne se posent jamais l'une sur l'autre. Réglages : `foe_bars` dans hud.json ; sans eux, toutes les barres.
 */

class FBSFlatJson;

/** Un ennemi, déjà projeté à l'écran (pixels de la base 1080p). */
struct FBSRunHudFoe
{
	/** Identité stable de l'ennemi, pour sa traînée. */
	uint32 Key = 0;
	/** Au-dessus de sa tête. */
	float X = 0.f;
	float Y = 0.f;
	float Health = 1.f;
	/** Échelle due à la distance (1 = au contact). */
	float Near = 1.f;
	/** Corps à l'écran ; nul : inconnu. */
	float BodyW = 0.f;
	float BodyH = 0.f;
	bool bElite = false;
	/** Il charge un coup. */
	bool bWindup = false;
	/** Cible verrouillée. */
	bool bLocked = false;
	/** Envoyé par une équipe (PvP) : sa barre prend la couleur Tint et deux pointes, pour se lire aussi sans la couleur. */
	bool bSent = false;
	/** Affixes d'une Élite (« RAPIDE · BLINDÉ ») et leur couleur. */
	FString Title;
	FBSMenuColor Tint;
};

struct FBSFoeBarsTuning
{
	/** Barres montrées à la fois ; 0 : toutes, sans tri ni écart. */
	int32 Max = 0;
	/** Places gardées libres pour les ennemis qui chargent un coup ; et barres en plus, le temps qu'une barre toute neuve ait été vue. */
	int32 Spare = 0;
	/** Secondes pendant lesquelles un ennemi frappé garde sa barre. */
	float HitS = 2.5f;
	/** Avance d'une barre déjà montrée sur une nouvelle (s) : les barres ne sautent pas d'un ennemi à l'autre. */
	float KeepS = 0.8f;
	/** Une barre qui vient de paraître reste au moins ce temps ; de même un nom d'Élite, montré ou retiré (s). */
	float HoldS = 0.f;
	/** Une barre qui vient de s'éteindre attend ce temps avant de revenir (s). */
	float RestS = 0.f;
	/** Montée de plus laissée à une barre déjà montrée, avant de la retirer (px). */
	float SlackPx = 0.f;
	/** Visée tenue ce temps avant qu'une barre s'ouvre : balayer la foule n'en allume pas. */
	float AimOpenS = 0.f;
	/** Une Élite plus loin que cette échelle passe après un ennemi ordinaire qui charge un coup. */
	float EliteNear = 0.f;
	/** Largeur : celle du corps × BodyK, entre ces bornes (px). */
	float BodyK = 1.1f;
	float MinPx = 40.f;
	float MaxPx = 96.f;
	float EliteMinPx = 64.f;
	float EliteMaxPx = 132.f;
	/** Vide entre deux barres, et montée au plus avant de céder la place (px). */
	float GapPx = 5.f;
	float LiftPx = 48.f;
	/** Sans place au-dessus : descente au plus, sur le corps (px). */
	float DropPx = 0.f;
	/** Descente au plus pour rester sous une plaque du haut de l'écran (barre du boss, annonce, alliés). */
	float DuckPx = 90.f;
	float FadeS = 0.12f;
	/** Écart au viseur qui compte encore comme visé (px). */
	float AimPx = 14.f;
	/** feedback.json > hero_readability.bars : barres d'ennemis qui couvrent le héros. */
	float HeroMarginPx = 24.f;
	float Faded = 0.1f;
	float VeilPerS = 8.f;

	/** Lit `foe_bars` de hud.json ; clé absente : l'ancien affichage. */
	void Load(const FBSFlatJson& Hud);
};

class BESTSLAYER_API FBSFoeBars
{
public:
	struct FBar
	{
		FBSRunHudFoe Foe;
		/** Part affichée de la traînée, son attente et l'âge du dernier coup. */
		float Shown = 1.f;
		float Hold = 0.f;
		float Since = 100.f;
		float Last = 1.f;
		/** Opacité quand elle couvre le héros. */
		float Veil = 1.f;
		/** Opacité d'une barre choisie ou qui s'en va. */
		float Fade = 0.f;
		/** Montée pour ne pas toucher une voisine (px) ; négative : descendue sous une plaque du HUD. */
		float Lift = 0.f;
		bool bSeen = false;
		bool bPicked = false;
		/** Montrée à l'image d'avant. */
		bool bWas = false;
		/** Son nom d'Élite a la place de s'écrire. */
		bool bNamed = true;
		/** Depuis quand elle est montrée, son nom écrit ou non, et l'ennemi visé (s). */
		float PickedS = 0.f;
		float GoneS = 100.f;
		float NamedS = 0.f;
		float AimS = 0.f;
		/** Il charge un coup et n'a pas de barre : une petite marque, ici. */
		bool bMarked = false;
		FBSMenuPoint Mark;
	};

	void Configure(const FBSFoeBarsTuning& In) { Tuning = In; }
	void Restart() { Bars.Reset(); }
	/** Hero : héros à l'écran ; Reticle : viseur (négatif : aucun) ; Shut : plaques du HUD posées par-dessus, qu'aucune barre ne touche. */
	void Update(const TArray<FBSRunHudFoe>& Foes, const FBSMenuRect& Hero, const FBSMenuPoint& Reticle, float Dt, const TArray<FBSMenuRect>& Shut = {});
	void Paint(IBSMenuCanvas& C, float Alpha, bool bPhotosensitive) const;
	/** Opacité de la barre d'un ennemi : elle s'efface quand elle couvre le héros. */
	float Veil(uint32 Key) const;
	const TArray<FBar>& All() const { return Bars; }
	/** Place d'une marque de coup qui se charge : une pointe vers l'ennemi, une barre derrière, comme les flèches de danger. */
	static FBSMenuRect MarkRoom(const FBSMenuPoint& At);
	/** Barre et nom d'une Élite, à leur place. */
	FBSMenuRect Place(const FBar& B) const;
	FBSMenuRect NameRoom(const FBar& B) const;
	/** L'ennemi sous le viseur, le plus proche d'abord ; −1 : aucun. */
	static int32 Aimed(const TArray<FBSRunHudFoe>& Foes, const FBSMenuPoint& Reticle, float SlackPx);

private:
	FBSMenuRect Rest(const FBSRunHudFoe& F) const;
	void Choose(const FBSMenuPoint& Reticle, float Dt, const TArray<FBSMenuRect>& Shut);

	FBSFoeBarsTuning Tuning;
	TArray<FBar> Bars;
};
