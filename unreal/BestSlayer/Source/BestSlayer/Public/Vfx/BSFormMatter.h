#pragma once

#include "Vfx/BSBuildForms.h"

/**
 * La matière des formes de transformation : acier à gouttière, braise, maçonnerie, aiguille d'horloge, cristal. Tout est opaque et
 * éclairé par la scène ; la lumière sort d'un creux ou d'une fissure et s'éteint vers les bords. Rien n'est cerné.
 * Sans moteur, en cm. Les pièces passent par la couche des dalles (M_VfxSlab) : ses fentes de roche portent l'incandescence.
 */
namespace BSFormMatter
{
	/** Où l'on dessine, et avec quelle force. */
	struct FPen
	{
		FBSVfxMesh& Glow;
		FBSVfxMesh& Solid;
		FVector Eye;
		float Ref = 4.f;
		FBSFormPalette C;
		/** Temps des flammèches et du souffle (s). */
		float Clock = 0.f;
		/** Part des petits détails gardés (densité des effets, 0 à 1). */
		float Density = 1.f;
		/** 1 loin de l'œil, 0 contre lui (FBSVfxSim::EyeFade). */
		float Near = 1.f;
		/** Matière translucide et éclairée (la couche des poussières) ; nul : le cristal est opaque. */
		FBSVfxMesh* Veil = nullptr;

		FLinearColor Light(const FLinearColor& Color, float Energy) const { return BSVfxMath::WithAlpha(Color, Energy * Near / FMath::Max(Ref, 0.1f)); }
	};

	/** Une pièce dans son repère : base, axe, large, épais. */
	struct FShard
	{
		FVector Base, X, Y, Z;
		float Length = 100.f, Width = 10.f, Thick = 4.f, Bend = 0.f, Root = 0.6f, Tip = 0.f;
		/** Force de la lumière intérieure. */
		float Light = 1.f;
		/** Place de la gouttière en travers, −1 à 1. */
		float Core = 0.f;
		/** 0 matière froide, 1 tout juste sortie de la forge. */
		float Forge = 0.f;
		/** Part déjà consumée depuis la pointe (braise). */
		float Burnt = 0.f;
		/** Pierre : taille des blocs. */
		float Block = 1.f;
		int32 Seed = 0;
	};

	/** Tirage stable, 0 à 1. */
	float Roll(int32 Seed, int32 I);

	/** Lame d'acier : pans, éclats, une gouttière d'où sort la lumière, un seul tranchant vif. */
	void Steel(const FPen& Pen, const FShard& S);
	/** Lame de braise : métal noir craquelé, cœur incandescent, pointe froide, flammèches. */
	void Ember(const FPen& Pen, const FShard& S);
	/** Aiguille d'horloge ajourée : moyeu, deux branches, anneau, flèche ; un filet de lumière entre les branches. */
	void Hand(const FPen& Pen, const FShard& S);
	/** Cristal à six pans, sombre au pied, éclairé du dedans. */
	void Crystal(const FPen& Pen, const FShard& S);
	/** Maçonnerie : assises de blocs inégaux, joints creux, créneaux ; quelques joints seulement luisent. Rise : part montée, assise par assise. */
	void Masonry(const FPen& Pen, const FShard& S, float Rise, int32 Merlons);

	/** Traînée d'un tranchant : un fil clair et inégal devant, un voile qui se déchire derrière. P : le fil ; Out : vers l'avant du fil ; Show(T) : présence. */
	struct FSlashPoint { FVector P, Back; float Show = 0.f; };
	void Slash(const FPen& Pen, const TArray<FSlashPoint>& Path, const FLinearColor& Head, const FLinearColor& Tail, float LineCm, float Energy, int32 Seed);
	/** Rai de lumière : plein à la racine, éteint sur les bords et à la pointe. */
	void Ray(const FPen& Pen, const FVector& A, const FVector& Dir, float Length, float WidthCm, float Energy);
	/** Flammèche debout, face à l'œil. */
	void Lick(const FPen& Pen, const FVector& A, const FVector& Dir, float Length, float WidthCm, float Energy, float Seed);
}
