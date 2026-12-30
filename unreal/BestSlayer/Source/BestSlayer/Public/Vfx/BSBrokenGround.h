#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

/**
 * Sol brisé : la langue commune des dangers au sol (zones des boss, coups des ennemis, ondes). Sans moteur, en cm.
 *
 * Le sol est découpé en éclats de dalles ancrés au monde. Une zone prend tous les éclats qu'elle touche ; ceux qui en
 * sortent trop sont taillés à sa limite. La zone montrée contient donc toujours la zone qui blesse, et la dépasse d'un
 * demi-pas au plus (OverCm). Un disque se casse en longues arêtes droites et inégales, tangentes au cercle qui blesse :
 * leurs coins dépassent dans la même marge, et le bord ne se lit plus comme un cercle.
 * Des dalles se lèvent du bord vers le cœur : quand la dernière monte, le coup tombe. Rien ne part du centre.
 */
struct BESTSLAYER_API FBSGroundShape
{
	enum class EKind : uint8
	{
		/** Along × Across, demi-tailles autour de Center. */
		Rect,
		/** Corps balayé en ligne : un couloir aux deux bouts ronds. Along : demi-longueur, bouts compris ; Across : rayon. */
		Lane,
		/** Rayon Along, trou de rayon InnerCm, demi-ouverture HalfDeg (180 : disque ou anneau). */
		Sector
	};
	EKind Kind = EKind::Sector;
	FVector Center = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	float Along = 100.f, Across = 100.f;
	float InnerCm = 0.f;
	float HalfDeg = 180.f;
	/** Tirage du contour d'un disque ou d'un arc : ses cassures restent en place tant qu'il ne change pas. */
	int32 Seed = 0;

	/** Distance à plat (cm) d'un point à la forme ; 0 dedans. */
	float Gap(const FVector& P) const;
	/** Profondeur (cm) sous le bord le plus proche ; négative dehors. */
	float Depth(const FVector& P) const;
	/** Plus grande profondeur possible. */
	float Deepest() const;
	float AreaM2() const;
	/** Couloir : le point de l'axe le plus proche de P, compté depuis Center. */
	double AxisAt(const FVector& P) const;
};

/** Ordre de levée des dalles : il dit le geste. */
enum class EBSGroundOrder : uint8
{
	/** Du bord vers le cœur. */
	Inward,
	/** Dans le sens de Dir, puis à contresens. */
	Along,
	Against,
	/** D'un côté à l'autre (fauche). */
	Sweep,
	/** Des deux longs bords vers l'axe (entaille). */
	Closing
};

/** Couleur de la pierre d'un lieu (vfx.json > broken_ground > stone). */
struct BESTSLAYER_API FBSGroundStone
{
	FLinearColor Stone = FLinearColor(0.030f, 0.032f, 0.035f);
	/** 1 en plein soleil : la dalle levée prend la teinte du danger, la lumière seule ne suffirait pas. */
	float Day = 0.f;
	/** Chaleur de plus au tout début de la montée, là où le sol du lieu la noyait. */
	float Early = 0.f;
};

struct BESTSLAYER_API FBSGroundLook
{
	/** Déjà passée par BSVfxDanger. */
	FLinearColor Color = FLinearColor(1.f, 0.1f, 0.05f);
	EBSGroundOrder Order = EBSGroundOrder::Inward;
	/** 0 annoncé, 1 le coup tombe. */
	float Progress = 0.f;
	/** 0 vivante ; puis elle retombe (1 : plus rien). */
	float Release = 0.f;
	/** Saut des dalles au moment du coup ; 0 : elles se couchent sans bruit. */
	float Flash = 0.f;
	float TimeS = 0.f;
	/** Part de force quand plusieurs annonces se recouvrent (0 à 1). */
	float Share = 1.f;
	/** Côté des dalles (cm), figé au début de l'annonce si la zone change de taille ; 0 : celui de sa surface (CellCm). */
	float SideCm = 0.f;
	/** Hauteur des dalles, 1 pour une zone de boss. */
	float Height = 1.f;
	bool bPersistent = false;
	/** Flaque : les dalles couchées sont noyées, seuls des îlots de pierre dépassent. */
	bool bLiquid = false;
	/** Flaque qui déborde : nappe gonflée et marbrée, creux sombres, bulles qui crèvent, bord mangé (jamais au-delà de la zone). */
	bool bBoil = false;
	/** Pierres du bord d'une autre couleur que la matière (flaque d'un piège de l'arène) ; opacité 0 : la même. Déjà passée par BSVfxDanger. */
	FLinearColor RimColor = FLinearColor(0.f, 0.f, 0.f, 0.f);
	/** Chaleur des pierres de RimColor, ou de toute la zone si elle n'a qu'une couleur : une teinte pâle à pleine chaleur vire au blanc. */
	float Glow = 1.f;
	/** Le bord seul : il tire ou il prévient, il ne blesse pas. */
	bool bEdgeOnly = false;
	/** Photosensible : ni tremblement ni éclat. BSBrokenGround::UseCalm le pose déjà pour toute l'image. */
	bool bCalm = false;
};

namespace BSBrokenGround { struct FPiece; }

/**
 * Partage des sommets entre les zones d'une image. Les plus proches du héros ou de la caméra gardent leurs dalles
 * entières, les lointaines en ont de plus simples : l'ordre d'enregistrement ne compte pas, sauf l'image où des zones
 * naissent en nombre (FloorOf).
 */
struct BESTSLAYER_API FBSGroundCrowd
{
	/** 0 dalle ciselée, 1 dalle franche, 2 dalle simple, 3 contour en dalles simples. */
	static constexpr int32 LastDetail = 3;
	/** Nouvelle image : les limites de détail se règlent sur les zones de la précédente. */
	void Open(const FVector& InHero);
	/** Distance à plat (cm) de la zone au plus proche du héros ou de la caméra ; négative dedans. */
	float Away(const FBSGroundShape& Shape, const FVector& Camera) const;
	/** Une zone de cette image : ses dalles levées du bord et du cœur. */
	void Note(float AwayCm, int32 Rim, int32 Heart);
	/** Détail de la dalle Id : il change dalle après dalle, jamais toute la zone d'un coup. */
	int32 DetailOf(float AwayCm, int32 Id) const;
	/**
	 * Détail au plus fin d'une zone de plus que l'image d'avant : les limites ne la connaissent pas encore. Les zones où
	 * se tient le héros et les autres zones ont chacune leur moitié du budget : une foule n'ôte rien au danger du héros.
	 */
	int32 FloorOf(float AwayCm) const;

	/** Place d'une annonce parmi celles qu'elle croise : la première à tomber passe devant. */
	struct FTurn
	{
		/** Part de force : 1, moins quand une autre tombe avant. */
		float Share = 1.f;
		/** 0 à 1 : elle tombe avant une autre qu'elle croise. */
		float Lead = 0.f;
		/** Part cachée de ce point : une zone qui tombe avant l'occupe déjà. */
		float CoverAt(const FVector& P) const;
		/** Part cachée d'une dalle entière : 0 dès qu'un de ses coins dépasse de la voisine. */
		float CoverOf(const BSBrokenGround::FPiece& Piece, double Z) const;

	private:
		friend struct FBSGroundCrowd;
		struct FOver
		{
			FBSGroundShape Shape;
			float Weight = 0.f;
		};
		TArray<FOver> Over;
	};
	/**
	 * Note cette annonce et dit sa place. Le temps qui lui reste se lit à la vitesse de sa jauge, d'une image à l'autre :
	 * aucun appelant n'a rien à dire. Places : le cœur de ses dalles. Out : 1 vivante, 0 retombée.
	 */
	FTurn TurnOf(const FBSGroundShape& Shape, const TArray<FVector>& Places, float Progress, float TimeS, float Out);
	/** Deux coups plus proches que cela tombent ensemble : aucun ne s'efface. */
	static constexpr float SameBeatS = 0.08f;
	/** Force gardée hors du terrain commun, même presque toute recouverte. */
	static constexpr float LeastShare = 0.7f;
	/** Avance la plus rapide d'une jauge (par seconde), et recul toléré d'un recalage. */
	static constexpr float FastestRate = 4.f;
	static constexpr float SlipK = 0.25f;

private:
	struct FOmen
	{
		FBSGroundShape Shape;
		float K = 0.f, TimeS = 0.f, Age = 0.f, Out = 1.f;
		/** Avance de la jauge par seconde ; 0 : pas encore connue. */
		float Rate = 0.f;
		float LeftS() const;
	};
	TArray<FOmen> Omens, Before;
	struct FSeen
	{
		float Away = 0.f;
		int32 Rim = 0, Heart = 0;
		int32 Cost(int32 Detail) const;
	};
	static constexpr float NoLimit = 1.0e6f;
	void Share(int32 Budget, float* Out) const;
	/** À moins : le héros ou la caméra est dedans, ou presque. */
	static constexpr float NearCm = 60.f;
	TArray<FSeen> Seen;
	/** Zones de l'image d'avant, et sommets déjà donnés dans celle-ci : proches, lointaines. */
	int32 Known = 0;
	int32 Given[2] = {0, 0};
	FVector Hero = FVector::ZeroVector;
	bool bHero = false;
	/** Distance jusqu'où chaque détail est permis. */
	float Limits[LastDetail] = {NoLimit, NoLimit, NoLimit};
};

namespace BSBrokenGround
{
	/** Débord le plus grand de la pierre montrée hors de la zone qui blesse ; moindre pour une petite zone (OverOf). */
	constexpr float OverCm = 40.f;
	BESTSLAYER_API float OverOf(const FBSGroundShape& Shape);

	/** Hauteur du sol sous un point ; vide : le plan de Center. */
	using FFloor = TFunction<float(const FVector&)>;

	/** Un éclat de dalle taillé à la zone, à plat ; Rim : ce côté est la limite de la zone. */
	struct FPiece
	{
		static constexpr int32 Max = 14;
		FVector2D P[Max];
		bool Rim[Max] = {};
		int32 Num = 0;
		/** Tirage stable de l'éclat : le même d'une image à l'autre, même si la zone bouge. */
		int32 Id = 0;
		FVector2D Heart() const;
		bool HasRim() const;
	};
	/** Côté des dalles pour cette surface ; par pas : à figer (FBSGroundLook::SideCm) pour une zone qui grandit. */
	BESTSLAYER_API float CellCm(float AreaM2);
	/** SideCm : côté imposé des dalles, 0 : celui de la surface. SlackCm : débord imposé, 0 : OverOf. */
	BESTSLAYER_API void Pieces(const FBSGroundShape& Shape, TArray<FPiece>& Out, float SideCm = 0.f, float SlackCm = 0.f);
	/** Instant (part de Progress) où la dalle de ce point se lève. */
	BESTSLAYER_API float RiseAt(const FBSGroundShape& Shape, EBSGroundOrder Order, const FVector& P);

	/** Pierre du lieu dessinée par les annonces de cette image (ABSVfxWorld la pose avant de les appeler). */
	BESTSLAYER_API void UseStone(const FBSGroundStone& InStone);
	BESTSLAYER_API const FBSGroundStone& Stone();
	/** Part de teinte de la dalle Id, 0 à 1,2 : BareShare d'entre elles restent de pierre nue, sinon la zone fait un ruban uni. */
	BESTSLAYER_API float PaintOf(int32 Id, float BareShare);
	/** Effets réduits (photosensible) : posé une fois par image, il vaut pour toutes les annonces et toutes les ondes. */
	BESTSLAYER_API void UseCalm(bool bOn);
	BESTSLAYER_API bool IsCalm();
	/** Partage de la foule pour les zones qui suivent ; nullptr : le détail ne dépend que de la distance. */
	BESTSLAYER_API void UseCrowd(FBSGroundCrowd* InCrowd);

	/**
	 * Dessine la zone. Glow.Stone reçoit la pierre et ses tranches lumineuses (sans elle, tout passe dans Glow) ; Glow, la
	 * lueur au-dessus des dalles du bord. EnergyRef : 1 = lumière normale. Une zone garde toujours un contour en dalles
	 * levées : dans une foule, les plus lointaines perdent d'abord leurs détails (FBSGroundCrowd).
	 */
	BESTSLAYER_API void Build(const FBSGroundShape& Shape, const FBSGroundLook& Look, const FFloor& Floor, const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow);

	/** Une dalle, levée de RiseCm du côté Uphill. FloorZ : hauteur du sol sous chaque sommet de l'éclat. Lod : détail de FBSGroundCrowd ; Eye : une dalle simple n'a pas de tranche au dos. BackCm : la pierre s'est effritée d'autant, le trou ardent garde la vraie taille. */
	BESTSLAYER_API void Slab(const FPiece& Piece, const double* FloorZ, const FVector2D& Uphill, float RiseCm, float Heat, const FLinearColor& Hot, float Tint, int32 Lod, FBSVfxMesh& Rock, const FVector* Eye = nullptr, float BackCm = 0.f);

	/** Éclat de pierre pointu en vol, de At vers Dir : le trajet d'un corps ou d'un tir annoncé. */
	BESTSLAYER_API void Splinter(FBSVfxMesh& Glow, const FVector& At, const FVector& Dir, float LengthCm, float Spin, float Heat, const FLinearColor& Hot, int32 Id);

	/** Sommets de pierre partagés par toutes les zones d'une image. */
	constexpr int32 FullVertices = 32000;
}
