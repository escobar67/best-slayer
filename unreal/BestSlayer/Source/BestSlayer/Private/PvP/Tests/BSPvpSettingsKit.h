#pragma once

// Outils des tests de réglages et de duel : clés lues ou dormantes, et rotation de chaque héros tirée de ses données.

#include "BSPvpTestData.h"
#include "Hero/Common/BSHeroStats.h"
#include "PvP/BSPvpDuel.h"
#include "PvP/BSPvpDuelGuard.h"
#include "PvP/BSPvpMatchConfig.h"

namespace BSPvpSettingsKit
{
	/** Laisse passer les lectures et retient les clés demandées. */
	class FSpy : public IBSPvpNumbers
	{
	public:
		explicit FSpy(const IBSPvpNumbers& InSource) : Source(InSource) {}
		virtual bool Number(const FString& Key, double& Out) const override { Asked.Add(Key); return Source.Number(Key, Out); }
		virtual bool Text(const FString& Key, FString& Out) const override { Asked.Add(Key); return Source.Text(Key, Out); }
		virtual TArray<FString> Children(const FString& Prefix) const override { return Source.Children(Prefix); }
		mutable TSet<FString> Asked;

	private:
		const IBSPvpNumbers& Source;
	};

	/** Clés qui portent une valeur, en chemins à points. */
	inline void Leaves(const IBSPvpNumbers& From, const FString& Prefix, TArray<FString>& Out)
	{
		for (const FString& Child : From.Children(Prefix))
		{
			const FString Key = Prefix + TEXT(".") + Child;
			double Number = 0.0;
			FString Text;
			if (From.Number(Key, Number) || From.Text(Key, Text)) { Out.Add(Key); }
			else { Leaves(From, Key, Out); }
		}
	}

	struct FWaived
	{
		const TCHAR* Prefix;
		const TCHAR* Why;
	};
	/** Clés que ce jeu ne lit pas, et pourquoi. Une clé nouvelle n'y entre pas sans raison écrite. */
	inline const FWaived Waived[] = {
		{TEXT("modes.debordement.duration_s"), TEXT("double de end.timeout_s, seul lu ; Godot ne le lit pas non plus")},
		{TEXT("combat.predicted_hit."), TEXT("remplacé par la prévision du réseau Unreal (FBSNetForeseen)")},
		{TEXT("combat.capped_feedback.color"), TEXT("gerbe dessinée par ABSPvpEffects::PlayCapped")},
		{TEXT("combat.capped_feedback.count"), TEXT("gerbe dessinée par ABSPvpEffects::PlayCapped")},
		{TEXT("combat.capped_feedback.speed"), TEXT("gerbe dessinée par ABSPvpEffects::PlayCapped")},
		{TEXT("combat.capped_feedback.life_s"), TEXT("gerbe dessinée par ABSPvpEffects::PlayCapped")},
		{TEXT("combat.capped_feedback.size"), TEXT("gerbe dessinée par ABSPvpEffects::PlayCapped")},
		{TEXT("combat.capped_feedback.height_m"), TEXT("gerbe dessinée par ABSPvpEffects::PlayCapped")},
		{TEXT("modes.debordement.miniboss_arrival."), TEXT("mise en scène Godot ; ici ABSPvpEffects::PlayArrival")},
		{TEXT("modes.debordement.curses.curse_fog.look."), TEXT("rendu Godot ; ici ABSPvpEffects::SetFog")},
		{TEXT("modes.debordement.curses.curse_heavy.look."), TEXT("rendu Godot ; ici ABSPvpEffects::SetYoke")},
		{TEXT("modes.debordement.fanal_look."), TEXT("rendu Godot du Fanal ; seule la silhouette est lue")},
		{TEXT("modes.debordement.centre_boss.spot_"), TEXT("projecteur Godot du boss du centre")}};

	/** Nomme les clés fautives dans le journal du test. */
	inline void Tell(const char* What, const FString& Keys)
	{
#ifdef BS_CLOUD_TESTS
		if (!Keys.IsEmpty()) { std::printf("        %s :%s\n", What, *Keys); }
#endif
	}

	inline const FWaived* WaiverOf(const FString& Key)
	{
		for (const FWaived& W : Waived) { if (Key.StartsWith(W.Prefix)) { return &W; } }
		return nullptr;
	}

	/** Suite de coups d'un héros qui reste au contact : combo et compétence, tels que ses données les écrivent. */
	struct FBlow
	{
		int32 Tick = 0;
		float Base = 0.f;
		bool bPhysical = false;
		const TCHAR* Tag = TEXT("combo");
	};
	/** Cartes portées : ce que valent trois, puis six cartes de chaque famille, plafonds de base_caps compris. */
	struct FBuild
	{
		float Power = 0.f, Cadence = 1.f, Skill = 1.f, Cooldown = 1.f, Health = 0.f, Armor = 0.f, Crit = 0.f;
	};

	inline float Num(const IBSPvpNumbers& N, const TCHAR* Key, float Default = 0.f)
	{
		double V = Default;
		return N.Number(Key, V) ? static_cast<float>(V) : Default;
	}

	inline TArray<FBlow> Rotation(const char* Id, const FBuild& B, bool bTuned = false)
	{
		const IBSPvpNumbers& N = bTuned ? BSPvpTestData::TunedHero(Id) : BSPvpTestData::Hero(Id);
		// Kits d'Unreal : la chaleur du rythme, la Trempe du troisième coup et l'Acier résonant comptent aussi en duel
		const float Heat = bTuned ? Num(N, TEXT("attack.heat_bonus")) : 0.f, Temper = bTuned ? Num(N, TEXT("attack.temper_bonus")) : 0.f;
		const float Ring = bTuned ? Num(N, TEXT("passive.resonance_per_hit")) : 0.f, RingMax = Num(N, TEXT("passive.resonance_max"));
		int32 Hot = 0;
		const FString Hero(Id);
		const bool bMage = Hero == FString(TEXT("severe"));
		TArray<FBlow> Out;
		const float Skill = Num(N, TEXT("skill.damage"));
		float Next = 30.f;
		int32 Step = 0;
		for (int32 T = 0; T < 3600;)
		{
			if (static_cast<float>(T) >= Next)
			{
				const auto Cast = [&Out, &B, T](int32 After, float Damage, bool bPhysical) { Out.Add(FBlow{T + After, Damage * B.Skill, bPhysical, TEXT("skill")}); };
				if (Hero == FString(TEXT("fantassin")))
				{
					Cast(0, Skill, true);
					Cast(20, Skill * 0.5f + 3.f * Num(N, TEXT("passive.rip_damage_per_mark")), true);
				}
				else if (Hero == FString(TEXT("breche"))) { Cast(0, Skill, false); Cast(8, Skill, false); }
				else if (bMage)
				{
					const int32 Pulses = static_cast<int32>(Num(N, TEXT("skill.pulses")));
					for (int32 I = 0; I < Pulses; ++I) { Cast(21 * I, Skill, false); }
					Cast(21 * Pulses, Num(N, TEXT("skill.detonation_damage")) + (bTuned ? 0.5f * static_cast<float>(Pulses) * Num(N, TEXT("skill.detonation_per_pulse")) : 0.f), false); // la moitié des pulsations tombe
				}
				else { Cast(0, Skill * 0.5f, false); Cast(20, Skill + Num(N, TEXT("skill.mark_bonus")) + 0.25f * (Num(N, TEXT("skill.sweet_mult"), 1.f) + Num(N, TEXT("skill.early_mult"), 1.f)) * Num(N, TEXT("skill.departure_echo")), false); } // l'écho du départ : un sur deux touche, un sur deux est mûr
				Next = static_cast<float>(T) + Num(N, TEXT("skill.cooldown")) * 60.f * B.Cooldown * (bTuned ? 1.f - 0.5f * Num(N, TEXT("skill.catch_refund")) : 1.f); // une lame sur deux rattrapée
				T += 14;
			}
			const bool bLast = Step == 2;
			const FString Root = bLast ? FString(TEXT("attack.finisher_phases.")) : FString(TEXT("attack.phases."));
			int32 Phases[3] = {};
			for (int32 I = 0; I < 3; ++I) { Phases[I] = FMath::Max(1, FMath::RoundToInt(Num(N, *(Root + FString::FromInt(I))) / B.Cadence)); }
			const bool bTemper = bLast && Hot >= 3;
			const float Rhythm = (1.f + Heat * static_cast<float>(Hot)) * (bTemper ? 1.f + Temper : 1.f) * (1.f + Ring * FMath::Min(static_cast<float>(Out.Num()), RingMax) * 0.5f);
			Hot = bTemper ? 0 : FMath::Min(Hot + 1, 3);
			Out.Add(FBlow{T + Phases[0], Rhythm * Num(N, *(FString(TEXT("attack.combo_damage.")) + FString::FromInt(Step))), !bMage, bLast ? TEXT("finisher") : TEXT("combo")});
			T += Phases[0] + Phases[1] + Phases[2];
			Step = (Step + 1) % 3;
		}
		Out.Sort([](const FBlow& L, const FBlow& R) { return L.Tick != R.Tick ? L.Tick < R.Tick : L.Base < R.Base; });
		return Out;
	}

	/**
	 * L'approche, image par image : les deux héros partent à 12 m. Sévère garde 6 m en reculant (six dixièmes de sa vitesse), les
	 * autres viennent au contact ; chacun dashe de 4 m toutes les 4 s, Brèche pour rejoindre, son adversaire pour rompre.
	 * Rend, pour chaque image, l'écart entre les deux.
	 */
	inline TArray<float> Gaps(const char* One, const char* Two)
	{
		const auto Speed = [](const char* Id) { return Num(BSPvpTestData::TunedHero(Id), TEXT("stats.move_speed"), 7.f) / 60.f; };
		const auto Likes = [](const char* Id) { return FString(Id) == FString(TEXT("severe")) ? 6.f : 2.f; };
		TArray<float> Out;
		float Gap = 12.f;
		const char* const Who[2] = {One, Two};
		for (int32 T = 0; T < 3600; ++T)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				const float Want = Likes(Who[I]), Step = Speed(Who[I]);
				const bool bBreche = FString(Who[I]) == FString(TEXT("breche"));
				if (Gap > Want) { Gap = FMath::Max(Gap - Step, Want); }
				else if (Gap < Want - 0.5f) { Gap = FMath::Min(Gap + 0.6f * Step, Want); }
				if (T % 240 == 120 + 60 * I) { Gap = bBreche ? FMath::Max(Gap - 4.f, 1.5f) : Gap < 3.f ? Gap + 4.f : Gap; }
			}
			Out.Add(Gap);
		}
		return Out;
	}

	/** Secondes pour tuer, six coups sur dix au but. bOld : armure et PV d'objets comme avant (règle du solo, sans plafond). */
	inline float TimeToKill(const char* From, const char* To, const FBuild& B, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M, bool bOld = false, bool bTuned = false, bool bApproach = false)
	{
		TArray<float> Apart;
		if (bApproach) { Apart = Gaps(From, To); }
		const float Reach = Num(BSPvpTestData::TunedHero(From), TEXT("attack.range"), 3.f) + 0.5f, Cast = FMath::Max(Num(BSPvpTestData::TunedHero(From), TEXT("skill.range"), 0.f) + 0.5f, Reach);
		const IBSPvpNumbers& Body = BSPvpTestData::Hero(To);
		const float Own = Num(Body, TEXT("stats.max_health"));
		const float Armor = Num(Body, TEXT("stats.armor")) + B.Armor;
		const float Max = Own + B.Health;
		const float Crit = 1.f + FMath::Min(Num(BSPvpTestData::Hero(From), TEXT("stats.crit_chance")) + B.Crit, C.CritChanceMax) * (BSPvpDuel::CritDamage(2.f, M) - 1.f);
		FBSPvpDuelVictim Victim;
		float Left = Max;
		for (const FBlow& S : Rotation(From, B, bTuned))
		{
			if (bApproach && S.Tick < Apart.Num() && Apart[S.Tick] > (FString(S.Tag) == FString(TEXT("skill")) ? Cast : Reach)) { continue; } // trop loin : le coup part dans le vide
			FBSPvpDuelHit Hit;
			Hit.AttackerSlot = 1;
			Hit.AttackerHero = FString(From);
			Hit.VictimHero = FString(To);
			Hit.Tag = S.Tag;
			const float Raw = S.Base * Crit * 0.6f * BSPvpCombatRules::PowerFactor(B.Power, BSPvpDuel::IsCadenced(Hit.Tag) ? B.Cadence - 1.f : 0.f, C);
			Hit.PveDamage = bOld ? Raw * (S.bPhysical ? 1.f - FMath::Min(Armor / (Armor + 100.f), 0.6f) : 1.f) : BSPvpDuel::Incoming(Raw, Armor, S.bPhysical, Max, B.Health, C);
			Left -= Victim.Take(Hit, Max, S.Tick, 60, C, M).Damage;
			if (Left <= 0.f) { return static_cast<float>(S.Tick) / 60.f; }
		}
		return 99.f;
	}

	/** Avance moyenne d'un héros sur les trois autres : au-dessus de 1, il tue avant d'être tué. */
	inline float LeadOf(const char* Id, const FBuild& B, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M, bool bTuned, bool bApproach = false)
	{
		float Product = 1.f;
		for (const char* Foe : {"fantassin", "breche", "severe", "demain_9"})
		{
			if (FString(Foe) == FString(Id)) { continue; }
			Product *= TimeToKill(Foe, Id, B, C, M, false, bTuned, bApproach) / TimeToKill(Id, Foe, B, C, M, false, bTuned, bApproach);
		}
		return FMath::Pow(Product, 1.f / 3.f);
	}

	/** Avance moyenne de Brèche : au-dessus de 1, elle tue avant d'être tuée. */
	inline float BrecheLead(const FBuild& B, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M, bool bOld, float* OutKill = nullptr)
	{
		float Product = 1.f, Kill = 0.f;
		for (const char* Foe : {"fantassin", "severe", "demain_9"})
		{
			const float Mine = TimeToKill("breche", Foe, B, C, M, bOld);
			Product *= TimeToKill(Foe, "breche", B, C, M, bOld) / Mine;
			Kill += Mine / 3.f;
		}
		if (OutKill) { *OutKill = Kill; }
		return FMath::Pow(Product, 1.f / 3.f);
	}
}
