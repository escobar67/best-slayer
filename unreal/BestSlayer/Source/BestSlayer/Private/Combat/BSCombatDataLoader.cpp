#include "Combat/BSCombatDataLoader.h"

#include "Data/BSGameDataLoader.h"
#include "Dom/JsonObject.h"

#include <type_traits>

namespace
{
	/** Lecteur d'un objet JSON : chaque clé obligatoire absente ajoute une erreur « fichier > chemin : clé ». */
	struct FCombatJsonReader
	{
		TSharedPtr<FJsonObject> Obj;
		FString Where;
		TArray<FString>* Errors;
		bool bOk = true;

		FCombatJsonReader Child(const TCHAR* Key)
		{
			const TSharedPtr<FJsonObject>* Found = nullptr;
			FCombatJsonReader Out{nullptr, Where + TEXT(" > ") + Key, Errors};
			if (Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found != nullptr && Found->IsValid())
			{
				Out.Obj = *Found;
			}
			else
			{
				Errors->Add(FString::Printf(TEXT("%s : objet « %s » absent"), *Where, Key));
				bOk = false;
				Out.bOk = false;
			}
			return Out;
		}

		void Num(const TCHAR* Key, float& Out)
		{
			double V = 0.0;
			if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
			{
				Out = static_cast<float>(V);
				return;
			}
			Errors->Add(FString::Printf(TEXT("%s : nombre « %s » absent"), *Where, Key));
			bOk = false;
		}

		/** Réglage propre au portage (chemin à points) : absent, la valeur par défaut, sans erreur. Un booléen vaut 1 ou 0. */
		float Tuned(const TCHAR* Path, float Default) const
		{
			TArray<FString> Keys;
			FString(Path).ParseIntoArray(Keys, TEXT("."));
			TSharedPtr<FJsonObject> At = Obj;
			for (int32 I = 0; I + 1 < Keys.Num(); ++I)
			{
				const TSharedPtr<FJsonObject>* Next = nullptr;
				if (!At.IsValid() || !At->TryGetObjectField(Keys[I], Next) || Next == nullptr) { return Default; }
				At = *Next;
			}
			double V = 0.0;
			bool bV = false;
			if (!At.IsValid() || Keys.IsEmpty()) { return Default; }
			if (At->TryGetNumberField(Keys.Last(), V)) { return static_cast<float>(V); }
			return At->TryGetBoolField(Keys.Last(), bV) ? (bV ? 1.f : 0.f) : Default;
		}

		void Int(const TCHAR* Key, int32& Out)
		{
			double V = 0.0;
			if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
			{
				Out = FMath::RoundToInt(static_cast<float>(V));
				return;
			}
			Errors->Add(FString::Printf(TEXT("%s : nombre « %s » absent"), *Where, Key));
			bOk = false;
		}

		/** Objet facultatif (coup avancé qu'un héros n'a pas) : pas d'erreur s'il manque. */
		bool Has(const TCHAR* Key) const
		{
			const TSharedPtr<FJsonObject>* Found = nullptr;
			return Obj.IsValid() && Obj->TryGetObjectField(Key, Found) && Found != nullptr && Found->IsValid();
		}

		/** Valeur [minimum, maximum] ou nombre seul (`hero_moves.gd > scaled`). */
		void MinMax(const TCHAR* Key, float& OutMin, float& OutMax)
		{
			double V = 0.0;
			if (Obj.IsValid() && Obj->TryGetNumberField(Key, V))
			{
				OutMin = OutMax = static_cast<float>(V);
				return;
			}
			TArray<float> Pair;
			Array(Key, Pair);
			if (Pair.Num() >= 2)
			{
				OutMin = Pair[0];
				OutMax = Pair[1];
			}
		}

		void Bool(const TCHAR* Key, bool& Out)
		{
			bool V = false;
			if (Obj.IsValid() && Obj->TryGetBoolField(Key, V))
			{
				Out = V;
				return;
			}
			Errors->Add(FString::Printf(TEXT("%s : booléen « %s » absent"), *Where, Key));
			bOk = false;
		}

		void Strings(const TCHAR* Key, TArray<FString>& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Arr) || Arr == nullptr)
			{
				Errors->Add(FString::Printf(TEXT("%s : tableau « %s » absent"), *Where, Key));
				bOk = false;
				return;
			}
			Out.Reset();
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				FString Text;
				if (V.IsValid() && V->TryGetString(Text))
				{
					Out.Add(Text);
				}
			}
		}

		template <typename T>
		void Array(const TCHAR* Key, TArray<T>& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Arr) || Arr == nullptr)
			{
				Errors->Add(FString::Printf(TEXT("%s : tableau « %s » absent"), *Where, Key));
				bOk = false;
				return;
			}
			Out.Reset();
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				double D = 0.0;
				if (!V.IsValid() || !V->TryGetNumber(D))
				{
					Errors->Add(FString::Printf(TEXT("%s : « %s » contient autre chose qu'un nombre"), *Where, Key));
					bOk = false;
					return;
				}
				if constexpr (std::is_integral_v<T>)
				{
					Out.Add(static_cast<T>(FMath::RoundToInt(static_cast<float>(D))));
				}
				else
				{
					Out.Add(static_cast<T>(D));
				}
			}
		}
	};
}

namespace
{
	/** La charge du Fantassin est une ruée (strike_ticks), avec le saut et l'estoc armé qui vont avec. */
	bool HeroHasFantassinCharge(FCombatJsonReader& Combos)
	{
		return Combos.Has(TEXT("charge")) && Combos.Has(TEXT("jump_cancel")) && Combos.Has(TEXT("armed_thrust"));
	}
}

bool FBSCombatDataLoader::Parse(const TSharedPtr<FJsonObject>& Hero, const TSharedPtr<FJsonObject>& Controller,
	const TSharedPtr<FJsonObject>& Feedback, const TSharedPtr<FJsonObject>& Stats,
	FBSCombatConfig& Out, TArray<FString>& OutErrors)
{
	bool bOk = true;

	FCombatJsonReader H{Hero, TEXT("heroes/<id>.json"), &OutErrors};
	{
		FCombatJsonReader A = H.Child(TEXT("attack"));
		A.Array(TEXT("combo_damage"), Out.ComboDamage);
		A.Array(TEXT("combo_knockback"), Out.ComboKnockback);
		A.Num(TEXT("range"), Out.Range);
		A.Num(TEXT("half_angle_deg"), Out.HalfAngleDeg);
		A.Array(TEXT("phases"), Out.Phases);
		A.Array(TEXT("finisher_phases"), Out.FinisherPhases);
		A.Int(TEXT("combo_window_ticks"), Out.ComboWindowTicks);
		A.Num(TEXT("move_factor"), Out.MoveFactor);
		A.Num(TEXT("close_range"), Out.CloseRange);
		A.Num(TEXT("step_forward"), Out.StepForward);
		A.Num(TEXT("finisher_step_forward"), Out.FinisherStepForward);
		bOk &= A.bOk;

		FCombatJsonReader D = H.Child(TEXT("dash_attack"));
		D.Num(TEXT("damage"), Out.DashAttackDamage);
		D.Num(TEXT("knockback"), Out.DashAttackKnockback);
		D.Int(TEXT("strike_ticks"), Out.DashAttackStrikeTicks);
		D.Num(TEXT("strike_speed"), Out.DashAttackStrikeSpeed);
		D.Num(TEXT("hit_radius"), Out.DashAttackHitRadius);
		D.Int(TEXT("recover_ticks"), Out.DashAttackRecoverTicks);
		D.Int(TEXT("window_ticks"), Out.DashAttackWindowTicks);
		bOk &= D.bOk;

		FCombatJsonReader P = H.Child(TEXT("plunge"));
		P.Num(TEXT("damage"), Out.PlungeDamage);
		P.Num(TEXT("knockback"), Out.PlungeKnockback);
		P.Num(TEXT("radius"), Out.PlungeRadius);
		P.Num(TEXT("fall_speed"), Out.PlungeFallSpeed);
		P.Int(TEXT("recover_ticks"), Out.PlungeRecoverTicks);
		P.Int(TEXT("windup_ticks"), Out.PlungeWindupTicks);
		P.Num(TEXT("windup_rise"), Out.PlungeWindupRise);
		P.Num(TEXT("stab_offset"), Out.PlungeStabOffset);
		P.Num(TEXT("stab_radius"), Out.PlungeStabRadius);
		P.Num(TEXT("stab_damage"), Out.PlungeStabDamage);
		bOk &= P.bOk;

		FCombatJsonReader Combos = H.Child(TEXT("combos"));
		FCombatJsonReader Pause = Combos.Child(TEXT("pause_finisher"));
		Pause.Int(TEXT("pause_min"), Out.PauseMinTicks);
		Pause.Int(TEXT("pause_max"), Out.PauseMaxTicks);
		Pause.Num(TEXT("damage_mult"), Out.PauseDamageMult);
		Pause.Num(TEXT("knockback"), Out.PauseKnockback);
		Pause.Num(TEXT("radius_mult"), Out.PauseRadiusMult);
		bOk &= Pause.bOk;

		// Coups avancés : seul le Fantassin passe par ce simulateur, un autre héros peut ne pas les avoir
		if (HeroHasFantassinCharge(Combos))
		{
			FCombatJsonReader Ch = Combos.Child(TEXT("charge"));
			Ch.Int(TEXT("hold_ticks"), Out.ChargeHoldTicks);
			Ch.Int(TEXT("min_ticks"), Out.ChargeMinTicks);
			Ch.Int(TEXT("full_ticks"), Out.ChargeFullTicks);
			Ch.Num(TEXT("move_factor"), Out.ChargeMoveFactor);
			Ch.MinMax(TEXT("damage"), Out.ChargeDamageMin, Out.ChargeDamageMax);
			Ch.MinMax(TEXT("knockback"), Out.ChargeKnockbackMin, Out.ChargeKnockbackMax);
			Ch.MinMax(TEXT("strike_ticks"), Out.ChargeStrikeTicksMin, Out.ChargeStrikeTicksMax);
			Ch.Num(TEXT("strike_speed"), Out.ChargeStrikeSpeed);
			Ch.Num(TEXT("hit_radius"), Out.ChargeHitRadius);
			Ch.Int(TEXT("recover_ticks"), Out.ChargeRecoverTicks);
			bOk &= Ch.bOk;
			FCombatJsonReader Jc = Combos.Child(TEXT("jump_cancel"));
			Jc.Num(TEXT("damage"), Out.RisingDamage);
			Jc.Num(TEXT("knockback"), Out.RisingKnockback);
			Jc.Num(TEXT("half_angle_deg"), Out.RisingHalfAngleDeg);
			Jc.Num(TEXT("jump_mult"), Out.RisingJumpMult);
			Jc.Num(TEXT("finisher_mult"), Out.RisingFinisherMult);
			Jc.Bool(TEXT("window_only"), Out.bRisingWindowOnly);
			bOk &= Jc.bOk;
			FCombatJsonReader Th = Combos.Child(TEXT("armed_thrust"));
			Th.Num(TEXT("bonus_mult"), Out.ArmedThrustBonusMult);
			Th.Int(TEXT("invulnerable_ticks"), Out.ArmedThrustInvulnerableTicks);
			bOk &= Th.bOk;
		}
		bOk &= Combos.bOk;

		FCombatJsonReader S = H.Child(TEXT("stats"));
		S.Num(TEXT("move_speed"), Out.MoveSpeed);
		S.Num(TEXT("dash_cooldown"), Out.DashCooldown);
		S.Num(TEXT("max_health"), Out.MaxHealth);
		S.Num(TEXT("armor"), Out.Armor);
		bOk &= S.bOk;
		bOk &= H.bOk;
	}

	FCombatJsonReader C{Controller, TEXT("hero_controller.json"), &OutErrors};
	{
		FCombatJsonReader D = C.Child(TEXT("dash"));
		D.Num(TEXT("speed"), Out.DashSpeed);
		D.Int(TEXT("duration_ticks"), Out.DashDurationTicks);
		D.Num(TEXT("cooldown_mult_floor"), Out.DashCooldownMultFloor);
		D.Num(TEXT("cooldown_min_extra_seconds"), Out.DashCooldownMinExtraSeconds);
		D.Int(TEXT("air_dashes"), Out.AirDashes);
		D.Num(TEXT("fov_lerp_k"), Out.DashFovLerpK);
		bOk &= D.bOk;
		FCombatJsonReader M = C.Child(TEXT("movement"));
		M.Num(TEXT("acceleration"), Out.Acceleration);
		M.Num(TEXT("turn_speed"), Out.TurnSpeed);
		M.Num(TEXT("air_control"), Out.AirControl);
		bOk &= M.bOk;
		FCombatJsonReader J = C.Child(TEXT("jump"));
		J.Num(TEXT("velocity"), Out.JumpVelocity);
		J.Num(TEXT("gravity_multiplier"), Out.GravityMultiplier);
		bOk &= J.bOk;
		FCombatJsonReader I = C.Child(TEXT("input"));
		I.Num(TEXT("buffer_seconds"), Out.InputBufferSeconds);
		bOk &= I.bOk;
		FCombatJsonReader Assist = C.Child(TEXT("aim")).Child(TEXT("assist"));
		Assist.Num(TEXT("melee_snap_deg"), Out.MeleeSnapDeg);
		Assist.Num(TEXT("melee_snap_range_m"), Out.MeleeSnapRangeM);
		bOk &= Assist.bOk;
		FCombatJsonReader Aim = C.Child(TEXT("aim"));
		Aim.Num(TEXT("origin_height"), Out.AimOriginHeight);
		bOk &= Aim.bOk;
		FCombatJsonReader Rd = C.Child(TEXT("read_dodge"));
		Rd.Bool(TEXT("enabled"), Out.bReadDodge);
		Rd.Num(TEXT("refill_after_dash_seconds"), Out.ReadRefillAfterDashS);
		Rd.Num(TEXT("empowered_seconds"), Out.ReadEmpoweredS);
		Rd.Num(TEXT("damage_bonus"), Out.ReadDamageBonus);
		bOk &= Rd.bOk;
		FCombatJsonReader Sa = C.Child(TEXT("super_armor"));
		Sa.Bool(TEXT("enabled"), Out.bSuperArmor);
		Sa.Bool(TEXT("bosses_interrupt"), Out.bBossesInterrupt);
		Sa.Strings(TEXT("interrupters"), Out.SuperArmorInterrupters);
		bOk &= Sa.bOk;
		bOk &= C.bOk;
	}

	Out.Reflex.Read([&C](const TCHAR* Path, float Default) { return C.Tuned(Path, Default); },
		[&H](const TCHAR* Path, float Default) { return H.Tuned(Path, Default); });

	FCombatJsonReader F{Feedback, TEXT("feedback.json"), &OutErrors};
	{
		FCombatJsonReader Ms = F.Child(TEXT("hitstop_ms"));
		Ms.Int(TEXT("hit"), Out.HitstopHitMs);
		Ms.Int(TEXT("heavy"), Out.HitstopHeavyMs);
		Ms.Int(TEXT("crit"), Out.HitstopCritMs);
		Ms.Int(TEXT("finisher"), Out.HitstopFinisherMs);
		Ms.Int(TEXT("hurt"), Out.HitstopHurtMs);
		bOk &= Ms.bOk;
		F.Int(TEXT("hitstop_budget_ms_per_s"), Out.HitstopBudgetMsPerS);
		Out.HitstopHeavyCritMs = FMath::RoundToInt(F.Tuned(TEXT("hitstop_ms.heavy_crit"), static_cast<float>(Out.HitstopCritMs)));
		Out.HitstopTemperMs = FMath::RoundToInt(F.Tuned(TEXT("hitstop_ms.temper"), static_cast<float>(Out.HitstopFinisherMs)));
		Out.Impact.Read([&F](const TCHAR* Path, float Default) { return F.Tuned(Path, Default); });
		FCombatJsonReader Sh = F.Child(TEXT("shake"));
		Sh.Num(TEXT("hit"), Out.ShakeHit);
		Sh.Num(TEXT("crit"), Out.ShakeCrit);
		Sh.Num(TEXT("finisher"), Out.ShakeFinisher);
		Out.ShakeTemper = F.Tuned(TEXT("shake.temper"), Out.ShakeFinisher);
		Sh.Num(TEXT("hurt"), Out.ShakeHurt);
		FCombatJsonReader K = Sh.Child(TEXT("kick"));
		K.Num(TEXT("light_m"), Out.KickLightM);
		K.Num(TEXT("crit_m"), Out.KickCritM);
		K.Num(TEXT("finisher_m"), Out.KickFinisherM);
		K.Num(TEXT("in_s"), Out.KickInS);
		K.Num(TEXT("out_s"), Out.KickOutS);
		bOk &= Sh.bOk && K.bOk;
		F.Num(TEXT("shake_max_offset"), Out.ShakeMaxOffset);
		F.Num(TEXT("shake_max_roll_deg"), Out.ShakeMaxRollDeg);
		F.Num(TEXT("shake_decay_per_s"), Out.ShakeDecayPerS);
		F.Num(TEXT("dash_fov_kick"), Out.DashFovKickDeg);
		FCombatJsonReader R = F.Child(TEXT("hitstop_return"));
		R.Num(TEXT("s"), Out.HitstopReturnS);
		R.Num(TEXT("max_m"), Out.HitstopReturnMaxM);
		FCombatJsonReader Fr = F.Child(TEXT("hitstop_freeze"));
		Fr.Num(TEXT("shake_m"), Out.FreezeShakeM);
		Fr.Num(TEXT("shake_hz"), Out.FreezeShakeHz);
		bOk &= R.bOk && Fr.bOk && F.bOk;
	}

	FCombatJsonReader St{Stats, TEXT("stats.json"), &OutErrors};
	{
		FCombatJsonReader All = St.Child(TEXT("stats"));
		All.Child(TEXT("attack_speed_mult")).Num(TEXT("base"), Out.AttackSpeed);
		All.Child(TEXT("crit_chance")).Num(TEXT("base"), Out.CritChance);
		All.Child(TEXT("crit_damage")).Num(TEXT("base"), Out.CritDamage);
		All.Child(TEXT("damage_mult")).Num(TEXT("base"), Out.DamageMult);
		All.Child(TEXT("sword_reach_mult")).Num(TEXT("base"), Out.SwordReachMult);
		All.Child(TEXT("knockback_resist")).Num(TEXT("base"), Out.KnockbackResist);
		bOk &= All.bOk && St.bOk;
	}

	// Cohérence : un combo sans dégâts ou des phases incomplètes rendraient le combat injouable
	if (Out.ComboDamage.Num() == 0 || Out.ComboDamage.Num() != Out.ComboKnockback.Num())
	{
		OutErrors.Add(TEXT("heroes/<id>.json > attack : combo_damage et combo_knockback doivent avoir le même nombre de coups"));
		bOk = false;
	}
	if (Out.Phases.Num() != 3 || Out.FinisherPhases.Num() != 3)
	{
		OutErrors.Add(TEXT("heroes/<id>.json > attack : phases et finisher_phases ont 3 valeurs (préparation, coup, récupération)"));
		bOk = false;
	}
	return bOk && OutErrors.Num() == 0;
}

bool FBSCombatDataLoader::Load(const FString& DataDir, FName HeroId, FBSCombatConfig& Out, TArray<FString>& OutErrors)
{
	const TSharedPtr<FJsonObject> Hero = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("heroes") / (HeroId.ToString() + TEXT(".json")), OutErrors);
	const TSharedPtr<FJsonObject> Controller = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("hero_controller.json"), OutErrors);
	const TSharedPtr<FJsonObject> Feedback = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("feedback.json"), OutErrors);
	const TSharedPtr<FJsonObject> Stats = FBSGameDataLoader::ReadJsonFile(DataDir / TEXT("stats.json"), OutErrors);
	if (!Hero.IsValid() || !Controller.IsValid() || !Feedback.IsValid() || !Stats.IsValid())
	{
		return false;
	}
	return Parse(Hero, Controller, Feedback, Stats, Out, OutErrors);
}
