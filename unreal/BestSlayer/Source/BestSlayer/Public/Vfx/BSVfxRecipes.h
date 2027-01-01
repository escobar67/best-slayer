#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

/**
 * Recettes des effets : chaque fonction ajoute ses pièces à la simulation. Sans moteur, testées dans le cloud.
 * Positions en cm (au sol sauf mention), rayons et longueurs en cm, directions unitaires. Règles : la zone qui touche est
 * montrée à sa taille exacte ; aucun cercle plat au sol ; couleurs de l'art bible.
 */
namespace BSVfxRecipes
{
	// --- Boss (`fx_boss_impact.gd`, `fx_boss_shockwave.gd`) ---

	/** Impact en disque : couronne d'éclats et de poussière au bord exact, éclair au cœur, cratère si l'attaque en laisse. */
	BESTSLAYER_API void BossDisc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Center, float RadiusCm, bool bCrater);
	/** Coup d'un piège de l'arène : la pierre et la poussière d'un impact lourd, dans la couleur des pièges, sans braise ni étincelle de boss. */
	BESTSLAYER_API void TrapSlam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FLinearColor& Mark, const FVector& Center, float RadiusCm);
	/**
	 * Foudre d'un piège, tenue une image (Sustain) : un seul trait continu tendu en l'air d'une fourche à l'autre, jamais au sol, et les deux
	 * fourches allumées. K : 0 à 1, il s'épaissit pendant l'annonce ; bLive : il blesse. Beat : change la cassure du trait ; fixe, il ne bouge pas.
	 */
	/**
	 * Sol crevé là où un ennemi va sortir : des pierres poussées de dessous, l'une après l'autre, et la lueur de son genre d'attaque
	 * qui monte entre elles. LifeS : temps qui reste avant la sortie ; Scale : gabarit (Élite, boss). Rien n'y blesse : aucun bord de zone.
	 */
	BESTSLAYER_API void GroundBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color, float LifeS, float Scale, int32 Seed);
	/**
	 * Prise : un piège achève un ennemi qu'un héros y a poussé. Un trait d'or monte droit du corps, une couronne d'éclats d'os
	 * s'ouvre : ni la gerbe d'un coup, ni celle d'une mort. Count : ennemis tombés ensemble, un seul éclat à peine plus grand.
	 */
	BESTSLAYER_API void TrapCatch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FLinearColor& Mark, const FVector& Feet, int32 Count);
	BESTSLAYER_API void TrapArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color, float K, bool bLive, int32 Beat);
	/** Impact en secteur : WidthDeg = ouverture totale autour de Dir. */
	/** Couronne : la matière saute entre InnerCm et OuterCm, jamais au centre. */
	BESTSLAYER_API void BossRing(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Center, float InnerCm, float OuterCm);
	BESTSLAYER_API void BossSector(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Center, const FVector& Dir, float RadiusCm, float WidthDeg);
	/** Impact en rectangle (Presse, coup de bélier long) : à partir de Start, longueur vers Dir. */
	BESTSLAYER_API void BossRect(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Start, const FVector& Dir, float LengthCm, float WidthCm);
	/** Choc contre un mur : Normal sort du mur ; FloorZ = sol. */
	BESTSLAYER_API void WallCrash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Point, const FVector& Normal, float FloorZ);
	BESTSLAYER_API FBSVfxWave MakeWave(const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, int32 Id, const FVector& Center, float R0Cm, float R1Cm,
		float DurS, float WidthCm, float CrestCm);
	/** Départ du bélier : vapeur et pierres arrachées derrière lui. Feet au sol, BodyCm = rayon du corps. */
	BESTSLAYER_API void RamStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Feet, const FVector& Dir, float BodyCm);
	/** Coulée de la fournaise : un couloir de feu par direction. Les ids vont de FirstId à FirstId + nombre − 1. */
	BESTSLAYER_API void FurnaceLane(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, int32 Id, const FVector& Feet, const FVector& Dir,
		float StartCm, float LengthCm, float WidthCm, float FlowS);

	// --- Zones au sol (`fx_ground_zone.gd`) : flaque de feu, éclat de foudre des Élites, acide ---

	/** Nature d'une zone selon le type de dégâts (« feu », « foudre », « poison » ou « acide ») ; feu par défaut. */
	BESTSLAYER_API const FBSVfxZoneKind& ZoneKindOf(const FBSVfxConfig& Cfg, const FString& DamageType);
	/** Alerte : jaillissements de plus en plus serrés jusqu'au bord exact pendant Seconds, sans aplat ni anneau. */
	BESTSLAYER_API void ZoneOmen(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxZoneKind& Kind, const FVector& Center, float RadiusCm, float Seconds, int32 Id = -1);
	/** Allumage d'une flaque ou éclat unique : colonne au cœur, gerbes jusqu'au bord. */
	BESTSLAYER_API void ZoneStrike(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxZoneKind& Kind, const FVector& Center, float RadiusCm);
	/** Zone qui dure (jusqu'à StopZone si DurationS < 0). */
	BESTSLAYER_API FBSVfxZone MakeZone(const FBSVfxZoneKind& Kind, int32 Id, const FVector& Center, float RadiusCm, float DurationS);

	/** Choc de la dépouille au sol (`boss_model.gd > _death_impact`) ; bLast : le corps est à terre, la poussière court au sol. Aucun danger. */
	BESTSLAYER_API void CorpseFall(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Power, float BodyScale, bool bLast);
	/** Gerbe dorée qui accompagne le carillon de la victoire. */
	BESTSLAYER_API void CorpseReward(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float BodyScale);

	// --- Ennemis ---

	BESTSLAYER_API void PetardExplosion(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float FloorZ, float RadiusCm);
	BESTSLAYER_API void TankSlam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, float HalfAngleDeg);
	/** Traîne de l'orbe, à chaque image. DripCm = distance parcourue depuis la dernière goutte (tenue par l'appelant). */
	BESTSLAYER_API void OrbFlight(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, const FVector& Dir, bool bReflected, float MovedCm, float& DripCm);
	BESTSLAYER_API void OrbPop(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bReflected, bool bHit);
	BESTSLAYER_API void OrbReflect(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir);

	// --- Fantassin (`fantassin_fx.gd`) : ce que ABSCombatFx ne montre pas déjà ---

	BESTSLAYER_API void FantassinDash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float DistanceCm);
	BESTSLAYER_API void FantassinThrust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float LengthCm, float Charge = 0.f, float Presence = 1.f);
	BESTSLAYER_API void FantassinFinisher(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, bool bSlam = false, bool bShaped = false);
	BESTSLAYER_API void FantassinMoulinet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float RadiusCm, bool bOneTurn = false);
	BESTSLAYER_API void FantassinPlungeDive(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir);
	BESTSLAYER_API void FantassinPlungeLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Tip, float RadiusCm);
	/** Battement de l'Estoc chargé, à la garde : Ratio = charge (0 à 1) ; bFull = elle vient de se remplir. */
	BESTSLAYER_API void FantassinCharge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip, float Ratio, bool bFull);
	/** Charge tenue, à appeler à chaque image : l'énergie remonte la lame de la garde à la pointe. Ratio < 0 : pas encore prête. */
	BESTSLAYER_API void FantassinChargeHeld(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip, float Ratio, float TimeS);
	/** L'Estoc chargé peut partir. */
	BESTSLAYER_API void FantassinChargeReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip);
	BESTSLAYER_API void FantassinRising(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, bool bFinisher);
	/** Lame boomerang : départ (At = main), demi-tour, rattrapage (bCut = Tranche de retour prête). */
	BESTSLAYER_API void FantassinBladeThrow(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir);
	/** Moulinet-Lame : une taille courte par lame, sans arc commun. */
	BESTSLAYER_API void FantassinSpinThrow(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, int32 Count, float RadiusCm);
	/** Coup qui porte la Tranche de retour : second tranchant par-dessus l'entaille. */
	BESTSLAYER_API void FantassinReturnSlash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir, float ReachCm, float HalfDeg, float Side, float TiltDeg);
	/** Lame cueillie en ruée : le finisher est prêt. */
	BESTSLAYER_API void FantassinDashCatch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir);
	/** Épée allumée tant que la Tranche de retour attend (Left : part restante de la fenêtre). À appeler à chaque image. */
	BESTSLAYER_API void FantassinSwordLit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Guard, const FVector& Tip, float Left, float TimeS);
	/** Lumière portée par la lame en vol. À appeler à chaque image. */
	BESTSLAYER_API void FantassinBladeLight(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At);
	BESTSLAYER_API void FantassinBladeTurn(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bLight = false);
	BESTSLAYER_API void FantassinBladeCatch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bCut);
	/** Tranche de retour dépensée dans le Moulinet : deux grands tranchants décalés, jamais un anneau. */
	BESTSLAYER_API void FantassinReturnSpin(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Chest, const FVector& Dir, float ReachCm);
	/** Dernière lame de la Tempête absorbée : les autres convergent sur la main, une seule fois. */
	BESTSLAYER_API void FantassinStormCaught(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand);
	/** Marque d'Emprise posée : la fissure s'ouvre d'un coup sur le corps. */
	BESTSLAYER_API void FantassinMarkSet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, const FVector& From, int32 Marks);
	/** Fissures d'énergie tenues sur le corps marqué, une de plus par marque, du côté de l'œil. */
	BESTSLAYER_API void FantassinCracks(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Middle, float BodyRadiusCm, float BodyHeightCm, const FVector& Camera, int32 Marks, int32 BurstAt, int32 Seed);
	/** Tour de la lame en vol (rad), partagé avec son modèle 3D. */
	BESTSLAYER_API float FantassinBladeSpin(int32 Key, float TimeS);
	/** Axe de rotation de la lame : la verticale, penchée de bank_deg autour de la course. */
	BESTSLAYER_API FVector FantassinBladeAxis(const FBSVfxConfig& Cfg, const FVector& Dir);
	/** Croix d'énergie, une image : lame de l'ultime, ou repli quand le modèle 3D manque. */
	BESTSLAYER_API void FantassinBladeCross(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Axis, float SpinRad, float Scale, float Power);
	/** Braises semées par une lame de la compétence. */
	BESTSLAYER_API void FantassinBladeEmbers(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At);
	/** Emprise arrachée : elle sort du corps en filaments que le héros boit (FBSVfxSim::AimWisps). */
	BESTSLAYER_API void FantassinEmpriseRip(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, const FVector& HeroChest, int32 Marks);
	BESTSLAYER_API void FantassinEmpriseBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, const FVector& Ground, float RadiusCm);
	/** Corps marqué, à appeler toutes les 0,2 s : l'énergie turquoise suinte, plus fort avec les marques. */
	BESTSLAYER_API void FantassinEmpriseSeep(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& TargetFeet, float BodyRadiusCm, float BodyHeightCm, int32 Marks);
	/** Marques au-dessus de la tête, une image ; HalfScreenPerCm = demi-hauteur d'écran vue à 1 cm (tan du demi-champ vertical). */
	BESTSLAYER_API void FantassinMarks(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& HeadTop, const FVector& Camera, int32 Marks, int32 MaxMarks, int32 BurstAt, float HalfScreenPerCm);
	/** Tempête dévorante : lames qui se lèvent autour du héros (une image, K = part de la préparation), puis départ : une grande lame dans le sens de l'épée, et la pierre qui éclate quand il retombe. */
	BESTSLAYER_API void FantassinStormGather(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, int32 Count, float K);
	BESTSLAYER_API void FantassinStormRelease(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Floor, const FVector& Facing, int32 Count);

	// --- Sévère (`severe_fx.gd`) ---

	BESTSLAYER_API void SevereEruption(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Strength);
	BESTSLAYER_API FBSVfxZone SevereSeal(const FBSVfxConfig& Cfg, int32 Id, const FVector& Center, float RadiusCm);
	BESTSLAYER_API void SevereSealPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 ZoneId, const FVector& Center, float RadiusCm);
	/** Braises annonçant une frappe céleste ou un bûcher : elles montent dans la zone pendant Seconds. */
	BESTSLAYER_API void SevereOmen(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Seconds);
	BESTSLAYER_API void SevereCast(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, bool bFinisher, bool bShaped = false, const FVector* Palm = nullptr);
	BESTSLAYER_API void SevereSplit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir);
	BESTSLAYER_API void SevereDash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir);
	BESTSLAYER_API void SevereComet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float LengthCm);
	BESTSLAYER_API void SevereLift(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, bool bLanding);
	BESTSLAYER_API void SevereBoltHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet);
	BESTSLAYER_API void SevereHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, bool bFinisher);
	/** Éventail : lame et langues à la taille ; l'éclat du départ est dans la main (SevereChargeLaunch). */
	BESTSLAYER_API void SevereFan(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, const FVector& Origin, const FVector& Dir, float SpreadDeg, float Ratio, int32 Count);
	/** Main qui charge l'Éventail, depuis les pieds et le regard. */
	BESTSLAYER_API FVector SevereChargeHand(const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing);
	/** Battement de la charge (toutes les beat_ticks images) : de plus en plus de braises. Ratio : -1 avant le seuil, 0 à 1 ensuite. */
	BESTSLAYER_API void SevereChargeBeat(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, float Ratio);
	/** Éclats prêts à partir, tenus une image en éventail dressé au-dessus de la main : aucun avant le seuil, puis ils s'écartent ; à pleine charge ils battent. Leurs flammes suivent la main. FullAgeS : temps depuis la pleine charge, négatif avant. */
	BESTSLAYER_API void SevereChargeHold(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, const FVector& Facing, float Ratio, int32 Shards, float TimeS, float FullAgeS);
	/** Instant où la charge devient prête (bFull faux) ou pleine. */
	BESTSLAYER_API void SevereChargeMark(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, bool bFull);
	/** Départ de l'Éventail : la main se vide d'un coup vers l'avant. */
	BESTSLAYER_API void SevereChargeLaunch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand, const FVector& Dir);
	/** Place montrée d'un éclat de l'Éventail : il sort de la main et rejoint sa vraie trajectoire (At, partie de From) en launch_join mètres. */
	BESTSLAYER_API FVector SevereFanPath(const FBSVfxConfig& Cfg, const FVector& At, const FVector& From, const FVector& Hand);
	/** Charge abandonnée : les éclats retombent en braises. */
	BESTSLAYER_API void SevereChargeCancel(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Hand);
	/** Marque des flammes de la couronne : FBSVfxSim::EndOmen(SevereCrownMark) les éteint si l'ultime est annulé. */
	inline constexpr int32 SevereCrownMark = 5001;
	/** Même usage en fin de partie : zone annoncée (bûcher, sort aérien) et front de la Couronne. */
	inline constexpr int32 SevereOmenMark = 5002;
	inline constexpr int32 SevereWaveMark = 5003;
	BESTSLAYER_API void SevereCrown(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing, float Seconds);
	/** Sortie de l'ultime : croissants de feu, puis front de flammes qui avance jusqu'à ReachCm (WaveS secondes). */
	BESTSLAYER_API void SevereWave(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, const FVector& Dir, float ReachCm, float HalfAngleDeg, float WaveS, bool bEcho);
	/** Croissant tenu une image : au repos il est fermé et penché, en vol il tourne. */
	BESTSLAYER_API void SevereCrescent(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, const FVector& Heading, float Size, bool bFlying, bool bBurning, float TimeS, float Edge = -1.f);
	BESTSLAYER_API void SevereBolt(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At, const FVector& Heading);

	// --- Brèche (`breche_fx.gd`) ---

	BESTSLAYER_API void BrecheSwing(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, int32 Step, bool bShaped = false);
	BESTSLAYER_API void BrecheLaunch(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, bool bSkill);
	/** Traînée courte derrière un poing de Brèche, pendant qu'il frappe. */
	BESTSLAYER_API void BrecheFistTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& Fist);
	/** Éclat au poing, au moment où le coup part. */
	BESTSLAYER_API void BrecheFist(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Fist, const FVector& Dir, bool bHeavy);
	/** Traîne du rempart qui vole, à chaque image. */
	BESTSLAYER_API void BrecheRempart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, int32 Key, const FVector& At);
	BESTSLAYER_API void BrecheHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, bool bHeavy);
	/** Onde : front d'énergie de HalfDeg de part et d'autre d'Away, jamais un tour fermé ; Power 0..1. */
	BESTSLAYER_API void BrecheWave(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, const FVector& Away, float RadiusCm, float DurS, float Power, float HalfDeg = 0.f, float Soft = 1.f);
	/** Onde qui frappe tout autour : deux fronts opposés au rayon exact, ouverts sur les côtés (jamais un anneau). */
	BESTSLAYER_API void BrecheDisc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, const FVector& Facing, float RadiusCm, float DurS, float Power);
	/** Citadelle inversée : tout est aspiré vers le centre pendant Seconds, l'onde vient après. */
	BESTSLAYER_API void BrechePull(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, float Seconds);
	BESTSLAYER_API void BrecheRam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir);
	/** Bond du bélier : courte onde d'appui là où il quitte le sol (`leap`). */
	BESTSLAYER_API void BrecheLeap(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Ground, const FVector& Dir);
	/**
	 * Charge prête : fil de lumière tenu sur le bord extérieur d'un rempart (Side −1 gauche, 1 droit). SpinDeg : ouverture du rempart. PopK = sursaut
	 * restant (0..1), déjà passé par le quota de flashs.
	 */
	BESTSLAYER_API void BrecheChargeEdge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Wall, const FVector& Facing, int32 Side, float SpinDeg, float Ratio, float PopK);
	/** La charge vient d'être prête : quelques éclats d'ivoire au bord d'un rempart. */
	BESTSLAYER_API void BrecheChargeReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Wall);
	BESTSLAYER_API void BrecheCharge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Ratio, bool bFull);
	BESTSLAYER_API void BrechePush(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ReachCm, float HalfAngleDeg);
	BESTSLAYER_API void BrecheLine(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Start, const FVector& Dir, float LengthCm, float WidthCm);
	/** Bouclier de la garde, tenu une image. */
	BESTSLAYER_API void BrecheGuard(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing, float Ratio);
	BESTSLAYER_API void BrecheGuardHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Facing, bool bPerfect);
	BESTSLAYER_API void BrecheCitadelRise(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float Seconds);

	// --- Demain-9 (`demain_fx.gd`) ---

	/** Lame de temps et ses échos, de plus en plus pâles. */
	BESTSLAYER_API void DemainKick(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, int32 Step, bool bFinisher, bool bShaped = false);
	BESTSLAYER_API void DemainStep(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To);
	/** Écho mûr : quatre aiguilles de temps se dressent autour des pieds, à l'endroit où il frappera. */
	BESTSLAYER_API void DemainEchoRipe(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet);
	BESTSLAYER_API void DemainEcho(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, float RadiusCm);
	BESTSLAYER_API void DemainDive(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float RadiusCm, bool bOnGround);
	/**
	 * Préparation de son ultime : sept aiguilles immenses se plantent une à une dans l'air autour de lui, pointe en bas, et les pierres du
	 * sol se soulèvent : l'heure est suspendue. LifeS : durée de la préparation ; tout tombe avec DemainUltimate.
	 */
	BESTSLAYER_API void DemainWindup(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float LifeS);
	BESTSLAYER_API void DemainCharge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, bool bFull);
	BESTSLAYER_API void DemainMark(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Head);
	/** Onde de la Citadelle : des pans de rempart jaillissent devant Brèche jusqu'à la portée, tiennent, puis tombent vers l'ennemi. Un pan qui cacherait un ennemi ou un danger reste bas (FBSVfxSim::Sight). */
	BESTSLAYER_API void BrecheCitadelWalls(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, const FVector& Facing, float RadiusCm, float DurS);
	BESTSLAYER_API void DemainUltimate(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float RadiusCm);

	/**
	 * Coup d'exécution d'un boss étourdi (bosses.json > execution) : une entaille immense, à la taille du boss et dans la couleur
	 * du héros, le traverse en biais ; sa ferraille part derrière lui et la pierre se lève dans le sens de son recul.
	 * Feet : sous le boss. Impact : point frappé, sur la peau de son torse, du côté du héros. Dir : du héros vers lui. HeightCm, RadiusCm : sa taille.
	 */
	BESTSLAYER_API void BossExecution(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, FName HeroId, const FVector& Feet, const FVector& Impact, const FVector& Dir, float HeightCm, float RadiusCm);

	// --- Objets (Items/) : couleur de l'effet, `vfx.json > items` ---

	/** Explosion : des crêtes de feu jaillissent du sol jusqu'au rayon exact (jamais un anneau). Density < 1 : version légère. */
	BESTSLAYER_API void ItemBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color, float Density = 1.f);
	/** Tourbillon : trois lames penchées qui tournent autour du héros, à trois hauteurs. */
	BESTSLAYER_API void ItemWhirl(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color);
	/** Onde de blindage : deux rangs de plaques dressées qui repoussent. */
	BESTSLAYER_API void ItemRampart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color);
	/** Résonance, écho : rayons lancés du cœur jusqu'au bord. */
	BESTSLAYER_API void ItemStar(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color, float Density = 1.f);
	/** Frappe armée : deux entailles en croix. */
	BESTSLAYER_API void ItemCross(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color);
	/** Onde de soin : des flammes claires s'ouvrent en spirale autour du héros. */
	BESTSLAYER_API void ItemBloom(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Center, float RadiusCm, const FLinearColor& Color);
	/** Lame qui file de From à To (cm, à hauteur de corps), demi-largeur HalfCm ; les bords du couloir restent visibles. */
	BESTSLAYER_API void ItemSlash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, float HalfCm, const FLinearColor& Color);
	/** Foudre tendue d'un corps à l'autre, en l'air, hauteurs comprises. */
	/** Volée de fers fins le long d'un couloir (éventail de lames) : HalfCm = demi-largeur qui touche. */
	BESTSLAYER_API void ItemDart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, float HalfCm, const FLinearColor& Color);
	BESTSLAYER_API void ItemArc(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color);
	/** Pas de foudre : l'arc et des colonnes électriques le long du passage. */
	BESTSLAYER_API void ItemRail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color);
	/** Éclat lancé sur une cible, trois pointes à l'impact. */
	BESTSLAYER_API void ItemShard(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color);
	/** Soin, bouclier, recharge rendue : des traits de lumière montent le long du corps. */
	/** Second souffle : deux éventails de plumes depuis les épaules, sans rien poser au sol. */
	BESTSLAYER_API void ItemWings(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color);
	BESTSLAYER_API void ItemPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color);
	/** Objet posé par un geste, tenu HoldS secondes : nest, figure, gash, seals, hourglass, kindling, ghost, sun. Faux si la forme est inconnue. */
	BESTSLAYER_API bool ItemLaid(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Form, const FVector& At, float RadiusCm, const FLinearColor& Color, float HoldS);
	/** Zone d'un geste : hatch, spit, scatter, hammer, hooks, magnet, dial, standstill, shatter, again, pyre. HoldS : durée d'un arrêt du temps. */
	BESTSLAYER_API bool ItemZone(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Form, const FVector& At, float RadiusCm, const FLinearColor& Color, float Density, float HoldS);
	/** Trait d'un geste (cm, à hauteur de corps) : march, trail, stitch, feints, comet, rungs, brands. */
	BESTSLAYER_API bool ItemWay(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Form, const FVector& From, const FVector& To, float HalfCm, const FLinearColor& Color);
	/** Prochaine attaque armée : aiguilles aspirées vers la poitrine. */
	BESTSLAYER_API void ItemReady(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color);
	/** Le bouclier vole en éclats, en grands pans courbes. */
	BESTSLAYER_API void ItemBroken(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color);
	/** Bouclier encore debout : trois pans qui tournent. À rejouer toutes les `held.every_s`. */
	BESTSLAYER_API void ItemHeldShield(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, const FLinearColor& Color);
	/** Charges prêtes : une aiguille par charge, à l'épaule. */
	BESTSLAYER_API void ItemHeldCharges(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, int32 Count, const FLinearColor& Color);
	/** Riposte du Second souffle : flammes d'or dans le dos. */
	BESTSLAYER_API void ItemHeldRiposte(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, const FLinearColor& Color);
	/** Écorce vive (JcJ) : épines plantées dans le corps, pointe dehors, immobiles. */
	BESTSLAYER_API void ItemHeldBark(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color);
	/** Ralenti (JcJ) : traits qui tombent des hanches vers les pieds. */
	BESTSLAYER_API void ItemHeldHeavy(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float PhaseS, const FLinearColor& Color);
	/** Armure fendue (JcJ) : fêlures en zigzag sur le torse. */
	BESTSLAYER_API void ItemHeldCracked(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FLinearColor& Color);

	/** Temps fort d'une arrivée, d'une mort ou d'une relève (slam, embers, rift, echo, rise, fall, dust) ; bFull faux : allié, version allégée. */
	/** Traînée du balancier et du laser de l'Astrarique : dalles brisées de part et d'autre de la ligne, braises vert-de-gris entre elles, jamais un trait continu. */
	/** Matière du laser de l'Astrarique pendant qu'il brûle, à relancer toutes les 0,07 s : la Faille se déchire autour du rayon. */
	BESTSLAYER_API void AstralBeam(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, float LengthCm, float HalfWidthCm, int32 Serial);
	BESTSLAYER_API void AstralLine(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& Dir, float LengthCm, float Power);
	BESTSLAYER_API void HeroStage(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FString& Kind, const FVector& Feet, const FVector& Dir, const FLinearColor& Color, bool bFull);

	/** Traîne qui suit le corps pendant un déplacement rapide (dash, bélier, comète). */
	BESTSLAYER_API void BodyTrail(FBSVfxSim& Sim, const FBSVfxRamp& Ramp, int32 Key, const FVector& Chest, float RadiusM, float LifeS, float Energy);
}
