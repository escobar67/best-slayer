// Protections d'un duel entre héros (GDD multijoueur-pvp D3, F-P6, F-P7) : dash, percée, ultime, réapparition, blessure ;
// jauge d'ultime sur les monstres ; coup de héros reçu par un corps du roster.

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpTestData.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "PvP/BSPvpDuelGuard.h"
#include "Vfx/BSVfxTypes.h"

namespace BSPvpDuelGuardUtil
{
	inline FBSHeroDuelState Dashing(int32 Age, bool bStrike)
	{
		FBSHeroDuelState S;
		S.DashAgeTicks = Age;
		S.bDashStrike = bStrike;
		return S;
	}
	/** Un kit donne toujours les durées de son ultime ; Elapsed négatif : il n'en prépare pas. */
	inline FBSHeroDuelState Casting(int32 Elapsed)
	{
		FBSHeroDuelState S;
		S.UltElapsedTicks = Elapsed;
		S.UltWindupS = 0.2f;
		S.UltInvulnS = 1.f;
		S.bActing = Elapsed >= 0;
		return S;
	}
	inline FBSHeroIncomingHit Blow(float Damage, int32 Stagger)
	{
		FBSHeroIncomingHit H;
		H.Damage = Damage;
		H.Knockback = 6.f;
		H.From = FVector(-1, 0, 0);
		H.bInterrupts = Stagger > 0;
		H.bDuel = true;
		H.DuelStaggerTicks = Stagger;
		return H;
	}
}

BS_TEST(FBSPvpDuelGuardDashTest, "BestSlayer.PvP.DuelProtectionDash")
{
	using namespace BSPvpDuelGuardUtil;
	// Arrange
	const FBSPvpCombatConfig Cfg = BSPvpTestData::Combat();
	const FBSPvpDuelGuard Guard;
	// Assert : quelques ticks de dash seulement, et rien pour une percée
	BS_TRUE("début du dash protégé", Guard.Blocks(Dashing(0, false), 100, Cfg));
	BS_TRUE("dernier tick protégé", Guard.Blocks(Dashing(Cfg.DashInvulnTicks - 1, false), 100, Cfg));
	BS_FALSE("fin du dash vulnérable", Guard.Blocks(Dashing(Cfg.DashInvulnTicks, false), 100, Cfg));
	BS_TRUE("percée : règle des données", Guard.Blocks(Dashing(0, true), 100, Cfg) == Cfg.bDashStrikeInvulnerable);
	BS_FALSE("immobile : vulnérable", Guard.Blocks(FBSHeroDuelState(), 100, Cfg));
	FBSHeroDuelState Dead;
	Dead.bDead = true;
	BS_TRUE("à terre : plus aucun coup", Guard.Blocks(Dead, 100, Cfg));
	BS_PASS;
}

BS_TEST(FBSPvpKoCreditTest, "BestSlayer.PvP.DuelAuteur")
{
	FBSPvpKoCredit Credit;
	Credit.Struck(3, 100.f, 20.f);
	BS_TRUE("blessé puis achevé par un monstre : personne", Credit.Slot == 0);
	Credit.Struck(3, 20.f, 0.f);
	BS_TRUE("coup fatal : son auteur", Credit.Slot == 3);
	Credit.Struck(4, 0.f, 0.f);
	BS_TRUE("un coup sur un corps à terre ne prend rien", Credit.Slot == 0);
	Credit.Struck(3, 20.f, 0.f);
	Credit.Forget();
	BS_TRUE("nouvelle vie", Credit.Slot == 0);
	BS_PASS;
}

/** Le contour d'équipe lit bien SON fichier : une clé absente se verrait ici, pas en jeu (les valeurs de repli sont les mêmes). */
BS_TEST(FBSPvpOutlineLookTest, "BestSlayer.PvP.ContourReglages")
{
	const FBSPvpOutlineLook Look = FBSPvpOutlineLook::Load(BSPvpTestData::Outline());
	BS_EQ("toutes les clés trouvées", Look.Read, FBSPvpOutlineLook::Keys);
	BS_TRUE("étiquettes distinctes", Look.AllyStencil != Look.EnemyStencil && Look.AllyStencil > 0);
	const FLinearColor Foe = BSVfxMath::HexToLinear(Look.EnemyTint, FLinearColor::Black);
	BS_TRUE("trait adverse clair et peu saturé : ni feu, ni or, ni rouge de danger", Foe.B > 0.4f * Foe.R && Foe.G > 0.25f * Foe.R && Foe.R > 0.7f);
	BS_TRUE("la Brume l'efface presque", Look.FogShare > 0.f && Look.FogShare < 0.4f);
	BS_EQ("mauvais fichier : zéro clé", FBSPvpOutlineLook::Load(BSPvpTestData::Pvp()).Read, 0);
	BS_PASS;
}

BS_TEST(FBSPvpDuelGuardUltTest, "BestSlayer.PvP.DuelProtectionUltime")
{
	using namespace BSPvpDuelGuardUtil;
	// Arrange
	const FBSPvpCombatConfig Cfg = BSPvpTestData::Combat();
	FBSPvpDuelGuard Guard;
	const int32 Windup = FMath::RoundToInt(0.2f * FBSPvpDuelGuard::Tps);
	const int32 Total = FMath::RoundToInt(Cfg.UltInvulnTotalMaxS * FBSPvpDuelGuard::Tps);
	// Act / Assert : protégé pendant la préparation
	for (int32 T = 0; T < Windup; ++T)
	{
		Guard.Watch(Casting(T), T, Cfg);
		BS_TRUE("préparation protégée", Guard.Blocks(Casting(T), T, Cfg));
	}
	// l'ultime part : le reste est borné par le total entre héros, même avec 1 s en solo
	Guard.Watch(Casting(-1), Windup, Cfg);
	BS_TRUE("juste après", Guard.Blocks(FBSHeroDuelState(), Windup, Cfg));
	BS_TRUE("dernier tick", Guard.Blocks(FBSHeroDuelState(), Total - 1, Cfg));
	BS_FALSE("jamais au-delà du total", Guard.Blocks(FBSHeroDuelState(), Total, Cfg));
	BS_PASS;
}

BS_TEST(FBSPvpDuelGuardSpawnTest, "BestSlayer.PvP.DuelProtectionReapparition")
{
	// Arrange
	const FBSPvpCombatConfig Cfg = BSPvpTestData::Combat();
	FBSPvpDuelGuard Quiet;
	FBSPvpDuelGuard Eager;
	Quiet.Respawn(0, Cfg);
	Eager.Respawn(0, Cfg);
	FBSHeroDuelState Acting;
	Acting.bActing = true;
	const int32 End = FMath::RoundToInt(Cfg.SpawnInvulnS * FBSPvpDuelGuard::Tps);
	// Act
	const bool bIdle = Quiet.Watch(FBSHeroDuelState(), 10, Cfg);
	const bool bBroken = Eager.Watch(Acting, 10, Cfg);
	// Assert
	BS_FALSE("sans attaquer : gardée", bIdle);
	BS_TRUE("protégé jusqu'au bout", Quiet.Blocks(FBSHeroDuelState(), End - 1, Cfg));
	BS_FALSE("puis vulnérable", Quiet.Blocks(FBSHeroDuelState(), End, Cfg));
	BS_TRUE("attaquer la rompt", bBroken == Cfg.bSpawnInvulnBreaks);
	BS_FALSE("vulnérable aussitôt", Eager.Blocks(Acting, 10, Cfg));
	BS_FALSE("rompue une seule fois", Eager.Watch(Acting, 11, Cfg));
	BS_PASS;
}

BS_TEST(FBSPvpDuelGuardWoundTest, "BestSlayer.PvP.DuelBlessure")
{
	// Arrange
	const FBSPvpCombatConfig Cfg = BSPvpTestData::Combat();
	FBSPvpDuelGuard Guard;
	FBSHeroBody Body;
	Body.Configure(FBSHeroBodyConfig());
	const int32 End = 50 + FMath::RoundToInt(Cfg.HealWoundTimeS * FBSPvpDuelGuard::Tps);
	// Act
	Guard.Struck(50, Cfg);
	Body.ReceiveHit(BSPvpDuelGuardUtil::Blow(50.f, 0), FBSHeroHitContext());
	Body.SetHealMult(Guard.HealShare(End - 1, Cfg));
	const float Wounded = Body.Heal(10.f);
	Body.SetHealMult(Guard.HealShare(End, Cfg));
	const float Whole = Body.Heal(10.f);
	// Assert
	BS_NEAR("soin réduit", Wounded, 10.0 * Cfg.HealWoundMult, 1e-4);
	BS_NEAR("soin entier après", Whole, 10.0, 1e-4);
	Guard.Struck(500, Cfg);
	Guard.Respawn(510, Cfg);
	BS_NEAR("la mort efface la blessure", Guard.HealShare(511, Cfg), 1.0, 1e-6);
	Guard.Spared(2000, Cfg);
	BS_TRUE("sauvé : un répit", Guard.Blocks(FBSHeroDuelState(), 2001, Cfg));
	BS_PASS;
}

BS_TEST(FBSPvpDuelBodyBlowTest, "BestSlayer.PvP.DuelCoupRecu")
{
	using namespace BSPvpDuelGuardUtil;
	// Arrange : un corps protégé comme en solo, armure et mutateurs déjà comptés par la partie
	FBSHeroBodyConfig C;
	C.Armor = 100.f;
	FBSHeroBody Body;
	Body.Configure(C);
	Body.GrantIframes(30);
	FBSHeroHitContext Ctx;
	Ctx.bAttacking = true;
	Ctx.IncomingMult = 3.f;
	// Act : léger, puis lourd
	const FBSHeroHurtResult Light = Body.ReceiveHit(Blow(10.f, 0), Ctx);
	const float AfterLight = Body.GetHealth();
	Body.ClearIframes();
	const FBSHeroHurtResult Heavy = Body.ReceiveHit(Blow(10.f, 9), Ctx);
	// Assert
	BS_NEAR("ni protection, ni armure, ni mutateur en double", C.MaxHealth - AfterLight, 10.0, 1e-4);
	BS_TRUE("léger : l'attaque continue", Light.bKeptAttack && !Light.bStaggered);
	BS_TRUE("lourd : attaque coupée", Heavy.bStaggered && Heavy.bCancelledAttack);
	BS_FALSE("aucune invulnérabilité offerte", Body.IsInvulnerable());
	BS_NEAR("les deux coups portent", C.MaxHealth - Body.GetHealth(), 20.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSPvpDuelGaugeTest, "BestSlayer.PvP.DuelJauge")
{
	// Arrange
	const FBSPvpCombatConfig Cfg = BSPvpTestData::Combat();
	FBSUltimateGauge G;
	G.Configure(100.f, 2.f, 4.f, 6.f, 8.f, 1.f, TArray<FString>());
	G.MonsterMult = Cfg.UltMonsterMult;
	// Act / Assert : les monstres remplissent moins, une rupture autant
	BS_NEAR("touche sur un monstre", G.GainHit(TEXT("attack_1")), 2.0 * Cfg.UltMonsterMult, 1e-4);
	BS_NEAR("victime", G.Gain(FBSUltimateGauge::EEvent::Kill), 4.0 * Cfg.UltMonsterMult, 1e-4);
	BS_NEAR("interruption entière", G.Gain(FBSUltimateGauge::EEvent::Interrupt), 8.0, 1e-4);
	// un coup sur un héros est payé par la partie : la touche suivante du kit ne compte pas, celle d'après oui
	G.SkipNextHit();
	BS_NEAR("touche déjà payée", G.GainHit(TEXT("attack_1")), 0.0, 1e-6);
	BS_TRUE("une seule fois", G.GainHit(TEXT("attack_1")) > 0.f);
	BS_PASS;
}

BS_TEST(FBSPvpShieldGaugeTest, "BestSlayer.PvP.BouclierEtJauge")
{
	using namespace BSPvpDuelGuardUtil;
	/** Bouclier d'objet : absorbe jusqu'à Ward. */
	struct FWard : IBSHeroHurtHook
	{
		float Ward = 0.f;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			const float Held = FMath::Min(Ward, Hurt.Damage);
			Ward -= Held;
			return Hurt.Damage - Held;
		}
	};
	FBSHeroBody Body;
	FBSHeroBodyConfig Cfg;
	Cfg.MaxHealth = 100.f;
	Body.Configure(Cfg);
	FWard Shield;
	Body.AddHurtHook(&Shield, 0);
	const auto Hit = [&](float Damage, float Ward)
	{
		Shield.Ward = Ward;
		FBSPvpHurtMeter Meter;
		Body.AddHurtHook(&Meter, FBSPvpHurtMeter::Order);
		Body.ReceiveHit(Blow(Damage, 0), FBSHeroHitContext());
		Body.RemoveHurtHook(&Meter);
		return Meter.Taken(Damage);
	};
	BS_NEAR("tout absorbé : rien pour la jauge", Hit(20.f, 50.f), 0.0, 1e-4);
	BS_NEAR("PV intacts", Body.GetHealth(), 100.0, 1e-4);
	BS_NEAR("en partie : le reste seulement", Hit(20.f, 5.f), 15.0, 1e-4);
	BS_NEAR("sans bouclier : tout", Hit(20.f, 0.f), 20.0, 1e-4);
	BS_NEAR("le relevé ne change pas les dégâts", Body.GetHealth(), 65.0, 1e-4);
	BS_NEAR("coup remis à plus tard par le kit : compté en entier", FBSPvpHurtMeter().Taken(12.f), 12.0, 1e-4);
	BS_PASS;
}

#endif
