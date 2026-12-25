#pragma once

#include "CoreMinimal.h"
#include "Combat/BSAttackRunner.h"
#include "Combat/BSCombatConfig.h"
#include "Combat/BSDashModel.h"
#include "Hero/Common/BSHeroHurtHooks.h"
#include "Hero/Common/BSHeroDuelState.h"
#include "Hero/Common/BSHeroReflex.h"

/**
 * Combat du Fantassin en logique pure (GDD Combat F3 à F7, Contrôleur du héros règle 3 et F4, Héros & compétences),
 * porté de `player.gd`, `hero_tick.gd`, `hero_attack.gd`, `hero_rush.gd`, `hero_plunge.gd` et `hero_moves.gd`.
 *
 * Un appel de Tick = un tick de simulation à 60 Hz. Le simulateur ne connaît ni le monde ni les ennemis :
 * il dit QUAND et OÙ frapper (événements), le composant Unreal cherche les cibles et lui rend les touches
 * (RegisterTarget, ReportHits). Les dégâts restent décidés par la cible (IBSHittable), comme `Combat.hit` dans Godot.
 *
 * États (un seul à la fois) et transitions :
 * | État            | Entrée                                                   | Sortie                                          |
 * |-----------------|----------------------------------------------------------|-------------------------------------------------|
 * | Libre           | —                                                        | clic → Coup ; dash → Dash ; saut + clic → Plongée |
 * | Coup (combo)    | clic au sol (coups 1, 2, finisher, Moulinet)             | fin des phases → Libre ; dash → Dash (combo gardé) |
 * | Dash            | touche de dash, recharge finie                           | fin des ticks → Libre ; clic → Percée ; saut     |
 * | Percée          | clic pendant le dash ou juste après                      | fin de la ruée → Récupération de percée          |
 * | Récup. percée   | fin de la ruée                                           | fin → Libre (coup 2 prêt si la percée a touché)  |
 * | Plongée         | clic en l'air (≥ 4 ticks)                                | sol → Récupération de plongée                    |
 * | Récup. plongée  | réception                                                | fin → Libre (finisher prêt si elle a touché)     |
 * | Charge          | clic maintenu au sol                                     | relâché → Estoc chargé ; dash, saut, coup reçu → Libre |
 * | Estoc chargé    | charge relâchée après le seuil                           | fin de la ruée → récupération ; dash → Dash      |
 *
 * La lame boomerang, l'Emprise et la Tempête dévorante sont dans FBSFantassinKit, qui ouvre ici la Tranche de retour
 * (OpenReturnCut), le rattrapage en dash (OpenDashCatch) et tient la préparation de l'ultime (BeginUltimateWindup).
 * Écart assumé avec Godot : un coup reçu pendant l'Estoc chargé arrête la ruée (Godot la laissait finir sans la frappe).
 * Pas de PvP ici.
 */

/** Entrées d'un tick. Mètres et m/s, Z en haut, lacet Unreal en degrés. */
struct BESTSLAYER_API FBSCombatTickInput
{
	bool bAttackPressed = false;
	/** Clic gardé enfoncé (Estoc chargé). */
	bool bAttackHeld = false;
	bool bDashPressed = false;
	bool bJumpPressed = false;
	/** Direction voulue à plat (longueur ≤ 1), déjà relative à la caméra. */
	FVector MoveDir = FVector(0, 0, 0);
	/** Lacet visé (centre de l'écran), sans aimant : percée hors dash, plongée (`aim_forward` côté Godot). */
	float AimYawDeg = 0.f;
	/** Lacet des coups du combo, aimanté par BSHitGeometry::MeleeSnapYaw (`hero_attack.gd > melee_yaw`). */
	float SwingYawDeg = 0.f;
	bool bHasSwingYaw = false;
	/** Tangage visé (degrés, positif = vers le haut) : les coups au corps à corps s'inclinent vers le viseur. */
	float AimPitchDeg = 0.f;
	bool bGrounded = true;
	/** Où regarde le corps affiché, qui tourne avec un léger retard : dash sans direction. Nul : le lacet du modèle pur. */
	FVector BodyDir = FVector(0, 0, 0);
	/** Position des pieds (m). */
	FVector Position = FVector(0, 0, 0);
	/** Vitesse actuelle (m/s), celle que le mouvement du personnage a réellement gardée. */
	FVector Velocity = FVector(0, 0, 0);
	/** Place libre jusqu'à la cible dans l'axe du coup (m), murs et vide compris ; négative = pas de cible, aucun pas imposé. */
	float StepRoomM = -1.f;
};

/** Ce que le corps doit faire à ce tick. */
struct BESTSLAYER_API FBSCombatMoveOutput
{
	/** Vitesse voulue (m/s). Z n'est imposée que si bOverrideZ (sinon la gravité du personnage s'applique). */
	FVector Velocity = FVector(0, 0, 0);
	bool bOverrideZ = false;
	/** Un saut part à ce tick (Velocity.Z = vitesse de saut). */
	bool bJumped = false;
};

enum class EBSCombatEvent : uint8
{
	/** Départ d'un coup du combo (Step, bFinisher, bMoulinet, Dir). */
	SwingStart,
	/** Tick actif d'un coup : chercher les cibles (ActiveIndex sur ActiveCount, Dir = axe du secteur, HalfAngleDeg, Reach). */
	SwingActive,
	/** Fin d'un coup du combo. */
	SwingEnd,
	DashStart,
	DashEnd,
	/** Percée ou Estoc chargé (bCharge) : départ (Dir, Reach = longueur de la ruée, Ratio = part de charge). */
	LungeStart,
	/** Percée : segment balayé à ce tick (From, To, Reach = rayon). */
	LungeSweep,
	LungeEnd,
	/** Estoc plongeant : départ de la suspension. */
	PlungeStart,
	/** Fin de la suspension : chute. */
	PlungeDive,
	/** Réception : From = pieds (centre de l'onde, rayon Reach), To = pointe de la lame (estoc, rayon d'estoc de la fiche). */
	PlungeLand,
	Jump,
	/** Une touche a ouvert un enchaînement (après percée : coup 2 ; après plongée : finisher). */
	FollowUpOpened,
	/** Coup ou percée coupé avant sa fin (dash, coup reçu, plongée, mort) : l'animation de coup doit s'arrêter. */
	AttackCancelled,
	/** Estoc chargé : le héros arme, puis la charge atteint son seuil, puis sa pleine puissance, ou se perd. */
	ChargeStart,
	ChargeReady,
	ChargeFull,
	ChargeCancel,
	/** Lame montante : chercher les cibles (Dir, HalfAngleDeg, Reach) ; bFinisher = enchaînée d'un finisher. */
	RisingSlash,
	/** La lame a été rattrapée en dash : le clic qui suit est le finisher. */
	DashCatch,
	/** Tranche de retour prête (la lame rappelée vient de revenir), puis dépensée par le coup qui part. */
	ReturnCutReady,
	ReturnCutSpent,
};

struct BESTSLAYER_API FBSCombatEventData
{
	EBSCombatEvent Type = EBSCombatEvent::SwingStart;
	int32 Step = -1;
	bool bFinisher = false;
	bool bMoulinet = false;
	int32 ActiveIndex = 0;
	int32 ActiveCount = 0;
	FVector Dir = FVector(1, 0, 0);
	FVector From = FVector(0, 0, 0);
	FVector To = FVector(0, 0, 0);
	float Reach = 0.f;
	float HalfAngleDeg = 0.f;
	/** Inclinaison du secteur vers le viseur (degrés, positif = vers le haut), autour de la poitrine. */
	float PitchDeg = 0.f;
	/** Disque autour du héros au lieu d'un secteur (Moulinet, cible collée). */
	bool bDisc = false;
	/** Ruée de l'Estoc chargé (et non percée du dash). */
	bool bCharge = false;
	/** Part de charge (0 à 1) de l'Estoc chargé. */
	float Ratio = 0.f;

	/** Premier tick actif du coup : ActiveIndex compte à partir de 1. À tester pour ce qui part une fois par coup (traînée, son). */
	bool IsFirstActive() const { return ActiveIndex == 1; }
};

/** Nature d'un coup, pour le paquet de dégâts et le rendu. */
enum class EBSHitTag : uint8 { Combo, Finisher, Moulinet, DashAttack, PlungeStab, PlungeWave,
	/** Estoc chargé, Lame montante, estoc dévorant (plongée qui arrache l'Emprise), lame, lame de l'ultime, éclat d'Emprise. */
	ChargeThrust, RisingSlash, Devour, Blade, BladeUlt, RustBurst };

/** Étiquettes Godot des coups du Fantassin (`damage_packet.gd > tag`) : jauge des boss, objets, relevé, mannequin du hub. */
namespace BSHeroTags
{
	BESTSLAYER_API const TCHAR* Name(EBSHitTag Tag);
	/** Nature du coup d'après son étiquette (Combo si elle n'est pas au Fantassin). */
	BESTSLAYER_API EBSHitTag FromName(const FString& Name);
}

/** Dégâts et recul d'un coup (m/s), avant la résolution par la cible. */
struct BESTSLAYER_API FBSHitSpec
{
	float Damage = 0.f;
	float Knockback = 0.f;
	EBSHitTag Tag = EBSHitTag::Combo;
	bool bArea = false;
	/** L'estoc et l'onde de la plongée ne font jamais de critique (`hero_plunge.gd`). */
	bool bCanCrit = true;
	/** Numéro de la frappe (FBSKitHit::Blow). */
	int32 Blow = 0;
};

/** Coup d'un ennemi sur le héros, en unités du simulateur (m, m/s). */
struct BESTSLAYER_API FBSIncomingHit
{
	/** Dégâts bruts, avant l'armure du héros. */
	float Damage = 0.f;
	/** Recul (m/s), loin de From. */
	float Knockback = 0.f;
	/** Origine du coup (m). */
	FVector From = FVector(0, 0, 0);
	/** Pieds du héros au moment du coup (m). */
	FVector HeroPosition = FVector(0, 0, 0);
	bool bPhysical = true;
	/** Le coup coupe une attaque en cours malgré la super-armure (boss, ennemi de la liste, source inconnue). */
	bool bInterrupts = true;
	/** Coup doux (brûlure continue, Coulée du Contremaître) : dégâts seuls, sans recul, interruption, gel, secousse
	 *  ni invulnérabilité après coup ; jamais une esquive lue (`hero_hurt.gd > on_damage`, `HeroKit.is_read_dodge`). */
	bool bSoft = false;
	/** Coup d'un héros adverse déjà jugé par la partie (FBSEnemyHitPacket::bDuel). */
	bool bDuel = false;
	float DuelBase = 0.f;
	int32 DuelStaggerTicks = 0;
};

/** Le coup vu après les modificateurs (IBSHeroHurtHook). À part de FBSHurtResult, que FBSHeroHurtResult complète déjà. */
struct BESTSLAYER_API FBSHookedHit
{
	/** Le coup a porté (ni esquivé, ni annulé par l'armure), même si un bouclier a tout absorbé (Taken = 0). */
	bool bLanded = false;
	/** Mort annulée par un modificateur : le coup s'arrête là, sans réaction. */
	bool bDeathPrevented = false;
	/** Dégâts après l'armure, avant les modificateurs : ce que l'ennemi reçoit en retour de son coup, comme dans Godot. */
	int32 AfterArmor = 0;
};

/** Ce que le coup reçu a produit (pour le rendu : éclair, son, gel, secousse). */
struct BESTSLAYER_API FBSHurtResult
{
	/** PV retirés (0 si esquivé ou mort). */
	int32 Taken = 0;
	/** Coup ignoré : dash, percée, invulnérabilité après un coup. */
	bool bEvaded = false;
	/** Esquive lue : coup traversé en dash (une fois par dash), dash rechargé tôt, prochain coup renforcé. */
	bool bReadDodge = false;
	/** Encaissé sous super-armure : dégâts sans recul ni interruption. */
	bool bKeptAttack = false;
	bool bStaggered = false;
	bool bDied = false;
	/** Le coup reçu a coupé une attaque ou un dash en cours (à signaler à l'animation). */
	bool bCancelledAttack = false;
	bool bCancelledDash = false;
	/** Coup doux encaissé (brûlure) : lueur orange côté rendu, sans réaction. */
	bool bSoft = false;
	int32 HitstopMs = 0;
	float Trauma = 0.f;
	/** Recul du coup (m/s, avant résistance, comme le signal « hurt » de Godot) ; 0 si le coup n'a pas repoussé le héros. */
	float Knockback = 0.f;
};

/** Origine d'une série de touches, pour choisir le palier de ressenti. */
enum class EBSHitSource : uint8 { Swing, Lunge, Plunge, Rising };

/** Ressenti d'une série de touches à ce tick (feedback.json). Tout à 0 si rien n'a touché. */
struct BESTSLAYER_API FBSHitFeedback
{
	int32 HitstopMs = 0;
	float Trauma = 0.f;
	float KickM = 0.f;
};

class BESTSLAYER_API FBSHeroCombat
{
public:
	/** Secousse de la réception de la plongée, touche ou non (`hero_plunge.gd > land`, codée en dur côté Godot). */
	static constexpr float PlungeLandTrauma = 0.6f;
	/** La percée est gardée en l'air si le héros décolle ; vitesse de sortie de ruée (× vitesse de course). */
	static constexpr float LungeExitSpeedFactor = 0.5f;
	/** Ticks d'envol avant qu'un clic devienne l'estoc plongeant (`hero_attack.gd`, codé en dur côté Godot). */
	static constexpr int32 PlungeAirborneTicks = 4;
	/** Ticks ajoutés à la récupération de la plongée pour garder le finisher ouvert (`hero_plunge.gd`). */
	static constexpr int32 PlungeFollowUpExtraTicks = 14;
	/** Bande verticale des coups au corps à corps autour des pieds (m) : `hit_query.gd > wedge` (hauteur 2,6 depuis −0,4). */
	static constexpr float SwingMinZ = -0.4f;
	static constexpr float SwingMaxZ = 2.2f;
	/** Hauteur des disques (Moulinet, cible collée, plongée) : `hit_query.gd > disc`. */
	static constexpr float DiscHeight = 2.4f;
	/** Hauteur de poitrine de la ruée (m) : `hero_rush.gd > process_strike`. */
	static constexpr float LungeChestHeight = 0.9f;
	/** Petit bond du héros blessé (m/s vers le haut) : `hero_hurt.gd > on_damage`, codé en dur côté Godot. */
	static constexpr float HurtHopSpeed = 3.f;
	/** Secousse quand la super-armure encaisse (× shake.hurt) : `hero_hurt.gd`, codé en dur côté Godot. */
	static constexpr float SuperArmorTraumaFactor = 0.5f;
	/** Freinage du héros mort (m/s²) : `hero_tick.gd`, codé en dur côté Godot. */
	static constexpr float DeathDecel = 20.f;

	void Configure(const FBSCombatConfig& InConfig);
	/**
	 * Change les réglages en pleine partie (cartes, objets) sans rien remettre à zéro : le coup en cours et les recharges
	 * restent. Une hausse des PV max ajoute les PV gagnés, une baisse les borne ; un mort le reste.
	 */
	void Retune(const FBSCombatConfig& InConfig);
	const FBSCombatConfig& GetConfig() const { return Config; }

	/** Avance d'un tick (1/60 s) ; remplit les événements et la sortie de mouvement. */
	void Tick(const FBSCombatTickInput& In);
	/**
	 * Le même tick en deux temps, pour un kit qui agit au milieu comme dans Godot (`hero_tick.gd` : entrées et clic, puis
	 * compétence et ultime, puis coup, ruée, dash et déplacement). Tick = BeginTick puis EndTick.
	 */
	void BeginTick(const FBSCombatTickInput& In);
	void EndTick(const FBSCombatTickInput& In);

	const TArray<FBSCombatEventData>& GetEvents() const { return Events; }
	const FBSCombatMoveOutput& GetMove() const { return Move; }

	/** Une touche par cible et par coup (registre remis à zéro à chaque coup). Vrai si la cible est nouvelle. */
	bool RegisterTarget(uint64 TargetId);

	/** Dégâts et recul du coup du combo ou de la percée en cours. */
	FBSHitSpec CurrentHit() const;
	FBSHitSpec PlungeStabHit() const;
	FBSHitSpec PlungeWaveHit() const;
	/** Lame montante de l'événement RisingSlash du tick. */
	FBSHitSpec RisingHit() const;

	/**
	 * Le composant rend les touches du tick. Ouvre les enchaînements (percée ou plongée qui touche) et renvoie
	 * le ressenti (arrêt sur image, trauma, kick) au palier du GDD : finisher > critique > coup ; percée = lourd.
	 */
	FBSHitFeedback ReportHits(EBSHitSource Source, int32 Count, bool bAnyCrit);

	/**
	 * Ressenti d'un tick où le coup n'a fait que renvoyer des orbes ennemies (`hero_attack.gd > deal_hits`,
	 * orb_count > 0 sans touche) : arrêt sur image et secousse au palier finisher ou coup, sans kick ni critique.
	 * Ne change rien à l'état du combo (un renvoi n'est pas une touche).
	 */
	FBSHitFeedback ReflectFeedback() const;

	/**
	 * Coup d'un ennemi (`hero_hurt.gd > on_damage`, hors objets et PvP) : esquivé pendant l'invulnérabilité, sinon
	 * armure (BSCombatMath::ResolveDamage), PV, puis soit super-armure (le coup en cours continue), soit recul,
	 * petit bond, étourdissement et attaque coupée. Le recul part au tick suivant.
	 */
	FBSHurtResult ReceiveHit(const FBSIncomingHit& Hit) { return ReceiveHitFrom(Hit, 0, false, nullptr); }
	/**
	 * Même coup, avec sa source pour les modificateurs : SourceId (même clé que les cibles, 0 = inconnu) et projectile.
	 * OutHook, s'il est donné, dit ce que les modificateurs ont fait du coup.
	 */
	FBSHurtResult ReceiveHitFrom(const FBSIncomingHit& Hit, uint64 SourceId, bool bFromProjectile, FBSHookedHit* OutHook);

	/**
	 * Branche un modificateur de coup reçu (objet, carte, augment : IBSHeroHurtHook), mêmes règles que FBSHeroBody. Sans
	 * modificateur, ReceiveHit ne change en rien. Il reste branché après une réapparition ; à retirer avant sa destruction.
	 */
	void AddHurtHook(IBSHeroHurtHook* Hook, int32 Order = 0) { HurtHooks.Add(Hook, Order); }
	void RemoveHurtHook(IBSHeroHurtHook* Hook) { HurtHooks.Remove(Hook); }
	/** À appeler depuis PreventHeroDeath : PV laissés (1 au moins) et invulnérabilité, qui ne raccourcit jamais celle en cours. */
	void SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds);
	/** Soin borné aux PV max ; renvoie le soin réel (0 pour un mort). */
	float Heal(float Amount);
	/** Partie reprise : PV exacts d'avant (1 au moins, sans dépasser le maximum) ; sans effet sur un mort. */
	void RestoreHealth(float Value) { if (!bDead) { Health = FMath::Clamp(Value, 1.f, FMath::Max(Config.MaxHealth, 1.f)); } }

	/** Super-armure : vrai si un coup de ce type d'ennemi coupe l'attaque (`hero_hurt.gd > keeps_attack`). */
	static bool Interrupts(const FBSCombatConfig& Config, const FString& EnemyId, bool bBoss);

	// --- Liens avec le kit du Fantassin (FBSFantassinKit) ---
	/** Tranche de retour : le coup qui part dans les Ticks ticks frappe Bonus plus fort (`hero_attack.gd > consume_return_cut`). */
	void OpenReturnCut(int32 Ticks, float Bonus);
	/** Le coup en cours porte la Tranche de retour (marques d'Emprise en plus, `_recall_rust_extra`). */
	bool IsReturnCutActive() const { return bReturnCut; }
	int32 ReturnCutLeft() const { return ReturnCutTicks; }
	/** Lame rattrapée en dash : le clic au sol dans les Ticks ticks est le finisher (`hero_rush.gd > try_dash_catch`). */
	void OpenDashCatch(int32 Ticks);
	/** Moulinet en cours, à ses ticks actifs ou LateTicks après : la compétence lance les lames en cercle. */
	bool IsSpinThrowOpen(int32 LateTicks) const;
	/** La charge se perd sans coup (compétence, ultime). */
	void CancelCharge();
	/** Perd la charge au prochain tick sans rien lancer (le jeu relâche le clic à la place du joueur) ; il faut rappuyer pour recharger. */
	void AbandonCharge() { bAbandonAsked = true; }
	/** Fin de partie : au prochain tick, tout coup, plongée, charge ou préparation d'ultime s'arrête sans porter. */
	void StandDown() { bStandDownAsked = true; }
	/** Préparation de l'ultime : coup et charge coupés, petit bond HopSpeed (m/s), invulnérable jusqu'à EndUltimateWindup. */
	void BeginUltimateWindup(float HopSpeed);
	/** Fin de la préparation ; invulnérable encore InvulnerableTicks ticks. */
	void EndUltimateWindup(int32 InvulnerableTicks);
	bool IsUltimateWindingUp() const { return bUltWindup; }
	/** Le corps se tourne net (lancer de la lame). */
	void FaceTowards(const FVector& Dir);

	/** Part de charge de l'Estoc (0 à 1), −1 hors charge ou sous le seuil. */
	float ChargeRatio() const;
	bool IsCharging() const { return bCharging; }

	/**
	 * Secteur où ce coup renvoie les orbes pendant ce tick (`hero_attack.gd > deal_hits`) : tout l'arc autour de l'axe
	 * du coup, à chaque tick actif, Moulinet compris. L'arc que la lame balaie ne compte que pour les ennemis.
	 * Portée de la lame et demi-angle de la fiche ; la marge du renvoi est ajoutée par BSHitGeometry::OrbWedgeHits.
	 */
	struct FOrbSector
	{
		FVector Dir = FVector(1, 0, 0);
		float Reach = 0.f;
		float HalfAngleDeg = 0.f;
	};
	/** Vrai si un coup d'épée est dans un tick actif depuis le dernier Tick ; remplit Out. */
	bool OrbSector(FOrbSector& Out) const;

	/** Portée de la lame (attack.range × sword_reach_mult). */
	float SwordReach() const { return Config.Range * Config.SwordReachMult; }

	/** Mémoire d'appui, chaleur et pas imposé, communs aux quatre héros. */
	FBSHeroReflex& GetReflex() { return Reflex; }
	const FBSHeroReflex& GetReflex() const { return Reflex; }
	/** Un clic gardé peut faire partir un coup à ce tick : la visée aimantée doit être à jour. */
	bool WantsSwingAim() const { return bAttacking || bAttackBuffered || bCharging || Reflex.IsHeld(EBSHeroAction::Attack); }
	/** Étourdi, en réception ou en ruée : l'appui gardé attend sans vieillir. */
	bool IsActionLocked() const { return StaggerTicks > 0 || bPlunging || PlungeRecover > 0 || StrikeTicksLeft > 0 || StrikeRecover > 0; }

	// --- Lecture (HUD, animation, tests) ---
	bool IsAttacking() const { return bAttacking; }
	bool IsDashing() const { return Dash.IsDashing(); }
	bool IsLunging() const { return StrikeTicksLeft > 0; }
	bool IsPlunging() const { return bPlunging; }
	/**
	 * Invulnérable : dash, début de la percée (toute la ruée après une esquive lue, ou sans réglage `invulnerable_ticks`), début d'un Estoc chargé armé par le rappel,
	 * préparation de l'ultime, juste après un coup reçu, mort. L'Estoc chargé, lui, reste un engagement.
	 */
	bool IsInvulnerable() const
	{
		return Dash.IsDashing() || (Special == ESpecial::Dash && Reflex.GuardsDashStrike(StrikeTicksLeft, Config.DashAttackStrikeTicks, bReadThisDash))
			|| (StrikeTicksLeft > 0 && LungeInvulnAbove >= 0 && StrikeTicksLeft > LungeInvulnAbove)
			|| bUltWindup || HurtTicks > 0 || bDead;
	}
	bool IsDead() const { return bDead; }
	/** Ce que les règles d'un duel ont besoin de savoir ; l'ultime vient de FBSFantassinKit::DescribeDuel. */
	void DescribeDuel(FBSHeroDuelState& Out) const;
	/** Retire la protection en cours (réapparition rompue par une attaque, PvP). */
	void ClearIframes() { HurtTicks = 0; }
	/** Part des soins reçus (blessure entre héros, PvP) ; 1 = tout. */
	void SetHealMult(float Value) { HealMult = FMath::Max(Value, 0.f); }
	/** Ticks d'invulnérabilité restants après un coup reçu (clignotement du corps, `hero_tick.gd`). */
	int32 HurtIframesLeft() const { return HurtTicks; }
	/** Coup renforcé par une esquive lue (bonus de dégâts read_dodge.damage_bonus). */
	bool IsEmpowered() const { return ReadTicks > 0; }
	/** Multiplicateur de dégâts du prochain coup (1 + bonus si renforcé). */
	float EmpoweredDamageFactor() const { return IsEmpowered() ? 1.f + Config.ReadDamageBonus : 1.f; }
	/** Le coup renforcé a touché : le bonus tombe au tick suivant (`hero_hurt.gd > spend_read_dodge`). */
	void SpendEmpowered() { if (ReadTicks > 0) { bReadSpent = true; } }
	/** Vrai tant que le coup renforcé n'a encore touché personne (étincelles or sur la première cible seulement). */
	bool IsEmpoweredUnspent() const { return ReadTicks > 0 && !bReadSpent; }
	bool IsStaggered() const { return StaggerTicks > 0; }
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return Config.MaxHealth; }
	int32 ComboStep() const { return ComboStepIndex; }
	bool IsFinisher() const;
	bool IsMoulinet() const { return bMoulinet; }
	int32 ComboWindowLeft() const { return Runner.ComboWindowLeft; }
	const FBSAttackRunner& GetRunner() const { return Runner; }
	const FBSDashModel& GetDash() const { return Dash; }
	/** Dash modifiable : recharge rendue ou raccourcie par un objet. */
	FBSDashModel& GetDash() { return Dash; }
	float DashCooldownRatio() const { return Dash.CooldownRatio(); }
	int32 PlungeRecoverLeft() const { return PlungeRecover; }
	int32 StrikeRecoverLeft() const { return StrikeRecover; }
	FVector AttackDir() const { return AttackDirection; }
	FVector Facing() const { return FacingDir; }
	/** Prochain coup du combo si le joueur clique maintenant (curseur de visée). */
	int32 NextStepPreview() const;

	/** Réapparition : tout est remis à zéro ; HealthRatio = part des PV max (1 PV au moins), protection en secondes. */
	void Reset(float HealthRatio = 1.f, float InvulnerabilitySeconds = 0.f);

private:
	enum class ESpecial : uint8 { None, Dash, Charge };

	/** Réglages de la ruée en cours : percée (fiche) ou Estoc chargé (selon la charge). */
	struct FLunge
	{
		float Damage = 0.f;
		float Knockback = 0.f;
		float Speed = 0.f;
		float HitRadius = 0.f;
		int32 RecoverTicks = 0;
	};

	void ApplyTuning(const FBSCombatConfig& InConfig);
	void Emit(EBSCombatEvent Type);
	FBSCombatEventData& EmitData(EBSCombatEvent Type);

	void RunActions(const FBSCombatTickInput& In);
	EBSPressAnswer AttackAnswer(const FBSCombatTickInput& In) const;
	void RequestAttack(const FBSCombatTickInput& In);
	void StartSwing(const FBSCombatTickInput& In);
	void ProcessSwing(const FBSCombatTickInput& In);
	void CancelAttack();
	void ClearComboFlags() { bComboHitLive = false; bPauseReady = false; }
	bool PauseFinisherReady() const;

	void StartDash(const FBSCombatTickInput& In);
	void ProcessDash(const FBSCombatTickInput& In);
	void EndDash();
	bool DashReady(bool bGrounded) const;

	void StartDashAttack(const FBSCombatTickInput& In);
	void StartLunge(const FVector& Dir, ESpecial Kind, const FLunge& Spec, int32 Ticks, float Ratio);
	void ConsumeReturnCut();
	float ReturnCutDamage() const { return bReturnCut ? ReturnCutBonus * ReturnCutMult : 0.f; }

	void TickCharge(const FBSCombatTickInput& In);
	bool CanStartCharge(bool bGrounded) const;
	void ReleaseCharge(const FBSCombatTickInput& In);
	/** Saut depuis le sol : Lame montante si un coup vient d'ouvrir l'enchaînement (`hero_moves.gd > on_jump`). */
	void TryRisingSlash(const FBSCombatTickInput& In);
	void ProcessStrike(const FBSCombatTickInput& In);
	void ProcessStrikeRecover(const FBSCombatTickInput& In);

	void StartPlunge(const FBSCombatTickInput& In);
	void LandPlunge(const FBSCombatTickInput& In);

	void ProcessMovement(const FBSCombatTickInput& In, bool bJumpPressed);
	bool CanJump(bool bGrounded) const;

	FBSCombatConfig Config;
	FBSAttackRunner Runner;
	FBSDashModel Dash;
	FBSHeroReflex Reflex;

	TArray<FBSCombatEventData> Events;
	FBSCombatMoveOutput Move;
	TSet<uint64> SwingHits;

	int32 ComboStepIndex = 0;
	bool bAttacking = false;
	bool bAttackBuffered = false;
	bool bComboHitLive = false;
	bool bPauseReady = false;
	bool bMoulinet = false;
	/** Le coup d'épée est dans un tick actif (remis à faux à chaque tick). */
	bool bSwingActive = false;
	ESpecial Special = ESpecial::None;
	int32 IdleTicks = 999;

	FVector AttackDirection = FVector(1, 0, 0);
	FVector FacingDir = FVector(1, 0, 0);

	int32 TicksSinceDash = 999;
	int32 DashBuffer = 0;
	int32 JumpBuffer = 0;

	int32 StrikeTicksLeft = 0;
	int32 StrikeRecover = 0;
	bool bStrikeConnected = false;
	FLunge Lunge;
	/** Estoc armé : invulnérable tant qu'il reste plus de ticks de ruée que ce nombre ; −1 = non. */
	int32 LungeInvulnAbove = -1;
	float HealMult = 1.f;

	bool bCharging = false;
	/** Le kit a tourné le héros pendant ce tick (lancer) : la course ne l'écrase pas. */
	bool bFacingSet = false;
	int32 ChargeTicks = 0;
	int32 HoldTicks = 0;
	/** Coup du combo coupé par la charge, à reprendre si elle est relâchée trop tôt ; −1 = le combo repart du début. */
	int32 ChargeLinkStep = -1;
	bool bHoldEligible = false;
	/** Le coup du combo en cours a touché (Lame montante enchaînée d'un finisher). */
	bool bSwingLanded = false;
	/** Enchaînement ouvert par une ruée ou une plongée : le saut n'y déclenche pas la Lame montante. */
	bool bPendingLink = false;
	float RisingMult = 1.f;

	int32 ReturnCutTicks = 0;
	float ReturnCutBonus = 0.f;
	float ReturnCutMult = 1.f;
	bool bReturnCut = false;
	int32 DashCatchTicks = 0;
	bool bUltWindup = false;
	bool bAbandonAsked = false;
	bool bStandDownAsked = false;
	bool bTickSkipped = false;

	bool bPlunging = false;
	int32 PlungeWindup = 0;
	int32 PlungeRecover = 0;
	FVector PlungeDir = FVector(1, 0, 0);

	int32 TicksSinceFloor = 0;
	bool bJumpedSinceFloor = false;

	float Health = 0.f;
	bool bDead = false;
	int32 HurtTicks = 0;
	/** Modificateurs de coup reçu ; gardés par Reset. */
	FBSHeroHurtHooks HurtHooks;
	int32 StaggerTicks = 0;
	bool bKnockPending = false;
	bool bKnockHasDir = false;
	FVector KnockVelocity = FVector(0, 0, 0);
	float AimPitch = 0.f;
	bool bReadThisDash = false;
	int32 ReadTicks = 0;
	bool bReadSpent = false;
};
