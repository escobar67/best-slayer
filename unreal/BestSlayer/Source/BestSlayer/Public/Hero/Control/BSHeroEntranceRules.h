#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Control/BSHeroPoseMath.h"

/** Séquences mises en scène d'un héros (entrance_rules.gd > PHASES). */
enum class EBSHeroPhase : uint8 { Arrival, Death, Respawn, Revive, None };

/** Courbes d'accélération : In accélère, Out freine, InOut les deux, Snap part très vite puis se pose. */
enum class EBSHeroEase : uint8 { Linear, In, Out, InOut, Snap };

/** Champs interpolés d'une piste : décalage du corps, remparts de Brèche, plans de caméra. */
enum class EBSHeroTrack : uint8 { Up, Back, Spread, Drop, Yaw, Elev, Dist, Fov, AimUp, AimFwd, AimSide, Follow, Roll, Num };

/** Clé d'une piste simple ; un champ absent des données est ignoré à cette clé. */
struct BESTSLAYER_API FBSHeroTrackKey
{
	float T = 0.f;
	EBSHeroEase Ease = EBSHeroEase::Linear;
	uint32 Fields = 0;
	float Values[static_cast<int32>(EBSHeroTrack::Num)] = {};

	bool Has(EBSHeroTrack Field) const { return (Fields & (1u << static_cast<uint32>(Field))) != 0; }
	float Get(EBSHeroTrack Field) const { return Values[static_cast<int32>(Field)]; }
	void Set(EBSHeroTrack Field, float Value);
};

/** Retouche d'une pose (hero_sequence.gd > ops). Vecteurs des données : x droite, y haut, z devant, en mètres. */
struct BESTSLAYER_API FBSHeroPoseOp
{
	enum class EKind : uint8 { Hips, Turn, Limb, Aim };
	EKind Kind = EKind::Turn;
	FString Bone, Mid, End, From;
	FVector Vec = FVector::ZeroVector;
	FVector Pole = FVector(0.0, 0.0, 1.0);
	/** Turn : axe dans le repère du corps (déjà signé : positif penche en avant, à droite, ou tourne à gauche). */
	FVector Axis = FVector::ZeroVector;
	float Deg = 0.f;
};

/** Pose : image d'un clip, ou une autre pose retouchée ; Clip vide et Base −1 : repos. */
struct BESTSLAYER_API FBSHeroPoseSpec
{
	FString Name;
	FString Clip;
	float At = 0.f;
	/** Le bassin garde sa place au sol : le déplacement vient de la piste offset. */
	bool bInPlace = false;
	int32 Base = -1;
	TArray<FBSHeroPoseOp> Ops;
};

/** Pose clé d'une séquence : une pose atteinte à T, ou un clip joué de From à To depuis la clé précédente. */
struct BESTSLAYER_API FBSHeroPoseKey
{
	float T = 0.f;
	EBSHeroEase Ease = EBSHeroEase::InOut;
	int32 Pose = -1;
	FString Clip;
	float From = 0.f;
	float To = 1.f;
	float BlendS = 0.f;
	bool bInPlace = false;
};

/** Effet d'un temps fort : fraction de la durée et genre (slam, embers, rift, echo, rise, fall, dust). */
struct BESTSLAYER_API FBSHeroPhaseFx
{
	float At = 0.f;
	FString Kind;
};

/** Une séquence prête à jouer. */
struct BESTSLAYER_API FBSHeroPhaseData
{
	TArray<FBSHeroPoseKey> Keys;
	TArray<FBSHeroTrackKey> Offset;
	TArray<FBSHeroTrackKey> Walls;
	TArray<FBSHeroPhaseFx> Fx;
	float BlendInS = 0.1f;
	/** Verrou des commandes (arrivée). */
	float LockS = 0.f;
	/** Fraction après laquelle bouger rend la main ; négatif : jamais. */
	float CancelFrom = -1.f;

	bool IsValid() const { return Keys.Num() > 0; }
	float DurationS() const;
};

/** Règles pures des pistes et des segments (entrance_rules.gd). */
struct BESTSLAYER_API FBSHeroEntranceRules
{
	static float Curve(EBSHeroEase Ease, float U);
	static EBSHeroEase EaseOf(const FString& Name, EBSHeroEase Default);
	static const TCHAR* PhaseName(EBSHeroPhase Phase);
	/** Valeur du champ à T : tenue avant la première clé et après la dernière. */
	static float Track(const TArray<FBSHeroTrackKey>& Keys, float T, EBSHeroTrack Field, float Default);
	/** Clés de piste d'une liste JSON aplatie. */
	static TArray<FBSHeroTrackKey> ReadTrack(const FBSFlatJson& Json, const FString& Prefix);
	/** Sous-arbre d'un JSON aplati, clés raccourcies de « Prefix. » : une lecture dense reste rapide. */
	static FBSFlatJson Sub(const FBSFlatJson& Json, const FString& Prefix);

	struct FSegment { int32 Index = -1; float U = 1.f; float Raw = 1.f; };
	static FSegment Segment(const TArray<FBSHeroPoseKey>& Keys, float T);
};

/** Données `heroes/<id>.json > entrance`. */
struct BESTSLAYER_API FBSHeroEntranceConfig
{
	TArray<FBSHeroPoseSpec> Poses;
	FBSHeroPhaseData Phases[4];
	FString Color = TEXT("#40f2d9");
	bool bLightenAllies = true;
	float WaitLoadingMaxS = 2.f;

	/** Faux si le héros n'a pas de bloc entrance. */
	bool Load(const FBSFlatJson& Hero);
	/** Le pack de gestes du PC a son propre clip de mort : `entrance.pack.<phase>` passe devant les poses retouchées du modèle. */
	void UsePack(const FBSFlatJson& Hero);
	const FBSHeroPhaseData* Get(EBSHeroPhase Phase) const;
	/** Clips cités par les poses et les séquences. */
	TArray<FString> ClipNames() const;

private:
	int32 FindPose(const FString& Name) const;
	int32 ReadPose(const FBSFlatJson& Json, const FString& Key, int32 Depth);
	void FillPose(const FBSFlatJson& Json, const FString& Key, int32 Index, int32 Depth);
	FBSHeroPhaseData ReadPhase(const FBSFlatJson& Json, const FString& Name);
};

/** Image d'un clip : fraction 0 à 1 de sa durée → placements locaux ; faux si le clip manque. */
using FBSHeroClipSampler = TFunctionRef<bool(const FString& Clip, float At01, TArray<FBSPoseBone>& Out)>;

/** Pose du squelette d'une séquence, calculée à la demande (hero_sequence.gd, sans clip cuit). */
class BESTSLAYER_API FBSHeroSequencePose
{
public:
	/** À appeler quand le squelette change (héros, niveau de détail). */
	void Reset(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame);
	bool IsReady() const { return Skeleton.Num() > 0; }
	const FBSPoseSkeleton& GetSkeleton() const { return Skeleton; }
	const FBSPoseFrame& GetFrame() const { return Frame; }

	/** Pose de Phase au temps T (s). */
	TArray<FBSPoseBone> At(const FBSHeroEntranceConfig& Config, EBSHeroPhase Phase, float T, FBSHeroClipSampler Sample);
	/** Pose nommée (tests, repos). */
	TArray<FBSPoseBone> Named(const FBSHeroEntranceConfig& Config, int32 Pose, FBSHeroClipSampler Sample);

private:
	TArray<FBSPoseBone> FromClip(const FString& Clip, float At01, bool bInPlace, FBSHeroClipSampler Sample) const;
	TArray<FBSPoseBone> EndOf(const FBSHeroEntranceConfig& Config, const FBSHeroPoseKey& Key, FBSHeroClipSampler Sample);
	void Apply(FBSPoseBuilder& Builder, const FBSHeroPoseOp& Op) const;

	FBSPoseSkeleton Skeleton;
	FBSPoseFrame Frame;
	/** Poses fixes déjà calculées (index de FBSHeroEntranceConfig::Poses) ; vide : pas encore. */
	TArray<TArray<FBSPoseBone>> Cache;
};

/**
 * Déroulé d'une séquence (hero_entrance.gd) : temps, attente derrière l'écran de chargement, effets, passage par le
 * joueur, et verrou de l'arrivée compté en pas de 60 Hz pour rester le même sur toutes les machines.
 */
class BESTSLAYER_API FBSHeroEntrancePlayer
{
public:
	/** Réglages `feedback.json > sequence_camera > skip`. */
	bool bSkipEnabled = true;
	float SkipMinS = 0.5f;
	float SkipBlendS = 0.3f;

	void Setup(const FBSHeroEntranceConfig& InConfig, const FBSFlatJson& Feedback);
	/** Lance Phase ; faux sans données. bHidden : l'écran de chargement couvre encore l'arène. */
	bool Play(EBSHeroPhase Phase, bool bHidden);
	void Stop();
	/** Une image ; bActing : le joueur bouge, frappe ou dashe. */
	void Tick(float Dt, bool bHidden, bool bActing);
	/** Un pas de 60 Hz du verrou d'arrivée ; bSkip : appui d'attaque ou de dash à ce pas. */
	void TickLock(bool bSkip);

	EBSHeroPhase GetPhase() const { return Phase; }
	bool IsPlaying() const { return Phase != EBSHeroPhase::None; }
	bool IsWaiting() const { return bWaiting; }
	/** Dernière séquence dont la pose est tenue (corps à terre). */
	bool IsHoldingDeath() const { return bHoldDeath; }
	float GetTimeS() const { return Time; }
	float GetLengthS() const { return Length; }
	bool IsLocked() const { return LockTicks > 0; }
	float LockRemainingS() const { return static_cast<float>(LockTicks) / 60.f; }
	/** Décalage du corps (m) : X = vers l'arrière, Y = vers le haut. */
	FVector2D BodyOffsetM() const;
	/** Remparts de Brèche : Spread 1 = en place, Drop 1 = tombés. */
	void GetWalls(float& OutSpread, float& OutDrop) const;
	/** Effets dont l'instant vient de passer, vidés par l'appel. */
	TArray<FString> TakeFx();

private:
	const FBSHeroPhaseData* Current() const;
	void Finish();
	void FireFx();

	FBSHeroEntranceConfig Config;
	EBSHeroPhase Phase = EBSHeroPhase::None;
	/** Séquence dont on lit les pistes : reste sur la mort quand le corps est tenu à terre. */
	EBSHeroPhase Shown = EBSHeroPhase::None;
	float Time = 0.f;
	float Length = 0.f;
	float Rate = 1.f;
	float WaitedS = 0.f;
	bool bWaiting = false;
	bool bHoldDeath = false;
	int32 LockTicks = 0;
	int32 NextFx = 0;
	TArray<FString> Pending;
};
