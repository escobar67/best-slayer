#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSLateAttack.h"

/**
 * Bestiaire d'Unreal : Arpenteur, Bourdon et Glaneur, en LOGIQUE PURE (sans acteur ni monde). Chacun retourne une habitude
 * du joueur contre lui : esquiver sans regarder où, frapper sans s'arrêter, tuer sans regarder où.
 * Réglages : enemies.json > types > <id> > moves (fichier reglages/). Sans ces blocs, ces types n'existent pas.
 * Unités : cm, cm/s, s ; reculs en m/s comme les JSON.
 */
enum class EBSBestiaryAttack : uint8
{
	None,
	/** Arpenteur : l'entaille suit le tracé de la dernière esquive d'un héros. */
	Trace,
	/** Arpenteur : une entaille droite vers le héros qui n'esquive plus. */
	Point,
	/** Bourdon : coup de cloche à bout portant. */
	Swing,
	/** Bourdon : la note de trop. */
	Overload,
	/** Glaneur : coup de croc. */
	Hook,
	/** Glaneur : il déverse sa hotte. */
	Dump,
	KindCount
};

/** Un coup : durées, forme, force. La forme annoncée est celle qui blesse. */
struct BESTSLAYER_API FBSBestiaryMove
{
	float Windup = 0.8f;
	/** Part de la préparation pendant laquelle il tourne encore avec le héros. */
	float LockShare = 0.6f;
	float Active = 0.15f;
	float Recover = 0.8f;
	float RangeMax = 300.f;
	float Near = 0.f;
	float Far = 300.f;
	/** Demi-angle positif : arc de cercle devant lui ; nul : couloir de demi-largeur HalfWidth. */
	float HalfAngle = 0.f;
	float HalfWidth = 50.f;
	float DamageMult = 1.f;
	float KnockbackMS = 7.f;
	/** Part des PV max prise aux autres ennemis dans la zone, et leur étourdissement ; nuls : il ne blesse que les héros. */
	float FoeShare = 0.f;
	float FoeStunS = 0.f;

	template <typename FGetter>
	static FBSBestiaryMove FromData(FGetter&& Get, const TCHAR* Name)
	{
		const FString Root = FString(TEXT("moves.")) + Name + TEXT(".");
		const auto Num = [&Get, &Root](const TCHAR* Key, float Default) { return Get(*(Root + Key), Default); };
		FBSBestiaryMove M;
		M.Windup = Num(TEXT("windup"), 0.8f);
		M.LockShare = Num(TEXT("lock_share"), 0.6f);
		M.Active = Num(TEXT("active"), 0.15f);
		M.Recover = Num(TEXT("recover"), 0.8f);
		M.RangeMax = Num(TEXT("range"), 3.f) * 100.f;
		M.Near = Num(TEXT("near"), 0.f) * 100.f;
		M.Far = Num(TEXT("far"), 3.f) * 100.f;
		M.HalfAngle = Num(TEXT("half_angle"), 0.f);
		M.HalfWidth = Num(TEXT("width"), 1.f) * 50.f;
		M.DamageMult = Num(TEXT("damage_mult"), 1.f);
		M.KnockbackMS = Num(TEXT("knockback"), 7.f);
		M.FoeShare = Num(TEXT("foe_share"), 0.f);
		M.FoeStunS = Num(TEXT("foe_stun"), 0.f);
		return M;
	}

	FBSAttackZone Zone(const FVector& Feet, const FVector& Dir) const
	{
		return HalfAngle > 0.f ? FBSAttackZone::Arc(Feet, Dir, Near, Far, HalfAngle) : FBSAttackZone::Strip(Feet, Dir, Near, Far, HalfWidth);
	}
};

/** Déroulé commun : marcher, préparer, frapper, récupérer. Chaque type choisit son coup et sa marche. */
class BESTSLAYER_API FBSBestiaryBrain : public FBSEnemyBrain
{
public:
	virtual FBSEnemyIntent Step(const FBSEnemySense& Sense, float Dt, IBSEnemyDice& Dice) final;

	/** Coup en cours, de sa préparation à la fin de sa récupération. */
	EBSBestiaryAttack GetAttack() const { return Attack; }
	bool IsBusy() const { return Attack != EBSBestiaryAttack::None; }
	/** Forme du coup en cours : les mêmes zones sont dessinées et blessent. */
	TArray<FBSAttackZone> Zones(const FVector& Feet, const FVector& Forward) const;
	/** Les mêmes zones tant qu'elles menacent encore, de l'annonce au coup. */
	TArray<FBSAttackZone> Dangers(EBSEnemyPhase Phase, const FVector& Feet, const FVector& Forward) const
	{
		return BSDangerRules::IsLive(Phase) ? Zones(Feet, Forward) : TArray<FBSAttackZone>();
	}
	const FBSBestiaryMove& Current() const { return Shown; }
	/** Étourdi : le coup en cours est perdu. */
	void Drop() { Attack = EBSBestiaryAttack::None; }
	/** Copie chez l'invité : le coup reçu de l'hôte. Fixed : zone posée dans le monde (Trace), sinon elle suit le corps. */
	void Mirror(EBSBestiaryAttack Kind, const FBSBestiaryMove& Move, const TArray<FBSAttackZone>& Fixed);
	virtual FBSBestiaryMove MoveOf(EBSBestiaryAttack Kind) const = 0;

protected:
	virtual EBSBestiaryAttack Choose(const FBSEnemySense& S, IBSEnemyDice& Dice) = 0;
	virtual void Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I) = 0;
	/** Le coup part : zones posées, réserves vidées. */
	virtual void Opened(const FBSEnemySense& S) {}
	/** Le coup est fini, ou coupé (bWasLanded faux). */
	virtual void Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice) {}
	/** Le coup vient de partir. */
	virtual void Landed() {}
	/** Un coup plus pressé attend : la préparation ou la récupération en cours s'arrête là. */
	virtual bool IsUrgent() const { return false; }

	EBSBestiaryAttack Attack = EBSBestiaryAttack::None;
	FBSBestiaryMove Shown;
	/** Zones posées dans le monde ; vides : la zone suit le corps. */
	TArray<FBSAttackZone> Planted;
	float Windup = 0.8f;
	bool bLanded = false;
};

namespace BSBestiaryRules
{
	/** Marche qui tient une distance au héros : approche, recul, sinon pas de côté ; ramenée vers le centre près du bord. */
	BESTSLAYER_API FVector KeepRange(const FBSEnemySense& S, float MinCm, float MaxCm, float Side, float LeashCm);
	/** Dégâts à un ennemi pris dans le coup d'un autre : part de ses PV max, moindre pour un Élite. */
	BESTSLAYER_API float FoeDamage(float MaxHealth, float Share, bool bElite, float EliteShare);
}

// ---------------------------------------------------------------- Arpenteur

struct BESTSLAYER_API FBSArpenteurTuning
{
	float MinDistance = 600.f;
	float MaxDistance = 1050.f;
	float LeashRadius = 1700.f;
	/** Il mesure les esquives des héros dans ce rayon, plus longues que DashMin, vieilles de DashMemory au plus. */
	float SightCm = 1400.f;
	float DashMin = 150.f;
	float DashMemory = 0.45f;
	/** L'entaille dépasse le tracé de chaque côté. */
	float PadCm = 40.f;
	float Cooldown = 2.2f;
	float FirstDelay = 1.2f;
	/** Sans esquive mesurée depuis ce temps, il pointe le héros. */
	float IdleS = 5.f;
	/** Élite : une deuxième entaille croise la première au milieu (longueur, part de la première) ; 0 : non. */
	float CrossShare = 0.f;
	float EliteFoeShare = 0.25f;
	FBSBestiaryMove Trace;
	FBSBestiaryMove Point;

	template <typename FGetter>
	static FBSArpenteurTuning FromData(FGetter&& Get)
	{
		FBSArpenteurTuning T;
		T.MinDistance = Get(TEXT("min_distance"), 6.f) * 100.f;
		T.MaxDistance = Get(TEXT("max_distance"), 10.5f) * 100.f;
		T.LeashRadius = Get(TEXT("leash_radius"), 17.f) * 100.f;
		T.SightCm = Get(TEXT("sight"), 14.f) * 100.f;
		T.DashMin = Get(TEXT("dash_min"), 1.5f) * 100.f;
		T.DashMemory = Get(TEXT("dash_memory"), 0.45f);
		T.PadCm = Get(TEXT("trace_pad"), 0.4f) * 100.f;
		T.Cooldown = Get(TEXT("attack_cooldown"), 2.2f);
		T.FirstDelay = Get(TEXT("first_attack_delay"), 1.2f);
		T.IdleS = Get(TEXT("idle_time"), 5.f);
		T.EliteFoeShare = Get(TEXT("elite_foe_share"), 0.25f);
		T.Trace = FBSBestiaryMove::FromData(Get, TEXT("trace"));
		T.Point = FBSBestiaryMove::FromData(Get, TEXT("point"));
		return T;
	}
};

/** Suit un héros et rend le tracé de son esquive quand elle finit. Un appel par pas. */
class BESTSLAYER_API FBSDashWatch
{
public:
	/** Vrai au pas où une esquive vient de finir. */
	bool Step(bool bDashing, const FVector& Feet);
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;

private:
	bool bWas = false;
	bool bKnown = false;
	FVector Last = FVector::ZeroVector;
};

class BESTSLAYER_API FBSArpenteurBrain final : public FBSBestiaryBrain
{
public:
	FBSArpenteurTuning T;

	void Begin(IBSEnemyDice& Dice);
	/** Une esquive vient de finir ; trop courte ou trop loin de Self, il ne la relève pas. */
	bool NoteDash(const FVector& Self, const FVector& From, const FVector& To);
	/** Prêt à relever une esquive. */
	bool IsReady() const { return Cooldown <= 0.f && !IsBusy(); }
	/** Il tient déjà ce tracé (à WithinCm près) : une esquive n'ouvre qu'une entaille. */
	bool Holds(const FVector& From, const FVector& To, float WithinCm) const
	{
		// Tenu jusqu'à la fin du coup : à 30 images par seconde il ouvre son entaille entre deux regards des autres
		return HeldAge <= T.DashMemory + T.Trace.Windup + T.Trace.Active + T.Trace.Recover
			&& (DashFrom - From).Size() <= WithinCm && (DashTo - To).Size() <= WithinCm;
	}
	/** Horloge des mesures : un appel par pas, dans toutes les phases. */
	void Age(float Dt);
	virtual FBSBestiaryMove MoveOf(EBSBestiaryAttack Kind) const override { return Kind == EBSBestiaryAttack::Trace ? T.Trace : T.Point; }
	/** Entailles posées sur le tracé From → To. */
	TArray<FBSAttackZone> TraceZones(const FVector& From, const FVector& To) const;

protected:
	virtual EBSBestiaryAttack Choose(const FBSEnemySense& S, IBSEnemyDice& Dice) override;
	virtual void Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I) override;
	virtual void Opened(const FBSEnemySense& S) override;
	virtual void Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice) override;

private:
	FVector DashFrom = FVector::ZeroVector;
	FVector DashTo = FVector::ZeroVector;
	float DashAge = 1.e6f;
	/** Âge du dernier tracé relevé, entaille ouverte ou non. */
	float HeldAge = 1.e6f;
	float Quiet = 0.f;
	float Cooldown = 1.f;
	float Side = 1.f;
};

// ---------------------------------------------------------------- Bourdon

struct BESTSLAYER_API FBSBourdonTuning
{
	float StopDistance = 150.f;
	float Cooldown = 1.1f;
	/** Jauge : coups avant la note de trop, plus HitsPerHero par autre héros qui le frappe depuis CrowdS. */
	int32 Hits = 5;
	int32 HitsPerHero = 2;
	float CrowdS = 3.f;
	/** Part de ses PV qui, perdue sans silence, la fait déborder aussi : un coup lourd la fait monter de plusieurs crans. */
	float NoteShare = 0.45f;
	/** Part des dégâts qui passe quand la note monte : elle répond toujours avant de tomber. */
	float Brace = 0.2f;
	/** Deux touches du même geste plus rapprochées comptent pour une : coup d'arme, ruée ou plongée, compétence ou ultime (aller et retour compris). */
	float MinGapS = 0.12f;
	float GestureS = 0.45f;
	float SkillS = 2.4f;
	/** Sans geste pendant SilenceS, la cloche se tait. */
	float SilenceS = 0.8f;
	/** Premier coup dans le silence. */
	float SilentMult = 2.5f;
	float EliteFoeShare = 0.25f;
	FBSBestiaryMove Swing;
	FBSBestiaryMove Overload;

	template <typename FGetter>
	static FBSBourdonTuning FromData(FGetter&& Get)
	{
		FBSBourdonTuning T;
		T.StopDistance = Get(TEXT("stop_distance"), 1.5f) * 100.f;
		T.Cooldown = Get(TEXT("attack_cooldown"), 1.1f);
		T.Hits = FMath::RoundToInt(Get(TEXT("moves.gauge.hits"), 5.f));
		T.HitsPerHero = FMath::RoundToInt(Get(TEXT("moves.gauge.hits_per_hero"), 2.f));
		T.CrowdS = Get(TEXT("moves.gauge.crowd_time"), 3.f);
		T.NoteShare = FMath::Clamp(Get(TEXT("moves.gauge.note_share"), 0.45f), 0.05f, 1.f);
		T.Brace = FMath::Clamp(Get(TEXT("moves.gauge.brace"), 0.2f), 0.f, 1.f);
		T.MinGapS = Get(TEXT("moves.gauge.min_gap"), 0.12f);
		T.GestureS = Get(TEXT("moves.gauge.gesture_gap"), 0.45f);
		T.SkillS = Get(TEXT("moves.gauge.skill_gap"), 2.4f);
		T.SilenceS = Get(TEXT("moves.gauge.silence"), 0.8f);
		T.SilentMult = Get(TEXT("moves.gauge.silent_mult"), 2.5f);
		T.EliteFoeShare = Get(TEXT("elite_foe_share"), 0.25f);
		T.Swing = FBSBestiaryMove::FromData(Get, TEXT("swing"));
		T.Overload = FBSBestiaryMove::FromData(Get, TEXT("overload"));
		return T;
	}
};

/** Geste d'un héros vu par la cloche (reglages/enemies.json > moves.gauge.gestures). Silent : zone posée, écho, objet, brûlure. */
enum class EBSBellGesture : uint8 { Silent, Swing, Rush, Air, Skill, Ultimate };

/** Un coup reçu. Number : numéro de la frappe donné par le kit, 0 s'il n'en a pas. Share : part des PV max. */
struct BESTSLAYER_API FBSBellBlow
{
	uint32 Hero = 0;
	EBSBellGesture Gesture = EBSBellGesture::Silent;
	int32 Number = 0;
	float Share = 0.f;
};

/** Ce qu'elle en fait : part des dégâts qui passe, crans gagnés, coup porté dans le silence. */
struct BESTSLAYER_API FBSBellAnswer
{
	float Mult = 1.f;
	bool bRang = false;
	bool bInSilence = false;
};

/** Ce que la cloche a encaissé : elle monte à chaque geste, se tait si on la laisse, et déborde. */
class BESTSLAYER_API FBSBellGauge
{
public:
	void Step(const FBSBourdonTuning& T, float Dt);
	/** Un geste (clic, ruée, compétence, ultime) ne sonne qu'une fois, quel que soit le nombre de ses touches. */
	FBSBellAnswer Strike(const FBSBourdonTuning& T, const FBSBellBlow& Blow);
	/** Vrai si le prochain geste tombe dans le silence. Une zone posée ou un écho use la cloche, sans rompre le silence. */
	bool IsSilent(const FBSBourdonTuning& T) const { return !bClosed && !bDeaf && Rung == 0 && !IsFull(T) && Untouched + 1e-4f >= T.SilenceS; }
	int32 Limit(const FBSBourdonTuning& T) const;
	bool IsFull(const FBSBourdonTuning& T) const { return !bClosed && (Rung >= Limit(T) || Hurt + 1e-4f >= T.NoteShare); }
	/** Pleine, ou sa note en train de monter : presque rien ne passe. */
	bool IsBraced(const FBSBourdonTuning& T) const { return bRinging || IsFull(T); }
	/** Crans allumés : les gestes comptés, ou les PV perdus s'ils pèsent plus. */
	int32 GetRung(const FBSBourdonTuning& T) const;
	/** Fêlures allumées, 0 à 5. */
	int32 Cracks(const FBSBourdonTuning& T) const;
	/** La note de trop se prépare : elle ne remonte plus tant qu'il n'a pas récupéré. */
	void Close() { Clear(); bClosed = true; bRinging = true; }
	bool IsClosed() const { return bClosed; }
	/** La note est partie : ses coups passent de nouveau en entier. */
	void Release() { bRinging = false; }
	void Reopen() { Clear(); bClosed = false; bRinging = false; Untouched = 0.f; }
	/** Étourdie, elle n'entend rien : ni cran, ni silence. */
	void SetDeaf(bool bInDeaf) { bDeaf = bInDeaf; }
	/** Copie chez l'invité. */
	void Mirror(int32 Shown)
	{
		Clear();
		Untouched = Shown > 0 ? 0.f : Untouched;
		Rung = FMath::Max(Shown, 0);
	}

private:
	struct FHeard { uint32 Hero = 0; EBSBellGesture Gesture = EBSBellGesture::Silent; int32 Number = 0; float Age = 0.f; bool bInSilence = false; };
	/** Le geste en cours auquel ce coup appartient, nullptr s'il en ouvre un. */
	FHeard* Current(const FBSBourdonTuning& T, const FBSBellBlow& Blow);
	/** Ajoute une part de PV perdus et rend ce qui traverse. bWhole : né dans le silence, rien ne le freine, et il ne remplit jamais à lui seul. */
	float Wound(const FBSBourdonTuning& T, float Share, bool bWhole);
	void Clear() { Rung = 0; Hurt = 0.f; SinceRing = 0.f; SinceHurt = 0.f; }
	TArray<FHeard> Heard;
	int32 Rung = 0;
	float Hurt = 0.f;
	float SinceRing = 10.f;
	float SinceHurt = 10.f;
	float Untouched = 10.f;
	bool bClosed = false;
	bool bRinging = false;
	bool bDeaf = false;
};

class BESTSLAYER_API FBSBourdonBrain final : public FBSBestiaryBrain
{
public:
	FBSBourdonTuning T;
	FBSBellGauge Gauge;

	virtual FBSBestiaryMove MoveOf(EBSBestiaryAttack Kind) const override { return Kind == EBSBestiaryAttack::Overload ? T.Overload : T.Swing; }

protected:
	virtual EBSBestiaryAttack Choose(const FBSEnemySense& S, IBSEnemyDice& Dice) override;
	virtual void Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I) override;
	virtual void Opened(const FBSEnemySense& S) override;
	virtual void Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice) override;
	virtual void Landed() override { Gauge.Release(); }
	virtual bool IsUrgent() const override { return Attack != EBSBestiaryAttack::Overload && Gauge.IsFull(T); }

private:
	float Cooldown = 0.4f;
};

// ---------------------------------------------------------------- Glaneur

struct BESTSLAYER_API FBSGlaneurTuning
{
	static constexpr int32 MaxLoad = 5;
	/** En retrait tant que sa hotte est légère et qu'il lui reste des alliés. */
	float MinDistance = 420.f;
	float MaxDistance = 650.f;
	float LeashRadius = 1700.f;
	float StopDistance = 130.f;
	float Cooldown = 1.4f;
	/** Il ramasse ce qui meurt dans ce rayon : le débris vole CatchS, un seul toutes les IntakeS. */
	float ReachCm = 900.f;
	float CatchS = 0.7f;
	float IntakeS = 0.35f;
	/** Charge à partir de laquelle il déverse, et ce qu'une pièce ajoute. */
	int32 DumpFrom = 3;
	float FarPerLoad = 80.f;
	float DamagePerLoad = 0.2f;
	/** La hotte pare devant (par pièce, demi-angle) et rompt dans le dos. */
	float GuardPerLoad = 0.1f;
	float GuardHalfAngle = 70.f;
	float BackMult = 1.25f;
	/** Coup lourd dans le dos avec DumpFrom pièces : il s'étale (étourdi). */
	float ToppleS = 1.4f;
	/** Hotte renversée : rayon, part de PV par pièce, plafond. */
	float SpillRadius = 280.f;
	float SpillPerLoad = 0.09f;
	float SpillCap = 0.35f;
	float EliteFoeShare = 0.25f;
	FBSBestiaryMove Hook;
	FBSBestiaryMove Dump;

	template <typename FGetter>
	static FBSGlaneurTuning FromData(FGetter&& Get)
	{
		FBSGlaneurTuning T;
		T.MinDistance = Get(TEXT("min_distance"), 4.2f) * 100.f;
		T.MaxDistance = Get(TEXT("max_distance"), 6.5f) * 100.f;
		T.LeashRadius = Get(TEXT("leash_radius"), 17.f) * 100.f;
		T.StopDistance = Get(TEXT("stop_distance"), 1.3f) * 100.f;
		T.Cooldown = Get(TEXT("attack_cooldown"), 1.4f);
		T.ReachCm = Get(TEXT("moves.load.reach"), 9.f) * 100.f;
		T.CatchS = Get(TEXT("moves.load.flight"), 0.7f);
		T.IntakeS = Get(TEXT("moves.load.interval"), 0.35f);
		T.DumpFrom = FMath::Clamp(FMath::RoundToInt(Get(TEXT("moves.load.dump_from"), 3.f)), 1, MaxLoad);
		T.FarPerLoad = Get(TEXT("moves.load.far_per_scrap"), 0.8f) * 100.f;
		T.DamagePerLoad = Get(TEXT("moves.load.damage_per_scrap"), 0.2f);
		T.GuardPerLoad = Get(TEXT("moves.load.guard_per_scrap"), 0.1f);
		T.GuardHalfAngle = Get(TEXT("moves.load.guard_half_angle"), 70.f);
		T.BackMult = Get(TEXT("moves.load.back_mult"), 1.25f);
		T.ToppleS = Get(TEXT("moves.load.topple_stun"), 1.4f);
		T.SpillRadius = Get(TEXT("moves.load.spill_radius"), 2.8f) * 100.f;
		T.SpillPerLoad = Get(TEXT("moves.load.spill_share"), 0.09f);
		T.SpillCap = Get(TEXT("moves.load.spill_cap"), 0.35f);
		T.EliteFoeShare = Get(TEXT("elite_foe_share"), 0.25f);
		T.Hook = FBSBestiaryMove::FromData(Get, TEXT("hook"));
		T.Dump = FBSBestiaryMove::FromData(Get, TEXT("dump"));
		return T;
	}
};

class BESTSLAYER_API FBSGlaneurBrain final : public FBSBestiaryBrain
{
public:
	FBSGlaneurTuning T;

	/** Un allié meurt à cette distance : vrai si le débris part vers lui. */
	bool Reach(float DistanceCm);
	/** Vol des débris : un appel par pas ; renvoie ceux qui tombent dans la hotte ce pas. */
	int32 StepLoad(float Dt);
	int32 GetLoad() const { return Load; }
	/** Copie chez l'invité. */
	void SetLoad(int32 Pieces) { Load = FMath::Clamp(Pieces, 0, FBSGlaneurTuning::MaxLoad); }
	/** Hotte vidée d'un coup : ce qu'elle contenait. */
	int32 Spill();
	float SpillShare(int32 Pieces) const { return FMath::Min(T.SpillPerLoad * static_cast<float>(Pieces), T.SpillCap); }
	/** Dégâts reçus : Side = cosinus entre son regard et la direction d'où vient le coup. */
	float Guard(float FacingDot, bool bArea) const;
	bool IsFromBehind(float FacingDot) const { return FacingDot < 0.f; }
	/** Dégâts du coup en cours, pièces comprises. */
	float DamageMult() const;
	virtual FBSBestiaryMove MoveOf(EBSBestiaryAttack Kind) const override;

protected:
	virtual EBSBestiaryAttack Choose(const FBSEnemySense& S, IBSEnemyDice& Dice) override;
	virtual void Walk(const FBSEnemySense& S, float Dt, IBSEnemyDice& Dice, FBSEnemyIntent& I) override;
	virtual void Opened(const FBSEnemySense& S) override;
	virtual void Closed(EBSBestiaryAttack Kind, bool bWasLanded, IBSEnemyDice& Dice) override;

private:
	TArray<float> Flights;
	float SinceCatch = 10.f;
	int32 Load = 0;
	/** Pièces lancées par le coup en cours. */
	int32 Thrown = 0;
	float Cooldown = 0.8f;
	float Side = 1.f;
};
