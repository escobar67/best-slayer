#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSAssembleModel.h"
#include "Vfx/BSVfxTypes.h"

/**
 * Mise en scène de l'arrivée d'un boss, sans moteur (portée de `boss_door_arrival.gd`, `boss_leap_arrival.gd`,
 * `boss_rift_arrival.gd`, `boss_assemble_arrival.gd` et `boss_focus.gd`). Présentation seulement (ADR-0005) : le corps du boss est à sa place dès
 * l'apparition, invulnérable ; seul son modèle se déplace. Réglages : `bosses.json > <boss> > arrival` (m, s, degrés).
 * Positions en cm, Z vers le haut.
 */
enum class EBSArrivalStyle : uint8 { None, Door, Leap, Rift, Assemble, Ground };

/** Ce qui se produit à un instant de l'arrivée ; l'acteur de scène le joue (son, secousse, porte, gerbes). */
enum class EBSArrivalBeat : uint8
{
	/** Son Sound à At. */
	Sound,
	/** Secousse Trauma, et coup de caméra de KickM (m) depuis At. */
	Shake,
	/** Coup n° Index sur la porte : Bomb1, Bomb2, ouverture OpenDeg, lueur Glow. */
	DoorStrike,
	/** La porte est arrachée, puis son battant touche le sol, puis sa lumière retombe en Amount secondes. */
	DoorBurst,
	DoorLand,
	DoorSettle,
	/** Souffle au sol juste avant l'impact du saut, puis impact. */
	Gust,
	Impact,
	/** Le sol tremble au pied de la Faille (Amount 0..1), puis le boss la franchit. */
	Tremor,
	Emerge,
	/** Sortie de terre : le sol se soulève à Amount (0 à 1), puis le boss le crève. */
	GroundPulse,
	GroundBreak,
	/** Assemblage : étincelles sous un morceau qui attend, envol du morceau Index, sa pose, pose de la pièce Index du corps. */
	ScrapWait,
	ScrapLift,
	ScrapSnap,
	PartSet,
	/** Le corps est complet (vapeur, éclair), puis les scies partent. */
	Join,
	SawStart
};

struct BESTSLAYER_API FBSArrivalEvent
{
	EBSArrivalBeat Kind = EBSArrivalBeat::Sound;
	FString Sound;
	FVector At = FVector::ZeroVector;
	int32 Index = 0;
	float Trauma = 0.f;
	float KickM = 0.f;
	float Amount = 0.f;
	float Bomb1 = 0.f;
	float Bomb2 = 0.f;
	float OpenDeg = 0.f;
	float Glow = 0.f;
};

/** Lieu de l'arrivée. */
struct BESTSLAYER_API FBSArrivalPlace
{
	/** Pieds du boss à sa place de combat. */
	FVector Spot = FVector::ZeroVector;
	/** Héros local ; bHero faux : direction de repli du boss. */
	FVector Hero = FVector::ZeroVector;
	bool bHero = false;
	/** Porte de forge : milieu du seuil au sol, et sens de la sortie (à plat, unitaire). */
	bool bDoor = false;
	bool bDoorBroken = false;
	FVector Sill = FVector::ZeroVector;
	FVector Out = FVector(1, 0, 0);
	/** Sol sur le trajet de sortie : (distance au seuil, hauteur) en cm, par distance croissante ; vide : descente en ligne droite. */
	TArray<FVector2D> Path;
	/** Longueur de la sortie rapportée à celle de la fiche : au-delà de 1, plus de pas et un peu plus de temps. */
	float WalkScale = 1.f;
	/** Morceaux du boss dans l'arène, et sens de son regard (assemblage). */
	TArray<FBSScrapHome> Scraps;
	FVector Facing = FVector(1, 0, 0);
	/** Arène sans porte : il sort de terre (Arrival est alors `feedback.json > boss_arrival`), enfoui de DepthCm, et crie RoarSound. */
	bool bGround = false;
	float DepthCm = 700.f;
	FString RoarSound;
};

/** Place du modèle à cet instant. */
struct BESTSLAYER_API FBSArrivalPose
{
	FVector Feet = FVector::ZeroVector;
	float YawDeg = 0.f;
	/** Écrasement : échelle à plat, et en hauteur. */
	float ScaleFlat = 1.f;
	float ScaleUp = 1.f;
	bool bVisible = true;
};

/** Clip voulu : joué une fois en DurationS, relancé quand Key change ; Name vide = laisser faire. */
struct BESTSLAYER_API FBSArrivalClip
{
	FString Name;
	float DurationS = 0.f;
	FString Key;
	bool bLoop = false;
};

namespace BSBossArrival
{
	/** Clé des réglages d'une arrivée courte (boss déjà vu), posés par-dessus `<boss>.arrival` ; absente : toujours l'arrivée entière. */
	inline const TCHAR* ShortKey() { return TEXT("arrival_short"); }
	/** Json dont l'objet Block est complété par l'objet Over : une valeur remplace, une liste remplace toute la liste. */
	BESTSLAYER_API FBSFlatJson Overlay(const FBSFlatJson& Json, const FString& Block, const FString& Over);
	/** Style de `arrival > style` ; la porte demande une arène qui en a une. */
	BESTSLAYER_API EBSArrivalStyle StyleOf(const FBSVfxSheet& Arrival, bool bHasDoor);
	/** Part 0 à 1 de la sortie à la marche : démarrage lourd, vitesse tenue, arrêt planté. */
	BESTSLAYER_API float WalkEase(float U);
	/** Part sortie de terre à T : immobile jusqu'à From, puis de plus en plus vite jusqu'à To (boss_arrival.gd > rise). */
	BESTSLAYER_API float GroundRise(float T, float From, float To);
	/** Hauteur du sol à AlongCm du seuil, entre deux relevés de Path (non vide). */
	BESTSLAYER_API double PathHeight(const TArray<FVector2D>& Path, double AlongCm);
	/** Ajoute un relevé du sol à Path ; un relevé qui monte de plus de 25 cm d'un coup est un objet posé là, pas le sol : il est ignoré. */
	BESTSLAYER_API void AddPathPoint(TArray<FVector2D>& Path, double AlongCm, double HeightCm);
	/** Élan du dernier coup : immobile jusqu'à BurstT, puis vers la brèche, atteinte à WalkT. */
	BESTSLAYER_API float LungeEase(float T, float BurstT, float WalkT);
	/** Point du saut à la part U : avance régulière, hauteur en parabole qui culmine à ApexCm au-dessus de la droite. */
	BESTSLAYER_API FVector Arc(const FVector& From, const FVector& To, float ApexCm, float U);
	/** Écrasement S secondes après le contact : 1 au choc, rebond amorti, 0 à Dur. */
	BESTSLAYER_API float Squash(float S, float Dur);
	/** Ouverture de la Faille : fente fine, puis grande ouverture, puis fermeture. */
	BESTSLAYER_API float Opening(float T, const FBSVfxSheet& Arrival);
	/** Champ vertical (degrés) pour qu'un sujet de SizeM vu à DistM fasse Share de la hauteur d'image. */
	BESTSLAYER_API float ZoomFov(float SizeM, float DistM, float Share, float MinDeg, float MaxDeg);
	/** Lacet et tangage (degrés, repère Unreal) de From vers To ; faux si To est à la verticale. */
	BESTSLAYER_API bool LookAngles(const FVector& From, const FVector& To, float& OutYaw, float& OutPitch);
	/** Current vers Target par le plus court chemin, amorti exponentiel de vitesse K (/s). */
	BESTSLAYER_API float ApproachDeg(float Current, float Target, float K, float Dt);
	/** Lacet (degrés) d'une direction à plat. */
	BESTSLAYER_API float YawOf(const FVector& Dir);
}

/** Le joueur reprend la vue pendant une entrée de boss : son regard bouge pour de bon, pas un tremblement de souris ni un stick usé. */
struct BESTSLAYER_API FBSViewRelease
{
	/** Course du regard qui rend la vue (degrés) ; 0 : la vue reste tenue, comme dans Godot. */
	float ReleaseDeg = 0.f;
	/** Oubli des petits mouvements (degrés par s). */
	float ForgetDegS = 4.f;
	/** Début de l'entrée (s) où aucun geste ne compte : la main tourne encore du combat, on voit d'abord qui arrive. */
	float GraceS = 0.f;

	void Begin() { Moved = Held = 0.f; bFree = false; }
	/** Une image de vue tenue. Yaw, Pitch : regard demandé par la main du joueur depuis l'image d'avant. Vrai quand la vue est rendue, jusqu'à la fin de l'entrée. */
	bool Step(float Yaw, float Pitch, float Dt)
	{
		Held += Dt;
		if (Held <= GraceS) { return bFree; }
		const float Asked = FMath::Abs(FMath::UnwindDegrees(Yaw)) + FMath::Abs(FMath::UnwindDegrees(Pitch));
		Moved = FMath::Max(Moved - ForgetDegS * Dt, 0.f) + Asked;
		bFree = bFree || (ReleaseDeg > 0.f && Moved >= ReleaseDeg);
		return bFree;
	}
	bool IsFree() const { return bFree; }

private:
	float Moved = 0.f;
	float Held = 0.f;
	bool bFree = false;
};

/** Le déroulé d'une arrivée. */
class BESTSLAYER_API FBSBossArrival
{
public:
	/** Arrival : sous-arbre `<boss>.arrival` ; IntroS : durée de l'entrée ; bOwnRoar : le boss joue lui-même son cri. */
	void Setup(const FBSVfxSheet& Arrival, float IntroS, const FBSArrivalPlace& InPlace, bool bOwnRoar);
	/** Avance de Dt et ajoute à Out ce qui se produit. */
	void Step(float Dt, TArray<FBSArrivalEvent>& Out);

	EBSArrivalStyle GetStyle() const { return Style; }
	float GetTime() const { return T; }
	bool IsDone() const { return Style == EBSArrivalStyle::None || T >= Intro; }
	/** Place du modèle ; RestYaw : lacet du corps, qui suit le héros. */
	FBSArrivalPose Pose(float RestYaw) const;
	/** Point visé par la caméra ; faux : le boss lui-même. */
	bool Focus(FVector& Out) const;
	/** Hauteur (m) du sujet à cadrer ; négatif : champ normal. */
	float FrameM() const;
	FBSArrivalClip Clip() const;
	/** Instant de la carte-titre et de la barre (s). */
	float RevealS() const;
	/** Côté d'où il vient (saut, Faille) : à l'opposé du héros. */
	const FVector& GetAway() const { return Away; }
	/** Pied de la Faille et son ouverture (0 à 1). */
	FVector RiftFoot() const;
	float RiftOpening() const { return Style == EBSArrivalStyle::Rift ? BSBossArrival::Opening(T, Cfg) : 0.f; }
	const FBSVfxSheet& GetConfig() const { return Cfg; }
	/** L'assemblage (style Assemble) : place des morceaux, pièces du corps, gros plan. */
	const FBSAssembleModel& GetBuild() const { return Build; }
	FBSAssembleModel& GetBuild() { return Build; }

private:
	float GroundFrom() const { return Intro * Cfg.N(TEXT("rise_start"), 0.18f); }
	float GroundTo() const { return Intro * Cfg.N(TEXT("reveal_share"), 0.55f); }
	void StepGround(float Dt, TArray<FBSArrivalEvent>& Out);
	FBSVfxSheet Cfg;
	EBSArrivalStyle Style = EBSArrivalStyle::None;
	FBSArrivalPlace Place;
	FVector Away = FVector(1, 0, 0);
	float Intro = 0.f;
	float T = 0.f;
	bool bSelfRoar = false;

	FBSAssembleModel Build;
	int32 LiftIndex = 0;
	int32 SnapIndex = 0;
	int32 WaitTurn = 0;

	int32 HitIndex = 0;
	int32 StepIndex = 0;
	int32 ShockIndex = 0;
	float TremorLeft = 0.f;
	/** Faits déjà joués, un bit par instant unique. */
	uint32 Played = 0;

	bool Once(int32 Bit, float At);
	void StepDoor(TArray<FBSArrivalEvent>& Out);
	void StepLeap(TArray<FBSArrivalEvent>& Out);
	void StepRift(float Dt, TArray<FBSArrivalEvent>& Out);
	void StepAssemble(float Dt, TArray<FBSArrivalEvent>& Out);
	void WalkWindow(float& OutFrom, float& OutTo) const;
	/** Temps ajouté à une sortie plus longue que la fiche ; le cri garde au moins after_walk_s (1,4 s). */
	float WalkExtra() const;
	int32 WalkSteps() const;
	float BurstT() const;
	int32 HitCount() const;
	float Hit(int32 Index, int32 Field) const;
};
