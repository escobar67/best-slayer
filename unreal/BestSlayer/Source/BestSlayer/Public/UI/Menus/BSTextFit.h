#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Taille de texte réglable (100 à 150 %) sur des écrans mis en page au pixel, SANS moteur.
 *
 * L'écran se dessine d'abord ici. Chaque texte est ensuite agrandi à la taille voulue, puis réduit seulement s'il sortirait
 * de son cadre ou toucherait ce qu'il ne touchait pas : rien n'est coupé, rien ne se chevauche, et au pire un texte garde
 * sa taille d'origine. Tout part enfin vers la vraie surface, dans l'ordre d'origine.
 */
class BESTSLAYER_API FBSTextFit final : public IBSMenuCanvas
{
public:
	/** InSpread : part de l'agrandissement prise dès la mise en page (1 : les lignes s'écartent, 0 : place d'origine). */
	FBSTextFit(IBSMenuCanvas& InInner, float InTextScale, bool bInContrast, float InSpread);

	virtual float Width() const override { return Inner.Width(); }
	virtual float Reduction() const override { return Inner.Reduction(); }
	virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override;
	virtual FBSMenuPoint ImageSize(const FString& Path) const override { return Inner.ImageSize(Path); }
	virtual float Paragraph(float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float Leading, int32 MaxLines = 99) override;
	virtual void TextFit(float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float MinPx = 18.f) override;

	/** Choisit la taille de chaque texte ; renvoie combien débordent ou se touchent encore (les contacts voulus comptent aussi). */
	int32 Solve();
	/** Rejoue tout sur la vraie surface. */
	void Replay();
	/** Plus petit texte retenu (px à 1080p) ; 0 : aucun texte. */
	float SmallestPx() const;
	/** Moyenne de l'agrandissement obtenu sur les petits textes (28 px et moins), 1 si aucun. */
	float MeanGrowth() const;
	/** Textes encore en faute après Solve, pour les tests. */
	const TArray<FString>& Faults() const { return Wrong; }

	/** Ce qu'un écran retient d'une image à l'autre, pour que rien ne saute. */
	struct FMemory
	{
		float Spread = -1.f;
		int32 Faults = 0;
		int32 Texts = 0;
		/** Réglages et largeur d'écran jugés : s'ils changent, on rejuge tout. */
		float Scale = 0.f;
		float W = 0.f;
		bool bContrast = false;
		/** Dessins depuis le dernier jugement. */
		int32 Age = 0;
	};
	/** Textes serrés : on regarde de temps en temps si la place est revenue. */
	static constexpr int32 RetryAfter = 90;

	/**
	 * Dessine Paint(surface) avec les réglages de confort du moment, au plus grand écartement qui ne crée aucune faute de
	 * plus que la mise en page d'origine. Rejugé quand l'écran ou l'option change, et
	 * de temps en temps tant que les textes sont serrés.
	 */
	template <typename TPaint>
	static void Run(IBSMenuCanvas& Canvas, float InTextScale, bool bInContrast, FMemory& Kept, TPaint&& Paint)
	{
		if (Kept.Scale != InTextScale || Kept.bContrast != bInContrast || Kept.W != Canvas.Width())
		{
			Kept = FMemory();
			Kept.Scale = InTextScale;
			Kept.bContrast = bInContrast;
			Kept.W = Canvas.Width();
		}
		if (Kept.Spread >= 0.f && (Kept.Spread >= 1.f || ++Kept.Age < RetryAfter))
		{
			FBSTextFit Same(Canvas, InTextScale, bInContrast, Kept.Spread);
			Paint(static_cast<IBSMenuCanvas&>(Same));
			if (Same.Solve() <= Kept.Faults && FMath::Abs(Same.Lines.Num() - Kept.Texts) <= 3)
			{
				Same.Replay();
				return;
			}
		}
		Kept.Age = 0;
		FBSTextFit Plain(Canvas, InTextScale, bInContrast, 0.f);
		Paint(static_cast<IBSMenuCanvas&>(Plain));
		Kept.Faults = Plain.Solve();
		Kept.Texts = Plain.Lines.Num();
		for (const float Try : {1.f, 0.6f, 0.3f})
		{
			FBSTextFit Wide(Canvas, InTextScale, bInContrast, Try);
			Paint(static_cast<IBSMenuCanvas&>(Wide));
			if (Wide.Solve() <= Kept.Faults)
			{
				Kept.Spread = Try;
				Wide.Replay();
				return;
			}
		}
		Kept.Spread = 0.f;
		Plain.Replay();
	}

protected:
	virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override;
	virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override;
	virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override;
	virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) override;
	virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override;
	virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override;
	virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override;
	virtual void DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha) override;

private:
	enum class EKind : uint8 { Box, Gradient, Image, Text, Glow, Poly, Stroke, Mesh };
	struct FCommand
	{
		EKind Kind = EKind::Box;
		FBSMenuRect R;
		FBSMenuRect Uv;
		FBSMenuColor Color;
		FString Name;
		TArray<FBSMenuStop> Stops;
		TArray<FBSMenuPoint> Points;
		FBSMenuMeshRef Shape;
		FBSMenuPlace Place;
		float Amount = 0.f;
		bool bAlongX = false;
		/** Numéro du texte (Texts) ; −1 : une forme. */
		int32 Text = -1;
	};
	struct FLine
	{
		float X = 0.f;
		float Y = 0.f;
		float Scale = 1.f;
		/** Largeur permise ; 0 : libre. */
		float MaxWidth = 0.f;
		/** Paragraphe : interligne d'origine et nombre de lignes au plus ; 0 : une seule ligne. */
		float Leading = 0.f;
		int32 MaxLines = 0;
		FString Text;
		FBSMenuTextStyle Style;
		/** Largeur à la taille d'origine. */
		float BaseWidth = 0.f;
		/** Agrandissement retenu, et le plus grand permis. */
		float K = 1.f;
		float Most = 1.f;
		bool bCovered = false;
		TArray<FString> Rows;
	};
	IBSMenuCanvas& Inner;
	float TextScale;
	bool bContrast;
	float Spread;
	TArray<FCommand> Commands;
	TArray<FLine> Lines;
	TArray<FString> Wrong;
	/** Pendant un appel à Paragraph ou TextFit : la ligne en cours d'écriture. */
	FLine Pending;
	bool bPending = false;

	float Factor(float Px, float Share) const;
	static float LeadingAt(const FLine& L, float K);
	FBSMenuRect BoxOf(const FLine& L, float K) const;
	void Lay(FLine& L, float K) const;
};
