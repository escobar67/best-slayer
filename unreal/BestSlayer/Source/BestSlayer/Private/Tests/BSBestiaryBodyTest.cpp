#include "BSTestMacros.h"

// Bestiaire (E3, G7) : les corps de l'Arpenteur, du Bourdon et du Glaneur dans le système de corps vivant, sur leurs vrais
// squelettes. Cloud seulement : le banc lit ce que la fixture extrait des GLB.
#if defined(BS_CLOUD_TESTS)

#include "Animation/BSStrikeGlow.h"
#include "BSBodyFixture.h"

#include <cstdio>

namespace
{
	const FBSFlatJson& BestiaryJson()
	{
		static const FBSFlatJson Json = BodyFlat(BS_BODY_DIR "animation.flat");
		return Json;
	}

	FBodyRig BestiaryRig(const char* Id)
	{
		FBodyRig Rig;
		if (!Rig.Start(std::string(BS_BODY_DIR) + "enm_" + Id + ".txt", BestiaryJson(), Id, 1.0)) { BSCloud::Fail("banc", Id); }
		return Rig;
	}

	/** Bout du membre qui frappe : le point de strike_glow le plus loin devant (cm, repère de l'acteur). */
	FVector BestiaryReach(const FBodyRig& Rig, const FBSStrikeGlow& Glow, const char* Attack)
	{
		FVector Best(0.0, -1e9, 0.0);
		for (const FBSStrikeLimb& Limb : *Glow.Find(FString(Attack)))
		{
			const int32 From = Rig.Model.Skeleton.Find(Limb.From), To = Rig.Model.Skeleton.Find(Limb.To);
			BS_TRUE("os du membre", From >= 0 && To >= 0);
			const FVector B = Rig.World().Child(Rig.Model.Skeleton.Global(Rig.Pose, To)).ToParent(Limb.B) - Rig.Pos;
			if (B.Y > Best.Y) { Best = B; }
		}
		return Best;
	}
}

BS_TEST(FBSBestiaryFeetTest, "BestSlayer.Body.BestiairePieds")
{
	// Vitesses de reglages/enemies.json, à fond, au pas et en reculant
	const struct { const char* Id; double Speed; } Walkers[] = {{"bourdon", 2.9}, {"glaneur", 3.4}};
	for (const auto& W : Walkers)
	{
		for (const double Fps : {30.0, 144.0})
		{
			for (const double Part : {1.0, 0.5, -0.6})
			{
				FBodyRig Rig = BestiaryRig(W.Id);
				Rig.Play("move", true);
				const FVector V(0.0, W.Speed * Part * 100.0, 0.0);
				double High = 0.0, Path = 0.0;
				int Steps = 0;
				FVector Last[2];
				bool Held[2] = {false, false};
				for (int K = 0; K < static_cast<int>(6.0 * Fps); ++K)
				{
					Rig.Step(1.0 / Fps, V);
					for (int32 L = 0; L < 2; ++L)
					{
						const bool bNow = Rig.Body.IsStance(L);
						const FVector T = Rig.Tip(L);
						if (K > 2.0 * Fps && bNow)
						{
							High = FMath::Max(High, T.Z);
							Steps += Held[L] ? 0 : 1;
							if (Held[L]) { Path += FVector2D(T.X - Last[L].X, T.Y - Last[L].Y).Size(); }
						}
						Held[L] = bNow;
						Last[L] = T;
					}
				}
				const double Slide = Path / FMath::Max(Steps, 1);
				std::printf("  %s à %+.1f m/s, %3.0f images/s : pied qui porte à %.1f cm du sol au plus, glisse de %.1f cm\n", W.Id, W.Speed * Part, Fps, High, Slide);
				// Pose et déroulé compris : à 144 images par seconde, on voit le pied finir de se poser
				BS_TRUE("un pied qui porte ne flotte pas", High < 8.0);
				BS_TRUE("ni ne glisse", Slide < 5.0);
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryCompassTest, "BestSlayer.Body.ArpenteurSurSesPointes")
{
	// Une pointe au sol au moins, en marche comme à l'arrêt ; le buste penché ou frappé ne les décolle pas
	FBodyRig Rig = BestiaryRig("arpenteur");
	const auto Tip = [&Rig](const char* Bone, double Side)
	{
		const FBSPoseSkeleton& S = Rig.Model.Skeleton;
		const FVector Home(Side * 61.6, Side * 10.0, 0.0); // bout de l'aiguille dans enm_arpenteur.glb
		return Rig.World().ToParent(S.Global(Rig.Pose, S.Find(FString(Bone))).ToParent(S.Global(S.Rest, S.Find(FString(Bone))).ToLocal(Home)));
	};
	for (const double Speed : {0.0, 340.0})
	{
		Rig.Play(Speed > 0.0 ? "move" : "idle", true);
		double Worst = 0.0, Under = 0.0, Slide = 0.0, Way = 0.0;
		FVector Was[2];
		for (int K = 0; K < 240; ++K)
		{
			if (K == 120) { Rig.In.HitPush = FVector(0.0, -1.0, 0.0); Rig.In.HitPower = 1.0; ++Rig.In.HitSerial; }
			Rig.Step(1.0 / 60.0, FVector(0.0, Speed, 0.0));
			const double Low = FMath::Min(Tip("leg_L", 1.0).Z, Tip("leg_R", -1.0).Z);
			if (K > 30) { Worst = FMath::Max(Worst, Low); Under = FMath::Min(Under, Low); }
			// Quand une seule pointe porte (posée : elle recule sous lui), elle reste où elle est
			const FVector Now[2] = {Tip("leg_L", 1.0), Tip("leg_R", -1.0)};
			const int Down = Now[0].Z < Now[1].Z ? 0 : 1;
			if (K > 30 && Now[Down].Z < 1.5 && Now[1 - Down].Z > 5.0 && Now[Down].Y - Was[Down].Y < Speed / 120.0) { Slide += FVector2D(Now[Down].X - Was[Down].X, Now[Down].Y - Was[Down].Y).Size(); Way += Speed / 60.0; }
			Was[0] = Now[0];
			Was[1] = Now[1];
		}
		if (Speed > 0.0)
		{
			std::printf("  arpenteur : la pointe plantée glisse de %.0f %% du chemin fait\n", 100.0 * Slide / Way);
			BS_TRUE("il marche, il ne patine pas", Slide < Way * 0.08);
		}
		std::printf("  arpenteur à %.1f m/s : pointe la plus basse entre %.1f et %.1f cm du sol\n", Speed / 100.0, Under, Worst);
		BS_TRUE("il ne flotte pas", Worst < 14.0);
		BS_TRUE("il ne s'enfonce pas", Under > -8.0);
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryStrikeTest, "BestSlayer.Body.BestiaireFrappeDevant")
{
	// Le membre qui s'allume est derrière ou haut à la fin de l'annonce, et devant quand le coup blesse
	const struct { const char* Id; const char* Wind; const char* Blow; const char* Attack; double Gain; } Moves[] = {
		{"bourdon", "attack_windup", "attack", "swing", 90.0}, {"glaneur", "attack_windup", "attack", "hook", 60.0}, {"arpenteur", "point_windup", "point", "point", 150.0}};
	for (const auto& M : Moves)
	{
		FBSStrikeGlow Glow;
		BS_TRUE(M.Id, FBSStrikeGlow::Load(BestiaryJson(), TEXT("strike_glow"), FString(M.Id), Glow));
		FBodyRig Rig = BestiaryRig(M.Id);
		Rig.Play("idle", true);
		for (int K = 0; K < 30; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
		Rig.Play(M.Wind, false);
		for (int K = 0; K < 60; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
		const FVector Before = BestiaryReach(Rig, Glow, M.Attack);
		Rig.Play(M.Blow, false, 1.0, 0.05);
		FVector After(0.0, -1e9, 0.0);
		for (int K = 0; K < 18; ++K)
		{
			Rig.Step(1.0 / 60.0, FVector::ZeroVector);
			const FVector Now = BestiaryReach(Rig, Glow, M.Attack);
			if (Now.Y > After.Y) { After = Now; }
		}
		std::printf("  %s %s : bout de l'arme à %.0f cm devant à la fin de l'annonce, %.0f cm (et %.0f de côté) au coup\n", M.Id, M.Attack, Before.Y, After.Y, After.X);
		BS_TRUE("l'annonce arme en arrière", Before.Y < After.Y - M.Gain);
		BS_TRUE("le coup part devant", After.Y > 90.0);
	}
	BS_PASS;
}

#endif
