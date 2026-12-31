#pragma once

#include "CoreMinimal.h"

struct FBSPickupTuning;
struct FBSResourceDef;

/** Silhouette d'un objet au sol : chaque ressource se reconnaît à sa forme avant sa couleur. */
enum class EBSPickupShape : uint8
{
	/** Petit éclat taillé à six pans : expérience. */
	Gem,
	/** Tas de pièces couchées, plus fourni quand le lot vaut plus : or. */
	Coins,
	/** Lingot coulé : ferrite et tout matériau sans forme à lui. */
	Ingot,
	/** Petit tas de scories : cendre. */
	Heap,
	/** Goutte lisse et ses perles : sève. */
	Drop,
	/** Fémur de machine, couché : os de rouille. */
	Bone,
	/** Prisme et son éclat : poussière de Faille. */
	Prism
};

/** Facettes franches d'une forme, en unités (× taille = cm), Z vers le haut, sens des triangles d'Unreal. */
struct BESTSLAYER_API FBSPickupFacets
{
	TArray<FVector> Points;
	TArray<int32> Indices;
	TArray<FVector> Normals;
	/** X : clarté de la facette. Y : 0 au pied, 1 en haut (le pied s'assombrit et pose l'objet au sol). */
	TArray<FVector2D> Shades;
	/** Point le plus bas. */
	float Bottom = 0.f;

	/** Pièces : nombre de pièces du tas (Coins seulement). */
	static FBSPickupFacets Make(EBSPickupShape Shape, int32 Pieces = 0);
};

/** Ce qu'un objet au sol montre : forme, taille, matière. */
struct BESTSLAYER_API FBSPickupModel
{
	EBSPickupShape Shape = EBSPickupShape::Gem;
	int32 Pieces = 0;
	float SizeCm = 13.f;
	/** Flotte et tourne lentement (XP, poussière de Faille) ; sinon l'objet repose au sol, immobile. */
	bool bHover = false;
	/** Rare : une braise monte de temps en temps, on le repère de loin. */
	bool bRare = false;
	/** Teinte sRVB, en hexadécimal. */
	FString Color;
	float Metal = 0.f;
	float Rough = 0.5f;
	/** Lueur au repos, pour rester lisible dans les coins sombres. */
	float Idle = 0.05f;
	/** Hauteur de naissance au-dessus des pieds de la victime (cm) : sert de sol quand rien n'est trouvé dessous. */
	float BirthCm = 60.f;

	static FBSPickupModel ForXp(int32 Xp, const FBSPickupTuning& Tuning);
	static FBSPickupModel ForLoot(const FBSResourceDef& Def, int32 Amount, const FBSPickupTuning& Tuning);
	/** Clé d'une matière partagée entre objets de même teinte. */
	FString PaintKey(bool bLit) const;
};

/**
 * Vol montré d'un objet attiré, indépendant des règles : l'aimant avance et crédite à son rythme, l'image prend le temps
 * de montrer l'objet. Attiré au sol : il part en arc. Attiré avant d'être apparu (corps à corps, boss) : il jaillit d'abord
 * à côté du corps, tient un instant, puis part.
 */
struct BESTSLAYER_API FBSPickupFlight
{
	/** Durées (s) : jaillissement, tenue, vol (de près, de loin). */
	static constexpr float PopS = 0.24f, HangS = 0.14f, FlyS = 0.34f, FlyMaxS = 0.85f;
	/** Allure des longs vols (cm/s) : fin de vague, tout le sol part d'un coup. */
	static constexpr float FlyCmPerS = 2400.f;

	bool bOn = false;
	/** Place, et part de sa taille (0 tant qu'il attend). */
	FVector At = FVector::ZeroVector;
	float Show = 1.f;
	/** Vrai pendant le vol lui-même : l'objet s'allume et laisse sa traînée. */
	bool bFlying = false;

	/** Au sol, déjà vu : part d'ici, après WaitS (fin de vague : les départs s'égrènent, le proche d'abord). */
	void Leave(const FVector& From, float WaitS = 0.f);
	/** Pas encore vu : attend WaitS, puis jaillit de From vers PopTo. */
	void Burst(const FVector& From, const FVector& PopTo, float WaitS);
	/** Avance vers la poitrine du héros ; vrai à l'arrivée. */
	bool Step(float Dt, const FVector& Chest);

private:
	FVector Start = FVector::ZeroVector, Side = FVector::ZeroVector;
	/** Temps ; négatif pendant l'attente. */
	float Time = 0.f;
	/** Durée de ce vol, fixée au départ ; 0 : pas encore parti. */
	float Span = 0.f;
	bool bPop = false;
};

namespace BSPickupLook
{
	/** Hauteur d'apparition d'une gemme au-dessus des pieds de la victime (cm). */
	constexpr float GemBirthCm = 60.f;
	/** XP à partir de laquelle l'éclat est plus pâle. */
	constexpr int32 BigGem = 5;

	/** Part de sa taille à l'âge Age : 0 jusqu'à Delay (le corps tombe), puis un léger dépassement, puis 1. */
	BESTSLAYER_API float Reveal(float Age, float Delay, float Time);
	/** Écart d'une gemme au pied de la victime (cm) : le lot d'or tombe là, elle ne se plante pas dedans. */
	constexpr float GemAsideCm = 32.f;
	/** Hauteur du centre de la forme au-dessus du sol (cm) : jamais enfoncée, un peu levée si elle flotte. */
	BESTSLAYER_API float RestCm(const FBSPickupModel& Model, float Bottom, float HoverCm);
}
