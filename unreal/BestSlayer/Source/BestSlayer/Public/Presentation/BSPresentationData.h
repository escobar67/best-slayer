#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSArmEase.h"
#include "Presentation/BSBossFraming.h"

class UCapsuleComponent;

/** Clips d'un héros du roster (`models > <id> > hero_clips`) : clé de EBSRosterAnim → clip, durées tenues (s). */
struct BESTSLAYER_API FBSRosterClipTable
{
	/** « combo » y devient attack_1 à attack_3 ; une pièce vide n'y est pas. */
	TMap<FString, FString> Clips;
	TMap<FString, float> Holds;
	/** Relâché de la charge : temps du clip joué avant son impact (s) ; négatif = poses > kit > lead_s. */
	float ReleaseLeadS = -1.f;
	/** Fondu vers ce clip (s) ; négatif = celui des autres coups. */
	float ReleaseBlendS = -1.f;
	float RunSpeedRefMS = 6.5f;
	/** Clip joué bras gauche et droit échangés (vide : aucun), et os de la main qui porte la charge. */
	FString MirrorArmsClip;
	FString ChargeHand;
};

/** Un modèle de la scène jouable (`Data/presentation.json > models > <id>`). */
struct BESTSLAYER_API FBSModelEntry
{
	/** Dossier sous /Game/BestSlayer/Models/ (ex. enemies/enm_faucheur_tripo_rig). */
	FString Path;
	/** Suffixe des assets importés : SK_<Tag>. */
	FString Tag;
	/** Échelle fixe, ou lue dans les JSON du jeu (ScaleFrom : hero_stature, boss_model). */
	float Scale = 1.f;
	FString ScaleFrom;
	/** Corps de collision du jeu Godot (m) : rayon et hauteur totale de la capsule. */
	float RadiusM = 0.4f;
	float HeightM = 1.8f;
	/** Fichier des clips exporté avec le GLB (relatif au dossier du projet) : méta « impact » des coups. */
	FString ClipsSidecar;
	/** Clips prêtés : nom voulu → clip existant. */
	TMap<FString, FString> ClipAlias;
	/**
	 * Gestes venus d'un pack sous licence (`clip_pack`) : dossier sous /Game/BestSlayer/ et fiche des impacts. Un clip du même nom y
	 * passe devant celui du modèle. Ces fichiers ne sont pas dans le dépôt : sans eux, le modèle garde ses clips.
	 */
	FString PackPath;
	FString PackSidecar;
	/** Relâché de charge du pack (`clip_pack > charge_pose`) : avance et fondu propres à son clip ; négatif = ceux du modèle. */
	float PackReleaseLeadS = -1.f;
	float PackReleaseBlendS = -1.f;
	/** Traînée de lumière de chaque coup du pack (`slashes`) : sens (1 = vers la droite, -1 = vers la gauche) et pente en degrés. */
	TMap<FString, FVector2D> PackSlashes;
	/** Héros du roster seulement (vide pour le Fantassin, qui a `hero_clips` à la racine). */
	FBSRosterClipTable Roster;
	/** Arme tenue : fin du nom de l'os de la main, garde et pointe dans son repère (m, axes d'Unreal). Vide : pas d'arme. */
	FString WeaponBone;
	FVector WeaponGuardM = FVector(0, 0, 0);
	FVector WeaponTipM = FVector(0, 0, 0);
	/** Accessoires du modèle : rôle → id dans models. */
	TMap<FString, FName> Props;
	/** Accessoire fixe : noms de ses pièces (un StaticMesh chacune). */
	TArray<FString> Parts;

	/** Chemin d'objet du maillage, et d'un clip. */
	FString MeshObjectPath() const;
	FString ClipObjectPath(const FString& Clip) const;
	/** Chemin du même clip dans le pack ; vide sans pack, ou pack coupé par la console (bs.Anim.Pack 0). */
	FString PackObjectPath(const FString& Clip) const;
	FString PartObjectPath(const FString& Part) const;
};

/** Clips du héros (`presentation.json > hero_clips`). */
struct BESTSLAYER_API FBSHeroClips
{
	FString Idle, Run, Air, Jump, Land, Dash, DashAttack, Plunge, PlungeLand, Hit, Death;
	TArray<FString> Combo;
	float HoldDash = 0.22f;
	float HoldHit = 0.3f;
	float HoldLand = 0.18f;
};

/** Matières préparées au lancement de la carte (`presentation.json > warmup`), voir ABSShaderWarmup. */
struct BESTSLAYER_API FBSWarmupList
{
	/** Décalques, surfaces d'effet, voiles posés par-dessus un corps, peaux qui remplacent celles d'un corps. */
	TArray<FString> Decals, Surfaces, Overlays, Skins;
	/** Effets d'écran : passés une fois sur l'image, neutres à leurs réglages d'origine. */
	TArray<FString> Screens;
	/** Modèles qui portent les voiles et les peaux (clés de models). */
	TArray<FName> SkinnedModels;
	/** Temps et images passés devant la caméra avant de retirer les poses ; SeenS 0 = préparation coupée. */
	float SeenS = 0.f;
	int32 SeenFrames = 0;
	float SizeCm = 0.007f;
	float DistanceCm = 40.f;
};

/** Présentation de la scène jouable (`unreal/BestSlayer/Data/presentation.json`). */
struct BESTSLAYER_API FBSPresentationData
{
	float MeshYawDeg = -90.f;
	float BlendS = 0.1f;
	float EnemyMoveThresholdMS = 0.35f;
	float BossMoveThresholdMS = 0.4f;
	float HeroMoveThresholdMS = 0.5f;
	float BossHitCooldownS = 0.6f;
	float RunSpeedRefMS = 7.f;
	TMap<FName, FBSModelEntry> Models;
	FBSHeroClips Hero;

	float VerticalFovDeg = 70.f;
	float MouseRadPerPx = 0.005f;
	float GamepadRadS = 2.6f;
	float PitchMinDeg = -60.f;
	float PitchMaxDeg = 35.f;

	/** Boss entier dans le cadre, sous la barre de vie, mains et armes comprises (`boss_close`). */
	FBSBossFraming BossFraming;
	FBSBossLens::FPace BossPace;
	/** Os suivis en plus du corps, par boss, et épaisseur ajoutée autour (m). */
	TMap<FName, TArray<FName>> BossBones;
	float BossBonePadM = 0.f;
	/** Bras de caméra contre les murs (`camera_arm`) ; section absente : celui d'Unreal. */
	FBSArmEase::FConfig CameraArm;
	/** Place autour de l'objectif : à côté d'un mur, au-dessus d'un obstacle bas. */
	FBSArmRoom::FConfig CameraRoom;
	/** Corps traversé par l'objectif : caché au joueur sous cette marge (m) ; 0 : jamais. */
	float CameraBodyMarginM = 0.f;
	/** Boss : épaisseur (m) de son corps autour de ses os ; 0 : sa capsule. */
	float CameraBossFleshM = 0.f;
	/** L'objectif ne descend jamais sous cette hauteur au-dessus des pieds du héros (m) ; 0 : sans limite. */
	float CameraLensFloorM = 0.f;

	/** Distance caméra → pivot (m) sous laquelle le héros n'est plus dessiné pour son joueur ; 0 = jamais. */
	float HeroHideDistanceM = 0.f;
	/** Contre-lumière des personnages (`character_fill`) ; 0 lux = coupée. */
	float CharacterFillLux = 0.f;
	float CharacterFillPitchDeg = -20.f;
	FString CharacterFillColor = TEXT("#A9BCD6");

	FString ZoneMaterial;
	FString TelegraphOverlay;
	float DecalDepthM = 3.f;
	FBSWarmupList Warmup;

	/** Effets de coup (`combat_fx`) : matériau additif, gain de lumière, candelas par unité d'énergie de feedback.json. */
	FString FxMaterial;
	float FxGain = 8.f;
	float FxLightCandela = 12.f;

	bool bLoaded = false;

	/** Lu une fois (fichier du projet), puis gardé. */
	static const FBSPresentationData& Get();
	static bool Load(const FString& Path, FBSPresentationData& Out, TArray<FString>& OutErrors);
	static FString DefaultPath();

	const FBSModelEntry* FindModel(FName Id) const { return Models.Find(Id); }
};

namespace BSPresentation
{
	/** Capsule du corps de collision du jeu Godot pour ce modèle (à appeler dans le constructeur de l'acteur). */
	BESTSLAYER_API void ApplyBody(UCapsuleComponent* Capsule, FName ModelId);

	/** Méta « impact » (s) de chaque clip du fichier exporté avec le GLB ; vide s'il n'est pas là. */
	BESTSLAYER_API TMap<FString, float> LoadClipImpacts(const FString& SidecarRelativePath);
	/** Clips que le jeu Godot joue en boucle, d'après le même fichier. */
	BESTSLAYER_API TSet<FString> LoadClipLoops(const FString& SidecarRelativePath);
}
