#include "BSTestMacros.h"
#include "Presentation/BSBossFraming.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Contremaître (7,8 m) au contact, caméra reculée du combat de boss. */
	FBSBossFraming::FView FramingContact()
	{
		FBSBossFraming::FView V;
		V.CameraHeightM = 3.f;
		V.PitchDeg = -10.f;
		V.VerticalFovDeg = 76.f;
		V.BossTopM = 7.8f;
		V.BossDistanceM = 8.f;
		V.HeroDistanceM = 5.f;
		return V;
	}

	/** Hauteur à l'écran (−1 bas, 1 haut) d'un point, image relevée de TiltDeg. */
	float FramingScreenY(const FBSBossFraming::FView& V, float TiltDeg, float HeightM, float DistanceM)
	{
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(HeightM - V.CameraHeightM, DistanceM)) - V.PitchDeg - TiltDeg;
		return FMath::Tan(FMath::DegreesToRadians(Angle)) / FMath::Tan(FMath::DegreesToRadians(V.VerticalFovDeg * 0.5f));
	}
}

BS_TEST(FBSBossFramingTest, "BestSlayer.Presentation.BossFraming")
{
	const FBSBossFraming F;
	FBSBossFraming::FView V = FramingContact();
	const float Tilt = F.TiltDeg(V);
	BS_TRUE("Boss au contact : l'image se relève", Tilt > 0.f && Tilt <= F.MaxTiltDeg);
	BS_TRUE("Sommet du boss sous la barre de vie", FMath::Abs(FramingScreenY(V, Tilt, V.BossTopM, V.BossDistanceM) - F.TopScreen) < 0.01f);
	BS_TRUE("Héros toujours à l'écran", FramingScreenY(V, Tilt, F.HeroKeepM, V.HeroDistanceM) >= -F.HeroScreen - 0.01f);

	V.BossDistanceM = 30.f;
	BS_NEAR("Boss au loin : image inchangée", F.TiltDeg(V), 0.f, 1e-6);

	V = FramingContact();
	V.HeroDistanceM = 2.5f;   // mur dans le dos : bras raccourci
	V.BossDistanceM = 5.f;
	BS_TRUE("Bras raccourci : le héros passe avant le sommet du boss",
		FramingScreenY(V, F.TiltDeg(V), F.HeroKeepM, V.HeroDistanceM) >= -F.HeroScreen - 0.01f || F.TiltDeg(V) == 0.f);

	V = FramingContact();
	V.PitchDeg = 20.f;
	BS_NEAR("Le joueur regarde déjà vers le haut : rien à ajouter", F.TiltDeg(V), 0.f, 1e-6);
	BS_PASS;
}

#endif
