#pragma once

// Le Foyer à l'écran, SANS moteur : ce que l'accueil, l'écran de fin et la forge du hub en montrent (règles : Core/BSHearth.h).

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuPage.h"

struct FBSMenuCatalog;

/** Un palier : une chose ouverte, ou qui attend sa braise. */
struct FBSMenuHearthPiece
{
	/** « carte », « mutateur », « arene », « lueur », « voile », « titre » ou « page ». */
	FString Kind;
	FString Target;
	FString Name;
	/** Nom raccourci pour une brique étroite (4:3) ; vide : le nom entier y tient. */
	FString Short;
	/** Texte d'une page du monde ; vide pour le reste. */
	FString Text;
	bool bOwned = false;
	/** Lueur ou voile porté. */
	bool bWorn = false;
	/** Ouvert depuis peu, pas encore essayé. */
	bool bNew = false;
	/** Poinçons à gagner ; 0 : palier d'un ouvrage. */
	int32 Stamps = 0;
};

struct FBSMenuHearthWork
{
	FString Genre;
	/** « Lame » et « Le Râtelier ». */
	FString Label;
	FString Name;
	/** « Chauffe quand un corps à corps te tue. » */
	FString How;
	FBSMenuColor Color;
	int32 Lit = 0;
	/** Braises posées sur le prochain palier, et son prix (0 : terminé). */
	int32 Have = 0;
	int32 Cost = 0;
	/** Reçoit les braises du chemin, des boss et des records ; bChosen : parce que le joueur l'a attisé, et non parce qu'il est le plus près d'ouvrir. */
	bool bStoked = false;
	bool bChosen = false;
	/** Seules les victoires le chauffent. */
	bool bWinsOnly = false;
	TArray<FBSMenuHearthPiece> Pieces;
};

/** Boss vaincu : sa pièce est posée au hub. */
struct FBSMenuTrophy
{
	FString Boss;
	FString Name;
	FString Object;
	FString Text;
	bool bOwned = false;
};

/** Bougie de la Couronne, signée par la partie qui l'a allumée : « Brèche », « Vague 14. Dernier coup : un Tireur. ». */
struct FBSMenuCandle
{
	FString Hero;
	FString How;
	bool bWon = false;
};

/** Arène encore éteinte, et l'ouvrage qui l'ouvre. */
struct FBSMenuDarkArena
{
	FString Map;
	FString Work;
};

/** État du Foyer dans le profil du joueur. */
struct FBSMenuHearth
{
	bool bOn = false;
	/** Phrase de la Veilleuse, et couleur de sa flamme : celle de la dernière fin de partie. */
	FString Line;
	FBSMenuColor Flame;
	TArray<FBSMenuHearthWork> Works;
	TArray<FBSMenuHearthPiece> Bench;
	/** Plus grand nombre de poinçons gagnés ; bWon : une victoire au moins, le Banc d'épreuve est ouvert. */
	int32 Stamps = 0;
	bool bWon = false;
	/** En dessous de cette vague finale, une partie ne compte que ShortStamps poinçons. */
	int32 ShortWave = 0;
	int32 ShortStamps = 0;
	TArray<FBSMenuTrophy> Trophies;
	TArray<FBSMenuDarkArena> DarkArenas;
	/** Tous les ouvrages sont rallumés : les braises vont aux bougies de la Couronne. */
	bool bCrown = false;
	TArray<FBSMenuCandle> Candles;
	int32 CandleTotal = 0;
	int32 CandleHave = 0;
	int32 CandleCost = 0;
	/** Couronnes entières déjà brûlées. */
	int32 Nights = 0;
	/** Voile de la Porte choisi par le joueur. */
	bool bVeil = false;
	FBSMenuColor Veil;
	/** Ouvrage qui ouvre cette arène ; vide : elle est ouverte. */
	FString DarkBy(const FString& Map) const;
	bool IsNew(const FString& Kind, const FString& Target) const;
};

/** Les braises reçues par un ouvrage. */
struct FBSMenuHearthEmber
{
	FBSMenuColor Color;
	/** Nom court : « Trait ». */
	FString Work;
	int32 Count = 0;
};

/** Ce que la partie a apporté au Foyer (écran de fin). */
struct FBSMenuHearthGain
{
	bool bKnown = false;
	/** Un par ouvrage, dans l'ordre reçu, et leur somme. */
	TArray<FBSMenuHearthEmber> Embers;
	int32 Total = 0;
	/** D'où elles viennent : « chute 1  ·  chemin 4  ·  boss 2 ». */
	FString Why;
	/** « Un Tireur » ; vide après une victoire. L'écran de fin en fait la seule cause de la défaite. */
	FString Killer;
	/** « Ton bourreau » : nom de la carte qu'il garde, et fois où il a gagné ; vide : la partie n'a rien changé. */
	FString Stolen;
	int32 Beaten = 0;
	/** Aucune braise : vagues à tenir pour que la prochaine partie en donne une. */
	int32 WavesShort = 0;
	bool bReplayed = false;
	/** Bougies allumées par cette partie ; bNight : la dernière de la Couronne en fait partie. */
	int32 Candles = 0;
	bool bNight = false;
	/** Paliers ouverts, et la couleur de leur ouvrage. */
	TArray<FBSMenuHearthPiece> Lit;
	TArray<FBSMenuColor> LitColors;
	/** Genre de cet ouvrage (« trait ») ; vide pour le Banc d'épreuve. */
	TArray<FString> LitGenres;
	/** Palier le plus proche ; Name vide : tout est rallumé. */
	FBSMenuHearthPiece Next;
	FString NextWork;
	FBSMenuColor NextColor;
	int32 NextHave = 0;
	int32 NextCost = 0;
};

/** Brique qui s'ouvre au hub : le plus beau palier de la partie, et les autres nommés dessous. */
struct FBSMenuBreak
{
	FString Kind;
	FString Name;
	FString Use;
	/** Emblème de la carte ou vignette de l'arène ; vide : le signe du palier. */
	FString Art;
	FBSMenuColor Tint;
	FString Others;
};

namespace BSMenuHearth
{
	/** « #rrggbb » ; illisible : acier pâle. */
	inline FBSMenuColor ParseColor(const FString& Hex)
	{
		const FBSMenuColor Plain = FBSMenuColor::Hex(0xA9C6CC);
		if (Hex.Len() != 7) { return Plain; }
		uint32 Rgb = 0;
		const TCHAR* P = *Hex;
		for (int32 I = 1; I < 7; ++I)
		{
			const TCHAR Ch = P[I];
			const int32 V = Ch >= '0' && Ch <= '9' ? Ch - '0' : (Ch >= 'a' && Ch <= 'f' ? Ch - 'a' + 10 : (Ch >= 'A' && Ch <= 'F' ? Ch - 'A' + 10 : -1));
			if (V < 0) { return Plain; }
			Rgb = Rgb * 16u + static_cast<uint32>(V);
		}
		return FBSMenuColor::Hex(Rgb);
	}
	/** « Carte », « Règle de partie », « Arène », « Lueur », « Voile de la Porte », « Titre », « Page ». */
	BESTSLAYER_API FString KindName(const FString& Kind);
	/** Où la chose se retrouve une fois ouverte. */
	BESTSLAYER_API FString KindUse(const FString& Kind);
	/** Signe du genre de palier, dans un carré de Size px centré en Center. */
	BESTSLAYER_API void PaintSign(IBSMenuCanvas& C, const FString& Kind, const FBSMenuPoint& Center, float Size, const FBSMenuColor& Tint);
	/** Flamme posée sur Base (milieu du pied) ; Height en px ; Time la fait vivre (0 : immobile). */
	BESTSLAYER_API void PaintFlame(IBSMenuCanvas& C, const FBSMenuPoint& Base, float Height, const FBSMenuColor& Tint, float Time);
	/** Palier qui vient de s'ouvrir : sa brique tombe en place, blanche, puis refroidit à la couleur de l'ouvrage. T : secondes depuis l'ouverture. */
	BESTSLAYER_API void PaintKindled(IBSMenuCanvas& C, const FBSMenuRect& R, const FString& Kind, const FBSMenuColor& Tint, float T, float Time);
	/** Rang du palier à montrer en grand : une carte d'abord, puis une arène, puis un mutateur ; −1 : aucun. */
	BESTSLAYER_API int32 Finest(const TArray<FBSMenuHearthPiece>& Lit);
	/** Grande brique : elle se pose, sa face se fend, les éclats de gauche tombent et montrent l'image ; le nom est frappé à droite. */
	BESTSLAYER_API void PaintBreak(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuBreak& B, float T, float Time);
	inline constexpr float BreakW = 860.f;
	inline constexpr float BreakH = 376.f;
	/** Braises d'un palier : Have pleines sur Cost, de gauche à droite depuis X ; renvoie la largeur. */
	BESTSLAYER_API float PaintEmbers(IBSMenuCanvas& C, float X, float CenterY, int32 Have, int32 Cost, const FBSMenuColor& Tint);
	/** Bandeau de l'écran de fin ; K : avancée de son entrée (0 à 1). */
	BESTSLAYER_API void PaintGain(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuHearthGain& Gain, float K, float Time);
	/** Étroit, la raison des braises passe sous leur nombre : une ligne de plus. */
	inline constexpr float GainH(float W) { return W < 500.f ? 202.f : 176.f; }
}

/**
 * Le Foyer : sept conduits de forge côte à côte. Chaque palier ouvert est une brique chaude, la flamme se tient sur la dernière :
 * la hauteur des conduits raconte comment le joueur a fini ses parties. Septième conduit : le Banc d'épreuve, et les pièces des boss.
 * Événements : « stoke » (Arg : genre), « wear » (Arg : « lueur:id » ou « voile:id »), « close ».
 */
class BESTSLAYER_API FBSMenuHearthScreen : public FBSMenuScreen
{
public:
	FBSMenuHearthScreen(const FBSMenuCatalog& InCatalog, const FBSMenuHearth& InState);
	/** État changé pendant que l'écran est ouvert : le focus reste. */
	void SetState(const FBSMenuHearth& Fresh) { State = Fresh; Rebuild(); }

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuHearth State;
	/** Élément du Foyer sous un identifiant d'écran : conduit, rang de la brique (−1 : le pied). */
	struct FSpot { int32 Column = -1; int32 Row = -1; };
	FSpot SpotOf(const FString& Id) const;
	FBSMenuRect ColumnRect(int32 Column) const;
	FBSMenuRect BrickRect(int32 Column, int32 Row) const;
	FBSMenuRect SheetRect() const;
	const FBSMenuHearthPiece* PieceAt(const FSpot& Spot) const;
	/** Conduit pas encore rallumé, d'un seul bloc de maçonnerie. */
	void PaintShaft(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Cut) const;
	void PaintBrick(IBSMenuCanvas& C, const FBSMenuItem& It, const FSpot& Spot) const;
	void PaintSheet(IBSMenuCanvas& C) const;
	void PaintFoot(IBSMenuCanvas& C) const;
	/** Brique « suivante » de ce conduit : plus haute, son nom est écrit dessus ; -1 : tout est ouvert. */
	int32 NextRow(int32 Column) const;
	float MotionTime() const { return Env.bReduceMotion ? 0.f : Time; }
};
