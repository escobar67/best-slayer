#pragma once

#include "CoreMinimal.h"
#include "Combat/BSAttackRunner.h"

/**
 * Réflexes communs aux quatre héros, en logique pure à 60 Hz : mémoire d'appui unique, Frappe au rebond et pas imposé.
 * Tout est réglé dans `Data/reglages/` ; une clé absente laisse la règle éteinte, donc le comportement du jeu Godot.
 */

/** Les cinq gestes qui partagent la même mémoire d'appui. */
enum class EBSHeroAction : uint8 { None, Attack, Skill, Ultimate, Dash, Jump };

/** Ce que l'état du héros répond à un appui : tout de suite, bientôt (à garder), ou pas du tout (recharge longue, jauge vide). */
enum class EBSPressAnswer : uint8 { Now, Wait, Never };

struct BESTSLAYER_API FBSHeroReflexConfig
{
	/** `hero_controller.json > input.memory_ticks` : durée de la mémoire d'appui ; 0 = anciennes mémoires séparées. */
	int32 MemoryTicks = 0;
	/** `input.early_release_attack` : une charge relâchée trop tôt devient le coup suivant du combo. */
	bool bEarlyReleaseAttack = false;

	// --- Frappe au rebond (`hero_controller.json > rebound`, bonus dans `heroes/<id>.json > attack`) ---
	/** Fenêtre du clic juste, en ticks après l'impact ; ReboundTo = 0 éteint la règle. */
	int32 ReboundFrom = 0;
	int32 ReboundTo = 0;
	int32 HeatMax = 3;
	/** Sans coup donné pendant ce temps, l'arme refroidit. */
	int32 HeatTicks = 0;
	/** Crans gagnés par une esquive lue. */
	int32 ReadDodgeHeat = 0;
	/** Dégâts en plus par cran sur les coups légers, et sur la Trempe (finisher à chaleur pleine). */
	float HeatBonus = 0.f;
	float TemperBonus = 0.f;

	// --- Pas imposé (`hero_controller.json > aim.step`, longueurs dans `heroes/<id>.json > attack`) ---
	float StepM = 0.f;
	float FinisherStepM = 0.f;
	int32 StepLeadTicks = 0;
	/** Cible cherchée dans ce demi-angle et à cette distance ; le héros s'arrête à StepGapM de sa surface. */
	float StepConeDeg = 0.f;
	float StepSeekM = 0.f;
	float StepGapM = 0.f;

	/** `heroes/<id>.json > dash_attack.invulnerable_ticks` : début protégé de la percée ; −1 = toute la ruée. */
	int32 DashStrikeGuardTicks = -1;

	/** Percée martelée : dans ce délai après une percée entière, les suivantes gardent cette part de leurs dégâts
	 *  (`dash_attack.tire_s`, `tire_mult`) et refroidissent l'arme (`tire_cools`) ; 0 = jamais. Elles ne relancent pas le délai :
	 *  on n'y reste pas enfermé. Un dash sans attaque, pour esquiver, ne compte pas. */
	int32 RushTireTicks = 0;
	float RushTireMult = 1.f;
	bool bRushTireCools = false;
	/** Récupération en plus après une percée essoufflée (`dash_attack.tire_recover_ticks`) : le héros reprend son souffle. */
	int32 RushTireRecover = 0;

	bool HasStep() const { return StepM > 0.f || FinisherStepM > 0.f; }
	bool HasRebound() const { return ReboundTo > 0; }

	/** Controller et Hero : fonctions (chemin à points, défaut) → nombre. */
	template <typename TController, typename THero>
	void Read(TController&& Controller, THero&& Hero)
	{
		const auto Whole = [](float V) { return FMath::RoundToInt(V); };
		MemoryTicks = Whole(Controller(TEXT("input.memory_ticks"), 0.f));
		bEarlyReleaseAttack = Controller(TEXT("input.early_release_attack"), 0.f) != 0.f;
		ReboundFrom = Whole(Controller(TEXT("rebound.from_ticks"), 0.f));
		ReboundTo = Whole(Controller(TEXT("rebound.to_ticks"), 0.f));
		HeatMax = Whole(Controller(TEXT("rebound.heat_max"), 3.f));
		HeatTicks = Whole(Controller(TEXT("rebound.heat_ticks"), 0.f));
		ReadDodgeHeat = Whole(Controller(TEXT("rebound.read_dodge_heat"), 0.f));
		StepLeadTicks = Whole(Controller(TEXT("aim.step.lead_ticks"), 0.f));
		StepConeDeg = Controller(TEXT("aim.step.cone_deg"), 0.f);
		StepSeekM = Controller(TEXT("aim.step.seek_m"), 0.f);
		StepGapM = Controller(TEXT("aim.step.gap_m"), 0.f);
		HeatBonus = Hero(TEXT("attack.heat_bonus"), 0.f);
		TemperBonus = Hero(TEXT("attack.temper_bonus"), 0.f);
		StepM = Hero(TEXT("attack.step_m"), 0.f);
		FinisherStepM = Hero(TEXT("attack.finisher_step_m"), 0.f);
		RushTireTicks = Whole(Hero(TEXT("dash_attack.tire_s"), 0.f) * 60.f);
		RushTireMult = Hero(TEXT("dash_attack.tire_mult"), 1.f);
		bRushTireCools = Hero(TEXT("dash_attack.tire_cools"), 0.f) != 0.f;
		RushTireRecover = Whole(Hero(TEXT("dash_attack.tire_recover_ticks"), 0.f));
		DashStrikeGuardTicks = Whole(Hero(TEXT("dash_attack.invulnerable_ticks"), -1.f));
	}
};

enum class EBSHeroReflexKind : uint8
{
	/** Un appui gardé vient de partir (Action). */
	PressReplayed,
	/** Clic juste d'un coup qui a touché, une fois le coup suivant parti : Heat = crans après le gain. */
	Rebound,
	/** Finisher à chaleur pleine : la Trempe frappe, la chaleur est dépensée. */
	Temper,
	/** Clic martelé, coup reçu ou arme refroidie : au moins deux crans sont perdus. */
	HeatLost,
	/** Une percée martelée vient de partir : elle frappe moins fort. Dite à chaque fois, arme chaude ou froide. */
	RushTired,
	/** Après au moins une percée essoufflée : la prochaine sera entière. */
	RushReady,
};

struct BESTSLAYER_API FBSHeroReflexEvent
{
	EBSHeroReflexKind Kind = EBSHeroReflexKind::PressReplayed;
	EBSHeroAction Action = EBSHeroAction::None;
	int32 Heat = 0;
	int32 HeatMax = 0;

	float Ratio() const { return HeatMax > 0 ? FMath::Clamp(static_cast<float>(Heat) / static_cast<float>(HeatMax), 0.f, 1.f) : 0.f; }
};

/** Déclencheur sonore d'une annonce (`audio_cues.json`) ; vide : rien à entendre. Chaque cran a sa note, plus haute que la précédente. */
inline FString BSHeroReflexCue(const FBSHeroReflexEvent& Event)
{
	switch (Event.Kind)
	{
	case EBSHeroReflexKind::Temper: return TEXT("hero.temper");
	case EBSHeroReflexKind::HeatLost: return TEXT("hero.heat_lost");
	case EBSHeroReflexKind::RushTired: return TEXT("hero.rush_tired");
	case EBSHeroReflexKind::RushReady: return TEXT("hero.rush_ready");
	case EBSHeroReflexKind::Rebound: return Event.Ratio() >= 1.f ? TEXT("hero.rebound_full") : Event.Heat <= 1 ? TEXT("hero.rebound_first") : TEXT("hero.rebound");
	default: return FString();
	}
}

class BESTSLAYER_API FBSHeroReflex
{
public:
	FBSHeroReflexConfig Config;

	void Reset()
	{
		Held = EBSHeroAction::None;
		HeldTicks = 0;
		Heat = HeatLeft = 0;
		SwingFactor = 1.f;
		SinceStrike = -1;
		Swing = 0;
		ForgetClicks();
		bSwingLive = bSwingJudged = bSwingFinisher = false;
		bThrownUp = false;
		bTemper = false;
		StepLeft = 0.f;
		StepTicks = 0;
		bStepping = false;
		RushTired = 0;
		LastWeak = -1;
		bRushWeak = bRushOwed = false;
		Events.Reset();
	}

	/** Début d'un tick. bLocked : état subi (étourdi, réception, ruée) ; l'appui gardé ne vieillit pas. */
	void BeginTick(bool bLocked, bool bGrounded)
	{
		bThrownUp = bThrownUp && (bLocked || !bGrounded);
		if (Held != EBSHeroAction::None && !bLocked && --HeldTicks <= 0) { Held = EBSHeroAction::None; }
		if (SinceStrike >= 0) { ++SinceStrike; }
		if (RushTired > 0 && --RushTired == 0 && bRushOwed) { bRushOwed = false; Say(EBSHeroReflexKind::RushReady); }
		if (HeatLeft > 0 && --HeatLeft == 0) { LoseHeat(); }
	}

	// --- Mémoire d'appui : une seule place, le dernier appui gagne ---
	bool HasMemory() const { return Config.MemoryTicks > 0; }
	bool IsHeld(EBSHeroAction Action) const { return Action != EBSHeroAction::None && Held == Action; }
	EBSHeroAction HeldAction() const { return Held; }
	/** Soulevé par un coup reçu, pas par un saut : le clic donne un coup debout, pas une plongée que le joueur n'a pas voulue. */
	bool IsThrownUp() const { return bThrownUp; }
	void ForgetPress() { Held = EBSHeroAction::None; HeldTicks = 0; }
	/** Réponse d'une recharge ou d'une attente de TicksLeft ticks : gardée si elle finit avant la mémoire. */
	EBSPressAnswer Within(int32 TicksLeft) const
	{
		return TicksLeft <= 0 ? EBSPressAnswer::Now : TicksLeft <= Config.MemoryTicks ? EBSPressAnswer::Wait : EBSPressAnswer::Never;
	}

	/** Vrai si le geste doit être tenté à ce tick. Un appui refusé pour longtemps est tenté quand même : le kit le refuse comme avant. */
	bool Take(EBSHeroAction Action, bool bPressed, EBSPressAnswer Answer)
	{
		if (!HasMemory()) { return bPressed; }
		if (bPressed)
		{
			if (Answer == EBSPressAnswer::Wait) { Hold(Action); return false; }
			// La compétence se pose par-dessus un combo : elle laisse le clic gardé
			if (Answer == EBSPressAnswer::Now && (Action != EBSHeroAction::Skill || Held == Action)) { ForgetPress(); }
			return true;
		}
		if (Held != Action || Answer != EBSPressAnswer::Now) { return false; }
		ForgetPress();
		Say(EBSHeroReflexKind::PressReplayed, Action);
		return true;
	}

	/** Dash et saut : à la fin du tick, l'appui a servi (bUsed) ou attend son tour. */
	void Settle(EBSHeroAction Action, bool bPressed, bool bUsed, EBSPressAnswer Answer)
	{
		if (!HasMemory()) { return; }
		if (bUsed)
		{
			bThrownUp = false;
			if (Held == Action && !bPressed) { Say(EBSHeroReflexKind::PressReplayed, Action); }
			// Le dash efface le clic d'avant, pas celui du même tick : dash et clic ensemble donnent la percée
			if (Held == Action || (Action == EBSHeroAction::Dash && HeldTicks < Config.MemoryTicks)) { ForgetPress(); }
		}
		else if (bPressed && Answer != EBSPressAnswer::Never) { Hold(Action); }
	}

	// --- Frappe au rebond ---
	int32 GetHeat() const { return Heat; }
	/** Ticks depuis l'impact du coup en cours, −1 avant lui (jauge de rythme, animation). */
	int32 TicksSinceStrike() const { return SinceStrike; }
	bool IsTempered() const { return bTemper; }
	/** Chaleur de 0 à 1 ; 0 si la règle est éteinte. */
	float HeatRatio() const { return Config.HasRebound() && Config.HeatMax > 0 ? static_cast<float>(Heat) / static_cast<float>(Config.HeatMax) : 0.f; }
	bool IsHot() const { return Config.HasRebound() && Heat >= Config.HeatMax; }
	/** Multiplicateur de dégâts du coup en cours, fixé à son impact. */
	float Factor() const { return SwingFactor; }
	/** Numéro du coup en cours : un tir l'emporte et le rend à SwingTouched quand il touche. */
	int32 CurrentSwing() const { return Swing; }

	/** Une ruée part (attaque de dash, percée) : elle a son propre numéro de frappe, hors du compte du combo. */
	void RushStarted() { ++Rushes; }
	/** Part que garderait une percée partie maintenant, sans la compter. */
	float RushFactor() const { return RushTired > 0 ? Config.RushTireMult : 1.f; }
	bool IsRushTired() const { return RushTired > 0; }
	/** Part des dégâts de la percée qui part, comptée une fois à son départ : martelée, elle s'essouffle. */
	float RushYield()
	{
		const float Out = RushFactor();
		bRushWeak = RushTired > 0;
		if (!bRushWeak) { RushTired = Config.RushTireTicks; return Out; }
		// Le son et la traînée de la percée essoufflée disent aussi la chaleur perdue : une seule annonce
		if (Config.bRushTireCools) { LoseHeat(false); }
		TellWeak();
		return Out;
	}
	/** Annonce la ruée en cours comme essoufflée, une fois par ruée (le bélier de Brèche frappe avant son onde). */
	void TellWeak()
	{
		if (LastWeak == Rushes) { return; }
		LastWeak = Rushes;
		bRushOwed = true;
		Say(EBSHeroReflexKind::RushTired);
	}
	/** La percée en cours est partie essoufflée : sa traînée est terne. */
	bool IsRushWeak() const { return bRushWeak; }
	int32 WeakRecover() const { return bRushWeak ? Config.RushTireRecover : 0; }
	/** Numéro de frappe de la ruée en cours, négatif : jamais celui d'un coup du combo. */
	int32 RushBlow() const { return -Rushes; }

	void SwingStarted(bool bFinisher)
	{
		// Le coup suivant part : le clic juste qui l'a demandé est validé, si son coup a touché
		FClick& Last = Clicks[Swing % ClickSlots];
		Last.bChained = Last.bGood;
		Settle(Last);
		++Swing;
		Clicks[Swing % ClickSlots] = FClick();
		SinceStrike = -1;
		bSwingLive = true;
		bSwingJudged = false;
		bSwingFinisher = bFinisher;
		bTemper = false;
		SwingFactor = 1.f;
		if (Heat > 0) { HeatLeft = Config.HeatTicks; }
	}
	/** Premier tick actif du coup : le rebond se compte d'ici, le coup prend la chaleur du moment et la Trempe se dépense. */
	void SwingStruck()
	{
		SinceStrike = 0;
		bTemper = bSwingFinisher && IsHot();
		SwingFactor = bTemper ? 1.f + Config.TemperBonus : bSwingFinisher ? 1.f : 1.f + Config.HeatBonus * static_cast<float>(Heat);
		if (!bTemper) { return; }
		Heat = HeatLeft = 0;
		++Spills;
		Say(EBSHeroReflexKind::Temper);
	}
	/** Le coup numéro InSwing a touché, au contact ou plus tard avec son tir. Frapper dans le vide ne chauffe pas l'arme. */
	void SwingTouched(int32 InSwing)
	{
		if (InSwing <= 0 || InSwing > Swing || Swing - InSwing >= ClickSlots) { return; }
		FClick& One = Clicks[InSwing % ClickSlots];
		One.bTouched = true;
		Settle(One);
	}
	void SwingEnded() { bSwingLive = false; SinceStrike = -1; }
	/** Clic pendant un coup du combo. Vrai : clic juste, à garder jusqu'à la fin du coup ; il ne paiera qu'au coup suivant. */
	bool ClickInSwing()
	{
		if (!Config.HasRebound() || !bSwingLive) { return false; }
		if (SinceStrike < 0 || bSwingJudged)
		{
			// Avant l'impact, ou un clic de plus dans le même coup : le rythme est cassé
			bSwingJudged = true;
			ForgetClicks();
			LoseHeat();
			return false;
		}
		bSwingJudged = true;
		if (SinceStrike < Config.ReboundFrom || SinceStrike > Config.ReboundTo) { return false; }
		Clicks[Swing % ClickSlots].bGood = true;
		return true;
	}
	/** Coop : la chaleur de l'hôte fait foi, l'invité se décale de l'écart (esquive lue, coup vu par un seul poste). Muet : seule la lueur de l'arme change. */
	void ShiftHeat(int32 Steps)
	{
		const int32 Was = Heat;
		Heat = FMath::Clamp(Heat + Steps, 0, FMath::Max(Config.HeatMax, 0));
		if (Heat == Was) { return; }
		HeatLeft = Heat > 0 ? Config.HeatTicks : 0;
	}
	/** Fois où l'arme s'est vidée ici (Trempe, rythme cassé, coup reçu, froid) : un accusé d'avant ne dit plus rien de la chaleur. */
	int32 HeatSpills() const { return Spills; }
	void ReadDodged()
	{
		if (Config.HasRebound() && Config.ReadDodgeHeat > 0) { GainHeat(Config.ReadDodgeHeat); }
	}
	/** Le coup est coupé (dash, coup reçu). bHurt : la chaleur part avec. */
	void Interrupted(bool bHurt)
	{
		SwingEnded();
		// Le coup suivant ne partira pas : le clic qui l'attendait ne paie pas
		Clicks[Swing % ClickSlots].bGood = false;
		StepLeft = 0.f;
		StepTicks = 0;
		bStepping = false;
		if (bHurt)
		{
			ForgetClicks();
			LoseHeat();
			bThrownUp = HasMemory();
		}
	}

	// --- Pas imposé ---
	void PlanStep(bool bFinisher, int32 ActiveTicks)
	{
		StepLeft = bFinisher ? Config.FinisherStepM : Config.StepM;
		StepTicks = StepLeft > 0.f ? Config.StepLeadTicks + ActiveTicks : 0;
	}
	/**
	 * Avance vers la cible pendant la phase active et les StepLeadTicks qui la précèdent. Room : place libre devant (m),
	 * négative sans cible. Walk : vitesse que la marche seule demanderait. Seule la part dans l'axe du coup est imposée.
	 */
	void ApplyStep(FVector& Velocity, const FVector& Dir, const FVector& Walk, const FBSAttackRunner& Runner, float Room)
	{
		const bool bDue = StepTicks > 0 && (Runner.Phase == FBSAttackRunner::EPhase::Active
			|| (Runner.Phase == FBSAttackRunner::EPhase::Windup
				&& Runner.TicksLeft() - Runner.Phases[1] - Runner.Phases[2] < Config.StepLeadTicks));
		const double Wanted = FVector::DotProduct(Walk, Dir);
		double Forward = FVector::DotProduct(Velocity, Dir);
		if (Room >= 0.f)
		{
			// L'élan propre au coup s'arrête lui aussi à la place mesurée ; la marche, elle, reste au joueur
			const double Most = FMath::Max(FMath::Max(static_cast<double>(Room) * 60.0, Wanted), 0.0);
			if (Forward > Most) { Velocity += Dir * (Most - Forward); Forward = Most; }
		}
		if (bDue)
		{
			const float Share = StepLeft / static_cast<float>(StepTicks);
			--StepTicks;
			if (Room > 0.f && Wanted > -StepAwaySpeed)
			{
				const float Advance = FMath::Min(Share, Room);
				StepLeft -= Share;
				bStepping = true;
				Velocity += Dir * (FMath::Max(Forward, static_cast<double>(Advance) * 60.0) - Forward);
				return;
			}
		}
		if (bStepping)
		{
			// Le pas s'arrête net : aucune glissade après le coup
			bStepping = false;
			Velocity += Dir * (FMath::Min(Forward, FMath::Max(Wanted, 0.0)) - Forward);
		}
	}

	/** Percée, vue après son tick : les DashStrikeGuardTicks premiers sont protégés, toute la ruée si elle suit une esquive lue. */
	bool GuardsDashStrike(int32 TicksLeft, int32 TicksTotal, bool bReadDodged) const
	{
		return TicksLeft > 0 && (Config.DashStrikeGuardTicks < 0 || bReadDodged || TicksTotal - TicksLeft <= Config.DashStrikeGuardTicks);
	}

	/** Annonces depuis le dernier appel, dans l'ordre. */
	TArray<FBSHeroReflexEvent> TakeEvents()
	{
		TArray<FBSHeroReflexEvent> Out = Events;
		Events.Reset();
		return Out;
	}

private:
	/** Le joueur qui recule franchement garde la main (m/s contre l'axe du coup). */
	static constexpr double StepAwaySpeed = 1.0;

	/** Perte annoncée à partir de ces crans : pour un seul, gagné souvent par hasard, l'arme refroidit en silence. */
	static constexpr int32 LossToldFrom = 2;

	/** Un clic juste paie quand son coup a touché ET que le coup suivant est parti, dans n'importe quel ordre (un croissant touche tard). */
	struct FClick
	{
		bool bGood = false;
		bool bTouched = false;
		bool bChained = false;
	};
	static constexpr int32 ClickSlots = 4;

	void Settle(FClick& One)
	{
		if (!One.bChained || !One.bTouched) { return; }
		One = FClick();
		GainHeat(1);
	}
	void ForgetClicks()
	{
		for (FClick& One : Clicks) { One = FClick(); }
	}
	void Hold(EBSHeroAction Action)
	{
		Held = Action;
		HeldTicks = Config.MemoryTicks;
	}
	void Say(EBSHeroReflexKind Kind, EBSHeroAction Action = EBSHeroAction::None)
	{
		FBSHeroReflexEvent E;
		E.Kind = Kind;
		E.Action = Action;
		E.Heat = Heat;
		E.HeatMax = Config.HeatMax;
		Events.Add(E);
	}
	void GainHeat(int32 Steps)
	{
		Heat = FMath::Min(Heat + Steps, Config.HeatMax);
		HeatLeft = Config.HeatTicks;
		Say(EBSHeroReflexKind::Rebound);
	}
	void LoseHeat(bool bAloud = true)
	{
		HeatLeft = 0;
		if (Heat <= 0) { return; }
		const bool bTell = bAloud && Heat >= LossToldFrom;
		Heat = 0;
		++Spills;
		if (bTell) { Say(EBSHeroReflexKind::HeatLost); }
	}

	EBSHeroAction Held = EBSHeroAction::None;
	int32 HeldTicks = 0;
	int32 Heat = 0;
	int32 HeatLeft = 0;
	int32 Spills = 0;
	float SwingFactor = 1.f;
	/** Ticks depuis l'impact du coup en cours ; −1 avant l'impact. */
	int32 SinceStrike = -1;
	bool bSwingLive = false;
	bool bSwingJudged = false;
	bool bSwingFinisher = false;
	int32 Swing = 0;
	int32 Rushes = 0;
	int32 RushTired = 0;
	/** Dernière ruée annoncée essoufflée ; −1 : aucune. */
	int32 LastWeak = -1;
	bool bRushWeak = false;
	/** Une percée essoufflée attend son retour. */
	bool bRushOwed = false;
	FClick Clicks[ClickSlots];
	bool bThrownUp = false;
	bool bTemper = false;
	float StepLeft = 0.f;
	int32 StepTicks = 0;
	bool bStepping = false;
	TArray<FBSHeroReflexEvent> Events;
};
