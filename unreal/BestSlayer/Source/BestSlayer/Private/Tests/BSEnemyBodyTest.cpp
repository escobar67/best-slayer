// Tests du corps des ennemis (Animation/BSEnemyBodyFx) : mêmes résultats que le jeu Godot pour la variante d'aspect,
// la façon de mourir, le plan de mort et le recul (BSEnemyBodyGolden.h, écrit par corps.golden.gd), plus les durées
// et amplitudes de feedback.json pour la bascule, le recul et la dépouille.
// Cloud seulement : bash unreal/tools/cloud-tests/run.sh corps (les réglages viennent de corps.fixture.sh, qui lit
// feedback.json comme BSAnimationData > AnimReadBody ; l'éditeur, lui, charge ces réglages par le vrai lecteur).

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) && __has_include("BSEnemyBodyCfgFixture.h")

#include "Animation/BSEnemyBodyFx.h"
#include "BSEnemyBodyCfgFixture.h"
#include "BSEnemyBodyGolden.h"

namespace
{
	/** Angle ramené dans [−π, π] (écart entre deux lacets). */
	double BodyTestWrap(double A)
	{
		while (A > PI) { A -= 2.0 * PI; }
		while (A < -PI) { A += 2.0 * PI; }
		return A;
	}
}

BS_TEST(FBSBodyLookGoldenTest, "BestSlayer.Animation.BodyLookMatchesGodot")
{
	using namespace BSEnemyBodyGolden;
	int32 Distinct = 0;
	for (int32 T = 0; T < TypeCount; ++T)
	{
		const FBSEnemyBodyConfig Cfg = BSEnemyBodyCfgFixture::Make(Types[T]);
		BS_TRUE("Trois variantes par type", Cfg.Looks.Variants.Num() == 3);
		bool bSeen[3] = {false, false, false};
		for (int32 I = 0; I < IdCount; ++I)
		{
			const FBSEnemyLook L = BSEnemyBodyFx::Look(Cfg.Looks, Ids[I]);
			const FLook& G = Looks[T][I];
			BS_TRUE("Même variante que Godot", L.Name == FString(G.Name));
			BS_NEAR("Teinte R", L.Tint.R, G.R, 1e-5);
			BS_NEAR("Teinte G", L.Tint.G, G.G, 1e-5);
			BS_NEAR("Teinte B", L.Tint.B, G.B, 1e-5);
			BS_NEAR("Rugosité", L.RoughnessAdd, G.Rough, 1e-6);
			BS_NEAR("Carrure x", L.Scale.X, G.Sx, 1e-5);
			BS_NEAR("Carrure y (hauteur)", L.Scale.Y, G.Sy, 1e-5);
			BS_NEAR("Carrure z", L.Scale.Z, G.Sz, 1e-5);
			BS_TRUE("Taille ±5 % au plus (hors carrure)", L.Scale.Y > 0.85 && L.Scale.Y < 1.15);
			for (int32 V = 0; V < 3; ++V)
			{
				bSeen[V] = bSeen[V] || L.Name == Cfg.Looks.Variants[V].Name;
			}
		}
		Distinct += (bSeen[0] && bSeen[1] && bSeen[2]) ? 1 : 0;
	}
	BS_EQ("Les trois variantes de chaque type sortent dans une vague de 45", Distinct, TypeCount);
	FBSLooksConfig Off;
	BS_TRUE("Sans looks : aspect neutre", BSEnemyBodyFx::Look(Off, 1000).IsNeutral());
	BS_PASS;
}

BS_TEST(FBSBodyDeathStyleGoldenTest, "BestSlayer.Animation.BodyDeathStyleMatchesGodot")
{
	using namespace BSEnemyBodyGolden;
	const FBSEnemyBodyConfig Cfg = BSEnemyBodyCfgFixture::Make("faucheur");
	for (int32 I = 0; I < IdCount; ++I)
	{
		BS_EQ("Mort sur un coup normal", static_cast<int32>(BSEnemyBodyFx::DeathStyle(Cfg.Death, Ids[I], false)), Styles[I][0]);
		BS_EQ("Mort sur un coup lourd", static_cast<int32>(BSEnemyBodyFx::DeathStyle(Cfg.Death, Ids[I], true)), Styles[I][1]);
	}
	// Un coup lourd projette dans 70 % des cas (death_styles > heavy), jamais d'agonie ni de chute en avant
	int32 Thrown = 0;
	int32 Wrong = 0;
	int32 Normal[4] = {0, 0, 0, 0};
	const int32 N = 4000;
	for (int32 I = 0; I < N; ++I)
	{
		const int64 Id = 50000 + static_cast<int64>(I) * 104729;
		const EBSDeathStyle Heavy = BSEnemyBodyFx::DeathStyle(Cfg.Death, Id, true);
		Thrown += Heavy == EBSDeathStyle::Projete ? 1 : 0;
		Wrong += (Heavy == EBSDeathStyle::Agonie || Heavy == EBSDeathStyle::Avant) ? 1 : 0;
		++Normal[static_cast<int32>(BSEnemyBodyFx::DeathStyle(Cfg.Death, Id, false))];
	}
	BS_NEAR("Coup lourd : projeté 70 %", static_cast<double>(Thrown) / N, 0.7, 0.03);
	BS_EQ("Coup lourd : ni agonie ni chute en avant", Wrong, 0);
	BS_EQ("Coup normal : jamais projeté", Normal[static_cast<int32>(EBSDeathStyle::Projete)], 0);
	BS_NEAR("Coup normal : chute en arrière 40 %", static_cast<double>(Normal[0]) / N, 0.4, 0.03);
	BS_NEAR("Coup normal : en avant 30 %", static_cast<double>(Normal[1]) / N, 0.3, 0.03);
	BS_NEAR("Coup normal : agonie 30 %", static_cast<double>(Normal[3]) / N, 0.3, 0.03);
	FBSDeathConfig Off;
	BS_EQ("Sans réglage : chute", static_cast<int32>(BSEnemyBodyFx::DeathStyle(Off, 1000, true)), 0);
	BS_PASS;
}

BS_TEST(FBSBodyDeathPlanGoldenTest, "BestSlayer.Animation.BodyDeathPlanMatchesGodot")
{
	using namespace BSEnemyBodyGolden;
	const FBSEnemyBodyConfig Cfg = BSEnemyBodyCfgFixture::Make("tank");
	for (int32 K = 0; K < IdCount; ++K)
	{
		// Identifiant pris dans Ids : au-delà de 2^53, la colonne en double le perdrait
		const auto& P = Plans[K];
		const FBSDeathPlan Plan = BSEnemyBodyFx::DeathPlan(Cfg.Death, Ids[K], FVector2D(P[1], P[2]), FVector2D(P[3], P[4]), P[5] > 0.5);
		BS_NEAR("Lacet de la dépouille", BodyTestWrap(Plan.Yaw - P[6]), 0.0, 1e-5);
		BS_NEAR("Sens du coup x", Plan.Push.X, P[7], 1e-5);
		BS_NEAR("Sens du coup z", Plan.Push.Y, P[8], 1e-5);
		BS_NEAR("Glissade", Plan.SlideM, P[9], 1e-5);
		BS_NEAR("Bascule", Plan.Tip, P[10], 1e-5);
		BS_NEAR("Durée de la glissade", Plan.SlideS, P[11], 1e-6);
	}
	// Sans écart propre, la dépouille tournée de Yaw regarde le tueur (regard = −Push)
	FBSDeathConfig NoJitter = Cfg.Death;
	NoJitter.YawJitterDeg = 0.f;
	const FVector2D Push(0.6, -0.8);
	const FVector2D Face(1.0, 0.0);
	const FBSDeathPlan Plan = BSEnemyBodyFx::DeathPlan(NoJitter, 1234, Push, Face, false);
	// rotate_y de Godot sur (x, z) : x' = x cos + z sin ; z' = −x sin + z cos
	const double C = FMath::Cos(Plan.Yaw);
	const double S = FMath::Sin(Plan.Yaw);
	BS_NEAR("Regard final x = −push", Face.X * C + Face.Y * S, -Push.X, 1e-5);
	BS_NEAR("Regard final z = −push", -Face.X * S + Face.Y * C, -Push.Y, 1e-5);
	BS_PASS;
}

BS_TEST(FBSBodyRecoilGoldenTest, "BestSlayer.Animation.BodyRecoilMatchesGodot")
{
	using namespace BSEnemyBodyGolden;
	const FBSEnemyBodyConfig Cfg = BSEnemyBodyCfgFixture::Make("faucheur");
	for (const auto& R : Recoils)
	{
		const FVector O = BSEnemyBodyFx::RecoilOffset(Cfg.Hit, FVector(R[0], 0.0, R[1]), R[2] > 0.5, R[3] > 0.5, R[4] > 0.5);
		BS_NEAR("Recul x", O.X, R[5], 1e-5);
		BS_NEAR("Recul y (sursaut)", O.Y, R[6], 1e-5);
		BS_NEAR("Recul z", O.Z, R[7], 1e-5);
	}
	BS_PASS;
}

BS_TEST(FBSBodyHitReactTest, "BestSlayer.Animation.BodyTiltsAndRecoilsWithTheBlow")
{
	const FBSEnemyBodyConfig Cfg = BSEnemyBodyCfgFixture::Make("faucheur");
	const FBSHitBodyConfig& H = Cfg.Hit;
	BS_NEAR("hit_react.light", H.ReactLight, 0.2, 1e-6);
	BS_NEAR("hit_react.heavy", H.ReactHeavy, 0.42, 1e-6);
	// impact > heavy_tags : le finisher, la ruée et le plongeon frappent en lourd même sans crit (feedback_service.gd)
	BS_TRUE("Finisher lourd", H.IsHeavy(false, TEXT("finisher")));
	BS_TRUE("Plongeon lourd", H.IsHeavy(false, TEXT("plunge")));
	BS_TRUE("Coup de combo léger", !H.IsHeavy(false, TEXT("combo")));
	BS_TRUE("Sans étiquette : léger", !H.IsHeavy(false, FString()));
	BS_TRUE("Crit lourd", H.IsHeavy(true, TEXT("combo")));
	// Coup de face (de l'avant vers l'arrière : +Z du modèle) : le buste part en arrière, le corps recule
	FBSHitBody Body;
	Body.Kick(H, FVector(0.0, 0.0, 1.0), false, false, false);
	Body.Tick(H.ReactInS);
	BS_NEAR("Bascule pleine à la fin de l'aller", Body.GetLean().X, H.ReactLight, 1e-4);
	BS_NEAR("Pas de roulis sur un coup de face", Body.GetLean().Y, 0.0, 1e-6);
	BS_NEAR("Recul vers l'arrière à la fin de l'aller", Body.GetOffset().Z, H.RecoilLight, 1e-4);
	BS_NEAR("Sursaut du recul", Body.GetOffset().Y, H.RecoilLight * H.RecoilLift, 1e-4);
	// Retour avec rebond : passe un instant de l'autre côté, puis repos
	double MinLean = 1.0;
	for (int32 I = 0; I < 30; ++I)
	{
		Body.Tick(0.01f);
		MinLean = FMath::Min(MinLean, static_cast<double>(Body.GetLean().X));
	}
	BS_TRUE("Rebond de l'autre côté (TRANS_BACK)", MinLean < -0.005);
	BS_TRUE("Revenu au repos", Body.IsIdle());
	BS_NEAR("Bascule nulle au repos", Body.GetLean().X, 0.0, 1e-9);
	BS_NEAR("Recul nul au repos", Body.GetOffset().Size(), 0.0, 1e-9);
	// Coup lourd venu de la gauche (pousse vers +X) : bascule vers la droite (roulis négatif), plus forte
	Body.Kick(H, FVector(1.0, 0.0, 0.0), true, false, false);
	Body.Tick(H.ReactInS);
	BS_NEAR("Coup lourd : 0,42 rad vers la droite", Body.GetLean().Y, -H.ReactHeavy, 1e-4);
	BS_NEAR("Coup lourd : recul 0,15 m", Body.GetOffset().X, H.RecoilHeavy, 1e-4);
	// Élite : recul moitié moins, bascule entière
	FBSHitBody Elite;
	Elite.Kick(H, FVector(1.0, 0.0, 0.0), true, false, true);
	Elite.Tick(H.ReactInS);
	BS_NEAR("Élite : recul × 0,5", Elite.GetOffset().X, H.RecoilHeavy * H.RecoilEliteMult, 1e-4);
	BS_NEAR("Élite : bascule entière", Elite.GetLean().Y, -H.ReactHeavy, 1e-4);
	BS_TRUE("Recul au plus 0,2 m", H.RecoilHeavy <= H.RecoilMaxM);
	// Un second coup repart de la pose en cours, sans saut
	FBSHitBody Chain;
	Chain.Kick(H, FVector(0.0, 0.0, 1.0), false, false, false);
	Chain.Tick(H.ReactInS + 0.05f);
	const double Before = Chain.GetLean().X;
	Chain.Kick(H, FVector(0.0, 0.0, 1.0), false, false, false);
	Chain.Tick(0.0001f);
	BS_NEAR("Second coup : pas de saut de pose", Chain.GetLean().X, Before, 0.01);
	BS_PASS;
}

BS_TEST(FBSBodyCorpseStageTest, "BestSlayer.Animation.BodyCorpseFourDeaths")
{
	const FBSEnemyBodyConfig Cfg = BSEnemyBodyCfgFixture::Make("faucheur");
	const FVector2D Push(0.0, 1.0);
	const FVector2D Face(0.0, -1.0);
	// Une instance par façon de mourir, coup lourd pour le projeté
	int64 Ids[4] = {-1, -1, -1, -1};
	for (int64 Id = 1000; Id < 200000 && (Ids[0] < 0 || Ids[1] < 0 || Ids[2] < 0 || Ids[3] < 0); Id += 7)
	{
		for (int32 Heavy = 0; Heavy < 2; ++Heavy)
		{
			const int32 S = static_cast<int32>(BSEnemyBodyFx::DeathStyle(Cfg.Death, Id, Heavy == 1));
			if (Ids[S] < 0 && (S == 2) == (Heavy == 1))
			{
				Ids[S] = Id;
			}
		}
	}
	BS_TRUE("Les quatre façons de mourir existent", Ids[0] > 0 && Ids[1] > 0 && Ids[2] > 0 && Ids[3] > 0);

	const FBSCorpseStage Back = FBSCorpseStage::Make(Cfg.Death, Ids[0], Push, Face, false, 1.f);
	BS_TRUE("Chute : bascule en arrière", Back.GetTip() > 0.f);
	const FBSCorpseFrame BackEnd = Back.At(5.f);
	BS_NEAR("Chute : glissade entière dans le sens du coup", BackEnd.Slide.Y, Back.GetSlide(), 1e-4);
	BS_NEAR("Chute : bascule finie", BackEnd.TipK, 1.0, 1e-6);
	BS_TRUE("Chute : glissade 0,3 m ± écart propre", Back.GetSlide() >= 0.3f * 0.7f - 1e-4f && Back.GetSlide() <= 0.3f * 1.15f + 1e-4f);

	const FBSCorpseStage Front = FBSCorpseStage::Make(Cfg.Death, Ids[1], Push, Face, false, 1.f);
	BS_TRUE("En avant : face au sol", Front.GetTip() < 0.f);
	BS_TRUE("En avant : bascule plus marquée", FMath::Abs(Front.GetTip()) >= FMath::DegreesToRadians(Cfg.Death.TipMinDeg) * 2.2f - 1e-4f);

	const FBSCorpseStage Thrown = FBSCorpseStage::Make(Cfg.Death, Ids[2], Push, Face, true, 1.3f);
	const float SlideS = Cfg.Death.SlideS * Cfg.Death.Styles[2].TimeMult;
	BS_NEAR("Projeté : soulevé au sommet de l'arc", Thrown.At(SlideS * 0.4f).Lift, Cfg.Death.Styles[2].LiftM * 1.3f, 1e-4);
	BS_NEAR("Projeté : retombé à la fin", Thrown.At(SlideS).Lift, 0.0, 1e-4);
	BS_TRUE("Projeté : jeté plus loin (glissade 0,8 m × 2,6)", Thrown.GetSlide() > 0.8f * 0.7f * 2.6f - 1e-3f);

	const FBSCorpseStage Agony = FBSCorpseStage::Make(Cfg.Death, Ids[3], Push, Face, false, 1.f);
	const FBSDeathStyleParams& A = Cfg.Death.Styles[3];
	BS_NEAR("Agonie : temps ajouté à la chute", Agony.ExtraFallS(), A.HoldS * (1.f - A.ClipSlow), 1e-5);
	const FBSCorpseFrame Hold = Agony.At(A.HoldS * 0.3f);
	BS_NEAR("Agonie : geste ralenti", Hold.ClipRate, A.ClipSlow, 1e-6);
	BS_TRUE("Agonie : la machine tressaute", Hold.Shake.Size() > 0.0);
	BS_NEAR("Agonie : pas de glissade pendant les secousses", Hold.Slide.Size(), 0.0, 1e-6);
	const FBSCorpseFrame After = Agony.At(A.HoldS + 0.01f);
	BS_NEAR("Agonie : la chute reprend à son allure", After.ClipRate, 1.0, 1e-6);
	BS_NEAR("Agonie : plus de secousse", After.Shake.Size(), 0.0, 1e-9);

	const FBSCorpseStage Unknown = FBSCorpseStage::Make(Cfg.Death, Ids[0], FVector2D(0.0, 0.0), Face, false, 1.f);
	BS_NEAR("Coup sans origine : pas de glissade", Unknown.At(5.f).Slide.Size(), 0.0, 1e-9);
	BS_PASS;
}

#endif
