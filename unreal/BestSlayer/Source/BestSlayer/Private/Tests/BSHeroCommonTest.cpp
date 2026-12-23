// Tests de la base commune des héros du roster (Hero/Common/) : JSON aplati, stats par nom, jauge d'ultime, corps.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.HeroCommon; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh heros_commun

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSHeroStats.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "BSCombatTestUtil.h"
#include "BSHeroTestData.h"

namespace BSHeroCommonTestUtil
{
	/** Coup d'ennemi de référence : l'ennemi est derrière (recul vers +X). */
	inline FBSHeroIncomingHit Hit(float Damage, bool bInterrupts = true, bool bPhysical = true, bool bSoft = false)
	{
		FBSHeroIncomingHit H;
		H.Damage = Damage;
		H.Knockback = 8.f;
		H.From = FVector(-1, 0, 0);
		H.bInterrupts = bInterrupts;
		H.bPhysical = bPhysical;
		H.bSoft = bSoft;
		return H;
	}

	/** Même coup, vu par le Fantassin. */
	inline FBSIncomingHit AsFantassin(const FBSHeroIncomingHit& H)
	{
		FBSIncomingHit F;
		F.Damage = H.Damage;
		F.Knockback = H.Knockback;
		F.From = H.From;
		F.HeroPosition = H.HeroPosition;
		F.bPhysical = H.bPhysical;
		F.bInterrupts = H.bInterrupts;
		F.bSoft = H.bSoft;
		return F;
	}

	/** Modificateur de coup reçu réglable, qui note l'ordre des appels. */
	struct FTestHurtHook : public IBSHeroHurtHook
	{
		FBSHeroBody* Body = nullptr;
		TArray<int32>* Calls = nullptr;
		int32 Id = 0;
		float Shield = 0.f;
		float Mult = 1.f;
		bool bSave = false;
		bool bSkipSurviveCall = false;
		float HealOnHurt = 0.f;
		/** Retiré du héros dès le premier appel. */
		IBSHeroHurtHook* RemoveOnModify = nullptr;
		/** Riposte immédiate d'un ennemi à un renvoi de dégâts. */
		float NestedDamage = 0.f;
		/** Même riposte, mais dès ModifyHeroHurt. */
		float NestedOnModify = 0.f;
		int32 Modified = 0;
		int32 Saves = 0;
		int32 Hurts = 0;
		FBSHeroHurtView Last;
		FBSHeroHurtResult Nested;

		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			++Modified;
			if (Calls)
			{
				Calls->Add(Id);
			}
			if (RemoveOnModify)
			{
				Body->RemoveHurtHook(RemoveOnModify);
			}
			if (NestedOnModify > 0.f)
			{
				const float Damage = NestedOnModify;
				NestedOnModify = 0.f;
				Nested = Body->ReceiveHit(Hit(Damage), FBSHeroHitContext());
			}
			const float Absorbed = FMath::Min(Shield, Hurt.Damage);
			Shield -= Absorbed;
			return (Hurt.Damage - Absorbed) * Mult;
		}
		virtual bool PreventHeroDeath(const FBSHeroHurtView& Hurt) override
		{
			Last = Hurt;
			if (!bSave)
			{
				return false;
			}
			++Saves;
			bSave = false;
			if (!bSkipSurviveCall)
			{
				Body->SurviveLethalHit(1.f, 1.5f);
			}
			return true;
		}
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			++Hurts;
			Last = Hurt;
			if (HealOnHurt > 0.f)
			{
				Body->Heal(HealOnHurt);
			}
			if (NestedDamage > 0.f)
			{
				const float Damage = NestedDamage;
				NestedDamage = 0.f;
				Nested = Body->ReceiveHit(Hit(Damage), FBSHeroHitContext());
			}
		}
	};

	/** Corps sans armure, 100 PV : un coup de N retire N. */
	inline void SetupBare(FBSHeroBody& B)
	{
		B.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));
		B.SetArmor(0.f);
		B.SetMaxHealth(100.f, true);
	}

	/** Un corps de héros commun qui suit pas à pas le Fantassin de test (mêmes réglages, mêmes ticks). */
	struct FTwin
	{
		BSCombatTestUtil::FBody Fantassin;
		FBSHeroBody Body;
		FVector BodyVel = FVector(0, 0, 0);
		bool bBodyOverrideZ = false;

		explicit FTwin(const FBSCombatConfig& C)
		{
			Fantassin.Combat.Configure(C);
			Body.Configure(FBSHeroBodyConfig::FromCombatConfig(C));
		}
		/** Un tick des deux ; bDash lance le dash des deux au même tick. */
		void Step(bool bDash = false, bool bAttack = false)
		{
			Fantassin.Next.bDashPressed = bDash;
			Fantassin.Next.bAttackPressed = bAttack;
			Fantassin.Step();
			// Ordre du Fantassin : compteurs, puis dash en cours OU déplacement (recul freiné) et nouveau dash
			BodyVel = Body.BeginTick(FVector(0, 0, 0), true, bBodyOverrideZ);
			if (Body.IsDashing())
			{
				Body.TickDash(false);
			}
			else
			{
				BodyVel = Body.Steer(BodyVel, FVector(0, 0, 0), 1.f, true);
				if (bDash)
				{
					Body.TryDash(FVector(1, 0, 0), true);
				}
			}
		}
		FBSHeroHitContext Ctx() const
		{
			FBSHeroHitContext C;
			C.bAttacking = Fantassin.Combat.IsAttacking();
			C.bKitInvulnerable = Fantassin.Combat.IsLunging();
			return C;
		}
	};

}


/** Les deux résultats doivent être identiques, champ par champ (macro : les tests Unreal appellent TestEqual sur this). */
#define BS_EXPECT_SAME(A, B, Fa, Bo) \
	do { \
		const FBSHurtResult& Xa = (A); \
		const FBSHeroHurtResult& Xb = (B); \
		BS_EQ("Taken identique", Xb.Taken, Xa.Taken); \
		BS_TRUE("Esquive identique", Xb.bEvaded == Xa.bEvaded && Xb.bReadDodge == Xa.bReadDodge); \
		BS_TRUE("Réaction identique", Xb.bKeptAttack == Xa.bKeptAttack && Xb.bStaggered == Xa.bStaggered && Xb.bSoft == Xa.bSoft); \
		BS_TRUE("Coupures identiques", Xb.bDied == Xa.bDied && Xb.bCancelledAttack == Xa.bCancelledAttack && Xb.bCancelledDash == Xa.bCancelledDash); \
		BS_EQ("HitstopMs identique", Xb.HitstopMs, Xa.HitstopMs); \
		BS_NEAR("Trauma identique", Xb.Trauma, Xa.Trauma, 1e-6); \
		BS_NEAR("PV identiques", (Bo).GetHealth(), (Fa).GetHealth(), 1e-6); \
		BS_EQ("Invulnérabilité identique", (Bo).HurtIframesLeft(), (Fa).HurtIframesLeft()); \
		BS_EQ("Recharge du dash identique", (Bo).GetDash().CooldownTicksLeft, (Fa).GetDash().CooldownTicksLeft); \
		BS_TRUE("États identiques", (Bo).IsStaggered() == (Fa).IsStaggered() && (Bo).IsEmpowered() == (Fa).IsEmpowered() && (Bo).IsDead() == (Fa).IsDead()); \
	} while (false)

// --- JSON aplati ----------------------------------------------------------------------------------------------------

BS_TEST(FBSHeroCommonFlatJsonReadsSevereTest, "BestSlayer.HeroCommon.FlatJson.ReadsSevereFile")
{
	FBSFlatJson J;
	BS_TRUE("severe.json lu", BSHeroTestData::Load(TEXT("heroes/severe.json"), J));
	BS_NEAR("Combo : 1er coup", J.NumberOr(TEXT("attack.combo_damage.0"), -1.f), 11.0, 1e-5);
	BS_EQ("Combo : 3 coups", J.ArrayNum(TEXT("attack.combo_damage")), 3);
	BS_EQ("Motifs d'orbite", J.ArrayNum(TEXT("orbit.patterns")), 3);
	BS_TRUE("Texte d'un motif", J.TextOr(TEXT("orbit.patterns.0.name"), TEXT("")) == TEXT("epaules"));
	BS_TRUE("Booléen en 1/0", J.BoolOr(TEXT("combos.charge.blast_on_contact"), false));
	float Lo = 0.f;
	float Hi = 0.f;
	BS_TRUE("Plage [min, max]", J.Range(TEXT("combos.charge.damage"), Lo, Hi));
	BS_NEAR("Éventail : dégâts min", Lo, 14.0, 1e-5);
	BS_NEAR("Éventail : dégâts max", Hi, 28.0, 1e-5);
	BS_TRUE("Nombre seul = plage égale", J.Range(TEXT("attack.range"), Lo, Hi) && Lo == Hi);
	BS_FALSE("Clés « _ » ignorées", J.HasObject(TEXT("_doc")));

	TArray<FString> Errors;
	FBSFlatReader R(J, TEXT("severe.json"), Errors);
	BS_NEAR("Lecture obligatoire", R.Num(TEXT("skill.cooldown")), 3.6, 1e-5);
	R.Num(TEXT("skill.absente"));
	BS_EQ("Clé absente : une erreur nommée", Errors.Num(), 1);
	BS_TRUE("Erreur « fichier > clé »", Errors.Num() == 1 && Errors[0] == TEXT("severe.json > skill.absente : nombre manquant"));
	BS_PASS;
}

// --- Stats par nom (stat_block.gd) ----------------------------------------------------------------------------------

BS_TEST(FBSHeroCommonStatsSoftCapsTest, "BestSlayer.HeroCommon.Stats.SoftCapsAndBoundsMatchStatBlock")
{
	FBSFlatJson J;
	BS_TRUE("stats.json lu", BSHeroTestData::Load(TEXT("stats.json"), J));
	FBSHeroStats S;
	S.LoadCatalog(J);
	BS_TRUE("skill_damage_mult connue", S.Has(TEXT("skill_damage_mult")));
	BS_NEAR("Base sans objet", S.Get(TEXT("skill_damage_mult")), 1.0, 1e-6);

	// Couche add, rendement décroissant K = 3 : +2,0 → +1,2 (exemple de stat_block.gd)
	S.AddModifier(TEXT("skill_damage_mult"), EBSStatLayer::Add, 1.5f, TEXT("a"));
	S.AddModifier(TEXT("skill_damage_mult"), EBSStatLayer::Add, 0.5f, TEXT("b"));
	BS_NEAR("1 + soft(2, 3) = 2,2", S.Get(TEXT("skill_damage_mult")), 2.2, 1e-5);
	S.RemoveSource(TEXT("a"));
	S.RemoveSource(TEXT("b"));
	// Couche mult compressée (free 2, K 4) : ×8 → ×4,4
	S.AddModifier(TEXT("skill_damage_mult"), EBSStatLayer::Mult, 2.f, TEXT("c"));
	S.AddModifier(TEXT("skill_damage_mult"), EBSStatLayer::Mult, 4.f, TEXT("c"));
	BS_NEAR("×8 compressé en ×4,4", S.Get(TEXT("skill_damage_mult")), 4.4, 1e-5);
	BS_NEAR("Exemple ×4 → ×3,33", FBSStatValue::MultCompressed(4.f, 4.f, 2.f), 2.0 + 2.0 / 1.5, 1e-5);
	BS_NEAR("Hâte −1,1 → 0,476", FBSStatValue::HasteFactor(-1.1f), 1.0 / 2.1, 1e-5);
	BS_NEAR("Somme négative linéaire", FBSStatValue::SoftCapped(-0.3f, 3.f), -0.3, 1e-6);

	// Bornes de stats.json : crescent_count_add 0..6
	S.AddModifier(TEXT("crescent_count_add"), EBSStatLayer::Flat, 9.f, TEXT("d"));
	BS_EQ("Croissants bornés à 6", S.GetInt(TEXT("crescent_count_add")), 6);
	BS_FALSE("Stat inconnue refusée", S.AddModifier(TEXT("inconnue"), EBSStatLayer::Add, 1.f, TEXT("e")));
	BS_FALSE("Méta-progression refusée", S.AddModifier(TEXT("skill_damage_mult"), EBSStatLayer::Add, 1.f, TEXT("meta:x")));
	BS_PASS;
}

BS_TEST(FBSHeroCommonStatsOrderTest, "BestSlayer.HeroCommon.Stats.ResultDoesNotDependOnOrder")
{
	FBSStatDef D;
	D.Name = TEXT("x");
	D.Base = 1.f;
	D.SoftCap = 3.f;
	FBSHeroStats A;
	FBSHeroStats B;
	A.Define(D);
	B.Define(D);
	const float Values[] = {0.7f, 0.1f, 0.35f, 1.3f};
	for (int32 i = 0; i < 4; ++i)
	{
		A.AddModifier(TEXT("x"), EBSStatLayer::Add, Values[i], TEXT("s"));
		B.AddModifier(TEXT("x"), EBSStatLayer::Add, Values[3 - i], TEXT("s"));
	}
	BS_TRUE("Même valeur au bit près", A.Get(TEXT("x")) == B.Get(TEXT("x")));
	BS_PASS;
}

BS_TEST(FBSHeroCommonStatsItemsTest, "BestSlayer.HeroCommon.Stats.ItemsFollowItemStatMap")
{
	FBSFlatJson J;
	BSHeroTestData::Load(TEXT("stats.json"), J);
	FBSHeroStats S;
	S.LoadCatalog(J);
	const float HealthBase = S.Get(TEXT("max_health"));
	TArray<FString> Unknown;
	// max_health_add → max_health (flat) ; damage_mult_x → damage_mult (mult) ; crescent_count_add (add, même nom)
	const TArray<FString> Keys = {TEXT("max_health_add"), TEXT("damage_mult_x"), TEXT("crescent_count_add"), TEXT("pas_une_stat")};
	const TArray<float> Values = {20.f, 1.5f, 1.f, 3.f};
	BS_EQ("Trois modificateurs posés", S.ApplyItem(J, Keys, Values, TEXT("objet"), &Unknown), 3);
	BS_NEAR("PV max + 20 (couche flat)", S.Get(TEXT("max_health")), HealthBase + 20.0, 1e-4);
	BS_NEAR("Dégâts ×1,5 (couche mult)", S.Get(TEXT("damage_mult")), 1.5, 1e-5);
	BS_EQ("Un croissant de plus", S.GetInt(TEXT("crescent_count_add")), 1);
	BS_EQ("Clé inconnue signalée", Unknown.Num(), 1);
	S.RemoveSource(TEXT("objet"));
	BS_NEAR("Objet retiré", S.Get(TEXT("damage_mult")), 1.0, 1e-6);
	BS_PASS;
}

// --- Jauge d'ultime (ultimate_gauge.gd) -----------------------------------------------------------------------------

BS_TEST(FBSHeroCommonGaugeTest, "BestSlayer.HeroCommon.Gauge.GainsTagsAndDamageSlices")
{
	FBSFlatJson J;
	BSHeroTestData::Load(TEXT("heroes/severe.json"), J);
	FBSUltimateGauge G;
	G.Configure(J.NumberOr(TEXT("ultimate.charge_max"), 0.f), J.NumberOr(TEXT("ultimate.gain_hit"), 0.f),
		J.NumberOr(TEXT("ultimate.gain_kill"), 0.f), J.NumberOr(TEXT("ultimate.gain_burst"), 0.f),
		J.NumberOr(TEXT("ultimate.gain_interrupt"), 0.f), J.NumberOr(TEXT("ultimate.gain_per_5_damage_taken"), 0.f),
		J.Texts(TEXT("ultimate.tags")));
	BS_NEAR("Plafond 100", G.MaxCharge, 100.0, 1e-5);
	BS_NEAR("Touche : +0,5", G.GainHit(TEXT("combo")), 0.5, 1e-5);
	BS_NEAR("Coup de l'ultime ignoré", G.GainHit(TEXT("couronne")), 0.0, 1e-6);
	BS_NEAR("Interruption : +10", G.Gain(FBSUltimateGauge::EEvent::Interrupt), 10.0, 1e-5);
	BS_NEAR("12 dégâts subis : 2 tranches", G.TakeDamage(12.f), 2.0, 1e-5);
	BS_NEAR("+3 : la tranche suivante tombe", G.TakeDamage(3.f), 1.0, 1e-5);
	BS_FALSE("Pas pleine", G.Consume());
	G.Add(500.f);
	BS_TRUE("Pleine et plafonnée", G.IsFull() && G.Charge == G.MaxCharge);
	BS_TRUE("Signal de remplissage", G.ConsumeFilledSignal());
	BS_FALSE("Une seule fois", G.ConsumeFilledSignal());
	BS_TRUE("Lancement", G.Consume());
	BS_NEAR("Vide après lancement", G.Charge, 0.0, 1e-6);
	BS_PASS;
}

// --- Corps : non-régression croisée avec le Fantassin ---------------------------------------------------------------

BS_TEST(FBSHeroCommonBodyMatchesFantassinTest, "BestSlayer.HeroCommon.Body.MatchesFantassin")
{
	using namespace BSHeroCommonTestUtil;
	// Variantes de réglages : celui du jeu, sans armure, résistant au recul, sans esquive lue
	TArray<FBSCombatConfig> Configs;
	Configs.Add(BSCombatTestUtil::FantassinConfig());
	FBSCombatConfig C2 = BSCombatTestUtil::FantassinConfig();
	C2.Armor = 0.f;
	C2.KnockbackResist = 0.5f;
	Configs.Add(C2);
	FBSCombatConfig C3 = BSCombatTestUtil::FantassinConfig();
	C3.bReadDodge = false;
	C3.Armor = 35.f;
	Configs.Add(C3);
	const float Damages[] = {0.4f, 7.5f, 20.f, 99.f, 500.f};

	for (const FBSCombatConfig& C : Configs)
	{
		for (const float Dmg : Damages)
		{
			for (int32 Variant = 0; Variant < 4; ++Variant)
			{
				// Au repos ; non physique ; coup doux ; coup qui n'interrompt pas
				FTwin T(C);
				T.Step();
				const FBSHeroIncomingHit H = Hit(Dmg, Variant != 3, Variant != 1, Variant == 2);
				const FBSHeroHitContext CtxT = T.Ctx();
				const FBSHurtResult A = T.Fantassin.Combat.ReceiveHit(AsFantassin(H));
				const FBSHeroHurtResult B = T.Body.ReceiveHit(H, CtxT);
				BS_EXPECT_SAME(A, B, T.Fantassin.Combat, T.Body);
				// Recul du tick suivant : même vitesse horizontale et même bond
				T.Step();
				BS_NEAR("Recul transmis", B.Knockback, A.Knockback, 1e-5);
				if (A.bStaggered)
				{
					BS_TRUE("Z imposée au tick du recul", T.bBodyOverrideZ);
					BS_NEAR("Recul X identique", T.BodyVel.X, T.Fantassin.Combat.GetMove().Velocity.X, 1e-5);
					BS_NEAR("Bond identique", T.BodyVel.Z, T.Fantassin.Combat.GetMove().Velocity.Z, 1e-5);
				}
				// Deuxième coup pendant l'invulnérabilité
				const FBSHeroHitContext CtxT2 = T.Ctx();
				const FBSHurtResult A2 = T.Fantassin.Combat.ReceiveHit(AsFantassin(H));
				const FBSHeroHurtResult B2 = T.Body.ReceiveHit(H, CtxT2);
				BS_EXPECT_SAME(A2, B2, T.Fantassin.Combat, T.Body);
			}
			{
				// En plein coup du combo (super-armure), un coup qui n'interrompt pas puis un qui interrompt
				FTwin T(C);
				T.Step(false, true);
				T.Step();
				const FBSHeroIncomingHit H = Hit(Dmg, false);
				const FBSHeroHitContext CtxT = T.Ctx();
				BS_EXPECT_SAME(T.Fantassin.Combat.ReceiveHit(AsFantassin(H)), T.Body.ReceiveHit(H, CtxT), T.Fantassin.Combat, T.Body);
				FTwin U(C);
				U.Step(false, true);
				const FBSHeroIncomingHit H2 = Hit(Dmg, true);
				const FBSHeroHitContext CtxU = U.Ctx();
				BS_EXPECT_SAME(U.Fantassin.Combat.ReceiveHit(AsFantassin(H2)), U.Body.ReceiveHit(H2, CtxU), U.Fantassin.Combat, U.Body);
			}
			{
				// En dash : esquive lue (une fois par dash), recharge avancée, coup renforcé
				FTwin T(C);
				T.Step(true);
				BS_EQ("Dash au même tick", T.Body.GetDash().TicksLeft, T.Fantassin.Combat.GetDash().TicksLeft);
				const FBSHeroIncomingHit H = Hit(Dmg);
				const FBSHeroHitContext CtxT = T.Ctx();
				BS_EXPECT_SAME(T.Fantassin.Combat.ReceiveHit(AsFantassin(H)), T.Body.ReceiveHit(H, CtxT), T.Fantassin.Combat, T.Body);
				BS_EXPECT_SAME(T.Fantassin.Combat.ReceiveHit(AsFantassin(H)), T.Body.ReceiveHit(H, CtxT), T.Fantassin.Combat, T.Body);
				for (int32 i = 0; i < 20; ++i)
				{
					T.Step();
				}
				const FBSHeroHitContext CtxLate = T.Ctx();
				BS_EXPECT_SAME(T.Fantassin.Combat.ReceiveHit(AsFantassin(H)), T.Body.ReceiveHit(H, CtxLate), T.Fantassin.Combat, T.Body);
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroCommonBodyHooksTest, "BestSlayer.HeroCommon.Body.KitHooksForRosterHeroes")
{
	using namespace BSHeroCommonTestUtil;
	FBSHeroBody B;
	B.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));

	// Multiplicateur des dégâts subis (avant l'armure) et valeur de base exposée
	FBSHeroHitContext Half;
	Half.IncomingMult = 0.5f;
	FBSHeroIncomingHit H = Hit(40.f);
	H.SourceId = 7;
	H.bFromProjectile = true;
	const FBSHeroHurtResult R = B.ReceiveHit(H, Half);
	BS_NEAR("Base avant armure = 40 × 0,5", R.BaseBeforeArmor, 20.0, 1e-5);
	BS_EQ("20 contre 10 d'armure → 18", R.Taken, 18);
	BS_TRUE("Source rendue", R.SourceId == 7);
	BS_TRUE("Projectile rendu", R.bFromProjectile);

	// Coup absorbé sans réaction : PV seulement, pas de recul ni d'étourdissement
	FBSHeroBody A;
	A.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));
	FBSHeroHitContext Guard;
	Guard.bAbsorbNoReaction = true;
	Guard.bAttacking = true;
	const FBSHeroHurtResult G = A.ReceiveHit(Hit(20.f), Guard);
	BS_TRUE("Absorbé", G.bAbsorbed);
	BS_FALSE("Pas d'étourdissement", G.bStaggered || A.IsStaggered());
	BS_FALSE("Attaque gardée", G.bCancelledAttack);
	BS_EQ("Pas de gel", G.HitstopMs, 0);
	BS_TRUE("Blessé", G.Taken > 0);
	BS_FALSE("Aucune invulnérabilité courte (comme Godot)", A.IsInvulnerable());
	BS_TRUE("Rafale : le coup suivant du même tick compte aussi", A.ReceiveHit(Hit(20.f), Guard).Taken > 0);
	bool bZ = false;
	const FVector V = A.BeginTick(FVector(0, 0, 0), true, bZ);
	BS_FALSE("Aucun recul au tick suivant", bZ || V.X != 0.0);

	// Invulnérabilité propre au kit : esquivé ; esquive lue seulement si le kit la compte comme esquive
	FBSHeroBody K;
	K.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));
	FBSHeroHitContext Cast;
	Cast.bKitInvulnerable = true;
	const FBSHeroHurtResult E = K.ReceiveHit(Hit(20.f), Cast);
	BS_TRUE("Préparation de l'ultime : esquivé", E.bEvaded && !E.bReadDodge);
	Cast.bKitDodging = true;
	BS_TRUE("Percée en dash : esquive lue", K.ReceiveHit(Hit(20.f), Cast).bReadDodge);
	BS_PASS;
}

BS_TEST(FBSHeroCommonBodyDashTest, "BestSlayer.HeroCommon.Body.HeroDashAndWallStop")
{
	FBSFlatJson J;
	BSHeroTestData::Load(TEXT("heroes/severe.json"), J);
	FBSHeroBodyConfig C = FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig());
	C.ApplyHeroDash(J);
	BS_NEAR("Dash de Sévère : 21 m/s", C.DashSpeed, 21.0, 1e-5);
	BS_EQ("Dash de Sévère : 9 ticks", C.DashDurationTicks, 9);
	FBSHeroBody B;
	B.Configure(C);
	bool bZ = false;
	B.BeginTick(FVector(0, 0, 0), true, bZ);
	BS_TRUE("Dash lancé", B.TryDash(FVector(0, 2, 0), true));
	BS_NEAR("Vitesse du dash", B.DashVelocity().Y, 21.0, 1e-5);
	BS_FALSE("Pas de second dash en recharge", B.TryDash(FVector(1, 0, 0), true));
	BS_FALSE("Un tick normal", B.TickDash(false));
	BS_TRUE("Mur devant : arrêt net", B.TickDash(true));
	BS_FALSE("Plus en dash", B.IsDashing());
	BS_PASS;
}

BS_TEST(FBSHeroCommonBodySkillTest, "BestSlayer.HeroCommon.Body.SkillCooldownCutAndBuffers")
{
	// HeroKit.cooldown_after_cut : max(reste − coupe, min(reste, plancher))
	BS_NEAR("3 − 1", FBSHeroBody::CooldownAfterCut(3.f, 1.f, 0.f), 2.0, 1e-6);
	BS_NEAR("Plancher 0,5", FBSHeroBody::CooldownAfterCut(1.f, 2.f, 0.5f), 0.5, 1e-6);
	BS_NEAR("Plancher au-dessus du reste : inchangé", FBSHeroBody::CooldownAfterCut(0.3f, 2.f, 0.5f), 0.3, 1e-6);

	FBSHeroBody B;
	B.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));
	B.StartSkillCooldown(3.6f);
	BS_FALSE("Compétence en recharge", B.SkillReady());
	B.CutSkillCooldown(1.f);
	BS_NEAR("Reste 2,6 s", B.SkillCooldownLeft(), 2.6, 1e-4);
	bool bZ = false;
	for (int32 i = 0; i < 156; ++i)
	{
		B.BeginTick(FVector(0, 0, 0), true, bZ);
	}
	BS_TRUE("Prête après 156 ticks", B.SkillReady());
	B.RestoreSkillCooldown(1.8f, 3.6f);
	BS_NEAR("Partie reprise : reste", B.SkillCooldownLeft(), 1.8, 1e-4);
	BS_NEAR("Partie reprise : cadran à moitié", B.SkillCooldownRatio(), 0.5, 1e-4);
	B.RestoreSkillCooldown(0.f, 3.6f);
	BS_TRUE("Partie reprise : prête", B.SkillReady());

	// Mémoire d'entrée (0,12 s = 7 ticks) : l'appui reste valable 7 ticks après celui de l'appui
	B.PressInputs(true, false, false, false);
	for (int32 i = 0; i < 7; ++i)
	{
		B.BeginTick(FVector(0, 0, 0), true, bZ);
	}
	BS_TRUE("Encore en mémoire au 7e tick", B.AttackBuffer.IsPending());
	B.BeginTick(FVector(0, 0, 0), true, bZ);
	BS_FALSE("Oublié au 8e", B.AttackBuffer.IsPending());
	BS_PASS;
}

BS_TEST(FBSHeroCommonChainAndSettersTest, "BestSlayer.HeroCommon.Body.ArmorHealthAndDamageChain")
{
	using namespace BSHeroCommonTestUtil;
	// F1 bis (combat_math.gd) : free 4, K 3 → chaîne ×8 ramenée à 4 + 4 / (1 + 4 / 3) = 5,714 ; ×3 intacte
	BS_NEAR("Chaîne ×8 → ×5,71", 8.0 * FBSStatValue::ChainFactor(8.f, 4.f, 3.f), 4.0 + 4.0 / (1.0 + 4.0 / 3.0), 1e-4);
	BS_NEAR("Chaîne ×3 intacte", FBSStatValue::ChainFactor(3.f, 4.f, 3.f), 1.0, 1e-6);

	FBSHeroBody B;
	B.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));
	B.SetArmor(0.f);
	BS_EQ("Sans armure : 20 pleins", B.ReceiveHit(Hit(20.f), FBSHeroHitContext()).Taken, 20);
	B.SetMaxHealth(160.f, true);
	BS_NEAR("PV gardés en proportion (80 % de 160)", B.GetHealth(), 128.0, 1e-4);
	B.SetMaxHealth(100.f, false);
	BS_NEAR("PV bornés au nouveau maximum", B.GetHealth(), 100.0, 1e-4);
	BS_PASS;
}

// --- Modificateurs de coup reçu (IBSHeroHurtHook) -------------------------------------------------------------------

BS_TEST(FBSHeroCommonHurtHookNeutralTest, "BestSlayer.HeroCommon.HurtHooks.NeutralHookChangesNothing")
{
	using namespace BSHeroCommonTestUtil;
	// Les mêmes coups sur un corps nu et sur un corps avec un modificateur neutre : mêmes résultats, armure comprise
	FBSHeroBody Plain;
	FBSHeroBody Hooked;
	Plain.Configure(FBSHeroBodyConfig::FromCombatConfig(BSCombatTestUtil::FantassinConfig()));
	Hooked.Configure(Plain.GetConfig());
	FTestHurtHook Neutral;
	Neutral.Body = &Hooked;
	Hooked.AddHurtHook(&Neutral);
	int32 Landed = 0;
	for (int32 i = 0; i < 12; ++i)
	{
		FBSHeroHitContext Ctx;
		Ctx.bAttacking = i % 3 == 0;
		Ctx.bAbsorbNoReaction = i % 4 == 1;
		const FBSHeroIncomingHit H = Hit(9.f + 3.f * i, i % 2 == 0, true, i % 5 == 4);
		const FBSHeroHurtResult A = Plain.ReceiveHit(H, Ctx);
		const FBSHeroHurtResult B = Hooked.ReceiveHit(H, Ctx);
		Landed += A.bLanded ? 1 : 0;
		BS_EQ("Taken", B.Taken, A.Taken);
		BS_NEAR("Damage", B.Damage, A.Damage, 0.0);
		BS_NEAR("Damage = Taken sans modificateur", A.Damage, A.Taken, 0.0);
		BS_TRUE("Réaction", B.bLanded == A.bLanded && B.bStaggered == A.bStaggered && B.bKeptAttack == A.bKeptAttack
			&& B.bAbsorbed == A.bAbsorbed && B.bSoft == A.bSoft && B.bDied == A.bDied && B.bEvaded == A.bEvaded);
		BS_TRUE("Ressenti", B.HitstopMs == A.HitstopMs && B.Trauma == A.Trauma && B.Knockback == A.Knockback);
		BS_NEAR("PV", Hooked.GetHealth(), Plain.GetHealth(), 0.0);
		BS_EQ("Invulnérabilité", Hooked.HurtIframesLeft(), Plain.HurtIframesLeft());
		bool bZ = false;
		for (int32 t = 0; t < 40; ++t)
		{
			Plain.BeginTick(FVector(0, 0, 0), true, bZ);
			Hooked.BeginTick(FVector(0, 0, 0), true, bZ);
		}
	}
	BS_TRUE("La série va jusqu'à la mort", Plain.IsDead() && Hooked.IsDead());
	BS_EQ("Un appel par coup porté, aucun après la mort", Neutral.Modified, Landed);
	BS_PASS;
}

BS_TEST(FBSHeroCommonHurtHookModifyTest, "BestSlayer.HeroCommon.HurtHooks.ShieldAndFractionBeforeHealth")
{
	using namespace BSHeroCommonTestUtil;
	FBSHeroBody B;
	SetupBare(B);
	FTestHurtHook Ward;
	Ward.Body = &B;
	Ward.Shield = 30.f;
	B.AddHurtHook(&Ward);
	// Tout absorbé : aucun PV perdu, mais le coup réagit quand même, comme dans Godot
	const FBSHeroHurtResult Full = B.ReceiveHit(Hit(20.f), FBSHeroHitContext());
	BS_EQ("Rien de retiré", Full.Taken, 0);
	BS_EQ("L'ennemi voit un coup qui touche", Full.AfterArmor, 20);
	BS_TRUE("Le coup a porté", Full.bLanded && Full.bStaggered);
	BS_NEAR("PV intacts", B.GetHealth(), 100.0, 0.0);
	BS_TRUE("Invulnérabilité courte donnée", B.IsInvulnerable());
	BS_EQ("Après coup appelé même à 0", Ward.Hurts, 1);

	B.Reset();
	// Reste 10 de bouclier, puis un quart du reste : (20 − 10) × 0,25 = 2,5
	Ward.Mult = 0.25f;
	FBSHeroIncomingHit H = Hit(20.f);
	H.SourceId = 7;
	H.bFromProjectile = true;
	FBSHeroHitContext Ctx;
	Ctx.IncomingMult = 1.f;
	const FBSHeroHurtResult Part = B.ReceiveHit(H, Ctx);
	BS_NEAR("Dégâts fractionnaires", Part.Damage, 2.5, 1e-5);
	BS_EQ("Affiché arrondi au supérieur", Part.Taken, 3);
	BS_NEAR("PV", B.GetHealth(), 97.5, 1e-5);
	BS_TRUE("Source transmise", Ward.Last.SourceId == 7 && Ward.Last.bFromProjectile && !Ward.Last.bSoft);
	BS_NEAR("PV avant", Ward.Last.HealthBefore, 100.0, 1e-5);
	BS_NEAR("PV après", Ward.Last.HealthAfter, 97.5, 1e-5);
	BS_EQ("Entier après armure", Ward.Last.AfterArmor, 20);

	// Base brute : avant le multiplicateur et l'armure (épines, garde de Brèche)
	B.Reset();
	B.SetArmor(50.f);
	Ctx.IncomingMult = 0.5f;
	B.ReceiveHit(Hit(40.f), Ctx);
	BS_NEAR("Dégâts bruts", Ward.Last.RawDamage, 40.0, 1e-5);
	BS_TRUE("Armure et multiplicateur comptés avant", Ward.Last.AfterArmor < 20);

	// Jamais négatif : un modificateur ne soigne pas par ce chemin
	B.Reset();
	Ward.Mult = -3.f;
	BS_NEAR("Borné à 0", B.ReceiveHit(Hit(40.f), FBSHeroHitContext()).Damage, 0.0, 0.0);
	BS_NEAR("PV inchangés", B.GetHealth(), 100.0, 0.0);

	// Esquivé : aucune étape
	const int32 Before = Ward.Modified;
	BS_TRUE("Esquivé", B.ReceiveHit(Hit(40.f), FBSHeroHitContext()).bEvaded);
	BS_EQ("Aucun appel sur une esquive", Ward.Modified, Before);
	BS_PASS;
}

BS_TEST(FBSHeroCommonHurtHookSaveTest, "BestSlayer.HeroCommon.HurtHooks.LethalHitCanBePrevented")
{
	using namespace BSHeroCommonTestUtil;
	FBSHeroBody B;
	SetupBare(B);
	FTestHurtHook Cape;
	Cape.Body = &B;
	Cape.bSave = true;
	B.AddHurtHook(&Cape);
	B.ReceiveHit(Hit(99.f, true, true, true), FBSHeroHitContext());
	BS_EQ("Pas mortel : pas consulté", Cape.Saves, 0);
	BS_NEAR("Reste 1 PV", B.GetHealth(), 1.0, 0.0);
	B.Reset();
	Cape.Hurts = 0;
	FBSHeroHitContext Ctx;
	Ctx.bAttacking = true;
	const FBSHeroHurtResult R = B.ReceiveHit(Hit(100.f), Ctx);
	BS_TRUE("Mort annulée", R.bDeathPrevented && !R.bDied && !B.IsDead());
	BS_NEAR("Un PV", B.GetHealth(), 1.0, 0.0);
	BS_EQ("1,5 s d'invulnérabilité", B.HurtIframesLeft(), 90);
	BS_FALSE("Aucune réaction", R.bStaggered || R.bCancelledAttack || B.IsStaggered() || R.HitstopMs > 0);
	BS_EQ("Pas d'épines sur le coup annulé", Cape.Hurts, 0);
	BS_NEAR("La jauge compte le coup entier", R.Damage, 100.0, 0.0);
	bool bZ = false;
	B.BeginTick(FVector(0, 0, 0), true, bZ);
	BS_FALSE("Aucun recul au tick suivant", bZ);

	// La cape a servi : le coup suivant tue, et l'étape d'après coup le voit
	B.Reset();
	const FBSHeroHurtResult Dead = B.ReceiveHit(Hit(150.f), Ctx);
	BS_TRUE("Mort", Dead.bDied && Dead.bLanded && !Dead.bDeathPrevented && B.IsDead());
	BS_EQ("Après coup appelé sur un coup mortel", Cape.Hurts, 1);
	BS_NEAR("PV après", Cape.Last.HealthAfter, 0.0, 0.0);
	BS_FALSE("Mort : plus aucun appel", B.ReceiveHit(Hit(10.f), Ctx).bLanded);
	B.SurviveLethalHit(50.f, 1.f);
	BS_TRUE("Survivre ne relève pas un mort", B.IsDead());

	// Oubli de SurviveLethalHit : 1 PV quand même
	B.Reset();
	Cape.bSave = true;
	Cape.bSkipSurviveCall = true;
	BS_TRUE("Mort annulée sans l'appel", B.ReceiveHit(Hit(100.f), Ctx).bDeathPrevented);
	BS_NEAR("Un PV par défaut", B.GetHealth(), 1.0, 0.0);

	// Bouclier avant la cape : le coup absorbé n'est plus mortel, la cape reste prête
	B.Reset();
	Cape.bSave = true;
	Cape.Saves = 0;
	Cape.Shield = 10.f;
	BS_FALSE("Coup absorbé en partie", B.ReceiveHit(Hit(105.f), Ctx).bDeathPrevented);
	BS_EQ("Cape gardée", Cape.Saves, 0);
	BS_NEAR("Reste 5 PV", B.GetHealth(), 5.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSHeroCommonHurtHookOrderTest, "BestSlayer.HeroCommon.HurtHooks.OrderRemovalAndRespawn")
{
	using namespace BSHeroCommonTestUtil;
	FBSHeroBody B;
	SetupBare(B);
	TArray<int32> Calls;
	FTestHurtHook A;
	FTestHurtHook C;
	FTestHurtHook D;
	A.Id = 1;
	C.Id = 2;
	D.Id = 3;
	for (FTestHurtHook* Hook : {&A, &C, &D})
	{
		Hook->Body = &B;
		Hook->Calls = &Calls;
	}
	B.AddHurtHook(&A, 10);
	B.AddHurtHook(&C, 0);
	B.AddHurtHook(&D, 10);
	B.AddHurtHook(&D, -5);      // doublon ignoré
	B.AddHurtHook(nullptr);     // ignoré
	B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_EQ("Trois appels", Calls.Num(), 3);
	BS_TRUE("Ordre croissant, puis ordre d'ajout", Calls[0] == 2 && Calls[1] == 1 && Calls[2] == 3);

	// Retiré par un autre pendant le coup : plus jamais appelé (il peut être détruit)
	B.Reset();
	Calls.Reset();
	C.RemoveOnModify = &A;
	const int32 HurtsBefore = A.Hurts;
	B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_TRUE("A sauté dès cette étape", Calls.Num() == 2 && Calls[0] == 2 && Calls[1] == 3);
	BS_EQ("Et aux étapes suivantes", A.Hurts, HurtsBefore);

	// Une réapparition garde les modificateurs
	B.Revive(0.f);
	Calls.Reset();
	B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_EQ("Toujours branchés", Calls.Num(), 2);
	B.RemoveHurtHook(&C);
	B.RemoveHurtHook(&D);
	B.Reset();
	Calls.Reset();
	BS_EQ("Tous retirés : coup normal", B.ReceiveHit(Hit(10.f), FBSHeroHitContext()).Taken, 10);
	BS_EQ("Aucun appel", Calls.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSHeroCommonHurtHookFantassinTest, "BestSlayer.HeroCommon.HurtHooks.FantassinFollowsTheSameRules")
{
	using namespace BSHeroCommonTestUtil;
	FBSCombatConfig C = BSCombatTestUtil::FantassinConfig();
	C.Armor = 0.f;
	FBSHeroCombat Combat;
	Combat.Configure(C);
	// Bouclier puis cape, comme les objets : la cape passe par SurviveLethalHit du combat, pas du corps
	struct FGuard : public IBSHeroHurtHook
	{
		FBSHeroCombat* Owned = nullptr;
		float Shield = 0.f;
		bool bCape = false;
		FBSHeroHurtView Seen;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			const float Absorbed = FMath::Min(Shield, Hurt.Damage);
			Shield -= Absorbed;
			return Hurt.Damage - Absorbed;
		}
		virtual bool PreventHeroDeath(const FBSHeroHurtView&) override
		{
			if (!bCape) { return false; }
			bCape = false;
			Owned->SurviveLethalHit(1.f, 1.5f);
			return true;
		}
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override { Seen = Hurt; }
	};
	FGuard Guard;
	Guard.Owned = &Combat;
	Guard.Shield = 50.f;
	Combat.AddHurtHook(&Guard);
	const float Full = Combat.GetMaxHealth();
	FBSHookedHit Hooked;
	const FBSHurtResult A = Combat.ReceiveHitFrom(AsFantassin(Hit(20.f)), 7, true, &Hooked);
	BS_TRUE("Tout absorbé : le coup porte et réagit", A.Taken == 0 && Hooked.bLanded && A.bStaggered && A.HitstopMs > 0);
	BS_EQ("L'ennemi voit les dégâts après l'armure", Hooked.AfterArmor, 20);
	BS_NEAR("PV intacts", Combat.GetHealth(), Full, 0.0);
	BS_TRUE("Source transmise", Guard.Seen.SourceId == 7 && Guard.Seen.bFromProjectile);

	Combat.Reset();
	Guard.Shield = 0.f;
	Guard.bCape = true;
	const FBSHurtResult B = Combat.ReceiveHitFrom(AsFantassin(Hit(Full + 100.f)), 7, false, &Hooked);
	BS_TRUE("Mort annulée, modificateur gardé après Reset", Hooked.bDeathPrevented && !B.bDied && !B.bStaggered && !Combat.IsDead());
	BS_NEAR("Un PV", Combat.GetHealth(), 1.0, 0.0);
	BS_EQ("1,5 s d'invulnérabilité", Combat.HurtIframesLeft(), 90);

	Combat.Reset();
	BS_TRUE("Cape usée : le coup tue", Combat.ReceiveHitFrom(AsFantassin(Hit(Full + 100.f)), 7, false, &Hooked).bDied && Combat.IsDead());
	Combat.RemoveHurtHook(&Guard);
	Combat.Reset();
	const FBSHurtResult D = Combat.ReceiveHit(AsFantassin(Hit(20.f)));
	BS_EQ("Retiré : coup normal", D.Taken, 20);
	BS_PASS;
}

BS_TEST(FBSHeroCommonHurtHookNestedTest, "BestSlayer.HeroCommon.HurtHooks.NestedHitAndHealAreSafe")
{
	using namespace BSHeroCommonTestUtil;
	FBSHeroBody B;
	SetupBare(B);
	FTestHurtHook Thorns;
	Thorns.Body = &B;
	Thorns.NestedDamage = 500.f;
	B.AddHurtHook(&Thorns);
	// L'ennemi piqué riposte aussitôt et tue : une seule mort est rendue, par le coup imbriqué
	const FBSHeroHurtResult Outer = B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_TRUE("Mort par la riposte", Thorns.Nested.bDied && B.IsDead());
	BS_FALSE("Pas de seconde mort ni de réaction sur le premier coup", Outer.bDied || Outer.bStaggered);

	// Second modificateur : pas appelé après une mort imbriquée, et la vue suit les PV réels
	FTestHurtHook Next;
	Next.Body = &B;
	B.AddHurtHook(&Next, 10);
	B.Reset();
	Thorns.NestedDamage = 500.f;
	B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_EQ("Appelé par la riposte mortelle seulement, pas par le premier coup", Next.Hurts, 1);
	BS_NEAR("Vue de la riposte : mort", Next.Last.HealthAfter, 0.0, 0.0);

	// Riposte mortelle évitée : le premier coup ne raccourcit pas la protection et n'étourdit pas
	B.Reset();
	Thorns.NestedDamage = 500.f;
	Next.bSave = true;
	const FBSHeroHurtResult Saved = B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_TRUE("Riposte : mort annulée", Thorns.Nested.bDeathPrevented && !B.IsDead());
	BS_NEAR("Un PV", B.GetHealth(), 1.0, 0.0);
	BS_EQ("1,5 s gardées", B.HurtIframesLeft(), 90);
	BS_FALSE("Pas étourdi", Saved.bStaggered || B.IsStaggered());
	BS_EQ("Dégâts vus par l'ennemi", Saved.AfterArmor, 10);

	// Riposte mortelle avant même la perte de PV : le premier coup ne compte plus (jauge d'ultime)
	B.Reset();
	Thorns.NestedOnModify = 500.f;
	const FBSHeroHurtResult Cut = B.ReceiveHit(Hit(10.f), FBSHeroHitContext());
	BS_TRUE("Une seule mort, rendue par la riposte", Thorns.Nested.bDied && !Cut.bDied);
	BS_NEAR("Aucun dégât compté", Cut.Damage, 0.0, 0.0);

	// Onde vitale : le soin de l'étape d'après coup s'ajoute aux PV restants
	B.Reset();
	Thorns.HealOnHurt = 25.f;
	B.ReceiveHit(Hit(70.f), FBSHeroHitContext());
	BS_NEAR("100 − 70 + 25", B.GetHealth(), 55.0, 1e-5);
	BS_NEAR("Le suivant lit les PV du moment", Next.Last.HealthAfter, 55.0, 1e-5);
	BS_PASS;
}

#endif
