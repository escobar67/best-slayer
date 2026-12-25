// Réglages du Débordement : aucune clé de pvp.json ne reste sans lecteur, et les règles qui dormaient dans les données
// changent vraiment un duel (armure contre l'élémentaire, PV d'objets, protections, équilibre des quatre héros).

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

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
	const FWaived Waived[] = {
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

	const FWaived* WaiverOf(const FString& Key)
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

	inline TArray<FBlow> Rotation(const char* Id, const FBuild& B)
	{
		const IBSPvpNumbers& N = BSPvpTestData::Hero(Id);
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
					Cast(21 * Pulses, Num(N, TEXT("skill.detonation_damage")), false);
				}
				else { Cast(0, Skill * 0.5f, false); Cast(20, Skill + Num(N, TEXT("skill.mark_bonus")), false); }
				Next = static_cast<float>(T) + Num(N, TEXT("skill.cooldown")) * 60.f * B.Cooldown;
				T += 14;
			}
			const bool bLast = Step == 2;
			const FString Root = bLast ? FString(TEXT("attack.finisher_phases.")) : FString(TEXT("attack.phases."));
			int32 Phases[3] = {};
			for (int32 I = 0; I < 3; ++I) { Phases[I] = FMath::Max(1, FMath::RoundToInt(Num(N, *(Root + FString::FromInt(I))) / B.Cadence)); }
			Out.Add(FBlow{T + Phases[0], Num(N, *(FString(TEXT("attack.combo_damage.")) + FString::FromInt(Step))), !bMage, bLast ? TEXT("finisher") : TEXT("combo")});
			T += Phases[0] + Phases[1] + Phases[2];
			Step = (Step + 1) % 3;
		}
		Out.Sort([](const FBlow& L, const FBlow& R) { return L.Tick != R.Tick ? L.Tick < R.Tick : L.Base < R.Base; });
		return Out;
	}

	/** Secondes pour tuer, six coups sur dix au but. bOld : armure et PV d'objets comme avant (règle du solo, sans plafond). */
	inline float TimeToKill(const char* From, const char* To, const FBuild& B, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M, bool bOld = false)
	{
		const IBSPvpNumbers& Body = BSPvpTestData::Hero(To);
		const float Own = Num(Body, TEXT("stats.max_health"));
		const float Armor = Num(Body, TEXT("stats.armor")) + B.Armor;
		const float Max = Own + B.Health;
		const float Crit = 1.f + FMath::Min(Num(BSPvpTestData::Hero(From), TEXT("stats.crit_chance")) + B.Crit, C.CritChanceMax) * (BSPvpDuel::CritDamage(2.f, M) - 1.f);
		FBSPvpDuelVictim Victim;
		float Left = Max;
		for (const FBlow& S : Rotation(From, B))
		{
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

BS_TEST(FBSPvpSettingsReadTest, "BestSlayer.PvP.ReglagesTousLus")
{
	using namespace BSPvpSettingsKit;
	const FSpy Pvp(BSPvpTestData::TunedPvp());
	BSPvpConfig::LoadDebordement(Pvp, BSPvpTestData::Arena());
	BSPvpConfig::LoadEconomy(Pvp, BSPvpTestData::Waves());
	BSPvpConfig::LoadCombat(Pvp);
	BSPvpMatchConfig::Load(Pvp, BSPvpTestData::Waves(), BSPvpTestData::Enemies());

	TArray<FString> All;
	Leaves(BSPvpTestData::TunedPvp(), TEXT("combat"), All);
	Leaves(BSPvpTestData::TunedPvp(), TEXT("modes.debordement"), All);
	BS_TRUE("le fichier est bien parcouru", All.Num() > 400);
	FString Dead;
	TSet<FString> Used;
	for (const FString& Key : All)
	{
		const FWaived* Waiver = WaiverOf(Key);
		if (Waiver) { Used.Add(Waiver->Prefix); }
		if (!Pvp.Asked.Contains(Key) && !Waiver) { Dead = Dead + TEXT(" ") + Key; }
	}
	Tell("sans lecteur", Dead);
	BS_TRUE("aucune clé de pvp.json sans lecteur", Dead.IsEmpty());
	FString Stale;
	for (const FWaived& W : Waived) { if (!Used.Contains(W.Prefix)) { Stale = Stale + TEXT(" ") + W.Prefix; } }
	Tell("dispenses mortes", Stale);
	BS_TRUE("aucune dispense qui ne sert plus", Stale.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpArmorShareTest, "BestSlayer.PvP.ArmureContreElementaire")
{
	const FBSPvpCombatConfig C = BSPvpTestData::Combat();
	// Brèche, 32 d'armure : 100 de feu passaient entiers
	BS_NEAR("coup physique", BSPvpDuel::Incoming(100.f, 32.f, true, 165.f, 0.f, C), 100.0 * (1.0 - 32.0 / 182.0), 1e-3);
	BS_NEAR("feu, foudre, Faille : demi-armure", BSPvpDuel::Incoming(100.f, 32.f, false, 165.f, 0.f, C), 100.0 * (1.0 - 16.0 / 166.0), 1e-3);
	BS_NEAR("sans armure, rien ne change", BSPvpDuel::Incoming(100.f, 0.f, false, 100.f, 0.f, C), 100.0, 1e-4);
	FBSPvpCombatConfig Off = C;
	Off.ArmorNonPhysicalRatio = 0.f;
	BS_NEAR("clé absente : l'élémentaire ignore l'armure", BSPvpDuel::Incoming(100.f, 32.f, false, 165.f, 0.f, Off), 100.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSPvpItemHealthTest, "BestSlayer.PvP.PvObjetsPeses")
{
	const FBSPvpCombatConfig C = BSPvpTestData::Combat();
	BS_NEAR("aucun objet", BSPvpDuel::HealthWeight(100.f, 0.f, C), 1.0, 1e-6);
	// +100 PV d'objets sur 100 : ils valent 60 PV face à un héros, donc 160 PV utiles au lieu de 200
	BS_NEAR("+100 sur 100", 200.0 / BSPvpDuel::HealthWeight(200.f, 100.f, C), 160.0, 1e-2);
	BS_NEAR("+160 sur 100 (plafond des cartes)", 260.0 / BSPvpDuel::HealthWeight(260.f, 160.f, C), 177.42, 1e-1);
	float Before = 100.f;
	for (float Bonus = 20.f; Bonus <= 400.f; Bonus += 20.f)
	{
		const float Useful = (100.f + Bonus) / BSPvpDuel::HealthWeight(100.f + Bonus, Bonus, C);
		BS_TRUE("un objet de vie sert toujours, de moins en moins", Useful > Before && Useful - Before < 20.f);
		Before = Useful;
	}
	// Seules les sources d'objets comptent : PV du héros et niveaux restent entiers
	FBSHeroStats Stats;
	FBSStatDef Health;
	Health.Name = TEXT("max_health");
	Health.Base = 100.f;
	Stats.Define(Health);
	Stats.AddModifier(TEXT("max_health"), EBSStatLayer::Flat, 25.f, TEXT("niveau"));
	Stats.AddModifier(TEXT("max_health"), EBSStatLayer::Flat, 60.f, TEXT("item:vitalite_super_rare_pvp"));
	BS_NEAR("PV d'objets relevés", BSPvpDuel::ItemHealth(Stats), 60.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSPvpMonsterIframesTest, "BestSlayer.PvP.ProtectionDesMonstres")
{
	FBSPvpCombatConfig C = BSPvpTestData::Combat();
	FBSHeroDuelState S;
	S.bSoloInvulnerable = true; // un monstre vient de le toucher
	const FBSPvpDuelGuard Guard;
	BS_FALSE("un coup de monstre ne protège pas d'un héros", Guard.Blocks(S, 100, C));
	C.bMonsterIframesSeparate = false;
	BS_TRUE("réglage à faux : même protection pour tous", Guard.Blocks(S, 100, C));
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS // sur PC, les tests tournent sans Data/reglages
BS_TEST(FBSPvpDuelBalanceTest, "BestSlayer.PvP.DuelEquilibre")
{
	using namespace BSPvpSettingsKit;
	const FBSPvpCombatConfig Was = BSPvpTestData::Combat();
	const FBSPvpCombatConfig Now = BSPvpConfig::LoadCombat(BSPvpTestData::TunedPvp());
	const FBSPvpMatchConfig M = BSPvpTestData::Match();
	FBuild Mid;
	Mid.Power = 0.5f; Mid.Cadence = 1.35f; Mid.Skill = 1.6f; Mid.Cooldown = 0.75f; Mid.Health = 80.f; Mid.Armor = 40.f; Mid.Crit = 0.15f;
	FBuild Late;
	Late.Power = 0.9f; Late.Cadence = 1.7f; Late.Skill = 2.3f; Late.Cooldown = 0.55f; Late.Health = 160.f; Late.Armor = 80.f; Late.Crit = 0.3f;
	const FBuild Stages[] = {FBuild(), Mid, Late};
	const char* Names[] = {"début", "milieu", "fin"};
	float Low[2] = {99.f, 99.f}, High[2] = {0.f, 0.f};
	for (int32 I = 0; I < 3; ++I)
	{
		float KillWas = 0.f, KillNow = 0.f;
		const float Leads[2] = {BrecheLead(Stages[I], Was, M, true, &KillWas), BrecheLead(Stages[I], Now, M, false, &KillNow)};
		std::printf("        Brèche, %s : avance x%.2f -> x%.2f ; elle tue en %.1f s -> %.1f s\n", Names[I], Leads[0], Leads[1], KillWas, KillNow);
		for (int32 K = 0; K < 2; ++K) { Low[K] = FMath::Min(Low[K], Leads[K]); High[K] = FMath::Max(High[K], Leads[K]); }
		BS_TRUE("Brèche ne s'effondre plus en cours de partie", Leads[1] > 0.95f && Leads[1] < 1.35f);
		BS_TRUE("un duel dure entre 6 et 16 s", KillNow > 6.f && KillNow < 16.f);
	}
	BS_TRUE("son avance varie moins du début à la fin", High[1] / Low[1] < High[0] / Low[0]);
	const float FixWas = BSPvpFindNamed(Was.HeroDamageTaken, TEXT("breche"), 1.f);
	const float FixNow = BSPvpFindNamed(Now.HeroDamageTaken, TEXT("breche"), 1.f);
	BS_TRUE("correctif de dégâts subis nettement plus petit", FixNow - 1.f < 0.6f * (FixWas - 1.f));
	BS_PASS;
}
#endif

#endif
