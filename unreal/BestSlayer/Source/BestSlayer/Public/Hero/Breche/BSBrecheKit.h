#pragma once

#include "CoreMinimal.h"
#include "Combat/BSAttackRunner.h"
#include "Combat/BSHeroCombat.h"
#include "Hero/Breche/BSBrecheConfig.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSHeroStats.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Hero/Common/BSUltimateGauge.h"

/**
 * Kit de Brèche en logique pure (GDD Héros & compétences, fiche `heroes/breche.json`, audit des héros du 2026-12-05),
 * porté de `roster_kit.gd` (partie « breche »), `hero_attack.gd`, `hero_moves.gd`, `hero_rush.gd`, `hero_plunge.gd`,
 * `hero_ultimate.gd`, `hero_hurt.gd` et `hero_kit.gd`. Un appel de Tick = un tick de 60 Hz. Le monde (cibles, murs,
 * sol, orbes) est injecté par IBSHeroWorld : le kit cherche lui-même ses cibles et rend au composant des événements
 * de présentation (animation, effets, sons) et le ressenti du tick (arrêt sur image, secousse, kick).
 *
 * États exclusifs du corps et transitions :
 * | État              | Entrée                                             | Sortie                                              |
 * |-------------------|----------------------------------------------------|-----------------------------------------------------|
 * | Libre             | —                                                  | clic → Coup ; dash → Bélier ; clic en l'air → Chute ; compétence → Garde ; ultime → Préparation |
 * | Coup (remparts)   | clic au sol (droite, gauche, Rupture)              | fin des phases → Libre ; dash → Bélier (combo gardé) ; saut → Bond |
 * | Mur d'acier       | clic maintenu `hold_ticks` (hors préparation/coup) | relâché → Poussée (≥ min_ticks) ou annulé ; saut, dash, coup reçu → annulé |
 * | Bélier (dash)     | dash prêt                                          | fin des ticks ou mur → Libre (ou onde si armé)        |
 * | Chute du rempart  | clic en l'air (≥ 4 ticks)                          | sol → Récupération (faille en ligne)                  |
 * | Récupération      | Poussée, onde du bélier blindé, réception          | fin des ticks → Libre                                 |
 * | Préparation ult.  | ultime, jauge pleine                               | 29 ticks → Citadelle de Faille                        |
 * La Garde (compétence) se superpose à Libre et Coup ; elle bloque le clic (sauf en dash) et se finit au 2e appui
 * (lancer), à expiration (lancer auto si stock), par un dash (Bélier blindé) ou par l'ultime.
 *
 * Écarts assumés (à valider sur PC) : pas de PvP, ni d'objets hors Brèche ; `ranged_attack_connected` (effets
 * d'objets sur touche) non porté ; le critique est tiré par le composant (IBSHeroWorld::ApplyHit).
 */

/** Constantes codées en dur côté Godot (pas dans les JSON) : gardées telles quelles, citées par fichier. */
namespace BSBrecheConst
{
	/** `roster_kit.gd > OUTBOUND` : aller d'un rempart (s). */
	constexpr float RempartOutboundS = 0.16f;
	/** `roster_kit.gd > VOLLEY_TIME` : aller + retour en main (s). */
	constexpr float RempartVolleyS = 0.44f;
	/** `_tick_volley` : rayon balayé d'un rempart de compétence / du combo (m). */
	constexpr float SkillSweepRadius = 1.15f;
	constexpr float ComboSweepRadius = 0.76f;
	/** `_launch_remparts` : les remparts lancés en compétence s'écartent de ±0,21 rad (12,03°). */
	constexpr float SkillEdgeDeg = 12.0321f;
	/** `_launch_remparts` : hauteur du point de convergence (m). */
	constexpr float LaunchHeight = 0.9f;
	/** `_clear_to_enemy` : visée du torse de la cible (m au-dessus des pieds). */
	constexpr float TargetTorsoHeight = 0.65f;
	/** `ram_segment` : capsule à hauteur de poitrine (m) et origine du recul 0,25 m derrière. */
	constexpr float RamChestHeight = 0.85f;
	constexpr float RamOriginBack = 0.25f;
	/** Recul fixe du lancer de compétence et du Sursaut de garde (`_throw_guard`, `_hit`). */
	constexpr float SkillKnockback = 5.f;
	/** Durées des ondes : convergence 0,19 s, arrivée du bélier 0,20 s. */
	constexpr float ConvergenceWaveS = 0.19f;
	constexpr float RamWaveS = 0.20f;
	/** Densité de fissures des ondes (rendu) et rotation des remparts en vol (rad). */
	constexpr float ConvergenceFractures = 0.30f;
	constexpr float RamWaveFractures = 0.35f;
	constexpr float RempartSpinRad = 0.28f;
	/** Secousses (`add_shake`) : touche du bélier, parade, convergence, réception, onde du bélier, ultime. */
	constexpr float ShakeRamHit = 0.28f;
	constexpr float ShakePerfectGuard = 0.35f;
	constexpr float ShakePushBase = 0.35f;
	constexpr float ShakePushRatio = 0.35f;
	constexpr float ShakeConvergence = 0.48f;
	constexpr float ShakePlungeLand = 0.6f;
	constexpr float ShakeRamWave = 0.62f;
	constexpr float ShakeUltimate = 1.f;
	/** `hero_plunge.gd` : vitesse horizontale gardée au départ de la chute, ticks ajoutés à la fenêtre du combo. */
	constexpr float PlungeKeepHorizontal = 0.3f;
	constexpr int32 PlungeFollowUpExtraTicks = 14;
	/** `hero_attack.gd` : ticks en l'air avant qu'un clic devienne la chute. */
	constexpr int32 PlungeAirborneTicks = 4;
	/** `roster_animator.gd` : remparts au repos (m, repère du héros avant×droite×haut, × stature). */
	constexpr float WallRestSide = 0.69f;
	constexpr float WallRestBack = 0.18f;
	constexpr float WallGuardSide = 0.37f;
	constexpr float WallGuardFront = 0.42f;
	constexpr float WallHeight = 1.31f;
	/** Élan du coup : `sin(attack × π)` écarte et avance les boucliers ; `attack` retombe de 4,6/s, la pose suit à 16/s. */
	constexpr float WallSwingSide = 0.24f;
	constexpr float WallSwingFront = 0.8f;
	constexpr float WallSwingDecay = 4.6f;
	constexpr float WallFollow = 16.f;
	/** Horloge du flottement : × 1,5 à l'arrêt, × 10 à 5 m/s et plus. */
	constexpr float WallClockIdle = 1.5f;
	constexpr float WallClockRun = 10.f;
	constexpr float WallClockSpeed = 5.f;
	/** Flottement (m, rad/s) et ouverture des boucliers en main (rad : repos, garde). */
	constexpr float WallBobHeight = 0.04f;
	constexpr float WallBobSpeed = 1.7f;
	constexpr float WallRestOpenRad = 0.08f;
	constexpr float WallGuardOpenRad = 0.38f;
}

/** Entrées d'un tick (mètres, m/s, Z en haut, lacet Unreal en degrés). */
struct BESTSLAYER_API FBSBrecheTickInput
{
	bool bAttackPressed = false;
	/** Clic tenu (Mur d'acier). */
	bool bAttackHeld = false;
	bool bDashPressed = false;
	bool bJumpPressed = false;
	bool bSkillPressed = false;
	bool bUltimatePressed = false;
	/** Direction voulue à plat (longueur ≤ 1), relative à la caméra. */
	FVector MoveDir = FVector(0, 0, 0);
	/** Lacet visé (centre de l'écran), sans aimant. */
	float AimYawDeg = 0.f;
	/** Lacet des remparts du combo, aimanté (BSHitGeometry::MeleeSnapYaw) ; sinon AimYawDeg. */
	float SwingYawDeg = 0.f;
	bool bHasSwingYaw = false;
	/** Hauteur visée (degrés, positif = vers le haut) : les remparts du combo partent vers le viseur, en hauteur aussi. */
	float AimPitchDeg = 0.f;
	/** Face affichée du corps (lissée par le composant) : les remparts partent de cette pose ; sinon la face du kit. */
	FVector BodyDir = FVector(1, 0, 0);
	bool bHasBodyDir = false;
	bool bGrounded = true;
	/** Le corps a buté contre un mur au tick précédent (le bélier s'arrête net). */
	bool bOnWall = false;
	FVector Position = FVector(0, 0, 0);
	FVector Velocity = FVector(0, 0, 0);
	/** Place libre jusqu'à la cible dans l'axe du coup (m) ; négative = pas de cible, aucun pas imposé. */
	float StepRoomM = -1.f;
};

enum class EBSBrecheEvent : uint8
{
	/** Départ d'un coup du combo (Step 0 droite, 1 gauche, 2 Rupture ; Dir). */
	SwingStart,
	/** Rempart lancé (Side 0 gauche / 1 droite ; From, To ; bFlag = compétence ; Radius > 0 si convergence). */
	RempartLaunch,
	/** Rempart qui percute une cible (From = pieds de la cible, Dir ; bFlag = lourd). */
	RempartHit,
	/** Onde au sol qui s'ouvre (From = centre, Radius, Duration, Ratio = fractures ; Name = étiquette). */
	Wave,
	/** Garde posée / refermée (Dir = face). */
	GuardOpen,
	GuardClose,
	/** Coup encaissé en garde (bFlag = parade parfaite ; Ratio = stock / plafond). */
	GuardHit,
	/** Armure gagnée en garde (Ratio = armure totale gagnée). */
	GuardArmor,
	/** Lancer des Remparts impériaux (bFlag = Riposte de faille ; Ratio = stock emporté ; Step = 0 relancé par le joueur, -1 en fin de garde). */
	SkillThrow,
	/** Sursaut de garde (Unique) : From, Radius. */
	GuardBurst,
	/** Bélier : départ (Dir ; bFlag = blindé), touche (From = pieds de la cible), fin. */
	RamStart,
	RamHit,
	RamEnd,
	/** Mur d'acier : début, seuil min atteint, charge pleine, annulé. */
	ChargeStart,
	ChargeReady,
	ChargeFull,
	/** Battement de la charge, tous les 12 ticks (Ratio 0..1) ; à pleine charge, ChargeFull le remplace sur son tick. */
	ChargePulse,
	ChargeCancel,
	/** Poussée des remparts (Dir, Radius = portée, HalfAngleDeg, Ratio = charge). */
	Push,
	/** Bond du bélier (Dir). */
	Leap,
	Jump,
	/** Chute du rempart : départ, réception (From = pieds, Radius), faille en ligne (From, Dir, Radius = longueur, Width ;
	 * bFlag = ancre), chute coupée avant le sol (dash, mort, relance). */
	PlungeStart,
	PlungeLand,
	PlungeLine,
	PlungeCancel,
	/**
	 * Ultime : préparation (From, Dir, Radius = rayon à venir), Citadelle (From, Radius, Dir), attraction (légendaire,
	 * Radius = rayon attiré), ultime coupé avant sa vague (mort, relance). Bastion : un BastionRaise par mur (Step = rang,
	 * From = pied du mur au sol, Dir = sa face, Radius = largeur, Width = épaisseur, Duration), puis un seul BastionFall.
	 */
	UltWindup,
	UltRelease,
	CitadelPull,
	UltCancel,
	BastionRaise,
	BastionFall,
	/** Coup ou charge coupé avant sa fin (animation à arrêter). */
	AttackCancelled,
	/** Coup de face encaissé par le Mur d'acier (Dir = vers l'attaquant) : éclat violet sur les remparts. */
	FrontBlock,
	/** Annonce d'enchaînement (`combo_cue` : ram_armed, charged_rupture, riposte, armored_ram, perfect_guard, rupture_anchor, plunge_followup, bastion). */
	ComboCue,
	/** Son (Name = événement de audio.json, From = position). */
	Sound,
};

struct BESTSLAYER_API FBSBrecheEventData
{
	EBSBrecheEvent Type = EBSBrecheEvent::SwingStart;
	int32 Step = -1;
	int32 Side = -1;
	FVector Dir = FVector(1, 0, 0);
	FVector From = FVector(0, 0, 0);
	FVector To = FVector(0, 0, 0);
	float Radius = 0.f;
	float Duration = 0.f;
	float Ratio = 0.f;
	/** Largeur totale (m) et demi-angle (degrés) de la zone, pour la dessiner sans recopier les réglages. */
	float Width = 0.f;
	float HalfAngleDeg = 0.f;
	bool bFlag = false;
	FString Name;
};

/** Un rempart (Side 0 = RempartL, 1 = RempartR) : position du monde pour le rendu (en main, en vol ou au retour). */
struct BESTSLAYER_API FBSRempartPose
{
	FVector Position = FVector(0, 0, 0);
	bool bInFlight = false;
	/** Degrés de lacet ajoutés à celui du corps : en vol `sin(progress × π) × ±0,28 rad` ; en main, ouverture du bouclier. */
	float SpinDeg = 0.f;
};

/** Monde de Brèche : une cible qui est aussi un mur (cube du Grand Recycleur) ne se cache pas elle-même. */
class BESTSLAYER_API IBSBrecheWorld : public IBSHeroWorld
{
public:
	/**
	 * Vrai si rien, à part la cible, ne coupe la ligne de A à B. Écart voulu avec Godot (choix de Juan David, 2026-12-22) :
	 * `_clear_to_enemy` y butait sur le cube visé, que les remparts n'abîmaient jamais.
	 */
	virtual bool HasClearLineTo(const FVector& A, const FVector& B, uint64 /*TargetId*/) const { return HasClearLine(A, B); }
};

class BESTSLAYER_API FBSBrecheKit
{
public:
	static constexpr float TickSeconds = 1.f / 60.f;

	/** Réglages, catalogue de stats (`stats.json` aplati) et monde. Remet tout à zéro. */
	void Configure(const FBSBrecheConfig& InConfig, const FBSFlatJson& StatsJson, IBSBrecheWorld* InWorld);
	const FBSBrecheConfig& GetConfig() const { return Config; }
	/** Duel : préparation d'ultime d'au moins MinS secondes, pour qu'un adversaire ait le temps de la voir. */
	void HoldUltWindup(float MinS) { Config.UltWindup = FMath::Max(Config.UltWindup, MinS); }
	/**
	 * Réapparition : PV pleins, garde, volées, ondes et Bastion effacés ; la jauge et les objets sont gardés. Les états
	 * ouverts sont refermés par leurs événements de fin (au tick suivant). Demandée pendant un tick, elle attend sa fin.
	 * InvulnerabilityS : protection à l'arrivée ; HealthRatio : part des PV max (`hero_life.gd > respawn`).
	 */
	void Reset(float InvulnerabilityS = 0.f, float HealthRatio = 1.f);
	/** Face de départ (apparition, réapparition) : sans elle, le corps pivoterait vers +X. */
	void SetFacing(const FVector& Dir);

	void Tick(const FBSBrecheTickInput& In);
	const TArray<FBSBrecheEventData>& GetEvents() const { return Events; }
	const FBSCombatMoveOutput& GetMove() const { return Move; }
	/** Ressenti cumulé du tick : arrêt sur image le plus long, secousse additionnée, kick le plus fort. */
	const FBSHitFeedback& GetFeedback() const { return Feedback; }
	/** Sens du kick de caméra du dernier coup porté : du héros vers la cible. */
	FVector GetKickDir() const { return KickDir; }
	/** Cibles que l'arrêt sur image du tick fige avec le héros (`impact_feel`) ; la Poussée et la chute ne figent que lui. */
	const TArray<uint64>& GetFreezeTargets() const { return FreezeTargets; }

	/**
	 * Coup d'un ennemi (`hero_hurt.gd > on_damage`) : garde (× guard_damage_mult, stock, parade, armure gagnée, sans
	 * réaction), Mur d'acier de face (× (1 − front_block), sans réaction), super-armure, invulnérabilités du kit.
	 */
	FBSHeroHurtResult ReceiveHit(const FBSHeroIncomingHit& Hit);

	/** Prend tout de suite ce que ReceiveHit a produit hors tick, au lieu d'attendre le tick suivant. */
	void TakePending(TArray<FBSBrecheEventData>& OutEvents, FBSHitFeedback& OutFeedback);

	// --- Augments et objets ---
	/** Stats d'un objet (`loot_items.json > items[i].stats` aplati) : couches de `stats.json > item_stat_map`. */
	int32 ApplyItemStats(const FBSFlatJson& StatsJson, const TArray<FString>& Keys, const TArray<float>& Values,
		const FString& Source);
	/** Un seul modificateur (carte, niveau, pacte) ; faux si la stat est inconnue. Retiré par RemoveItem. */
	bool AddStatModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& Source);
	void RemoveItem(const FString& Source);
	/** Effet spécial d'objet (`special` : citadel_gravity, unique_guard_burst) ; Count ≤ 0 le retire. */
	void SetSpecial(const FString& Special, int32 Count);
	int32 SpecialCount(const FString& Special) const;

	// --- Formules pures (`hero_kit.gd`), testées à part ---
	/** Passif Acier résonant : bonus de dégâts = min(max(bonus, 0) × par point × échelle, plafond × échelle). */
	static float ArmorPower(float ArmorBonus, float PerPoint, float Cap, float Scale);
	/** Armure gagnée en garde : niveau ≤ 0 → inchangée, sinon max(actuelle, min(actuelle + pas × niveau, plafond × niveau)). */
	static float GuardArmorAfter(float Current, float Step, float Cap, float Level);
	/** Parade : fenêtre > 0, coup franc et 0 ≤ écoulé ≤ fenêtre. */
	static bool IsPerfectGuard(float Elapsed, float Window, bool bSoft);
	/**
	 * Coop, héros d'un invité : temps (s) entre l'arrivée de sa garde chez l'hôte et le coup tel que lui le voit, en plus de ce que
	 * mesure l'horloge du kit. La garde parfaite garde ainsi la même fenêtre qu'en solo. 0 ailleurs.
	 */
	void SetGuardLead(float Seconds) { GuardLeadS = Seconds; }
	/** Charge : −1 sous le minimum, sinon (ticks − min) / (plein − min) borné à [0 ; 1]. */
	static float ChargeRatio(int32 Ticks, int32 MinTicks, int32 FullTicks);
	/** Mur d'acier : 1 − blocage si la source est dans le demi-angle devant, sinon 1 (dégénéré → 1). */
	static float FrontBlockMultiplier(const FVector& Pos, const FVector& Facing, const FVector& From, float HalfAngleDeg, float Block);

	// --- Lecture (HUD, animation, tests) ---
	const FBSHeroBody& GetBody() const { return Body; }
	FBSHeroBody& GetBody() { return Body; }
	/** Recharge complète de la compétence, objets compris (s). */
	float SkillCooldownTotal() const;
	const FBSHeroStats& GetStats() const { return Stats; }
	FBSHeroStats& GetStats() { return Stats; }
	const FBSUltimateGauge& GetGauge() const { return Gauge; }
	FBSUltimateGauge& GetGauge() { return Gauge; }
	bool IsAttacking() const { return bAttacking; }
	/** Un coup du combo peut partir à ce tick sans nouveau clic : la visée aimantée doit être à jour. */
	bool WantsSwingAim() const { return bAttacking || bAttackBuffered || bCharging || Body.Reflex.IsHeld(EBSHeroAction::Attack); }
	int32 ComboStep() const { return Step; }
	int32 ComboWindowLeft() const { return Runner.ComboWindowLeft; }
	const FBSAttackRunner& GetRunner() const { return Runner; }
	bool IsGuarding() const { return GuardLeft > 0.f; }
	float GuardLeftSeconds() const { return GuardLeft; }
	float StoredImpact() const { return Stock; }
	float StockCap() const;
	float GuardArmor() const { return GuardArmorValue; }
	/** Partie reprise : armure gagnée en garde. */
	void RestoreGuardArmor(float Value) { SetGuardArmor(Value); }
	bool IsCharging() const { return bCharging; }
	/** Fin de partie, cartes ouvertes : la charge tombe sans Poussée des remparts. */
	void AbandonCharge() { CancelCharge(); }
	/** Ratio de charge du Mur d'acier (−1 sous le minimum). */
	float CurrentChargeRatio() const { return bCharging ? ChargeRatio(ChargeTicks, Config.ChargeMinTicks, Config.ChargeFullTicks) : -1.f; }
	bool IsRamming() const { return Body.IsDashing(); }
	bool IsRamArmed() const { return bRamArmed; }
	bool IsPlunging() const { return bPlunging; }
	int32 RecoverLeft() const { return PlungeRecover; }
	/** Ce que les règles d'un duel (PvP) ont besoin de savoir ; From et HeroPosition en mètres. */
	void DescribeDuel(const FVector& From, const FVector& HeroPosition, FBSHeroDuelState& Out) const;
	bool IsCastingUltimate() const { return UltWindupLeft >= 0; }
	/** Fin de partie : coup, garde, bélier, charge et ultime s'arrêtent sans porter. */
	void StandDown();
	/** Une onde de duel ouvre sa garde et son bélier : le stock est perdu, rien ne part. */
	void BreakGuard();
	int32 BastionWalls() const { return Bastion.Num(); }
	int32 ActiveVolleys() const { return Volleys.Num(); }
	int32 ActiveWaves() const { return Waves.Num(); }
	/** Bonus de dégâts du passif (0,4 au plafond) : armure actuelle − armure de base du héros. */
	float ArmorPowerBonus() const;
	/** Facteur de dégâts des coups du héros (`_hero_opts > damage_stat`) : damage_mult × (1 + passif) × esquive lue. */
	float DamageStat() const;
	/** Coup d'un effet d'objet déjà porté : il charge l'ultime comme les autres coups du héros. */
	void CreditItemHit(const FString& Tag, bool bKilled);
	/** Remparts devant (garde ou Mur d'acier) plutôt qu'aux épaules. */
	bool HoldsGuardPose() const { return GuardLeft > 0.f || bCharging; }
	/**
	 * Pose d'un rempart (Side 0 ou 1) pour le rendu, depuis la position et la face du héros. Alpha : avancée entre le tick
	 * précédent (0) et le dernier (1), pour un mouvement continu au-delà de 60 images par seconde.
	 */
	FBSRempartPose RempartPose(int32 Side, const FVector& HeroFeet, const FVector& BodyForward, float Alpha) const;
	FBSRempartPose RempartPose(int32 Side, const FVector& HeroFeet) const
	{
		return RempartPose(Side, HeroFeet, FacingDir, 1.f);
	}
	FVector Facing() const { return FacingDir; }
	FVector AttackDir() const { return AttackDirection; }
	double Clock() const { return ClockSeconds; }

private:
	/** Impact d'un coup du kit (`impact` des dictionnaires Godot). */
	struct FImpact
	{
		float Damage = 0.f;
		float Knockback = 0.f;
		FString Tag;
		bool bSkill = false;
		bool bArea = false;
		bool bConvergence = false;
		float ConvergenceDistance = 0.f;
		float Radius = 0.f;
		bool bPierce = false;
		float StunS = 0.f;
		/** Pas de critique (zones du plongeon, Poussée). */
		bool bNoCrit = false;
		/** Type « physique » (soumis à l'armure) au lieu de « faille ». */
		bool bPhysical = false;
		/** Numéro de la frappe qui l'a lancé (FBSKitHit::Blow : combo, course du bélier, 0 pour le reste), et sa Trempe : le rempart touche plus tard. */
		int32 Swing = 0;
		bool bTemper = false;
	};
	struct FRegistry
	{
		TArray<uint64> Ids;
		bool Has(uint64 Id) const { return Ids.Contains(Id); }
	};
	struct FPath
	{
		int32 Side = 0;
		FVector Start = FVector(0, 0, 0);
		FVector End = FVector(0, 0, 0);
		FVector Previous = FVector(0, 0, 0);
		int32 Registry = -1;
	};
	struct FVolley
	{
		TArray<FPath> Paths;
		float Elapsed = 0.f;
		int32 Registry = -1;
		FImpact Impact;
		FVector Center = FVector(0, 0, 0);
	};
	struct FWave
	{
		FVector Center = FVector(0, 0, 0);
		float Radius = 0.f;
		float Duration = 0.f;
		float Elapsed = 0.f;
		FImpact Impact;
		int32 Registry = -1;
	};
	struct FBastionWall
	{
		FVector Center = FVector(0, 0, 0);
		FVector Dir = FVector(1, 0, 0);
	};
	enum class EFeel : uint8 { Hit, Heavy, Temper, Ultimate };

	void ResetNow(bool bKeepTickEvents);
	void TickInner(const FBSBrecheTickInput& In);
	void UpdateFacing(const FBSBrecheTickInput& In);
	/** Volées, ondes et Bastion effacés (mort) ; attend la fin du tick si un tick est en cours. */
	void ClearEffects();
	FBSBrecheEventData& Emit(EBSBrecheEvent Type);
	/** Ressenti du tick en cours, ou en attente du prochain hors tick (coup reçu). */
	FBSHitFeedback& FeelTarget();
	void EmitSound(const FString& Key, const FString& Fallback, const FVector& At);
	void Cue(const TCHAR* Name);
	int32 NewRegistry();
	float StatOr(const TCHAR* Name, float Default) const;
	/** Corps à jour des stats d'objets : PV max (les PV suivent une hausse), armure, résistance au recul. */
	void SyncStats();

	// Combo et remparts
	/** En garde depuis assez longtemps : le clic jette les remparts (FBSBrecheConfig::ClickThrowsS). */
	bool ClickThrows() const;
	EBSPressAnswer AttackAnswer(const FBSBrecheTickInput& In) const;
	void RequestAttack(const FBSBrecheTickInput& In, FVector& V);
	void StartSwing(const FBSBrecheTickInput& In);
	void ProcessSwing(const FBSBrecheTickInput& In, FVector& V);
	void CancelAttack();
	void LaunchRemparts(const FVector& Dir, float Reach, int32 SideMask, const FImpact& Impact);
	/** Place d'un bouclier en main (`roster_animator.gd > _process`) : épaule, garde ou élan, à la pose lissée du tick. */
	FVector HeldPose(int32 Side, const FVector& HeroFeet, const FVector& BodyForward, float Alpha) const;
	void TickHeldWalls(float FlatSpeed);
	void TickVolleys();
	void StartWave(const FVector& Center, float Radius, float Duration, const FImpact& Impact, float Fractures, int32 Registry);
	void TickWaves();
	/** Une touche par registre ; renvoie vrai si la cible a pris des dégâts. */
	bool HitOnce(uint64 Id, int32 Registry, const FImpact& Impact, const FVector& Origin, bool bStruck);
	FBSKitHitResult KitHit(uint64 Id, const FImpact& Impact, const FVector& Origin);
	bool ClearToTarget(const FVector& Origin, uint64 Id) const;
	void ImpactFeel(EFeel Kind, uint64 Id);

	// Garde et compétence
	void TrySkill(const FBSBrecheTickInput& In);
	void OpenGuard(float Seconds);
	void CloseGuard();
	void ThrowGuard(const FVector& Dir, bool bRecast);
	void StoreImpact(float Damage, bool bSoft, uint64 Attacker);
	void SetGuardArmor(float Value);

	// Bélier
	bool RamReady(bool bGrounded) const;
	void StartRam(const FBSBrecheTickInput& In);
	void RamSegment(const FVector& From, const FVector& To);
	void ExitRam(FVector& V);
	void EndRam(const FBSBrecheTickInput& In, FVector& V);

	// Mur d'acier
	void TickCharge(const FBSBrecheTickInput& In);
	void CancelCharge();
	void ReleasePush(float Ratio, const FBSBrecheTickInput& In);

	// Saut et chute
	bool CanJump(bool bGrounded) const;
	void DoJump(const FBSBrecheTickInput& In, FVector& V);
	void StartPlunge(const FBSBrecheTickInput& In, FVector& V);
	void LandPlunge(const FBSBrecheTickInput& In, FVector& V);

	// Ultime
	void TryUltimate(const FBSBrecheTickInput& In, FVector& V);
	void ReleaseUltimate(const FBSBrecheTickInput& In);
	void TickBastion();

	void Die();
	float MoveFactor() const;
	FVector AimFlat(const FBSBrecheTickInput& In) const;

	FBSBrecheConfig Config;
	IBSBrecheWorld* World = nullptr;
	FBSHeroBody Body;
	FBSHeroStats Stats;
	FBSUltimateGauge Gauge;
	FBSAttackRunner Runner;

	TArray<FBSBrecheEventData> Events;
	FBSCombatMoveOutput Move;
	FBSHitFeedback Feedback;
	/** Événements et ressenti produits hors tick (ReceiveHit) : ils sortent au tick suivant. */
	TArray<FBSBrecheEventData> PendingEvents;
	FBSHitFeedback PendingFeedback;
	bool bInTick = false;
	bool bResetPending = false;
	float ResetInvulnerabilityS = 0.f;
	float ResetHealthRatio = 1.f;
	TArray<uint64> FreezeTargets;
	bool bClearEffects = false;
	FVector KickDir = FVector(1, 0, 0);

	TArray<FString> SpecialNames;
	TArray<int32> SpecialCounts;

	double ClockSeconds = 0.0;
	FVector Position = FVector(0, 0, 0);
	FVector FacingDir = FVector(1, 0, 0);
	FVector AttackDirection = FVector(1, 0, 0);
	/** Direction 3D des remparts du combo (viseur) et face affichée du corps ce tick. */
	FVector StrikeDirection = FVector(1, 0, 0);
	FVector BodyDir = FVector(1, 0, 0);

	/** Boucliers en main (X = écart, Y = avance, Z = hauteur ; m avant stature), tick précédent et dernier ; élan du coup. */
	FVector HeldWall = FVector(BSBrecheConst::WallRestSide, -BSBrecheConst::WallRestBack, BSBrecheConst::WallHeight);
	FVector HeldWallBefore = HeldWall;
	float WallSwing = 0.f;
	double WallClock = 0.0;

	// Combo
	int32 Step = 0;
	bool bAttacking = false;
	bool bAttackBuffered = false;
	/** `_combo_hit_live` : le combo peut encore donner le Bond ; `_pending_combo_link == "plunge"` : fenêtre ouverte par la chute. */
	bool bComboHitLive = false;
	bool bPlungeLink = false;

	// Remparts et ondes
	TArray<FRegistry> Registries;
	TArray<FVolley> Volleys;
	TArray<FWave> Waves;
	double LastConvergenceAt = -100.0;
	FVector LastConvergencePoint = FVector(0, 0, 0);

	// Garde
	float GuardLeft = 0.f;
	float Stock = 0.f;
	double GuardPosedAt = -100.0;
	float GuardLeadS = 0.f;
	double RiposteUntil = -100.0;
	bool bGuardBurstUsed = false;
	float GuardArmorValue = 0.f;

	// Bélier
	FVector RamDir = FVector(1, 0, 0);
	FVector RamPrevious = FVector(0, 0, 0);
	bool bRamArmed = false;
	float RamStock = 0.f;
	TArray<uint64> RamHits;

	// Mur d'acier
	int32 HeldTicks = 0;
	/** Coup coupé par la charge, à reprendre si elle est relâchée trop tôt (−1 = aucun). */
	int32 ChargeLinkStep = -1;
	bool bHoldEligible = false;
	bool bCharging = false;
	int32 ChargeTicks = 0;
	int32 RuptureTicks = 0;

	// Chute, récupération
	bool bPlunging = false;
	FVector PlungeDir = FVector(1, 0, 0);
	bool bHasAnchor = false;
	FVector Anchor = FVector(0, 0, 0);
	int32 PlungeRecover = 0;

	// Ultime : -1 = rien ; sinon ticks de préparation restants (relâché quand il passe sous 0)
	int32 UltWindupLeft = -1;
	int32 KitInvulnTicks = 0;
	bool bCitadelPending = false;
	double CitadelReleaseAt = 0.0;
	FVector CitadelCenter = FVector(0, 0, 0);
	float CitadelRadius = 0.f;
	float CitadelDamage = 0.f;
	TArray<FBastionWall> Bastion;
	float BastionLeft = 0.f;
};
