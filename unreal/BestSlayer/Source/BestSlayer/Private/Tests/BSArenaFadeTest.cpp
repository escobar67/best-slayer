// Le décor perd ses couleurs au fil de la partie (FBSArenaFadeRamp) : départ, milieu, fin, et fiche absente.

#include "Arena/BSArenaFadeRamp.h"
#include "BSTestMacros.h"
#include "Hero/Common/BSFlatJson.h"

BS_TEST(FBSArenaFadeTest, "BestSlayer.Arena.Fade.DecorLosesItsColours")
{
	constexpr float Tol = 0.001f;
	FBSFlatJson Json;
	Json.AddNumber(TEXT("decor_desaturation.start"), 1.f);
	Json.AddNumber(TEXT("decor_desaturation.end"), 0.72f);
	Json.AddNumber(TEXT("decor_desaturation.time_s"), 1500.f);
	FBSArenaFadeRamp Fade;
	Fade.Load(Json);
	BS_NEAR("pleine couleur au départ", Fade.SaturationAt(0.0), 1.f, Tol);
	BS_NEAR("à mi-chemin", Fade.SaturationAt(750.0), 0.86f, Tol);
	BS_NEAR("au bout de la rampe", Fade.SaturationAt(1500.0), 0.72f, Tol);
	BS_NEAR("puis elle ne bouge plus", Fade.SaturationAt(9000.0), 0.72f, Tol);
	BS_NEAR("jamais plus vive avant le départ", Fade.SaturationAt(-5.0), 1.f, Tol);

	FBSArenaFadeRamp Still;
	Still.Load(FBSFlatJson());
	BS_NEAR("sans fiche, le décor garde ses couleurs", Still.SaturationAt(1500.0), 1.f, Tol);
	BS_PASS;
}
