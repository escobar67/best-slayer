#include "Items/BSItemEffects.h"

#include "Hero/Common/BSFlatJson.h"
#include "BSItemsJson.h"

#include <cmath>

namespace BSItemEffectsDetail
{
	constexpr float ItemTicksPerSecond = 60.f;
	/** Hauteur (m) du balayage du dash et des lames, au milieu du corps, comme Godot. */
	const FVector BodyHeight(0.0, 0.0, 0.9);
	const TCHAR* const BladeSound = TEXT("fantassin_blade_throw");
	const TCHAR* const PulseSound = TEXT("bulwark_pulse");

	int32 Ticks(double Seconds) { return FMath::Max(BSProgressionNum::Round(Seconds * ItemTicksPerSecond), 0); }

	/** Lecteur d'un effet : valeur obligatoire (erreur nommée), ou facultative. */
	struct FReader
	{
		const FBSItemCatalog& Catalog;
		TArray<FString>& Errors;
		FString Effect;

		double Get(const TCHAR* Key) const
		{
			const FString Full = Effect + TEXT(".") + Key;
			const FBSItemStat* P = BSItemsJson::FindStat(Catalog.SpecialParams, Full);
			if (P == nullptr) { Errors.Add(FString(TEXT("loot_items.json > special_params.")) + Full + TEXT(" : nombre manquant")); }
			return P ? P->Value : 0.0;
		}
		double Opt(const TCHAR* Key, double Default) const { return Catalog.SpecialParam(Effect, Key, Default); }
		float F(const TCHAR* Key) const { return static_cast<float>(Get(Key)); }
		/** Compte d'au moins 1 (« tous les N coups »). */
		int32 Needed(const TCHAR* Key) const { return FMath::Max(BSProgressionNum::Round(Get(Key)), 1); }
		/** Zone de l'effet. KnockbackDefault ≥ 0 : recul écrit en dur côté Godot, absent des données. */
		FBSItemEffectsConfig::FArea Area(float KnockbackDefault = -1.f) const
		{
			FBSItemEffectsConfig::FArea A;
			A.Radius = F(TEXT("radius"));
			A.Damage = F(TEXT("damage"));
			A.Knockback = KnockbackDefault >= 0.f ? static_cast<float>(Opt(TEXT("knockback"), KnockbackDefault)) : F(TEXT("knockback"));
			return A;
		}
	};
}

bool FBSItemEffectsConfig::Load(const FBSItemCatalog& Catalog, const FBSFlatJson& LootItems, TArray<FString>& OutErrors)
{
	using namespace BSItemEffectsDetail;
	const int32 Before = OutErrors.Num();
	const auto Of = [&](const TCHAR* Effect) { return FReader{Catalog, OutErrors, FString(Effect)}; };

	KillBurst.Area = Of(TEXT("kill_burst")).Area();
	{
		const FReader R = Of(TEXT("blade_wave"));
		BladeWave.HitsNeeded = R.Needed(TEXT("hits_needed"));
		BladeWave.Damage = R.F(TEXT("damage"));
		BladeWave.Length = R.F(TEXT("length"));
		BladeWave.HalfWidth = R.F(TEXT("half_width"));
		BladeWave.Knockback = R.F(TEXT("knockback"));
	}
	{
		const FReader R = Of(TEXT("blood_nova"));
		BloodNova.Area = R.Area();
		BloodNova.Threshold = R.F(TEXT("threshold"));
		BloodNova.HealRatio = R.F(TEXT("heal_ratio"));
		BloodNova.CooldownTicks = Ticks(R.Get(TEXT("cooldown")));
	}
	{
		const FReader R = Of(TEXT("thorns"));
		Thorns.Ratio = R.F(TEXT("ratio"));
		Thorns.Flat = R.F(TEXT("flat"));
		Thorns.Range = R.F(TEXT("range"));
		Thorns.Knockback = R.F(TEXT("knockback"));
		Thorns.Stun = R.F(TEXT("stun"));
	}
	SkillEmpower.Area = Of(TEXT("skill_empower")).Area();
	// Anneaux et secousses : écrits en dur dans Godot, remplaçables par les clés `ring` et `shake`
	SkillEmpower.Ring = static_cast<float>(Of(TEXT("skill_empower")).Opt(TEXT("ring"), 1.2));
	SkillWard.Ring = static_cast<float>(Of(TEXT("skill_ward")).Opt(TEXT("ring"), 1.2));
	LastBreath.Ring = static_cast<float>(Of(TEXT("last_breath")).Opt(TEXT("ring"), 1.4));
	LastBreath.Shake = static_cast<float>(Of(TEXT("last_breath")).Opt(TEXT("shake"), 0.8));
	FinisherBlast.Shake = static_cast<float>(Of(TEXT("finisher_blast")).Opt(TEXT("shake"), 0.4));
	HurtRecharge.Ring = static_cast<float>(Of(TEXT("hurt_recharge")).Opt(TEXT("ring"), 1.2));
	DashThrough.HitRing = static_cast<float>(Of(TEXT("dash_through")).Opt(TEXT("ring"), 1.2));
	DashThrough.EndRing = static_cast<float>(Of(TEXT("dash_through")).Opt(TEXT("end_ring"), 2.0));
	SkillEmpower.Charges = Of(TEXT("skill_empower")).Needed(TEXT("charges"));
	{
		const FReader R = Of(TEXT("dash_through"));
		DashThrough.Damage = R.F(TEXT("damage"));
		DashThrough.Radius = R.F(TEXT("radius"));
		DashThrough.Stun = R.F(TEXT("stun"));
		DashThrough.Knockback = static_cast<float>(R.Opt(TEXT("knockback"), 2.0));
	}
	{
		const FReader R = Of(TEXT("kill_shards"));
		KillShards.Count = R.Needed(TEXT("count"));
		KillShards.Range = R.F(TEXT("range"));
		KillShards.Damage = R.F(TEXT("damage"));
		KillShards.Knockback = R.F(TEXT("knockback"));
	}
	WhirlCleave.Area = Of(TEXT("whirl_cleave")).Area();
	WhirlCleave.HitsNeeded = Of(TEXT("whirl_cleave")).Needed(TEXT("hits_needed"));
	KillPulse.Area = Of(TEXT("kill_pulse")).Area();
	KillPulse.KillsNeeded = Of(TEXT("kill_pulse")).Needed(TEXT("kills_needed"));
	KillPulse.HealRatio = Of(TEXT("kill_pulse")).F(TEXT("heal_ratio"));
	GuardShock.Area = Of(TEXT("guard_shock")).Area();
	GuardShock.BlowsNeeded = Of(TEXT("guard_shock")).Needed(TEXT("blows_needed"));
	SkillNova.Area = Of(TEXT("skill_nova")).Area();
	DashLanding.Area = Of(TEXT("dash_landing")).Area();
	DashLanding.Stun = Of(TEXT("dash_landing")).F(TEXT("stun"));
	DashStrike.Area = Of(TEXT("dash_strike")).Area();
	{
		const FReader R = Of(TEXT("skill_fan"));
		SkillFan.Count = R.Needed(TEXT("count"));
		SkillFan.SpreadDeg = R.F(TEXT("spread_deg"));
		SkillFan.Length = R.F(TEXT("length"));
		SkillFan.HalfWidth = R.F(TEXT("half_width"));
		SkillFan.Damage = R.F(TEXT("damage"));
		SkillFan.Knockback = R.F(TEXT("knockback"));
	}
	HitMend.HitsNeeded = Of(TEXT("hit_mend")).Needed(TEXT("hits_needed"));
	HitMend.HealRatio = Of(TEXT("hit_mend")).F(TEXT("heal_ratio"));
	SkillWard.Shield = Of(TEXT("skill_ward")).F(TEXT("shield"));
	SkillWard.DurationTicks = Ticks(Of(TEXT("skill_ward")).Get(TEXT("duration")));
	HurtRecharge.Cut = Of(TEXT("hurt_recharge")).F(TEXT("cut"));
	HurtRecharge.CooldownTicks = Ticks(Of(TEXT("hurt_recharge")).Get(TEXT("cooldown")));

	// Reculs de ces trois effets : écrits en dur dans Godot (hero_attack.gd, hero_rush.gd), repris si les données se taisent
	FinisherBlast.Area = Of(TEXT("finisher_blast")).Area(8.f);
	DashEcho.Area = Of(TEXT("dash_echo")).Area(4.f);
	{
		const FReader R = Of(TEXT("overcharge_chain"));
		OverchargeChain.HitsNeeded = R.Needed(TEXT("hits_needed"));
		OverchargeChain.Damage = R.F(TEXT("damage"));
		OverchargeChain.TargetsBase = R.Needed(TEXT("targets_base"));
		OverchargeChain.Range = R.F(TEXT("range"));
		OverchargeChain.Knockback = static_cast<float>(R.Opt(TEXT("knockback"), 2.0));
	}
	VampireKill.Heal = Of(TEXT("vampire_kill")).F(TEXT("heal"));
	Hourglass.Cut = Of(TEXT("hourglass")).F(TEXT("cooldown_cut"));
	{
		const FReader R = Of(TEXT("last_breath"));
		LastBreath.Burst.Radius = R.F(TEXT("burst_radius"));
		LastBreath.Burst.Damage = R.F(TEXT("burst_damage"));
		LastBreath.Burst.Knockback = R.F(TEXT("burst_knockback"));
		LastBreath.Invuln = R.F(TEXT("invuln"));
		LastBreath.RiposteTicks = Ticks(R.Get(TEXT("riposte_time")));
		LastBreath.RiposteHeal = R.F(TEXT("riposte_heal"));
		LastBreath.RiposteHealCap = R.F(TEXT("riposte_heal_cap"));
		LastBreath.RechargeKills = R.Needed(TEXT("recharge_kills"));
	}
	{
		const FReader R = Of(TEXT("dette_faille"));
		RiftDebt.Burst.Radius = static_cast<float>(R.Opt(TEXT("radius"), 0.0));
		RiftDebt.Burst.Damage = static_cast<float>(R.Opt(TEXT("damage"), 0.0));
		RiftDebt.Burst.Knockback = static_cast<float>(R.Opt(TEXT("knockback"), 0.0));
		RiftDebt.Heal = static_cast<float>(R.Opt(TEXT("heal"), 0.0));
		RiftDebt.Shake = static_cast<float>(R.Opt(TEXT("shake"), 0.0));
	}
	BulwarkPulse.Area = Of(TEXT("bulwark_pulse")).Area();
	BulwarkPulse.ArmorRatio = Of(TEXT("bulwark_pulse")).F(TEXT("armor_ratio"));
	BulwarkPulse.CooldownTicks = Ticks(Of(TEXT("bulwark_pulse")).Get(TEXT("cooldown")));

	Colors.Reset();
	for (const FString& Effect : BSItemsJson::Children(LootItems, TEXT("special_params")))
	{
		FBSTextPair P;
		P.Key = Effect;
		if (LootItems.Text(FString(TEXT("special_params.")) + Effect + TEXT(".color"), P.Value)) { Colors.Add(P); }
	}
	// Teintes écrites en dur dans Godot pour les effets sans `color`
	const auto Tint = [this](const TCHAR* Effect, const TCHAR* Hex)
	{
		if (FBSItemCatalog::TextOf(Colors, Effect, FString()).IsEmpty())
		{
			FBSTextPair P;
			P.Key = Effect;
			P.Value = Hex;
			Colors.Add(P);
		}
	};
	Tint(TEXT("finisher_blast"), TEXT("#ff8c26"));
	Tint(TEXT("overcharge_chain"), TEXT("#8cd9ff"));
	Tint(TEXT("dash_echo"), TEXT("#99ccff"));
	Tint(TEXT("last_breath"), TEXT("#ffd94d"));
	Tint(TEXT("bulwark_pulse"), TEXT("#bac7d9"));
	FBSItemGesture::LoadAll(LootItems, Gestures, OutErrors);
	GestureGrowth = LootItems.NumberOr(TEXT("gesture_growth_per_wave"), 0.f);
	return OutErrors.Num() == Before;
}

// --- Règles pures ------------------------------------------------------------------------------------------------------

int32 BSItemEffectRules::Step(int32& Counter, int32 Hits, int32 Needed)
{
	const int32 Every = FMath::Max(Needed, 1);
	const int32 Total = Counter + FMath::Max(Hits, 0);
	Counter = Total % Every;
	return Total / Every;
}

bool BSItemEffectRules::NovaTriggers(float Before, float After, float MaxHealth, float Threshold, int32 Tick, int32 ReadyTick)
{
	const float Line = MaxHealth * Threshold;
	return After > 0.f && MaxHealth > 0.f && Tick >= ReadyTick && After < Line && Before >= Line;
}

float BSItemEffectRules::ThornsDamage(float Received, float Ratio, float Flat, int32 Stacks)
{
	return (FMath::Max(Received, 0.f) * Ratio + Flat) * static_cast<float>(FMath::Max(Stacks, 0));
}

float BSItemEffectRules::WardAbsorb(float Damage, float& Ward, int32 Tick, int32 EndTick)
{
	const float Incoming = FMath::Max(Damage, 0.f);
	if (Tick >= EndTick || Ward <= 0.f)
	{
		Ward = 0.f;
		return Incoming;
	}
	const float Taken = FMath::Min(Incoming, Ward);
	Ward -= Taken;
	return Incoming - Taken;
}

TArray<FVector> BSItemEffectRules::FanDirs(const FVector& Forward, int32 Count, float SpreadDeg)
{
	FVector Flat = FVector(Forward.X, Forward.Y, 0.0);
	Flat = Flat.SizeSquared() < 1e-4 ? FVector(1, 0, 0) : Flat.GetSafeNormal();
	TArray<FVector> Out;
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = FMath::DegreesToRadians(SpreadDeg) * (static_cast<float>(i) - static_cast<float>(Count - 1) * 0.5f);
		const double C = FMath::Cos(Angle);
		const double S = FMath::Sin(Angle);
		Out.Add(FVector(Flat.X * C - Flat.Y * S, Flat.X * S + Flat.Y * C, 0.0));
	}
	return Out;
}

float BSItemEffectRules::RiposteHeal(float Dealt, float Ratio, float CapLeft, float Missing)
{
	return FMath::Max(FMath::Min(FMath::Min(Dealt * Ratio, CapLeft), Missing), 0.f);
}

bool FBSItemEffects::IsEffectTag(const FString& Tag)
{
	static const TCHAR* const Tags[] = {TEXT("kill_burst"), TEXT("blade_wave"), TEXT("blood_nova"), TEXT("thorns"),
		TEXT("skill_empower"), TEXT("dash_through"), TEXT("kill_shards"), TEXT("whirl_cleave"), TEXT("kill_pulse"),
		TEXT("guard_shock"), TEXT("skill_nova"), TEXT("dash_landing"), TEXT("dash_strike"), TEXT("skill_fan"),
		TEXT("finisher_blast"), TEXT("chain"), TEXT("dash_echo"), TEXT("second_souffle"), TEXT("bulwark_pulse"), TEXT("dette_faille")};
	for (const TCHAR* const T : Tags)
	{
		if (Tag == T) { return true; }
	}
	return FBSItemGesture::IsGestureTag(Tag);
}

FBSItemEffectsState FBSItemEffects::SaveState() const
{
	const int32 Now = Host->ItemTick();
	FBSItemEffectsState Out = State;
	for (int32* const T : {&Out.NovaReadyTick, &Out.RechargeReadyTick, &Out.BulwarkReadyTick, &Out.WardEndTick, &Out.RiposteEndTick})
	{
		*T = FMath::Max(*T - Now, 0);
	}
	return Out;
}

void FBSItemEffects::LoadState(const FBSItemEffectsState& Saved)
{
	const int32 Now = Host->ItemTick();
	State = Saved;
	for (int32* const T : {&State.NovaReadyTick, &State.RechargeReadyTick, &State.BulwarkReadyTick, &State.WardEndTick, &State.RiposteEndTick})
	{
		*T = Now + FMath::Max(*T, 0);
	}
}

// --- Frappes -----------------------------------------------------------------------------------------------------------

void FBSItemEffects::Cue(const TCHAR* Effect, EBSItemCue Shape, const FVector& From, const FVector& To, float Radius, const TCHAR* Sound,
	float Shake) const
{
	FBSItemCue C;
	C.Effect = Effect;
	C.Shape = Shape;
	C.From = From;
	C.To = To;
	C.Radius = Radius;
	C.Color = Config->Color(Effect);
	C.Sound = Sound;
	C.Shake = Shake;
	Host->ShowItemCue(C);
}

bool FBSItemEffects::Strike(uint64 Id, const TCHAR* Effect, float Damage, float Knockback, const FVector& From, bool bArea,
	float Stun, const TCHAR* DamageType)
{
	FBSKitHit Hit;
	Hit.Damage = Damage;
	Hit.Knockback = Knockback;
	Hit.From = From;
	Hit.Tag = Effect;
	Hit.DamageType = DamageType;
	Hit.bArea = bArea;
	Hit.StunSeconds = Stun;
	return Host->ItemWorld().ApplyHit(Id, Hit).Final > 0;
}

int32 FBSItemEffects::StrikeArea(const FVector& Center, const FBSItemEffectsConfig::FArea& Area, int32 Count, const TCHAR* Effect,
	const TCHAR* Sound, uint64 Excluded, float Stun, float Shake)
{
	// Liste locale : une mort peut relancer un autre effet pendant la boucle
	TArray<uint64> Ids;
	Host->ItemWorld().QueryDisc(Center, Area.Radius, Ids);
	Cue(Effect, EBSItemCue::Burst, Center, Center, Area.Radius, Sound, Shake);
	int32 Touched = 0;
	for (const uint64 Id : Ids)
	{
		if (Id != Excluded && Strike(Id, Effect, Area.Damage * Count, Area.Knockback, Center, true, Stun)) { ++Touched; }
	}
	return Touched;
}

void FBSItemEffects::StrikeLine(const FVector& Origin, const FVector& Dir, float Length, float HalfWidth, float Damage,
	float Knockback, const TCHAR* Effect, const TCHAR* Sound)
{
	TArray<uint64> Ids;
	const FVector Feet = Host->HeroFeet();
	Host->ItemWorld().QueryBox(Origin, Dir, Length, HalfWidth, Ids);
	Cue(Effect, EBSItemCue::Line, Origin + BSItemEffectsDetail::BodyHeight, Origin + Dir * Length + BSItemEffectsDetail::BodyHeight,
		HalfWidth, Sound);
	for (const uint64 Id : Ids)
	{
		Strike(Id, Effect, Damage, Knockback, Feet, true);
	}
}

// --- Attaques ------------------------------------------------------------------------------------------------------------

void FBSItemEffects::OnAttackHits(int32 Hits, const FVector& At, bool bRush, int32 Blow)
{
	using namespace BSItemEffectsDetail;
	if (Hits <= 0)
	{
		return;
	}
	const int32 Waves = Stacks(TEXT("blade_wave"));
	if (Waves > 0 && BSItemEffectRules::Step(State.WaveHits, Hits, Config->BladeWave.HitsNeeded) > 0)
	{
		const auto& C = Config->BladeWave;
		const FVector Dir = BSItemEffectRules::FanDirs(Host->HeroAimDir(), 1, 0.f)[0];
		StrikeLine(Host->HeroFeet() + Dir * 0.6, Dir, C.Length, C.HalfWidth, C.Damage * Waves, C.Knockback, TEXT("blade_wave"), BladeSound);
	}
	const int32 Empowers = Stacks(TEXT("skill_empower"));
	if (State.EmpowerCharges > 0 && Empowers > 0)
	{
		--State.EmpowerCharges;
		StrikeArea(At, Config->SkillEmpower.Area, Empowers, TEXT("skill_empower"));
	}
	const int32 Whirls = Stacks(TEXT("whirl_cleave"));
	if (Whirls > 0 && BSItemEffectRules::Step(State.WhirlHits, Hits, Config->WhirlCleave.HitsNeeded) > 0)
	{
		StrikeArea(Host->HeroFeet(), Config->WhirlCleave.Area, Whirls, TEXT("whirl_cleave"), BladeSound);
	}
	if (State.bStrikeArmed)
	{
		State.bStrikeArmed = false;
		const int32 Strikes = Stacks(TEXT("dash_strike"));
		if (Strikes > 0) { StrikeArea(At, Config->DashStrike.Area, Strikes, TEXT("dash_strike")); }
	}
	const int32 Mends = Stacks(TEXT("hit_mend"));
	if (Mends > 0 && BSItemEffectRules::Step(State.MendHits, Hits, Config->HitMend.HitsNeeded) > 0 && Host->HeroHealth() > 0.f)
	{
		Host->HealHero(Host->HeroMaxHealth() * Config->HitMend.HealRatio * Mends);
		Cue(TEXT("hit_mend"), EBSItemCue::Pulse, Host->HeroFeet(), Host->HeroFeet(), 0.f);
	}
	const int32 Chains = bRush ? 0 : Stacks(TEXT("overcharge_chain"));
	if (Chains > 0)
	{
		State.ChainHits += Hits;
		if (State.ChainHits >= Config->OverchargeChain.HitsNeeded)
		{
			State.ChainHits = 0;   // le surplus est perdu, comme Godot
			Chain(Chains);
		}
	}
	Gesture(FBSItemGesture::EOn::Attack, At, Host->HeroFeet(), Hits, FString(), Blow);
}

int32 FBSItemEffects::OnFinisher(const FVector& Center)
{
	Gesture(FBSItemGesture::EOn::Finisher, Center, Host->HeroFeet());
	const int32 Count = Stacks(TEXT("finisher_blast"));
	return Count > 0 ? StrikeArea(Center, Config->FinisherBlast.Area, Count, TEXT("finisher_blast"), TEXT(""), 0, 0.f, Config->FinisherBlast.Shake) : 0;
}

void FBSItemEffects::Chain(int32 Count)
{
	const auto& C = Config->OverchargeChain;
	TArray<uint64> Ids;
	Host->ItemWorld().QueryDisc(Host->HeroFeet(), C.Range, Ids);
	const FVector Hero = Host->HeroFeet();
	FVector From = Hero + FVector(0.0, 0.0, 1.2);
	// Un exemplaire de plus = un rebond de plus, pas plus de dégâts
	for (int32 i = 0; i < Ids.Num() && i < C.TargetsBase + Count; ++i)
	{
		FVector Feet;
		if (!Host->ItemWorld().TargetFeet(Ids[i], Feet)) { continue; }
		const FVector To = Feet + BSItemEffectsDetail::BodyHeight;
		Cue(TEXT("overcharge_chain"), EBSItemCue::Line, From, To, 0.f);
		Strike(Ids[i], TEXT("chain"), C.Damage, C.Knockback, Hero, false, 0.f, TEXT("foudre"));
		From = To;
	}
}

// --- Compétence et dash ------------------------------------------------------------------------------------------------

void FBSItemEffects::OnSkillUsed()
{
	const FVector Feet = Host->HeroFeet();
	if (Stacks(TEXT("skill_empower")) > 0)
	{
		State.EmpowerCharges = Config->SkillEmpower.Charges;
		Cue(TEXT("skill_empower"), EBSItemCue::Ready, Feet, Feet, Config->SkillEmpower.Ring);
	}
	const int32 Novas = Stacks(TEXT("skill_nova"));
	if (Novas > 0)
	{
		StrikeArea(Feet, Config->SkillNova.Area, Novas, TEXT("skill_nova"));
	}
	const int32 Fans = Stacks(TEXT("skill_fan"));
	if (Fans > 0)
	{
		const auto& C = Config->SkillFan;
		const TCHAR* Sound = BSItemEffectsDetail::BladeSound;
		for (const FVector& Dir : BSItemEffectRules::FanDirs(Host->HeroAimDir(), C.Count, C.SpreadDeg))
		{
			StrikeLine(Feet + Dir * 0.5, Dir, C.Length, C.HalfWidth, C.Damage * Fans, C.Knockback, TEXT("skill_fan"), Sound);
			Sound = TEXT("");   // un seul son pour tout l'éventail
		}
	}
	const int32 Wards = Stacks(TEXT("skill_ward"));
	if (Wards > 0)
	{
		GiveWard(Config->SkillWard.Shield * Wards, Config->SkillWard.DurationTicks);
		Cue(TEXT("skill_ward"), EBSItemCue::Pulse, Feet, Feet, Config->SkillWard.Ring);
	}
	if (Stacks(TEXT("skill_dash_reset")) > 0)
	{
		Host->ResetDashCooldown();
		Cue(TEXT("skill_dash_reset"), EBSItemCue::Pulse, Feet, Feet, 0.f);
	}
	Gesture(FBSItemGesture::EOn::Skill, Feet, Feet);
}

void FBSItemEffects::GiveWard(float Shield, int32 DurationTicks)
{
	// Pas de cumul de deux boucliers : le plus fort reste, la durée repart
	const int32 Now = Host->ItemTick();
	State.Ward = FMath::Max(Now < State.WardEndTick ? State.Ward : 0.f, Shield);
	State.WardEndTick = FMath::Max(Now < State.WardEndTick ? State.WardEndTick : 0, Now + DurationTicks);
}

void FBSItemEffects::OnDashStart(const FVector& From)
{
	const int32 Echoes = Stacks(TEXT("dash_echo"));
	if (Echoes > 0) { StrikeArea(From, Config->DashEcho.Area, Echoes, TEXT("dash_echo")); }
	Gesture(FBSItemGesture::EOn::DashStart, From, From);
}

void FBSItemEffects::OnDashEnd(const FVector& From, const FVector& To)
{
	const int32 Landings = Stacks(TEXT("dash_landing"));
	if (Landings > 0)
	{
		StrikeArea(To, Config->DashLanding.Area, Landings, TEXT("dash_landing"), TEXT(""), 0, Config->DashLanding.Stun);
	}
	if (Stacks(TEXT("dash_strike")) > 0)
	{
		State.bStrikeArmed = true;   // une seule frappe armée, pas de cumul
		Cue(TEXT("dash_strike"), EBSItemCue::Ready, To, To, 0.f);
	}
	const int32 Throughs = Stacks(TEXT("dash_through"));
	if (Throughs > 0)
	{
		const auto& C = Config->DashThrough;
		TArray<uint64> Ids;
		Host->ItemWorld().QuerySweep(From + BSItemEffectsDetail::BodyHeight, To + BSItemEffectsDetail::BodyHeight, C.Radius, Ids);
		Cue(TEXT("dash_through"), EBSItemCue::Line, From + BSItemEffectsDetail::BodyHeight, To + BSItemEffectsDetail::BodyHeight, C.Radius);
		bool bTouched = false;
		for (const uint64 Id : Ids)
		{
			FVector Feet;
			const bool bSeen = Host->ItemWorld().TargetFeet(Id, Feet);
			if (Strike(Id, TEXT("dash_through"), C.Damage * Throughs, C.Knockback, From, true, C.Stun, TEXT("foudre")))
			{
				bTouched = true;
				if (bSeen) { Cue(TEXT("dash_through"), EBSItemCue::Pulse, Feet, Feet, C.HitRing); }
			}
		}
		if (bTouched) { Cue(TEXT("dash_through"), EBSItemCue::Pulse, To, To, C.EndRing); }
	}
	Gesture(FBSItemGesture::EOn::DashEnd, To, From);
}

// --- Éliminations --------------------------------------------------------------------------------------------------------

void FBSItemEffects::OnKill(uint64 VictimId, const FVector& VictimFeet, const FString& HitTag)
{
	if (Host->HeroHealth() <= 0.f)
	{
		return;
	}
	const FVector Feet = Host->HeroFeet();
	// Profondeur 1, reconnue à l'étiquette : la mort peut être annoncée après coup par le moteur
	if (!(HitTag == TEXT("kill_burst")) && !(HitTag == TEXT("kill_shards")) && !(HitTag == TEXT("kill_pulse")))
	{
		KillShards(VictimId, VictimFeet);
		KillPulse();
		const int32 Bursts = Stacks(TEXT("kill_burst"));
		if (Bursts > 0) { StrikeArea(VictimFeet, Config->KillBurst.Area, Bursts, TEXT("kill_burst"), TEXT("explosion"), VictimId); }
		if (!FBSItemGesture::IsGestureTag(HitTag)) { Gesture(FBSItemGesture::EOn::Kill, VictimFeet, Feet, 1, HitTag); }
	}
	const int32 Vampires = Stacks(TEXT("vampire_kill"));
	if (Vampires > 0) { Host->HealHero(Config->VampireKill.Heal * Vampires); }
	const int32 Glasses = Stacks(TEXT("hourglass"));
	if (Glasses > 0)
	{
		Host->CutDashCooldown(Config->Hourglass.Cut * Glasses);
		Host->CutSkillCooldown(Config->Hourglass.Cut * Glasses);
	}
	if (BreathRecharge <= 0 && State.BreathKillsLeft > 0 && --State.BreathKillsLeft == 0)
	{
		Cue(TEXT("last_breath"), EBSItemCue::Ready, Feet, Feet, Config->LastBreath.Ring);
	}
}

void FBSItemEffects::KillShards(uint64 VictimId, const FVector& At)
{
	const int32 Count = Stacks(TEXT("kill_shards"));
	if (Count <= 0)
	{
		return;
	}
	const auto& C = Config->KillShards;
	TArray<uint64> Ids;
	Host->ItemWorld().QueryDisc(At, C.Range, Ids);
	int32 Sent = 0;
	for (const uint64 Id : Ids)
	{
		// QueryDisc trie déjà du plus proche au plus loin ; le centre de la cible doit être à portée
		FVector Feet;
		if (Sent >= C.Count) { break; }
		if (Id == VictimId || !Host->ItemWorld().TargetFeet(Id, Feet) || (Feet - At).Size() > C.Range) { continue; }
		++Sent;
		Cue(TEXT("kill_shards"), EBSItemCue::Line, At + BSItemEffectsDetail::BodyHeight, Feet + BSItemEffectsDetail::BodyHeight, 0.f);
		Strike(Id, TEXT("kill_shards"), C.Damage * Count, C.Knockback, At, false);
	}
}

void FBSItemEffects::KillPulse()
{
	const int32 Count = Stacks(TEXT("kill_pulse"));
	if (Count > 0 && BSItemEffectRules::Step(State.PulseKills, 1, Config->KillPulse.KillsNeeded) > 0)
	{
		Host->HealHero(Host->HeroMaxHealth() * Config->KillPulse.HealRatio * Count);
		StrikeArea(Host->HeroFeet(), Config->KillPulse.Area, Count, TEXT("kill_pulse"));
	}
}

void FBSItemEffects::OnHitDealt(float Dealt)
{
	if (!IsRiposteActive() || Host->HeroHealth() <= 0.f)
	{
		return;
	}
	const float Cap = Config->LastBreath.RiposteHealCap * Host->HeroMaxHealth();
	const float Amount = BSItemEffectRules::RiposteHeal(Dealt, Config->LastBreath.RiposteHeal, Cap - State.RiposteHealed,
		Host->HeroMaxHealth() - Host->HeroHealth());
	if (Amount > 0.f)
	{
		State.RiposteHealed += Amount;
		Host->HealHero(Amount);
	}
}

// --- Coups reçus ---------------------------------------------------------------------------------------------------------

float FBSItemEffects::Absorb(float Damage)
{
	if (State.Ward <= 0.f)
	{
		return Damage;
	}
	const float Passed = BSItemEffectRules::WardAbsorb(Damage, State.Ward, Host->ItemTick(), State.WardEndTick);
	if (Passed < Damage)
	{
		Cue(TEXT("skill_ward"), State.Ward > 0.f ? EBSItemCue::Pulse : EBSItemCue::Broken, Host->HeroFeet(), Host->HeroFeet(),
			State.Ward > 0.f ? 0.f : Config->SkillWard.Ring);
	}
	return Passed;
}

bool FBSItemEffects::TrySecondWind(float Damage)
{
	const float Health = Host->HeroHealth();
	const bool bCape = bBreathAllowed && State.BreathKillsLeft <= 0 && Stacks(TEXT("last_breath")) > 0;
	if (Health <= 0.f || Health - Damage > 0.f || (!bCape && State.DebtsUsed >= Stacks(TEXT("dette_faille"))))
	{
		return false;
	}
	Breathe();
	return true;
}

void FBSItemEffects::SetDuelBreath(bool bAllowed, int32 RechargeTicks)
{
	bBreathAllowed = bAllowed;
	BreathRecharge = RechargeTicks;
	if (BreathRecharge > 0 && State.BreathKillsLeft > 0 && Host->ItemTick() >= BreathReadyTick)
	{
		State.BreathKillsLeft = 0;
		Cue(TEXT("last_breath"), EBSItemCue::Ready, Host->HeroFeet(), Host->HeroFeet(), Config->LastBreath.Ring);
	}
}

void FBSItemEffects::Breathe()
{
	const auto& C = Config->LastBreath;
	++Breaths;
	Host->SurviveAtOneHealth(C.Invuln);
	// La cape d'abord : elle se réarme, une dette ne sert qu'une fois
	if ((!bBreathAllowed || State.BreathKillsLeft > 0 || Stacks(TEXT("last_breath")) <= 0) && State.DebtsUsed < Stacks(TEXT("dette_faille")))
	{
		++State.DebtsUsed;
		const auto& D = Config->RiftDebt;
		Host->HealHero(Host->HeroMaxHealth() * D.Heal);
		const FVector At = Host->HeroFeet();
		TArray<uint64> Near;
		Host->ItemWorld().QueryDisc(At, D.Burst.Radius, Near);
		Cue(TEXT("dette_faille"), EBSItemCue::Burst, At, At, D.Burst.Radius, TEXT(""), D.Shake);
		for (const uint64 Id : Near) { Strike(Id, TEXT("dette_faille"), D.Burst.Damage, D.Burst.Knockback, At, true); }
		return;
	}
	State.RiposteEndTick = Host->ItemTick() + C.RiposteTicks;
	State.RiposteHealed = 0.f;
	State.BreathKillsLeft = C.RechargeKills;
	BreathReadyTick = Host->ItemTick() + BreathRecharge;
	// Étiquette « second_souffle » : les dégâts de l'onde ne dépendent pas des exemplaires
	const FVector Feet = Host->HeroFeet();
	TArray<uint64> Ids;
	Host->ItemWorld().QueryDisc(Feet, C.Burst.Radius, Ids);
	Cue(TEXT("last_breath"), EBSItemCue::Burst, Feet, Feet, C.Burst.Radius, TEXT(""), C.Shake);
	for (const uint64 Id : Ids)
	{
		Strike(Id, TEXT("second_souffle"), C.Burst.Damage, C.Burst.Knockback, Feet, true);
	}
}

void FBSItemEffects::OnDamageTaken(const FBSItemHurt& Hurt)
{
	using namespace BSItemEffectsDetail;
	const int32 Tick = Host->ItemTick();
	const int32 Bulwarks = Stacks(TEXT("bulwark_pulse"));
	if (Bulwarks > 0 && !Hurt.bSoft && Host->HeroHealth() > 0.f && Tick >= State.BulwarkReadyTick)
	{
		State.BulwarkReadyTick = Tick + Config->BulwarkPulse.CooldownTicks;
		FBSItemEffectsConfig::FArea Area = Config->BulwarkPulse.Area;
		Area.Damage += Host->HeroArmor() * Config->BulwarkPulse.ArmorRatio;
		StrikeArea(Host->HeroFeet(), Area, Bulwarks, TEXT("bulwark_pulse"), PulseSound);
	}
	Thorns(Hurt);
	BloodNova(Hurt);
	if (Hurt.bSoft || Host->HeroHealth() <= 0.f)
	{
		return;
	}
	while (Moves.Each.Num() < Config->Gestures.Num()) { Moves.Each.Add(FBSItemGestureState::FOne()); }
	for (int32 i = 0; i < Config->Gestures.Num(); ++i)
	{
		const FBSItemGesture& G = Config->Gestures[i];
		if (G.StoreRatio > 0.f && Stacks(*G.Id) > 0) { Moves.Each[i].Stored = FMath::Min(Moves.Each[i].Stored + Hurt.Base * G.StoreRatio, G.StoreCap); }
	}
	FVector Attacker;
	const bool bSeen = Hurt.AttackerId != 0 && Host->ItemWorld().TargetFeet(Hurt.AttackerId, Attacker);
	Gesture(FBSItemGesture::EOn::Hurt, bSeen ? Attacker : Host->HeroFeet(), Host->HeroFeet());
	const int32 Shocks = Stacks(TEXT("guard_shock"));
	if (Shocks > 0 && BSItemEffectRules::Step(State.ShockBlows, 1, Config->GuardShock.BlowsNeeded) > 0)
	{
		StrikeArea(Host->HeroFeet(), Config->GuardShock.Area, Shocks, TEXT("guard_shock"), PulseSound);
	}
	const int32 Recharges = Stacks(TEXT("hurt_recharge"));
	if (Recharges > 0 && Tick >= State.RechargeReadyTick)
	{
		State.RechargeReadyTick = Tick + Config->HurtRecharge.CooldownTicks;
		Host->CutSkillCooldown(Config->HurtRecharge.Cut * Recharges);
		Cue(TEXT("hurt_recharge"), EBSItemCue::Pulse, Host->HeroFeet(), Host->HeroFeet(), Config->HurtRecharge.Ring);
	}
}

void FBSItemEffects::Thorns(const FBSItemHurt& Hurt)
{
	const int32 Count = Stacks(TEXT("thorns"));
	FVector Feet;
	if (Count <= 0 || Hurt.bSoft || Hurt.AttackerId == 0 || !Host->ItemWorld().TargetFeet(Hurt.AttackerId, Feet))
	{
		return;
	}
	const auto& C = Config->Thorns;
	const FVector Hero = Host->HeroFeet();
	if ((Feet - Hero).Size() > C.Range)
	{
		return;   // tirs et frappes lointaines : seule la mêlée se pique
	}
	const float Damage = BSItemEffectRules::ThornsDamage(FMath::Max(Hurt.Base, Hurt.Lost), C.Ratio, C.Flat, Count);
	if (Strike(Hurt.AttackerId, TEXT("thorns"), Damage, C.Knockback, Hero, false, C.Stun))
	{
		Cue(TEXT("thorns"), EBSItemCue::Line, Hero + BSItemEffectsDetail::BodyHeight, Feet + BSItemEffectsDetail::BodyHeight, 0.f);
	}
}

void FBSItemEffects::BloodNova(const FBSItemHurt& Hurt)
{
	const int32 Count = Stacks(TEXT("blood_nova"));
	const auto& C = Config->BloodNova;
	const int32 Tick = Host->ItemTick();
	if (Count <= 0 || !BSItemEffectRules::NovaTriggers(Hurt.HealthBefore, Host->HeroHealth(), Host->HeroMaxHealth(), C.Threshold,
		Tick, State.NovaReadyTick))
	{
		return;
	}
	State.NovaReadyTick = Tick + C.CooldownTicks;
	Host->HealHero(Host->HeroMaxHealth() * C.HealRatio * Count);
	StrikeArea(Host->HeroFeet(), C.Area, Count, TEXT("blood_nova"), BSItemEffectsDetail::PulseSound);
}
