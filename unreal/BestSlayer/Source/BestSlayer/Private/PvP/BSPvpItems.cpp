#include "PvP/BSPvpItems.h"

#include "PvP/BSPvpConfig.h"
#include "PvP/BSPvpMatchState.h"

namespace BSPvpItemsDetail
{
	const TCHAR* const Grudge = TEXT("bouclier_rancune");
	const TCHAR* const Grave = TEXT("pas_fossoyeur");
	const TCHAR* const Relay = TEXT("relais_foule");
	const TCHAR* const Hooves = TEXT("sabots_foudre");
	const TCHAR* const Last = TEXT("dernier_elan");
	const TCHAR* const Reap = TEXT("coup_de_grace");
	const TCHAR* const Bounce = TEXT("competence_voisine");
	const TCHAR* const Seal = TEXT("sceau_ultime");
	const TCHAR* const Guard = TEXT("garde_brisee");
	const TCHAR* const Mourn = TEXT("bouclier_dernier_coup");
	const TCHAR* const Bark = TEXT("ecorce_vive");
	const TCHAR* const Pact = TEXT("pacte_sang");
	const TCHAR* const Purse = TEXT("poche_profonde");
	const TCHAR* const Bet = TEXT("pari_combat");
	const TCHAR* const Glass = TEXT("sablier_fele");

	/** Un nouveau lancer de compétence recharge les rebonds après ce répit. */
	constexpr float CastGapS = 1.f;

	/** Lit les réglages d'un objet : F(« clé », champ). */
	struct FReader
	{
		const IBSPvpNumbers& J;
		FString Root;
		void F(const TCHAR* Key, float& Out) const
		{
			double V = 0.0;
			if (J.Number(Root + Key, V)) { Out = static_cast<float>(V); }
		}
		void I(const TCHAR* Key, int32& Out) const
		{
			float V = static_cast<float>(Out);
			F(Key, V);
			Out = FMath::RoundToInt(V);
		}
	};

	/** Distance d'un point au trajet From → To. */
	double ToPath(const FVector2D& P, const FVector2D& From, const FVector2D& To)
	{
		const FVector2D Way = To - From;
		const double Len2 = Way.X * Way.X + Way.Y * Way.Y;
		const double K = Len2 > 0.0 ? FMath::Clamp(((P.X - From.X) * Way.X + (P.Y - From.Y) * Way.Y) / Len2, 0.0, 1.0) : 0.0;
		return FVector2D::Distance(P, From + Way * K);
	}
}

FBSPvpItemsConfig FBSPvpItemsConfig::Load(const IBSPvpNumbers& Json)
{
	using namespace BSPvpItemsDetail;
	FBSPvpItemsConfig C;
	const auto At = [&Json](const TCHAR* Id) { return FReader{Json, FString(TEXT("items.")) + Id + TEXT(".params.")}; };
	const FReader G = At(BSPvpItemsDetail::Grudge);
	G.F(TEXT("trigger_min_hit_share"), C.Grudge.MinHitShare);
	G.F(TEXT("shield_share"), C.Grudge.ShieldShare);
	G.F(TEXT("duration_s"), C.Grudge.DurationS);
	G.F(TEXT("cooldown_s"), C.Grudge.CooldownS);
	const FReader V = At(BSPvpItemsDetail::Grave);
	V.F(TEXT("slow_hero"), C.Grave.Slow);
	V.F(TEXT("slow_hero_s"), C.Grave.SlowS);
	V.F(TEXT("pass_radius_m"), C.Grave.RadiusM);
	V.F(TEXT("pass_height_m"), C.Grave.HeightM);
	V.F(TEXT("follow_bonus"), C.Grave.Follow);
	V.F(TEXT("follow_s"), C.Grave.FollowS);
	const FReader R = At(BSPvpItemsDetail::Relay);
	R.F(TEXT("heal_share_kill"), C.Relay.Kill);
	R.F(TEXT("heal_share_elite"), C.Relay.Elite);
	R.F(TEXT("hero_kill_share"), C.Relay.Hero);
	R.F(TEXT("radius_m"), C.Relay.RadiusM);
	R.F(TEXT("far_share"), C.Relay.FarShare);
	R.F(TEXT("ally_share"), C.Relay.AllyShare);
	R.F(TEXT("ally_radius_m"), C.Relay.AllyRadiusM);
	const FReader H = At(BSPvpItemsDetail::Hooves);
	H.F(TEXT("charge_after_s"), C.Hooves.ChargeS);
	H.F(TEXT("min_speed_share"), C.Hooves.MinSpeedShare);
	H.F(TEXT("dash_distance_mult"), C.Hooves.DashMult);
	H.F(TEXT("dash_extra_m"), C.Hooves.ExtraM);
	H.F(TEXT("dash_pauses_charge"), C.Hooves.DashPauses);
	const FReader L = At(BSPvpItemsDetail::Last);
	L.F(TEXT("hp_below"), C.Last.HealthBelow);
	L.F(TEXT("speed_bonus"), C.Last.Speed);
	L.F(TEXT("speed_bonus_after_hero_hit"), C.Last.SpeedHurt);
	L.F(TEXT("hero_hit_window_s"), C.Last.HurtWindowS);
	L.F(TEXT("linger_s"), C.Last.LingerS);
	const FReader E = At(BSPvpItemsDetail::Reap);
	E.F(TEXT("execute_below"), C.Reap.Monster);
	E.F(TEXT("elite_below"), C.Reap.Elite);
	E.F(TEXT("hero_below"), C.Reap.Hero);
	const FReader N = At(BSPvpItemsDetail::Bounce);
	N.F(TEXT("range_m"), C.Bounce.RangeM);
	N.F(TEXT("share"), C.Bounce.Share);
	N.I(TEXT("max_bounces"), C.Bounce.Max);
	for (int32 I = 0;; ++I)
	{
		FString Tag;
		if (!Json.Text(N.Root + TEXT("skill_tags.") + FString::FromInt(I), Tag)) { break; }
		C.Bounce.Tags.Add(Tag);
	}
	const FReader S = At(BSPvpItemsDetail::Seal);
	S.F(TEXT("heal_share"), C.Seal.First);
	S.F(TEXT("per_extra_target"), C.Seal.Extra);
	S.F(TEXT("hero_target_share"), C.Seal.HeroExtra);
	S.F(TEXT("cap"), C.Seal.Cap);
	S.F(TEXT("window_s"), C.Seal.WindowS);
	const FReader W = At(BSPvpItemsDetail::Guard);
	W.I(TEXT("hits"), C.Guard.Hits);
	W.F(TEXT("window_s"), C.Guard.WindowS);
	W.F(TEXT("radius_m"), C.Guard.RadiusM);
	W.F(TEXT("knockback"), C.Guard.KnockbackMS);
	W.F(TEXT("armor_reduction"), C.Guard.ArmorCut);
	W.F(TEXT("armor_reduction_s"), C.Guard.ArmorCutS);
	W.F(TEXT("cooldown_s"), C.Guard.CooldownS);
	W.F(TEXT("hero_hit_share"), C.Guard.HitShare);
	const FReader M = At(BSPvpItemsDetail::Mourn);
	M.F(TEXT("ally_radius_m"), C.Mourn.RadiusM);
	M.F(TEXT("shield_share"), C.Mourn.ShieldShare);
	M.F(TEXT("duration_s"), C.Mourn.DurationS);
	M.F(TEXT("cooldown_s"), C.Mourn.CooldownS);
	const FReader K = At(BSPvpItemsDetail::Bark);
	K.F(TEXT("rest_s"), C.Bark.RestS);
	K.F(TEXT("hero_hit_mult"), C.Bark.HitMult);
	const FReader P = At(BSPvpItemsDetail::Pact);
	P.F(TEXT("lifesteal"), C.Pact.Lifesteal);
	P.F(TEXT("damage_taken_mult_add"), C.Pact.TakenAdd);
	const FReader O = At(BSPvpItemsDetail::Purse);
	O.F(TEXT("drop_chance"), C.Purse.Chance);
	C.Purse.RaidChance = C.Purse.Chance;
	O.F(TEXT("raid_chance"), C.Purse.RaidChance);
	O.F(TEXT("gold_base"), C.Purse.Gold);
	O.F(TEXT("gold_per_wave"), C.Purse.GoldPerWave);
	O.F(TEXT("elite_chance"), C.Purse.EliteChance);
	O.F(TEXT("elite_mult"), C.Purse.EliteMult);
	const FReader B = At(BSPvpItemsDetail::Bet);
	B.F(TEXT("per_hit"), C.Bet.PerHit);
	B.F(TEXT("cap"), C.Bet.Cap);
	B.F(TEXT("hero_cap"), C.Bet.HeroCap);
	B.F(TEXT("reset_idle_s"), C.Bet.IdleS);
	B.I(TEXT("lost_per_hit"), C.Bet.Loss);
	const FReader T = At(BSPvpItemsDetail::Glass);
	T.F(TEXT("first_seconds"), C.Glass.Seconds);
	T.F(TEXT("speed_bonus"), C.Glass.Speed);
	const FReader Q{Json, TEXT("rules.")};
	Q.F(TEXT("p_ralenti.cap"), C.Slow.Cap);
	Q.F(TEXT("p_ralenti.exit_s"), C.Slow.ExitS);
	Q.F(TEXT("p_ralenti.immune_s"), C.Slow.ImmuneS);
	Q.F(TEXT("p_soins_objets.cap_share_per_s"), C.Heal.CapShare);
	Q.I(TEXT("p_soins_objets.window_ticks"), C.Heal.WindowTicks);
	return C;
}

// --- Règles pures ---------------------------------------------------------------------------------------------------

float FBSPvpItems::SealShare(int32 Monsters, int32 Heroes, const FBSPvpItemsConfig::FSeal& P)
{
	if (Monsters + Heroes <= 0) { return 0.f; }
	const float Extras = P.Extra * static_cast<float>(Monsters) + P.HeroExtra * static_cast<float>(Heroes) - (Monsters > 0 ? P.Extra : P.HeroExtra);
	return FMath::Min(P.First + Extras, P.Cap);
}

int32 FBSPvpItems::PurseGold(int32 Wave, bool bElite, const FBSPvpItemsConfig::FPurse& P)
{
	const float Gold = P.Gold * (1.f + P.GoldPerWave * static_cast<float>(FMath::Max(Wave, 0))) * (bElite ? P.EliteMult : 1.f);
	return FMath::Max(FMath::RoundToInt(Gold), 1);
}

float FBSPvpItems::ReapBelow(EBSPvpPrey Prey, const FBSPvpItemsConfig::FReap& P)
{
	switch (Prey)
	{
	case EBSPvpPrey::Monster: return P.Monster;
	case EBSPvpPrey::Elite: return P.Elite;
	case EBSPvpPrey::Hero: return P.Hero;
	default: return -1.f;
	}
}

// --- Porteurs ---------------------------------------------------------------------------------------------------------

FBSPvpItems::FCarrier* FBSPvpItems::Seek(int32 Slot)
{
	return Carriers.FindByPredicate([Slot](const FCarrier& C) { return C.Slot == Slot; });
}

const FBSPvpItems::FCarrier* FBSPvpItems::Find(int32 Slot) const
{
	return Carriers.FindByPredicate([Slot](const FCarrier& C) { return C.Slot == Slot; });
}

FBSPvpItems::FCarrier& FBSPvpItems::Of(int32 Slot)
{
	if (FCarrier* C = Seek(Slot)) { return *C; }
	FCarrier& Added = Carriers.AddDefaulted_GetRef();
	Added.Slot = Slot;
	Added.Body.Slot = Slot;
	Added.Body.Team = Slot % 2 != 0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu; // corrigé par le premier relevé
	Added.LastSwing = Tick;
	return Added;
}

int32 FBSPvpItems::CountOf(const FCarrier& C, const TCHAR* Special) const
{
	int32 N = 0;
	for (const FString& Id : C.Owned) { N += Id == Special ? 1 : 0; }
	return N;
}

int32 FBSPvpItems::Count(int32 Slot, const FString& Special) const
{
	const FCarrier* C = Find(Slot);
	return C ? CountOf(*C, *Special) : 0;
}

TArray<FString> FBSPvpItems::OwnedBy(int32 Slot) const
{
	const FCarrier* C = Find(Slot);
	return C ? C->Owned : TArray<FString>();
}

bool FBSPvpItems::HasAny() const
{
	return Carriers.ContainsByPredicate([](const FCarrier& C) { return C.Owned.Num() > 0; });
}

void FBSPvpItems::Take(int32 Slot, const FString& Special)
{
	using namespace BSPvpItemsDetail;
	FCarrier& C = Of(Slot);
	C.Owned.Add(Special);
	if (Special == BSPvpItemsDetail::Pact)
	{
		Host->SetBonus(Slot, Special, TEXT("damage_taken_mult"), EBSStatLayer::Mult, 1.f + Cfg.Pact.TakenAdd * static_cast<float>(CountOf(C, BSPvpItemsDetail::Pact)));
	}
	else if (Special == BSPvpItemsDetail::Bark) { C.LastSwing = Tick; }
}

float FBSPvpItems::ShieldOf(int32 Slot) const
{
	const FCarrier* C = Find(Slot);
	return C && Tick < C->ShieldEnd ? C->Shield : 0.f;
}

// --- Effets communs -----------------------------------------------------------------------------------------------------

void FBSPvpItems::Heal(FCarrier& C, float Amount, const TCHAR* Item)
{
	if (Amount <= 0.f || !C.Body.bAlive) { return; }
	const int32 Since = Tick - Cfg.Heal.WindowTicks;
	C.Heals.RemoveAll([Since](const FCarrier::FHealed& H) { return H.At <= Since; });
	float Room = C.Body.MaxHealth * Cfg.Heal.CapShare;
	for (const FCarrier::FHealed& H : C.Heals) { Room -= H.Amount; }
	const float Kept = FMath::Min(FMath::Min(Amount, Room), C.Body.MaxHealth - C.Body.Health);
	if (Kept <= 0.f) { return; }
	FCarrier::FHealed& Now = C.Heals.AddDefaulted_GetRef();
	Now.At = Tick;
	Now.Amount = Kept;
	C.Body.Health += Kept;
	Host->HealBy(C.Slot, Kept);
	if (Item) { Host->Tell(C.Slot, Item, TEXT("heal"), 0, 0.f); }
}

void FBSPvpItems::GiveShield(FCarrier& C, const TCHAR* Item, float Amount, float DurationS)
{
	// Deux boucliers ne s'ajoutent pas : le plus grand compte, le second prolonge
	const float Left = Tick < C.ShieldEnd ? C.Shield : 0.f;
	C.Shield = FMath::Max(Left, Amount);
	C.ShieldEnd = FMath::Max(Left > 0.f ? C.ShieldEnd : 0, Tick + Ticks(DurationS));
	Host->Tell(C.Slot, Item, TEXT("shield"), 0, static_cast<float>(C.ShieldEnd - Tick) / static_cast<float>(Tps));
}

bool FBSPvpItems::Slow(FCarrier& Victim, int32 From, float Value, float Seconds)
{
	FSlowed& S = Victim.Slowed;
	const bool bOn = S.Start >= 0 && Tick < S.End;
	if (!bOn && Tick < S.Immune) { return false; }
	const int32 Lasts = FMath::Max(Ticks(Seconds * Host->SlowScale(Victim.Slot)), 1);
	const float Kept = FMath::Min(Value, Cfg.Slow.Cap);
	if (!bOn)
	{
		S.Start = Tick;
		S.Value = 0.f;
		S.End = Tick;
	}
	S.End = FMath::Min(FMath::Max(S.End, Tick + Lasts), S.Start + Ticks(Cfg.Slow.ExitS));
	S.Immune = S.End + Ticks(Cfg.Slow.ImmuneS);
	if (Kept > S.Value)
	{
		S.Value = Kept;
		Host->SetBonus(Victim.Slot, BSPvpItemsDetail::Grave, TEXT("move_speed_mult"), EBSStatLayer::Mult, 1.f - Kept);
	}
	Host->Tell(From, BSPvpItemsDetail::Grave, TEXT("slow"), Victim.Slot, static_cast<float>(S.End - Tick) / static_cast<float>(Tps));
	return true;
}

void FBSPvpItems::DropBet(FCarrier& C)
{
	C.BetStacks = 0;
	if (C.BetShown == 0) { return; }
	const bool bFull = static_cast<float>(C.BetShown) * Cfg.Bet.PerHit >= Cfg.Bet.Cap - 0.0001f;
	C.BetShown = 0;
	Host->ClearBonus(C.Slot, BSPvpItemsDetail::Bet);
	if (bFull) { Host->Tell(C.Slot, BSPvpItemsDetail::Bet, TEXT("broken"), 0, 0.f); }
}

// --- Coups ----------------------------------------------------------------------------------------------------------------

void FBSPvpItems::OnHit(int32 Slot, uint64 Target, EBSPvpPrey Prey, const FString& Tag, bool bUltimate, float Damage, float HealthRatio)
{
	using namespace BSPvpItemsDetail;
	FCarrier* C = Seek(Slot);
	if (!C || C->Owned.Num() == 0 || !C->Body.bAlive || Damage <= 0.f) { return; }
	FStruck& S = C->Struck.AddDefaulted_GetRef();
	S.Target = Target;
	S.Prey = Prey;
	S.HealthRatio = HealthRatio;
	S.Damage = Damage;
	S.bSkill = Cfg.Bounce.Tags.Contains(Tag);
	if (CountOf(*C, BSPvpItemsDetail::Bet) > 0 && C->BetTick != Tick)
	{
		C->BetTick = Tick;
		C->BetStacks = FMath::Min(C->BetStacks + 1, FMath::RoundToInt(Cfg.Bet.Cap / FMath::Max(Cfg.Bet.PerHit, 0.0001f)));
	}
	if (bUltimate && CountOf(*C, BSPvpItemsDetail::Seal) > 0)
	{
		if (Tick - C->SealStart > Ticks(Cfg.Seal.WindowS))
		{
			C->SealStart = Tick;
			C->SealSeen.Reset();
			C->SealHeroes = 0;
			C->SealGiven = 0.f;
		}
		if (!C->SealSeen.Contains(Target))
		{
			C->SealSeen.Add(Target);
			C->SealHeroes += Prey == EBSPvpPrey::Hero ? 1 : 0;
		}
	}
}

void FBSPvpItems::OnDuel(int32 Attacker, int32 Victim)
{
	if (FCarrier* Hurt = Seek(Victim)) { Hurt->DuelHurt = Tick; }
	FCarrier* C = Seek(Attacker);
	if (C && CountOf(*C, BSPvpItemsDetail::Reap) > 0 && !C->ReapHeroes.Contains(Victim)) { C->ReapHeroes.Add(Victim); }
}

float FBSPvpItems::DuelFactor(int32 Attacker, int32 Victim)
{
	float K = 1.f;
	if (const FCarrier* C = Find(Attacker); C && C->BetStacks > 0) { K += FMath::Min(static_cast<float>(C->BetStacks) * Cfg.Bet.PerHit, Cfg.Bet.HeroCap); }
	if (FCarrier* C = Seek(Attacker); C && C->FollowOn == Victim && C->FollowOn > 0)
	{
		if (Tick < C->FollowEnd) { K *= 1.f + Cfg.Grave.Follow; }
		C->FollowOn = 0;
	}
	if (FCarrier* Hurt = Seek(Victim); Hurt && Hurt->bBark)
	{
		Hurt->bBark = false;
		Hurt->LastSwing = Tick;
		K *= Cfg.Bark.HitMult;
		Host->Tell(Victim, BSPvpItemsDetail::Bark, TEXT("broken"), Attacker, 0.f);
	}
	return K;
}

float FBSPvpItems::Absorb(int32 Slot, float Damage)
{
	FCarrier* C = Seek(Slot);
	if (!C || C->Shield <= 0.f || Tick >= C->ShieldEnd || Damage <= 0.f) { return Damage; }
	const float Kept = FMath::Min(C->Shield, Damage);
	C->Shield -= Kept;
	if (C->Shield <= 0.f) { Host->Tell(Slot, BSPvpItemsDetail::Grudge, TEXT("broken"), 0, 0.f); }
	return Damage - Kept;
}

void FBSPvpItems::OnHurt(int32 Slot, float Received, float HealthAfter, bool bSoft)
{
	using namespace BSPvpItemsDetail;
	FCarrier* C = Seek(Slot);
	if (!C || C->Owned.Num() == 0 || bSoft || Received <= 0.f) { return; }
	C->BetStacks = Cfg.Bet.Loss > 0 ? FMath::Max(C->BetStacks - Cfg.Bet.Loss, 0) : 0;
	C->RunTicks = 0;
	if (C->bHooves && !C->bHoovesSpent)
	{
		C->bHooves = false;
		Host->ClearBonus(Slot, BSPvpItemsDetail::Hooves);
		Host->Tell(Slot, BSPvpItemsDetail::Hooves, TEXT("broken"), 0, 0.f);
	}
	if (HealthAfter <= 0.f) { return; }
	if (CountOf(*C, BSPvpItemsDetail::Guard) > 0)
	{
		const int32 Since = Tick - Ticks(Cfg.Guard.WindowS);
		C->Blows.RemoveAll([Since](int32 At) { return At <= Since; });
		C->Blows.Add(Tick);
		if (C->Blows.Num() >= Cfg.Guard.Hits && Tick >= C->GuardReady) { C->bWave = true; }
	}
	if (CountOf(*C, BSPvpItemsDetail::Grudge) > 0 && Tick >= C->GrudgeReady && Received >= Cfg.Grudge.MinHitShare * C->Body.MaxHealth)
	{
		C->GrudgeReady = Tick + Ticks(Cfg.Grudge.CooldownS);
		GiveShield(*C, BSPvpItemsDetail::Grudge, Cfg.Grudge.ShieldShare * C->Body.MaxHealth, Cfg.Grudge.DurationS);
	}
}

void FBSPvpItems::OnKill(int32 Slot, EBSPvpPrey Prey, const FVector2D& At, int32 Wave, bool bRaid)
{
	using namespace BSPvpItemsDetail;
	FCarrier* C = Seek(Slot);
	if (!C || C->Owned.Num() == 0) { return; }
	const bool bBig = Prey == EBSPvpPrey::Elite || Prey == EBSPvpPrey::Boss;
	const int32 Relays = CountOf(*C, BSPvpItemsDetail::Relay);
	const float Reached = FVector2D::Distance(C->Body.At, At) <= static_cast<double>(Cfg.Relay.RadiusM) ? 1.f : Cfg.Relay.FarShare;
	if (Relays > 0 && C->Body.bAlive && Reached > 0.f)
	{
		const float Share = Reached * static_cast<float>(Relays) * (Prey == EBSPvpPrey::Hero ? Cfg.Relay.Hero : (bBig ? Cfg.Relay.Elite : Cfg.Relay.Kill));
		const TCHAR* const Shown = Prey == EBSPvpPrey::Monster ? nullptr : BSPvpItemsDetail::Relay;
		Heal(*C, Share * C->Body.MaxHealth, Shown);
		FCarrier* Near = nullptr;
		double Best = static_cast<double>(Cfg.Relay.AllyRadiusM);
		for (FCarrier& Ally : Carriers)
		{
			const double D = FVector2D::Distance(Ally.Body.At, C->Body.At);
			if (Ally.Slot == Slot || IsFoe(Ally, *C) || !Ally.Body.bAlive || D > Best) { continue; }
			Best = D;
			Near = &Ally;
		}
		if (Near) { Heal(*Near, Share * Cfg.Relay.AllyShare * Near->Body.MaxHealth, Shown); }
	}
	const int32 Pockets = CountOf(*C, BSPvpItemsDetail::Purse);
	if (Pockets > 0 && Prey != EBSPvpPrey::Hero)
	{
		int32 Purses = 0;
		if (bBig) { Purses = FMath::FloorToInt(Cfg.Purse.EliteChance * static_cast<float>(Pockets) + 0.0001f); }
		else
		{
			C->PurseShare += (bRaid ? Cfg.Purse.RaidChance : Cfg.Purse.Chance) * static_cast<float>(Pockets);
			Purses = FMath::FloorToInt(C->PurseShare + 0.0001f);
			C->PurseShare -= static_cast<float>(Purses);
		}
		if (Purses > 0) { Host->DropPurse(Slot, Purses * PurseGold(Wave, bBig, Cfg.Purse), At); }
	}
}

void FBSPvpItems::OnHeroDown(int32 Victim)
{
	const FCarrier* Fallen = Find(Victim);
	if (!Fallen) { return; }
	const FBSPvpItemBody Body = Fallen->Body;
	for (FCarrier& C : Carriers)
	{
		if (C.Slot == Victim || C.Body.Team != Body.Team || !C.Body.bAlive || CountOf(C, BSPvpItemsDetail::Mourn) == 0 || Tick < C.MournReady
			|| FVector2D::Distance(C.Body.At, Body.At) > static_cast<double>(Cfg.Mourn.RadiusM)) { continue; }
		C.MournReady = Tick + Ticks(Cfg.Mourn.CooldownS);
		GiveShield(C, BSPvpItemsDetail::Mourn, Cfg.Mourn.ShieldShare * C.Body.MaxHealth, Cfg.Mourn.DurationS);
	}
}

void FBSPvpItems::OnBreachOpened()
{
	using namespace BSPvpItemsDetail;
	bool bTeam[2] = {false, false};
	for (const FCarrier& C : Carriers) { bTeam[BSPvpTeams::Index(C.Body.Team)] |= CountOf(C, BSPvpItemsDetail::Glass) > 0; }
	for (FCarrier& C : Carriers)
	{
		// Deux Sabliers dans l'équipe ne s'ajoutent pas
		if (!bTeam[BSPvpTeams::Index(C.Body.Team)] || !C.Body.bAlive) { continue; }
		C.GlassEnd = Tick + Ticks(Cfg.Glass.Seconds);
		Host->SetBonus(C.Slot, BSPvpItemsDetail::Glass, TEXT("move_speed_mult"), EBSStatLayer::Mult, 1.f + Cfg.Glass.Speed);
		Host->Tell(C.Slot, BSPvpItemsDetail::Glass, TEXT("haste"), 0, Cfg.Glass.Seconds);
	}
}

// --- Un pas ----------------------------------------------------------------------------------------------------------------

void FBSPvpItems::PlayStruck(FCarrier& C)
{
	using namespace BSPvpItemsDetail;
	const TArray<FStruck> Struck = C.Struck;
	const TArray<int32> Heroes = C.ReapHeroes;
	C.Struck.Reset();
	C.ReapHeroes.Reset();
	const float Steal = Cfg.Pact.Lifesteal * static_cast<float>(CountOf(C, BSPvpItemsDetail::Pact));
	const int32 Neighbours = CountOf(C, BSPvpItemsDetail::Bounce);
	const bool bReaps = CountOf(C, BSPvpItemsDetail::Reap) > 0;
	for (const FStruck& S : Struck)
	{
		if (Steal > 0.f) { Heal(C, S.Damage * Steal, nullptr); }
		if (Neighbours > 0 && S.bSkill)
		{
			if (Tick - C.LastSkill > Ticks(CastGapS)) { C.Bounces = Cfg.Bounce.Max; }
			C.LastSkill = Tick;
			if (C.Bounces > 0)
			{
				--C.Bounces;
				Host->BounceFrom(C.Slot, S.Target, Cfg.Bounce.RangeM, S.Damage * Cfg.Bounce.Share * static_cast<float>(Neighbours));
			}
		}
		if (bReaps && S.Prey != EBSPvpPrey::Hero && S.HealthRatio > 0.f && S.HealthRatio < ReapBelow(S.Prey, Cfg.Reap) && Host->Reap(C.Slot, S.Target))
		{
			if (S.Prey == EBSPvpPrey::Elite) { Host->Tell(C.Slot, BSPvpItemsDetail::Reap, TEXT("reap"), 0, 0.f); }
		}
	}
	for (const int32 Victim : Heroes)
	{
		const FCarrier* Hurt = Find(Victim);
		const float Ratio = Hurt && Hurt->Body.bAlive ? Hurt->Body.Health / FMath::Max(Hurt->Body.MaxHealth, 1.f) : 0.f;
		if (Ratio > 0.f && Ratio < Cfg.Reap.Hero && ShieldOf(Victim) <= 0.f && Host->ReapHero(C.Slot, Victim)) { Host->Tell(C.Slot, BSPvpItemsDetail::Reap, TEXT("reap"), Victim, 0.f); }
	}
	// Les touches comptent pendant la fenêtre ; ce que le plafond par seconde a retenu finit de couler ensuite
	const float FlowS = Cfg.Seal.Cap / FMath::Max(Cfg.Heal.CapShare, 0.001f) + 1.f;
	if (CountOf(C, BSPvpItemsDetail::Seal) > 0 && Tick - C.SealStart <= Ticks(Cfg.Seal.WindowS + FlowS))
	{
		const float Total = SealShare(C.SealSeen.Num() - C.SealHeroes, C.SealHeroes, Cfg.Seal);
		if (Total > C.SealGiven)
		{
			const bool bFirst = C.SealGiven <= 0.f;
			// Le plafond par seconde étale le soin : ce qui n'est pas passé est repris au pas suivant
			const float Before = C.Body.Health;
			Heal(C, (Total - C.SealGiven) * C.Body.MaxHealth, bFirst ? BSPvpItemsDetail::Seal : nullptr);
			C.SealGiven += FMath::Max(C.Body.Health - Before, 0.f) / FMath::Max(C.Body.MaxHealth, 1.f);
		}
	}
}

void FBSPvpItems::StepGrave(FCarrier& C)
{
	if (!C.Body.bDashing) { C.Crossed.Reset(); return; }
	if (CountOf(C, BSPvpItemsDetail::Grave) == 0) { return; }
	for (FCarrier& Foe : Carriers)
	{
		if (!IsFoe(C, Foe) || !Foe.Body.bAlive || C.Crossed.Contains(Foe.Slot)
			|| FMath::Abs(Foe.Body.FeetM - C.Body.FeetM) > Cfg.Grave.HeightM
			|| BSPvpItemsDetail::ToPath(Foe.Body.At, C.Before, C.Body.At) > static_cast<double>(Cfg.Grave.RadiusM)) { continue; }
		C.Crossed.Add(Foe.Slot);
		if (!Slow(Foe, C.Slot, Cfg.Grave.Slow, Cfg.Grave.SlowS)) { continue; }
		C.FollowOn = Foe.Slot;
		C.FollowEnd = Tick + Ticks(Cfg.Grave.FollowS);
	}
}

void FBSPvpItems::StepHooves(FCarrier& C)
{
	if (CountOf(C, BSPvpItemsDetail::Hooves) == 0) { return; }
	if (C.bHooves)
	{
		if (C.Body.bDashing) { C.bHoovesSpent = true; }
		else if (C.bHoovesSpent)
		{
			C.bHooves = C.bHoovesSpent = false;
			C.RunTicks = 0;
			Host->ClearBonus(C.Slot, BSPvpItemsDetail::Hooves);
			Host->Tell(C.Slot, BSPvpItemsDetail::Hooves, TEXT("spent"), 0, 0.f);
		}
		return;
	}
	if (C.Body.bDashing && Cfg.Hooves.DashPauses > 0.f) { return; }
	const bool bRuns = !C.Body.bDashing && C.Body.SpeedMS >= C.Body.BaseSpeedMS * Cfg.Hooves.MinSpeedShare;
	C.RunTicks = bRuns ? C.RunTicks + 1 : 0;
	if (C.RunTicks < Ticks(Cfg.Hooves.ChargeS)) { return; }
	C.bHooves = true;
	C.bHoovesSpent = false;
	Host->SetBonus(C.Slot, BSPvpItemsDetail::Hooves, TEXT("dash_speed_mult"), EBSStatLayer::Mult, Cfg.Hooves.ExtraM > 0.f ? 1.f + Cfg.Hooves.ExtraM / FMath::Max(C.Body.DashM, 0.5f) : Cfg.Hooves.DashMult);
	Host->Tell(C.Slot, BSPvpItemsDetail::Hooves, TEXT("hooves"), 0, 0.f);
}

void FBSPvpItems::StepLast(FCarrier& C)
{
	if (CountOf(C, BSPvpItemsDetail::Last) == 0) { return; }
	const bool bLow = C.Body.Health < C.Body.MaxHealth * Cfg.Last.HealthBelow;
	C.LastLinger = bLow ? Ticks(Cfg.Last.LingerS) : FMath::Max(C.LastLinger - 1, 0);
	const float Speed = C.LastLinger <= 0 ? 0.f : (Tick - C.DuelHurt < Ticks(Cfg.Last.HurtWindowS) ? Cfg.Last.SpeedHurt : Cfg.Last.Speed);
	if (Speed == C.LastSpeed) { return; }
	const bool bStarts = C.LastSpeed <= 0.f;
	C.LastSpeed = Speed;
	if (Speed <= 0.f) { Host->ClearBonus(C.Slot, BSPvpItemsDetail::Last); return; }
	Host->SetBonus(C.Slot, BSPvpItemsDetail::Last, TEXT("move_speed_mult"), EBSStatLayer::Mult, 1.f + Speed);
	if (bStarts) { Host->Tell(C.Slot, BSPvpItemsDetail::Last, TEXT("haste"), 0, Cfg.Last.LingerS); }
}

void FBSPvpItems::StepBark(FCarrier& C)
{
	if (CountOf(C, BSPvpItemsDetail::Bark) == 0 || C.bBark) { return; }
	if (C.Body.bActing) { C.LastSwing = Tick; }
	if (Tick - C.LastSwing < Ticks(Cfg.Bark.RestS)) { return; }
	C.bBark = true;
	Host->Tell(C.Slot, BSPvpItemsDetail::Bark, TEXT("bark"), 0, 0.f);
}

void FBSPvpItems::StepBet(FCarrier& C)
{
	if (C.BetStacks > 0 && Tick - C.BetTick > Ticks(Cfg.Bet.IdleS)) { C.BetStacks = 0; }
	if (C.BetStacks == 0) { DropBet(C); return; }
	if (C.BetStacks == C.BetShown) { return; }
	C.BetShown = C.BetStacks;
	const float Bonus = FMath::Min(static_cast<float>(C.BetStacks) * Cfg.Bet.PerHit, Cfg.Bet.Cap);
	Host->SetBonus(C.Slot, BSPvpItemsDetail::Bet, TEXT("damage_mult"), EBSStatLayer::Mult, 1.f + Bonus);
	if (Bonus >= Cfg.Bet.Cap - 0.0001f) { Host->Tell(C.Slot, BSPvpItemsDetail::Bet, TEXT("bet"), 0, 0.f); }
}

void FBSPvpItems::StepGuard(FCarrier& C)
{
	if (!C.bWave) { return; }
	C.bWave = false;
	C.Blows.Reset();
	C.GuardReady = Tick + Ticks(Cfg.Guard.CooldownS);
	Host->Tell(C.Slot, BSPvpItemsDetail::Guard, TEXT("wave"), 0, Cfg.Guard.RadiusM);
	Host->PushMonsters(C.Slot, Cfg.Guard.RadiusM, Cfg.Guard.KnockbackMS);
	for (FCarrier& Foe : Carriers)
	{
		if (!IsFoe(C, Foe) || !Foe.Body.bAlive || FVector2D::Distance(C.Body.At, Foe.Body.At) > static_cast<double>(Cfg.Guard.RadiusM)) { continue; }
		// Esquivée, l'onde ne fait rien : ni armure perdue, ni message
		if (!Host->BreakHero(Foe.Slot, C.Slot, C.Body.At, Cfg.Guard.KnockbackMS, Cfg.Guard.HitShare * Foe.Body.MaxHealth)) { continue; }
		Foe.CutEnd = Tick + Ticks(Cfg.Guard.ArmorCutS);
		Host->SetBonus(Foe.Slot, BSPvpItemsDetail::Guard, TEXT("armor"), EBSStatLayer::Mult, 1.f - Cfg.Guard.ArmorCut);
		Host->Tell(C.Slot, BSPvpItemsDetail::Guard, TEXT("cut"), Foe.Slot, Cfg.Guard.ArmorCutS);
	}
}

void FBSPvpItems::Fall(FCarrier& C)
{
	using namespace BSPvpItemsDetail;
	for (const TCHAR* const Item : {BSPvpItemsDetail::Grave, BSPvpItemsDetail::Hooves, BSPvpItemsDetail::Last, BSPvpItemsDetail::Guard, BSPvpItemsDetail::Bet, BSPvpItemsDetail::Glass})
	{
		Host->ClearBonus(C.Slot, Item);
	}
	C.Struck.Reset();
	C.ReapHeroes.Reset();
	C.Blows.Reset();
	C.Heals.Reset();
	C.SealSeen.Reset();
	C.Crossed.Reset();
	C.Slowed = FSlowed();
	C.Shield = C.LastSpeed = 0.f;
	C.ShieldEnd = C.GlassEnd = C.CutEnd = C.RunTicks = C.LastLinger = C.BetStacks = C.BetShown = C.Bounces = 0;
	C.bBark = C.bHooves = C.bHoovesSpent = C.bWave = false;
	C.SealStart = -1000000;
	C.FollowOn = 0;
	Host->Tell(C.Slot, FString(), TEXT("fallen"), 0, 0.f);
}

void FBSPvpItems::Step(int32 InTick, const TArray<FBSPvpItemBody>& InBodies)
{
	Tick = InTick;
	for (const FBSPvpItemBody& B : InBodies)
	{
		FCarrier& C = Of(B.Slot);
		const bool bFell = C.bSeen && C.Body.bAlive && !B.bAlive;
		C.Before = C.bSeen ? C.Body.At : B.At;
		if (!C.bSeen || !B.bAlive || !C.Body.bAlive) { C.LastSwing = Tick; }
		C.Body = B;
		C.bSeen = true;
		if (bFell) { Fall(C); }
	}
	if (!HasAny()) { return; }
	// Tous les corps sont connus : la liste ne bouge plus pendant les effets
	for (FCarrier& C : Carriers)
	{
		if (!C.Body.bAlive) { continue; }
		if (C.Slowed.Start >= 0 && Tick >= C.Slowed.End && C.Slowed.Value > 0.f)
		{
			C.Slowed.Value = 0.f;
			Host->ClearBonus(C.Slot, BSPvpItemsDetail::Grave);
		}
		if (C.CutEnd > 0 && Tick >= C.CutEnd) { C.CutEnd = 0; Host->ClearBonus(C.Slot, BSPvpItemsDetail::Guard); }
		if (C.GlassEnd > 0 && Tick >= C.GlassEnd) { C.GlassEnd = 0; Host->ClearBonus(C.Slot, BSPvpItemsDetail::Glass); }
		PlayStruck(C);
		StepBet(C);
		StepGuard(C);
		StepGrave(C);
		StepHooves(C);
		StepLast(C);
		StepBark(C);
	}
}
