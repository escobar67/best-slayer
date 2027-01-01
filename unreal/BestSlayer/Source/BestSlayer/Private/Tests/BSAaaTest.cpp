// Effets AAA (BestSlayer.Aaa.*) : planches animées, air, laser, coups, zones, héros, en logique pure sur les vraies données.
#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Bosses/BSCrapaudLogic.h"
#include "Bosses/BSRecycleurLogic.h"
#include "Vfx/BSAaaAir.h"
#include "Vfx/BSAaaUltHush.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSAaaHero.h"
#include "Vfx/BSAaaHit.h"
#include "Vfx/BSAaaLaser.h"
#include "Vfx/BSAaaRift.h"
#include "Vfx/BSAaaTear.h"
#include "Vfx/BSHubPortal.h"
#include "Vfx/BSAaaZone.h"

namespace BSAaaTestKit
{
	bool LoadOwn(FBSFlatJson& Out)
	{
#ifdef BS_CLOUD_TESTS
		return BSVfxTestData::Load(TEXT("vfx_aaa.json"), Out);
#else
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadFile(FPaths::ProjectDir() / TEXT("Data/vfx_aaa.json"), Out, Errors);
#endif
	}
	struct FAll
	{
		FBSFlatJson Aaa, Feedback, Bosses, Enemies;
		FBSVfxSources Src;
		FBSVfxConfig Vfx;
		TArray<FString> Errors;
		bool bOk = false;
		FAll()
		{
			bOk = LoadOwn(Aaa) && BSVfxTestData::Load(TEXT("feedback.json"), Feedback) && BSVfxTestData::Load(TEXT("bosses.json"), Bosses)
				&& BSVfxTestData::Load(TEXT("enemies.json"), Enemies) && BSVfxTestData::LoadAll(Src) && Vfx.Load(Src, Errors);
		}
	};
	bool Sane(const FBSVfxMesh& M)
	{
		for (const FVector& V : M.Vertices)
		{
			if (!(FMath::Abs(V.X) < 1.0e6 && FMath::Abs(V.Y) < 1.0e6 && FMath::Abs(V.Z) < 1.0e6)) { return false; }
		}
		return M.Colors.Num() == M.Vertices.Num() && M.UVs.Num() == M.Vertices.Num();
	}
}
using namespace BSAaaTestKit;

BS_TEST(FBSAaaFlipDataTest, "BestSlayer.Aaa.Planches.Donnees")
{
	FAll D;
	FBSAaaFlipConfig C;
	TArray<FString> E;
	BS_TRUE("Données", D.bOk);
	BS_TRUE("Réglages complets", C.Load(D.Feedback, D.Aaa, E));
	BS_EQ("Aucun réglage manquant", E.Num(), 0);
	BS_EQ("Dix-neuf planches", C.Sheets.Num(), 19);
	BS_EQ("Quatorze effets de Godot et trois des héros", C.Effects.Num(), 17);
	for (const TCHAR* Name : {TEXT("hit_light"), TEXT("hit_heavy"), TEXT("hit_area"), TEXT("hit_crit"), TEXT("hit_finisher"), TEXT("death"), TEXT("dash"), TEXT("explosion"),
		TEXT("elem_foudre"), TEXT("elem_feu"), TEXT("elem_faille"), TEXT("zone_foudre"), TEXT("zone_feu"), TEXT("boss_shatter")})
	{
		const FBSAaaFlipConfig::FEffect* Fx = C.Find(Name);
		BS_TRUE("Effet présent", Fx && Fx->Layers.Num() > 0);
		if (!Fx) { continue; }
		for (const FBSAaaLayer& L : Fx->Layers)
		{
			BS_TRUE("Aucune planche en anneau", C.Sheets[L.Sheet].Name != TEXT("shockwave"));
			BS_TRUE("Aucun anneau de foudre au sol", !Fx->Name.StartsWith(TEXT("zone_")) || C.Sheets[L.Sheet].Name != TEXT("lightning_ring"));
		}
	}
	BS_TRUE("L'onde du finisher passe dans l'air", C.Find(TEXT("hit_finisher"))->Rings.Num() == 1);
	BS_TRUE("Coup léger et lourd diffèrent", FString(FBSAaaFlipConfig::HitEffect(false, false, false, false)) != FString(FBSAaaFlipConfig::HitEffect(false, false, false, true)));
	BS_NEAR("Zone de 1,5 m : échelle 1", C.ZoneScale(150.f), 1.f, 0.001f);
	BS_NEAR("Zone géante bornée", C.ZoneScale(5000.f), 3.f, 0.001f);
	BS_PASS;
}

BS_TEST(FBSAaaFlipPlayTest, "BestSlayer.Aaa.Planches.Vie")
{
	FAll D;
	FBSAaaFlip F;
	TArray<FString> E;
	F.Config.Load(D.Feedback, D.Aaa, E);
	const FLinearColor Tint(0.2f, 0.5f, 1.f);
	const FBSAaaView View = FBSAaaView::LookAt(FVector(-600, 0, 300), FVector(0, 0, 100));
	TArray<FBSAaaRing> Rings;
	const int32 Born = F.Play(TEXT("hit_finisher"), FVector(0, 0, 100), FVector(1, 0, 0), Tint, 1.f, 1.f, &Rings);
	BS_TRUE("Le finisher naît", Born > 0 && F.Num() == Born);
	BS_EQ("Une onde à jouer dans l'air", Rings.Num(), 1);
	BS_EQ("Effet inconnu : rien", F.Play(TEXT("absent"), FVector(0, 0, 0), FVector(1, 0, 0), Tint), 0);
	F.Step(0.05f);
	TArray<FBSAaaQuads> Out;
	F.Build(View, nullptr, Out);
	BS_EQ("Une couche par planche", Out.Num(), F.Config.Sheets.Num());
	int32 Quads = 0;
	for (const FBSAaaQuads& Q : Out)
	{
		Quads += Q.Vertices.Num() / 4;
		BS_TRUE("Couches cohérentes", Q.UV0.Num() == Q.Vertices.Num() && Q.UV1.Num() == Q.Vertices.Num() && Q.UV2.Num() == Q.Vertices.Num() && Q.UV3.Num() == Q.Vertices.Num());
		for (const FVector2D& U : Q.UV1) { BS_TRUE("Image 0 à 63", U.X >= 0.0 && U.X <= 63.0); }
	}
	BS_TRUE("Des images à l'écran", Quads > 0);
	// Arrêt sur image : ce qui est né avant se fige, ce qui naît pendant joue
	const int32 Before = F.Num();
	F.SetFrozen(true);
	for (int32 I = 0; I < 600; ++I) { F.Step(1.f / 60.f); }
	BS_EQ("Figé pendant l'arrêt sur image", F.Num(), Before);
	F.Play(TEXT("hit_light"), FVector(0, 0, 100), FVector(1, 0, 0), Tint);
	for (int32 I = 0; I < 600; ++I) { F.Step(1.f / 60.f); }
	BS_EQ("Né pendant l'arrêt : il joue", F.Num(), Before);
	F.SetFrozen(false);
	for (int32 I = 0; I < 600; ++I) { F.Step(1.f / 60.f); }
	BS_EQ("Tout s'éteint", F.Num(), 0);
	// Foule : la réserve borne tout
	for (int32 I = 0; I < 400; ++I) { F.Play(TEXT("death"), FVector(0, 0, 0), FVector(1, 0, 0), Tint); }
	int32 Cap = 0;
	for (const FBSAaaSheet& S : F.Config.Sheets) { Cap += S.Cap * F.Config.PoolMax; }
	BS_TRUE("Réserve bornée", F.Num() <= Cap);
	BS_NEAR("Présence : pleine au milieu", FBSAaaFlip::Ramp(0.5f), 1.f, 0.001f);
	BS_NEAR("Présence : nulle à la fin", FBSAaaFlip::Ramp(1.f), 0.f, 0.001f);
	BS_PASS;
}

BS_TEST(FBSAaaFlipCoverTest, "BestSlayer.Aaa.Planches.HerosVisible")
{
	FAll D;
	FBSAaaFlip F;
	TArray<FString> E;
	F.Config.Load(D.Feedback, D.Aaa, E);
	FString Covered;
	for (const FBSAaaFlipConfig::FEffect& Fx : F.Config.Effects) { if (Fx.bHeroCover) { Covered = Fx.Name; } }
	BS_TRUE("Des effets protègent la vue du héros", Covered.Len() > 0);
	const FBSAaaView View = FBSAaaView::LookAt(FVector(-600, 0, 300), FVector(0, 0, 90));
	const auto Light = [&](const FVector& At)
	{
		F.Clear();
		F.Play(Covered, At, FVector(1, 0, 0), FLinearColor(1.f, 1.f, 1.f));
		F.Step(0.05f);
		const FVector Feet(0, 0, 0);
		TArray<FBSAaaQuads> Out;
		F.Build(View, &Feet, Out);
		float Sum = 0.f;
		for (const FBSAaaQuads& Q : Out) { for (const FLinearColor& C : Q.Colors) { Sum += C.A; } }
		return Sum;
	};
	BS_TRUE("Devant le buste, l'effet s'efface", Light(FVector(-250, 0, 180)) < 0.35f * Light(FVector(150, 0, 90)));
	F.FeedOrb(7, FVector(0, 0, 100), 28.f, FLinearColor(0.1f, 1.f, 0.1f), 0.1f);
	BS_EQ("Orbe suivi", F.NumOrbs(), 1);
	F.Step(0.1f);
	F.Step(0.1f);
	BS_EQ("Orbe parti : oublié", F.NumOrbs(), 0);
	BS_PASS;
}

BS_TEST(FBSAaaLaserWidthTest, "BestSlayer.Aaa.Laser.LargeurMontreeEgaleLargeurQuiFrappe")
{
	FAll D;
	FBSAaaLaser L;
	TArray<FString> E;
	BS_TRUE("Réglages du laser", L.Config.Load(D.Bosses, E));
	const float Width = D.Bosses.NumberOr(TEXT("mere_crachat.attacks.jet.width"), 0.f) * 100.f, Front = D.Bosses.NumberOr(TEXT("mere_crachat.attacks.jet.front"), 0.f) * 100.f;
	BS_NEAR("4,5 m", L.Config.WidthCm, Width, 0.01f);
	const FVector Boss(100, 50, 0), Dir = BSVfxMath::Yaw(FVector(1, 0, 0), 33.f);
	const float Length = 1800.f;
	FBSAaaZoneMark M;
	M.Shape = 1;
	M.Dir = Dir;
	M.Center = Boss + Dir * ((Front + Length) * 0.5f);
	M.HalfAlong = (Length - Front) * 0.5f;
	M.HalfAcross = L.Config.HalfWidthCm();
	int32 Inside = 0;
	for (int32 X = -30; X <= 40; ++X)
	{
		for (int32 Y = -30; Y <= 40; ++Y)
		{
			const FVector P(X * 51.3, Y * 50.7, 90.0);
			const bool bHit = BSLaserLock::Hits(Boss, Dir, Length, P, Front, Width);
			Inside += bHit ? 1 : 0;
			BS_EQ("Couloir montré = couloir qui frappe", M.Covers(P), bHit);
		}
	}
	BS_TRUE("Le balayage traverse le couloir", Inside > 50);
	// Le rayon plein remplit le couloir, sans le dépasser, même à l'ouverture
	FBSVfxSim Sim;
	FBSAaaLaserPose P;
	P.bShown = P.bFiring = true;
	P.Fire = 1.f;
	P.LengthCm = Length;
	P.Mouth = FVector(0, 0, 150);
	float Widest = 0.f;
	for (int32 I = 0; I < 30; ++I)
	{
		L.Step(P, 1.f / 60.f, Sim, D.Vfx);
		for (const FBSAaaBeamLayer& Layer : L.Config.Layers)
		{
			Widest = FMath::Max(Widest, L.LayerRadius(Layer));
			BS_TRUE("Jamais plus large que le coup", L.LayerRadius(Layer) <= Width * 0.5f + 0.01f);
		}
	}
	BS_NEAR("Aussi large que le coup", Widest, Width * 0.5f, 0.5f);
	BS_TRUE("Il crache et éclaire", !Sim.IsEmpty() && Sim.GetLights().Num() >= 0);
	TArray<FBSVfxLight> Lamps;
	L.Lights(Lamps);
	BS_TRUE("Le sol prend sa lumière", Lamps.Num() >= 3);
	FBSVfxMesh Glow;
	L.Build(FBSAaaView::LookAt(FVector(-600, 0, 300), P.Mouth), 4.f, Glow);
	BS_TRUE("Maillage sain", Glow.Vertices.Num() > 0 && Sane(Glow));
	L.Step(FBSAaaLaserPose(), 0.016f, Sim, D.Vfx);
	Lamps.Reset();
	L.Lights(Lamps);
	BS_EQ("Fini : plus de lumière", Lamps.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAaaGrinderTest, "BestSlayer.Aaa.Zones.BroyeursExacts")
{
	TArray<FBSAaaZoneMark> Bands;
	const FVector Center(120, -40, 0);
	const float Edge = 2000.f, Margin = 400.f, Inner = BSRecycleurMath::GrinderInnerEdge(Edge, Margin);
	BSAaaZone::GrinderBands(Center, Inner, Margin, FLinearColor(1.f, 0.f, 0.f), Bands);
	BS_EQ("Quatre côtés", Bands.Num(), 4);
	for (int32 X = -19; X <= 19; ++X)
	{
		for (int32 Y = -19; Y <= 19; ++Y)
		{
			const FVector Rel(X * 103.7, Y * 103.7, 0.0);
			int32 Shown = 0;
			for (const FBSAaaZoneMark& M : Bands) { Shown += M.Covers(Center + Rel) ? 1 : 0; }
			BS_EQ("Bande montrée = bande qui blesse, une seule couche", Shown, BSRecycleurMath::InGrinder(Rel, Inner) ? 1 : 0);
		}
	}
	FBSVfxMesh Drum;
	BSAaaZone::GrinderDrum(4000.f, 60.f, Drum);
	BS_TRUE("Rouleau sain", Drum.Vertices.Num() > 500 && Sane(Drum));
	bool bGrain = true, bInside = true;
	for (const FVector2D& Uv : Drum.UVs) { bGrain = bGrain && Uv.Y < -2.0; }
	for (const FVector& V : Drum.Vertices) { bInside = bInside && FVector(0, V.Y, V.Z).Size() < 60.0 * 1.13 && FMath::Abs(V.X) < 2020.0; }
	BS_TRUE("Le métal porte sa matière partout", bGrain);
	BS_TRUE("Aucune dent hors du rouleau", bInside);
	BS_PASS;
}

BS_TEST(FBSAaaZoneTest, "BestSlayer.Aaa.Zones.DallesEtBattement")
{
	BS_NEAR("Pas de battement au début", BSAaaZone::Pulse(0.5f, 1.f), 0.f, 0.0001f);
	float Late = 0.f, Early = 0.f;
	for (int32 I = 0; I < 60; ++I)
	{
		Late = FMath::Max(Late, BSAaaZone::Pulse(0.97f, static_cast<float>(I) / 60.f));
		Early = FMath::Max(Early, BSAaaZone::Pulse(0.76f, static_cast<float>(I) / 60.f));
	}
	BS_TRUE("Le battement monte vers le coup", Late > 0.8f && Early < 0.3f);
	float Jump = 0.f;
	for (int32 I = 1; I < 60; ++I) { Jump = FMath::Max(Jump, FMath::Abs(BSAaaZone::Pulse(0.95f, static_cast<float>(I) / 60.f, true) - BSAaaZone::Pulse(0.95f, static_cast<float>(I - 1) / 60.f, true))); }
	BS_TRUE("Photosensible : aucun clignotement", Jump < 0.1f);
	BS_TRUE("Coup porté : elle éclate", BSAaaZone::Struck(0.995f, 0.02f));
	BS_TRUE("Coup annulé en route : elle s'efface sans éclat", !BSAaaZone::Struck(0.5f, 0.02f));
	BS_EQ("Rouge : braise", BSAaaZone::PatternOf(FLinearColor(0.8f, 0.05f, 0.02f)), 0);
	BS_EQ("Orange : braise", BSAaaZone::PatternOf(FLinearColor(1.f, 0.25f, 0.02f)), 0);
	BS_EQ("Vert : acide", BSAaaZone::PatternOf(FLinearColor(0.1f, 0.9f, 0.03f)), 1);
	BS_EQ("Bleu : énergie", BSAaaZone::PatternOf(FLinearColor(0.05f, 0.4f, 1.f)), 2);
	BS_EQ("Violet : énergie", BSAaaZone::PatternOf(FLinearColor(0.3f, 0.06f, 1.f)), 2);
	for (const int32 Shape : {0, 1, 2, 4})
	{
		FBSAaaZoneMark M;
		M.Shape = Shape;
		M.HalfDeg = 45.f; // lu par le quartier seul
		M.HalfAlong = 400.f;
		M.HalfAcross = 150.f;
		M.InnerCm = 250.f;
		M.Progress = 0.6f;
		M.Seed = 5;
		FBSVfxMesh Glow, Rock;
		Glow.Stone = &Rock;
		BSAaaZone::Break(M, 1.3f, nullptr, FVector(-600, 0, 300), 4.f, Glow);
		BS_TRUE("Dalles saines", Rock.Vertices.Num() > 0 && Sane(Glow) && Sane(Rock));
		const float Over = BSBrokenGround::OverOf(BSAaaZone::GroundShape(M));
		for (const FVector& V : Rock.Vertices) { BS_TRUE("Jamais hors de la zone de plus d'un éclat", M.Gap(V) <= Over + 0.1f); }
		M.Release = 1.f;
		FBSVfxMesh Off;
		BSAaaZone::Break(M, 1.3f, nullptr, FVector(-600, 0, 300), 4.f, Off);
		BS_EQ("Consumée : plus rien", Off.Vertices.Num(), 0);
	}
	BS_PASS;
}

BS_TEST(FBSAaaQuarterTest, "BestSlayer.Aaa.Zones.QuartiersDuCadran")
{
	// Les quartiers montrés sont ceux qui blessent (BSAstrariqueMath::DialHits), et l'autre étape reste sûre
	for (const int32 Sectors : {4, 6})
	{
		const float Width = 360.f / static_cast<float>(Sectors);
		for (int32 I = 0; I < 720; ++I)
		{
			const float Deg = 0.25f + 0.5f * static_cast<float>(I), Ray = 60.f + 1500.f * BSVfxMath::Hash(I, 5);
			const FVector P(Ray * FMath::Cos(FMath::DegreesToRadians(Deg)), Ray * FMath::Sin(FMath::DegreesToRadians(Deg)), 0.0);
			bool bShown = false;
			for (int32 S = 0; S < Sectors; S += 2)
			{
				FBSAaaZoneMark M;
				M.Shape = 4;
				M.HalfAlong = M.HalfAcross = 1400.f;
				M.HalfDeg = Width * 0.5f;
				const float Mid = FMath::DegreesToRadians(Width * (static_cast<float>(S) + 0.5f));
				M.Dir = FVector(FMath::Cos(Mid), FMath::Sin(Mid), 0.0);
				bShown = bShown || M.Covers(P);
			}
			BS_EQ("Quartier montré = quartier qui frappe", bShown ? 1 : 0, Ray <= 1400.f && static_cast<int32>(Deg / Width) % 2 == 0 ? 1 : 0);
		}
	}
	BS_PASS;
}

BS_TEST(FBSAaaHitTest, "BestSlayer.Aaa.Coups.EclatEtEcrasement")
{
	FAll D;
	FBSAaaHitConfig C;
	TArray<FString> E;
	BS_TRUE("Réglages", C.Load(D.Feedback, D.Enemies, E));
	BS_EQ("Aucun réglage manquant", E.Num(), 0);
	const FLinearColor Blue(0.05f, 0.3f, 1.f);
	FBSAaaFlash F = FBSAaaFlash::Hit(C, Blue, false, 1.f, true, false);
	BS_NEAR("Pic plein pendant 33 ms", FBSAaaFlash::Level(0.02f, C.HoldS, C.DecayS), 1.f, 0.0001f);
	BS_NEAR("Couleur du pic", F.Color().R, C.Peak.R, 0.001f);
	F.Age = C.HoldS + C.DecayS * 0.3f;
	BS_TRUE("Chute rapide", F.Now() < 0.2f && F.Now() > 0.f);
	F.Age = 0.3f;
	BS_TRUE("Éteint avant 0,3 s", !F.IsAlive() && F.Now() == 0.f);
	const FBSAaaFlash Soft = FBSAaaFlash::Hit(C, Blue, false, 0.3f, false, true);
	BS_TRUE("Photosensible : ni pic ni corps éclairé", Soft.HoldS == 0.f && Soft.Emission == 0.f && Soft.Strength < 0.7f);
	const FBSAaaFlash Hurt = FBSAaaFlash::Hurt(C, false, 1.f), Burn = FBSAaaFlash::Hurt(C, true, 0.45f);
	BS_TRUE("Héros touché : rouge dès la première image, jamais blanc", Hurt.Color().R > 5.f * Hurt.Color().G && Hurt.Emission > 0.3f);
	BS_TRUE("Brûlure : orange, plus douce", Burn.Color().G > 2.f * Hurt.Color().G && Burn.Strength < Hurt.Strength * 0.5f);
	BS_NEAR("Durée du jeu Godot", Hurt.HoldS + Hurt.DecayS, 0.15, 0.001);
	// Éclat autour du point touché : tout le corps sans les réglages d'Unreal, puis une zone qui suit la taille du corps
	BS_TRUE("Sans réglage : tout le corps, comme dans Godot", C.ReachOf(800.f) == 0.f || C.ReachCm > 0.f);
	C.ReachCm = 90.f; C.ReachPart = 0.3f; C.Far = 0.1f;
	BS_NEAR("Ennemi ordinaire : la portée minimale", C.ReachOf(180.f), 90.f, 0.001f);
	BS_NEAR("Boss : une part de sa hauteur", C.ReachOf(800.f), 240.f, 0.001f);
	BS_NEAR("Hors de la zone : un reste de liseré", C.FarOf(2.f, 0.f), 0.1f, 0.001f);
	BS_NEAR("Élite : son liseré permanent ne baisse pas", C.FarOf(2.f, 0.9f) * 2.f, 0.9f, 0.001f);
	BS_TRUE("Jamais plus fort au loin", C.FarOf(0.1f, 0.9f) <= 1.f);
	FBSAaaSquash S;
	S.Hit(C.SquashHeavy, C.SquashInS, C.SquashBackS);
	S.Age = C.SquashInS;
	BS_NEAR("Tassement lourd", S.Now(), C.SquashHeavy, 0.001f);
	const FVector K = FBSAaaSquash::ScaleFor(S.Now());
	BS_NEAR("Volume gardé", K.X * K.Y * K.Z, 1.0, 0.0001);
	const float Mid = S.Now();
	S.Hit(C.SquashLight, C.SquashInS, C.SquashBackS);
	BS_NEAR("Pas de saut au coup suivant", S.Now(), Mid, 0.001f);
	S.Age = 1.f;
	BS_NEAR("Revenu", S.Now(), 0.f, 0.0001f);
	BS_TRUE("Le Tireur est rigide", C.Rigid.Contains(FString(TEXT("tireur"))));
	const FVector Dash(1.25, 1.25, 0.8);
	BS_NEAR("Ruée : tassé dès la première image", FBSAaaSquash::HeroScale(Dash, 0.f).Z, 0.8, 0.0001);
	BS_NEAR("Ruée : taille rendue", FBSAaaSquash::HeroScale(Dash, 1.f).Z, 1.0, 0.0001);
	BS_PASS;
}

BS_TEST(FBSAaaHeroGestureTest, "BestSlayer.Aaa.Heros.CouleurEsquiveGel")
{
	FAll D;
	const FLinearColor None(0.f, 0.f, 0.f);
	TArray<FLinearColor> Seen;
	for (const TCHAR* Id : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		const FLinearColor Own = BSAaaRecipes::HeroColor(D.Feedback, FString(Id), None);
		BS_TRUE("Couleur propre trouvée", Own.R + Own.G + Own.B > 0.3f);
		for (const FLinearColor& Other : Seen)
		{
			BS_TRUE("Couleur propre à un seul héros", FMath::Abs(Own.R - Other.R) + FMath::Abs(Own.G - Other.G) + FMath::Abs(Own.B - Other.B) > 0.1f);
		}
		Seen.Add(Own);
	}
	FBSVfxSim Sim;
	const FVector Chest(0, 0, 110);
	BSAaaRecipes::ReadDodge(Sim, D.Vfx, Chest, FVector(1, 0, 0));
	BS_EQ("Esquive : deux traits", Sim.GetSpears().Num(), 2);
	Sim.Step(0.04f);
	const float Held = Sim.GetSpears()[0].Age;
	Sim.SetFrozen(true);
	BSAaaRecipes::ReadDodge(Sim, D.Vfx, Chest, FVector(1, 0, 0));
	const float Fresh = Sim.GetSpears()[2].Age;
	Sim.Step(0.05f);
	BS_NEAR("Arrêt sur image : l'effet déjà né ne bouge plus", Sim.GetSpears()[0].Age, Held, 0.0001f);
	BS_TRUE("L'éclat du coup joue quand même", Sim.GetSpears()[2].Age > Fresh + 0.04f);
	Sim.SetFrozen(false);
	Sim.Step(0.01f);
	BS_TRUE("Reprise", Sim.GetSpears()[0].Age > Held);
	BS_PASS;
}

BS_TEST(FBSAaaReboundTest, "BestSlayer.Aaa.Heros.FrappeAuRebond")
{
	FAll D;
	const FLinearColor Own = BSAaaRecipes::HeroColor(D.Feedback, FString(TEXT("fantassin")), FLinearColor(0.f, 0.f, 0.f));
	const FVector Tip(85, 0, 110);
	const auto Sparks = [&](float Heat, bool bTemper)
	{
		FBSVfxSim Sim;
		BSAaaRecipes::Rebound(Sim, D.Vfx, Tip, FVector(1, 0, 0), Own, Heat, bTemper);
		return Sim.Count(EBSVfxPart::Spark);
	};
	const int32 First = Sparks(1.f / 3.f, false);
	const int32 Full = Sparks(1.f, false);
	BS_TRUE("Le premier clic juste se voit", First > 0);
	BS_TRUE("La gerbe monte avec la chaleur", Full > First);
	BS_TRUE("La Trempe se voit bien plus qu'un clic juste", Sparks(0.f, true) >= Full * 3 / 2);
	// Arme prête : elle sème du métal sans arrêt, donc on la voit à toute image ; perdue : elle s'éteint, sans éclat
	FBSVfxSim Ready;
	int32 Empty = 0;
	float Next = 0.f;
	for (int32 I = 0, Drip = 0; I < 120; ++I)
	{
		Next -= 1.f / 60.f;
		if (Next <= 0.f) { Next = BSAaaRecipes::HotWeaponEveryS; BSAaaRecipes::HotWeapon(Ready, D.Vfx, Tip, FVector(0, 0, 0), Own, ++Drip); }
		Ready.Step(1.f / 60.f);
		if (I > 10) { Empty += Ready.Count(EBSVfxPart::Spark) + Ready.Count(EBSVfxPart::Ember) < 4 ? 1 : 0; }
	}
	BS_EQ("Arme prête : visible à toute image", Empty, 0);
	BS_TRUE("Sans noyer le héros", Ready.Count(EBSVfxPart::Spark) + Ready.Count(EBSVfxPart::Ember) <= 40);
	FBSVfxSim Cold;
	BSAaaRecipes::CoolWeapon(Cold, D.Vfx, Tip);
	BS_EQ("Chaleur perdue : aucune étincelle", Cold.Count(EBSVfxPart::Spark) + Cold.Count(EBSVfxPart::Ember), 0);
	BS_TRUE("Mais des éclats ternes qui tombent", Cold.Count(EBSVfxPart::Dust) + Cold.Count(EBSVfxPart::Chunk) + Cold.Count(EBSVfxPart::Shard) > 0);
	// Attaque de dash essoufflée : de la poussière grise derrière elle, aucune lumière ; puis un trait clair quand elle revient
	FBSVfxSim Tired, Back;
	BSAaaRecipes::TiredRush(Tired, D.Vfx, Tip, FVector(1, 0, 0));
	BS_EQ("Essoufflée : aucune étincelle, aucune lumière", Tired.Count(EBSVfxPart::Spark) + Tired.Count(EBSVfxPart::Ember) + Tired.GetLights().Num(), 0);
	BS_TRUE("Mais une vraie traînée terne", Tired.Count(EBSVfxPart::Dust) >= 6 && Tired.Count(EBSVfxPart::Chunk) + Tired.Count(EBSVfxPart::Shard) > 0);
	BSAaaRecipes::RushReady(Back, D.Vfx, Tip, FVector(1, 0, 0), Own);
	BS_TRUE("De nouveau entière : lumière et étincelles", Back.GetLights().Num() > 0 && Back.Count(EBSVfxPart::Spark) > 0 && Back.Count(EBSVfxPart::Spark) < Full);
	float Low = 9.f, High = 0.f;
	for (int32 I = 0; I < 60; ++I)
	{
		const float Now = FBSAaaHeroLights::WarmthOf(1.f, 40.0 + I / 60.0);
		Low = FMath::Min(Low, Now);
		High = FMath::Max(High, Now);
	}
	BS_NEAR("Arme froide : lueur d'avant", FBSAaaHeroLights::WarmthOf(0.f, 3.0), 1.0, 1e-6);
	BS_TRUE("Arme prête : la lueur bat, toujours au-dessus de l'arme tiède", Low > FBSAaaHeroLights::WarmthOf(0.99f, 3.0) && High > Low * 1.5f);
	BS_PASS;
}

BS_TEST(FBSAaaAirTest, "BestSlayer.Aaa.Air.OndesEtEcran")
{
	FAll D;
	FBSAaaAir A;
	TArray<FString> E;
	BS_TRUE("Réglages", A.Load(D.Aaa, E));
	for (const FBSAaaShockCall& C : A.Calls) { BS_TRUE("Chaque onde a une taille et une durée", (C.RadiusCm > 0.f || C.RadiusMult > 0.f) && C.Life > 0.1f); }
	BS_TRUE("Seize appels", A.Calls.Num() >= 16);
	BS_TRUE("Onde de boss", A.Play(TEXT("boss"), FVector(0, 0, 0), 400.f, FLinearColor(1.f, 1.f, 1.f)));
	BS_TRUE("Nom inconnu refusé", !A.Play(TEXT("rien"), FVector(0, 0, 0), 400.f, FLinearColor(1.f, 1.f, 1.f)));
	A.Step(0.1f);
	FBSAaaQuads Q;
	const FBSAaaView View = FBSAaaView::LookAt(FVector(-600, 0, 300), FVector(0, 0, 0));
	A.Build(View, Q);
	double Most = 0.0;
	for (const FVector2D& U : Q.UV1) { Most = FMath::Max(Most, FMath::Max(FMath::Abs(U.X), FMath::Abs(U.Y))); }
	BS_TRUE("Déformation visible et bornée", Most > 0.002 && Most < 0.06);
	for (const FLinearColor& C : Q.Colors) { BS_TRUE("Jamais un anneau opaque", C.A <= 0.2f); }
	BS_NEAR("Front au bout", A.Front(1.f), 1.f, 0.0001f);
	for (int32 I = 0; I < 40; ++I) { A.Play(TEXT("boss"), FVector(0, 0, 0), 400.f, FLinearColor(1.f, 1.f, 1.f)); }
	BS_TRUE("Nombre borné", A.Num() <= A.MaxShocks);
	A.Step(2.f);
	BS_EQ("Tout retombe", A.Num(), 0);
	FBSAaaPunch P;
	BS_TRUE("Réglages de l'écran", P.Load(D.Src.Severe, E));
	P.Charge(0.5f);
	P.Step(0.5f);
	BS_NEAR("Pincement plein", P.Barrel, P.PinchBarrel, 0.001f);
	P.Release();
	P.Step(0.01f);
	BS_TRUE("Le coup repousse l'image", P.Barrel > 0.1f && P.WaveStrength > 0.f);
	for (int32 I = 0; I < 60; ++I) { P.Step(1.f / 60.f); }
	BS_TRUE("Image rendue intacte", !P.IsActive() && P.Barrel == 0.f && P.Vignette == 0.f && P.Aberration == 0.f);
	P.Charge(0.3f);
	for (int32 I = 0; I < 120; ++I) { P.Step(1.f / 60.f); }
	BS_TRUE("Ultime coupé : l'écran se libère seul", !P.IsActive() && P.Barrel == 0.f);
	BS_PASS;
}

BS_TEST(FBSAaaUltHushTest, "BestSlayer.Aaa.Heros.UltimePenombre")
{
	FBSUltHush H;
	const auto Run = [&H](float Seconds) { for (float T = 0.f; T < Seconds; T += 1.f / 60.f) { H.Step(1.f / 60.f); } };
	Run(1.f);
	BS_NEAR("Rien sans ultime", H.Level(), 0.f, 0.0001f);
	H.Begin(0.5f);
	Run(0.25f);
	BS_TRUE("Le monde se tait pendant la préparation", H.Level() > 0.3f && H.Level() < 0.8f);
	Run(0.3f);
	BS_NEAR("Nuit entière au coup", H.Level(), 1.f, 0.0001f);
	for (int32 I = 0; I < 6; ++I)
	{
		H.Strike();
		Run(0.3f);
		BS_NEAR("Coups enchaînés : la nuit tient", H.Level(), 1.f, 0.0001f);
	}
	Run(H.HoldS + H.FadeS + 0.1f);
	BS_NEAR("Le jour revient", H.Level(), 0.f, 0.0001f);
	H.Begin(0.4f);
	Run(0.2f);
	H.Cancel();
	Run(H.FadeS + 0.1f);
	BS_NEAR("Ultime interrompu", H.Level(), 0.f, 0.0001f);
	H.Begin(0.3f);
	Run(0.3f + H.LostS + H.FadeS + 0.1f);
	BS_NEAR("Coup jamais venu : la nuit ne reste pas", H.Level(), 0.f, 0.0001f);
	BS_PASS;
}

BS_TEST(FBSAaaOcclusionTest, "BestSlayer.Aaa.Heros.Occultation")
{
	FAll D;
	FBSAaaOcclusion O;
	TArray<FString> E;
	BS_TRUE("Réglages", O.Load(D.Feedback, E));
	BS_NEAR("Derrière le héros : opaque", O.EnemyTarget(900.f, 800.f, 1.f, false), 0.f, 0.0001f);
	BS_NEAR("Devant et couvrant : plafond", O.EnemyTarget(500.f, 800.f, 1.f, false), O.EnemyMax, 0.0001f);
	BS_NEAR("En préparation : reste lisible", O.EnemyTarget(500.f, 800.f, 1.f, true), O.WindupMax, 0.0001f);
	BS_TRUE("Collé à la caméra : s'efface même sans couvrir", O.EnemyTarget(200.f, 800.f, 0.f, false) > 0.6f);
	BS_TRUE("Le mur devant cache", O.IsOccluder(300.f, 400.f, 800.f));
	BS_TRUE("Le mur du fond ne cache pas", !O.IsOccluder(300.f, 900.f, 800.f));
	// Grand corps contre l'objectif : sa boîte à l'écran n'existe plus, la vue est pourtant bouchée
	const FVector Lens(-450, 0, 230), HeroFeet(0, 0, 0);
	BS_TRUE("Objectif dans le corps : il s'efface", O.Blocks(Lens, HeroFeet, FVector(-420, 30, 0), 260.f, 130.f));
	BS_TRUE("Boss entre les deux", O.Blocks(Lens, HeroFeet, FVector(-250, 60, 0), 500.f, 220.f));
	BS_TRUE("Boss derrière le héros : entier", !O.Blocks(Lens, HeroFeet, FVector(320, 0, 0), 500.f, 220.f));
	BS_TRUE("Boss à côté : entier", !O.Blocks(Lens, HeroFeet, FVector(-200, 420, 0), 500.f, 220.f));
	BS_TRUE("Petit corps au ras du sol : entier", !O.Blocks(Lens, HeroFeet, FVector(-150, 0, 0), 60.f, 60.f));
	// Bloc du Recycleur (2 m de côté) : voilé contre l'objectif, entier dès qu'il laisse de l'air
	const FVector Block(0, 0, 100);
	BS_TRUE("Bloc contre l'objectif : voilé", FBSAaaOcclusion::BlockNear(FVector(-250, 0, 160), Block, 100.f) > 0.7f);
	BS_TRUE("Bloc à mi-chemin : voilé en partie", FBSAaaOcclusion::BlockNear(FVector(-420, 0, 160), Block, 100.f) > 0.1f && FBSAaaOcclusion::BlockNear(FVector(-420, 0, 160), Block, 100.f) < 0.65f);
	BS_TRUE("Bloc au loin : entier", FBSAaaOcclusion::BlockNear(FVector(-600, 0, 160), Block, 100.f) <= 0.001f);
	float F = 0.f;
	for (int32 I = 0; I < 12; ++I) { F = O.Approach(F, 0.65f, 1.f / 60.f); }
	BS_TRUE("Efface vite", F > 0.6f);
	for (int32 I = 0; I < 12; ++I) { F = O.Approach(F, 0.f, 1.f / 60.f); }
	BS_TRUE("Revient doucement", F > 0.1f);
	for (int32 I = 0; I < 200; ++I) { F = O.Approach(F, 0.f, 1.f / 60.f); }
	BS_EQ("Puis oublié", F, 0.f);
	const FBSAaaView View = FBSAaaView::LookAt(FVector(-700, 0, 350), FVector(0, 0, 100));
	FBSAaaScreenBox Hero, Front, Aside;
	BS_TRUE("Boîtes", FBSAaaScreenBox::Of(View, FVector(0, 0, 0), 190.f, 90.f, 0.6f, Hero) && FBSAaaScreenBox::Of(View, FVector(-150, 0, 0), 200.f, 120.f, 0.6f, Front)
		&& FBSAaaScreenBox::Of(View, FVector(-150, 500, 0), 200.f, 120.f, 0.6f, Aside));
	BS_TRUE("Devant : couvert", Hero.CoveredBy(Front) > 0.4f);
	BS_NEAR("De côté : libre", Hero.CoveredBy(Aside), 0.f, 0.0001f);
	BS_TRUE("Derrière la caméra : ignoré", !FBSAaaScreenBox::Of(View, FVector(-2000, 0, 0), 190.f, 90.f, 0.6f, Front));
	BS_PASS;
}

BS_TEST(FBSAaaHeroLightTest, "BestSlayer.Aaa.Heros.LumieresEtAura")
{
	FAll D;
	TArray<FString> E;
	FBSAaaHeroLights F, B;
	BS_TRUE("Fantassin", F.Load(D.Feedback, D.Src.Fantassin, E));
	BS_TRUE("Brèche", B.Load(D.Feedback, D.Src.Breche, E));
	BS_TRUE("Lame du Fantassin éclairée, remparts de Brèche aussi", F.Glows.Num() == 1 && F.Glows[0].Node == TEXT("Epee") && B.Glows.Num() == 2);
	BS_TRUE("Clé et liseré éteints, comme dans Godot", !F.bKey && !F.bAccent);
	const FVector Key = F.KeyAt(FVector(0, 0, 0), FVector(1, 0, 0)), Rim = F.AccentAt(FVector(0, 0, 0), FVector(1, 0, 0));
	BS_TRUE("Clé du côté de la caméra, en hauteur", Key.X < 0.0 && Key.Z > 200.0);
	BS_TRUE("Liseré derrière le héros", Rim.X > 200.0 && Rim.Z > 100.0);
	for (const TCHAR* Id : {TEXT("fantassin"), TEXT("breche"), TEXT("severe")})
	{
		FBSAaaAura A;
		BS_TRUE("Aura chargée", A.Load(D.Aaa, D.Feedback, Id, E));
		const float Rest = A.Now();
		A.Pulse(A.FinisherPeak);
		BS_TRUE("Le coup se voit à peine sur la lame", A.Now() > Rest && A.Now() < Rest * 1.15f);
		A.Step(1.f);
		BS_NEAR("Retour au repos", A.Now(), Rest, 0.0001f);
	}
	BS_PASS;
}

BS_TEST(FBSAaaLevelUpTest, "BestSlayer.Aaa.MonteeDeNiveau")
{
	FAll D;
	TArray<FString> E;
	FBSAaaLevelUpLook Look;
	BS_TRUE("Réglages", Look.Load(D.Aaa, E));
	FBSVfxSim Sim;
	Sim.Budget = D.Vfx.Budget;
	BSAaaRecipes::LevelUp(Sim, D.Vfx, FVector(0, 0, 0), Look, FVector(-500, 0, 250));
	float Tall = 0.f, Near = 1e6f;
	for (const FBSVfxSpear& S : Sim.GetSpears())
	{
		Tall = FMath::Max(Tall, S.LengthCm);
		Near = FMath::Min(Near, static_cast<float>(S.From.Size()));
		BS_TRUE("Rien entre la caméra et le héros", S.From.X > -55.0);
	}
	BS_NEAR("Colonne de 6 m", Tall, 600.f, 0.5);
	BS_TRUE("Elle entoure le héros sans le couvrir", Near > 55.f);
	BS_TRUE("Souffle au sol", Sim.GetWisps().Num() > 8);
	for (const FBSVfxWisp& W : Sim.GetWisps()) { BS_TRUE("Le souffle s'arrête à 3 m", W.To.Size() <= 302.0 && W.To.Size() > 170.0); }
	BS_PASS;
}

BS_TEST(FBSAaaManyLevelsTest, "BestSlayer.Aaa.PlusieursNiveaux")
{
	FAll D;
	TArray<FString> E;
	FBSAaaLevelUpLook Look;
	BS_TRUE("Réglages", Look.Load(D.Aaa, E));
	const FBSAaaLevelUpLook One = Look.For(1, false), Three = Look.For(3, false), Ally = Look.For(1, true);
	BS_NEAR("Un niveau : inchangé", One.HeightCm, Look.HeightCm, 1e-3);
	BS_TRUE("Trois niveaux : plus haut, plus long", Three.HeightCm > One.HeightCm * 1.15f && Three.Seconds > One.Seconds);
	BS_TRUE("Pas plus blanc ni plus large", Three.Jets == One.Jets && Three.Energy <= One.Energy && Three.WaveCm <= One.WaveCm);
	BS_TRUE("Allié plus doux", Ally.Energy < One.Energy * 0.6f && Ally.HeightCm < One.HeightCm);
	BS_PASS;
}

BS_TEST(FBSAaaEliteDeathTest, "BestSlayer.Aaa.MortElite")
{
	using BSAaaRecipes::EMatter;
	FAll D;
	const auto Spread = [&](float Wide)
	{
		FBSVfxSim Sim;
		Sim.Budget = D.Vfx.Budget;
		BSAaaRecipes::Death(Sim, D.Vfx, EMatter::Flesh, FVector(0, 0, 95), 1.9f, FLinearColor(0.f, 0.8f, 0.7f), 1, FVector(1, 0, 0), Wide);
		float Far = 0.f;
		for (const FBSVfxWisp& W : Sim.GetWisps()) { Far = FMath::Max(Far, static_cast<float>(FMath::Abs(W.To.X))); }
		return Far;
	};
	const float Plain = Spread(1.f), Elite = Spread(D.Feedback.NumberOr(TEXT("death_burst.elite_mult"), 0.f));
	BS_TRUE("Une Élite éclate au moins 1,5 fois plus loin", Plain > 50.f && Elite > Plain * 1.5f);
	BS_PASS;
}

BS_TEST(FBSAaaRemainsTest, "BestSlayer.Aaa.RestesPropresACorps")
{
	using BSAaaRecipes::EWeight;
	FAll D;
	const FLinearColor Hero(0.f, 0.8f, 0.7f);
	const FVector X(1, 0, 0);
	const TCHAR* const Ids[] = {TEXT("faucheur"), TEXT("petard"), TEXT("tireur"), TEXT("tank"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant"), TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur"),
		TEXT("contremaitre"), TEXT("grand_recycleur"), TEXT("astrarique"), TEXT("mere_crachat")};
	TArray<FString> Seen;
	for (const TCHAR* const Id : Ids)
	{
		const FBSVfxRemains* Of = D.Vfx.RemainsOf(Id);
		BS_TRUE("chaque ennemi et chaque boss a ses restes", Of != nullptr && Of->Pieces.Num() >= 2);
		FString Mark;
		for (const FBSVfxPieceLook& P : Of->Pieces)
		{
			Mark += FString::FromInt(static_cast<int32>(P.Shape)) + TEXT(":") + FString::FromInt(P.Count) + TEXT(" ");
			BS_FALSE("aucun morceau au rouge du danger", P.Color.R > 0.12f && P.Color.R > 3.f * FMath::Max(P.Color.G, P.Color.B));
			BS_TRUE("une taille qui se voit", P.Size0 >= 5.f && P.Size1 > P.Size0);
		}
		BS_FALSE("deux ennemis ne laissent pas la même chose", Seen.Contains(Mark));
		Seen.Add(Mark);
		FBSVfxSim Sim;
		Sim.Budget = D.Vfx.Budget;
		BSAaaRecipes::Death(Sim, D.Vfx, BSAaaRecipes::MatterOf(Id), FVector(0, 0, 95), 1.9f, Hero, 1, X, 1.f, Of);
		BS_TRUE("la mort jette ses morceaux", Sim.CountPieces() >= 8);
		Sim.Step(0.1f);
		FBSVfxMesh Glow, Dust, Solid;
		Sim.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
		BS_TRUE("et on les voit", Solid.Triangles.Num() > 60);
		for (int32 I = 0; I < 30; ++I) { Sim.Step(0.1f); }
		BS_EQ("rien ne reste au sol", Sim.CountPieces(), 0);
	}
	BS_TRUE("ennemi inconnu : débris de sa matière", D.Vfx.RemainsOf(TEXT("inconnu")) == nullptr);
	// Trente corps balayés trois fois de suite, puis dix morts : la foule reste sous le plafond
	FBSVfxSim Crowd;
	Crowd.Budget = D.Vfx.Budget;
	int32 First = 0;
	for (int32 Beat = 0; Beat < 3; ++Beat)
	{
		for (int32 I = 0; I < 30; ++I)
		{
			const TCHAR* const Id = Ids[I % 10];
			BSAaaRecipes::Struck(Crowd, D.Vfx, BSAaaRecipes::MatterOf(Id), EWeight::Light, FVector(100.0 * (I / 6), 100.0 * (I % 6), 110), X, Hero, Beat * 30 + I, false, D.Vfx.RemainsOf(Id));
		}
		First = Beat == 0 ? Crowd.CountPieces() : First;
		Crowd.Step(0.3f);
	}
	BS_TRUE("le coup léger jette un ou deux morceaux par corps", First >= 25 && First <= 75);
	for (int32 I = 0; I < 10; ++I) { BSAaaRecipes::Death(Crowd, D.Vfx, BSAaaRecipes::MatterOf(Ids[I]), FVector(100.0 * I, 0, 95), 1.9f, Hero, 200 + I, X, 1.f, D.Vfx.RemainsOf(Ids[I])); }
	BS_TRUE("jamais plus que le plafond", Crowd.CountPieces() <= FBSVfxSim::PiecesMax);
	// Demain-9 : trois reflets, aucun turquoise ni violet de la Faille
	BS_TRUE("reflets lus", D.Vfx.DemainSilk.Num() >= 3);
	for (int32 I = 0; I < D.Vfx.DemainSilk.Num(); ++I)
	{
		const FLinearColor C = D.Vfx.DemainAt(I).Body;
		BS_TRUE("nacre : le rouge et le bleu portent, jamais le turquoise", C.R > C.G && C.R > 0.4f);
		BS_FALSE("ni gris ni blanc", C.R - C.G < 0.15f);
	}
	BS_PASS;
}

BS_TEST(FBSAaaRecipesTest, "BestSlayer.Aaa.Recettes")
{
	FAll D;
	FBSVfxSheet Slam;
	Slam.Take(D.Feedback, TEXT("wall_slam"), TEXT("wall_slam"));
	FBSVfxSim Sim;
	Sim.Budget = D.Vfx.Budget;
	const FVector Up(0, 0, 1), O(0, 0, 0), X(1, 0, 0);
	const FBSAaaView View = FBSAaaView::LookAt(FVector(-600, 0, 300), O);
	BSAaaRecipes::AcidSplash(Sim, D.Vfx, O, 220.f, true);
	for (const FBSVfxTongue& T : Sim.GetTongues()) { BS_TRUE("Éclaboussure dans la zone qui frappe", FMath::Sqrt(T.Base.X * T.Base.X + T.Base.Y * T.Base.Y) + T.RadiusCm <= 225.0); }
	BSAaaRecipes::GulpSpit(Sim, D.Vfx, Up * 150.0, X);
	BSAaaRecipes::HopLand(Sim, D.Vfx, O, 200.f);
	BSAaaRecipes::EggBreak(Sim, D.Vfx, O);
	BSAaaRecipes::WallSlam(Sim, D.Vfx, Slam, Up * 100.0, X, 0.f, 9.5f);
	BSAaaRecipes::ShieldBlock(Sim, D.Vfx, Up * 100.0, X);
	BSAaaRecipes::ItemPickup(Sim, D.Vfx, O, FLinearColor(1.f, 0.6f, 0.05f), 8.f, 0.9f, 14, 2.4f, 350.f, 34.f);
	BSAaaRecipes::ScrapBreak(Sim, D.Vfx, Up * 80.0, 170.f);
	BSAaaRecipes::MeltHeat(Sim, D.Vfx, Up * 200.0, X, 160.f);
	BSAaaRecipes::VentSteam(Sim, D.Vfx, Up * 200.0, X, 160.f);
	const int32 BladesBefore = Sim.GetBlades().Num();
	BSAaaRecipes::SwordArc(Sim, D.Vfx, Up * 100.0, X, 320.f, 60.f, 1.f, 12.f, true, FLinearColor(0.f, 0.8f, 0.7f));
	BS_TRUE("La lame du coup sort", Sim.GetBlades().Num() > BladesBefore);
	for (const FBSVfxBlade& B : Sim.GetBlades()) { BS_TRUE("La lame ne dépasse pas la portée", B.R1 <= 320.01f); }
	// Chaque matière et chaque poids répondent autrement
	const auto Hit = [&](BSAaaRecipes::EMatter Matter, BSAaaRecipes::EWeight Weight)
	{
		FBSVfxSim One;
		One.Budget = D.Vfx.Budget;
		BSAaaRecipes::Struck(One, D.Vfx, Matter, Weight, Up * 100.0, X, FLinearColor(0.f, 0.8f, 0.7f), 4);
		return One;
	};
	using BSAaaRecipes::EMatter;
	using BSAaaRecipes::EWeight;
	const FBSVfxSim Light = Hit(EMatter::Metal, EWeight::Light), Crit = Hit(EMatter::Metal, EWeight::Crit), Final = Hit(EMatter::Stone, EWeight::Finisher);
	BS_EQ("Petit coup : une entaille", Light.GetSpears().Num(), 1);
	BS_EQ("Critique : deux traits croisés", Crit.GetSpears().Num(), 2);
	BS_TRUE("Un final se voit deux fois plus grand", Final.GetSpears()[0].LengthCm > Light.GetSpears()[0].LengthCm * 2.f);
	BSAaaRecipes::Death(Sim, D.Vfx, EMatter::Flesh, Up * 95.0, 1.9f, FLinearColor(0.f, 0.8f, 0.7f), 1);
	BSAaaRecipes::Death(Sim, D.Vfx, EMatter::Metal, Up * 95.0, 1.9f, FLinearColor(0.f, 0.8f, 0.7f), 2);
	BSAaaRecipes::Death(Sim, D.Vfx, EMatter::Stone, Up * 95.0, 1.9f, FLinearColor(0.f, 0.8f, 0.7f), 3);
	float Debt = 0.f;
	int32 Serial = 0;
	for (int32 I = 0; I < 30; ++I)
	{
		BSAaaRecipes::AcidFlight(Sim, D.Vfx, 9, FVector(I * 20.0, 0, 200));
		BSAaaRecipes::AcidPuddle(Sim, D.Vfx, O, 170.f, 0.2f, 1.f / 60.f, Debt, Serial);
		Sim.Step(1.f / 60.f);
	}
	BS_TRUE("La flaque bout", Serial > 2);
	const int32 Boiled = Serial;
	for (int32 I = 0; I < 60; ++I) { BSAaaRecipes::AcidPuddle(Sim, D.Vfx, O, 170.f, 1.f, 1.f / 60.f, Debt, Serial); }
	BS_EQ("Sèche, elle ne bout plus", Serial, Boiled);
	FBSVfxMesh Glow, Dust, Solid;
	Sim.Build(View.At, Glow, Dust, Solid);
	BSAaaRecipes::GulpFlow(Glow, D.Vfx, View, Up * 150.0, O, 1600.f, 2.f, 1.f);
	BSAaaRecipes::GulpMaw(Glow, D.Vfx, View, Up * 150.0, 2.f, 1.f);
	BSAaaRecipes::StunStars(Glow, Slam, View, Up * 220.0, 0.4f, 4.f, 1.3f);
	const int32 Chips = Solid.Vertices.Num();
	BSAaaRecipes::MagnetLines(Glow, Solid, View, Up * 200.0, FVector(1200, 300, 80), 0.7f, 4.f);
	const int32 GlowBefore = Glow.Vertices.Num();
	BSAaaRecipes::OpenCore(Glow, D.Vfx, View, Up * 200.0, 0.7f, 1.f);
	BS_TRUE("Limaille en acier opaque", Solid.Vertices.Num() > Chips + 100);
	BS_TRUE("Cœur ouvert dessiné", Glow.Vertices.Num() > GlowBefore);
	const int32 GlowOpen = Glow.Vertices.Num();
	BSAaaRecipes::OpenCore(Glow, D.Vfx, View, Up * 200.0, 0.7f, 0.f);
	BS_EQ("Cœur refermé : rien", Glow.Vertices.Num(), GlowOpen);
	const int32 Before = Solid.Vertices.Num();
	BSAaaRecipes::Chain(Solid, Up * 200.0, FVector(1400, 0, 120), 20.f, 26.f);
	BSAaaRecipes::Hook(Solid, FVector(1400, 0, 120), X, 60.f);
	BSAaaRecipes::Weight(Solid, FVector(1000, 0, 60), 70.f, 30.f);
	BS_TRUE("Chaîne et crochet en volume", Solid.Vertices.Num() > Before + 1000);
	BS_TRUE("Maillages sains", Sane(Glow) && Sane(Dust) && Sane(Solid));
	BS_EQ("Aucune gerbe manquante", Slam.Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAaaMatchRiftTest, "BestSlayer.Aaa.Faille.Partie")
{
	FAll D;
	BS_TRUE("Données", D.bOk);
	const FBSVfxSheet& Cfg = D.Vfx.MatchRift;
	const FBSVfxSheet& Rip = D.Vfx.RiftTear;
	BS_TRUE("Fermée à la naissance", BSAaaRift::Opening(Rip, 0.f, 1.f) < 0.001f);
	BS_TRUE("Grande ouverte ensuite", BSAaaRift::Opening(Rip, 2.f, 1.f) > 0.9f);
	BS_TRUE("Elle se referme", BSAaaRift::Opening(Rip, 2.f, 0.f) < 0.001f);
	const float High = BSAaaRift::HeightCm(Rip, 1.f);
	BS_TRUE("Plus haute qu'un héros, plus basse que celle d'un boss", High > 300.f && High < 600.f);
	BS_TRUE("Elle tourne par le plus court chemin", BSAaaRift::Turn(Cfg, 170.f, -170.f, 0.1f) > 170.f);
	BSAaaRift::FTear Tear;
	Tear.Foot = FVector(300, 200, 50);
	Tear.AgeS = 2.f;
	FBSVfxMesh Glow, Dust;
	BSAaaRift::Draw(Glow, Dust, Cfg, Rip, Tear, FVector(1200, 200, 300));
	BS_TRUE("Déchirure et gouffre dessinés", Glow.Vertices.Num() > 1000 && Dust.Vertices.Num() > 100);
	BS_TRUE("Maillages sains", Sane(Glow) && Sane(Dust));
	// Rien à plat : aucun triangle couché au ras du sol (ni cercle, ni anneau)
	bool bFlat = false;
	for (int32 I = 0; I + 2 < Glow.Vertices.Num(); I += 3)
	{
		const FVector& V = Glow.Vertices[I];
		bFlat = bFlat || (V.Z < 52.0 && FMath::Abs(Glow.Vertices[I + 1].Z - V.Z) < 0.5 && FMath::Abs(Glow.Vertices[I + 2].Z - V.Z) < 0.5);
	}
	BS_TRUE("Aucun disque au sol", !bFlat);
	const int32 Drawn = Glow.Vertices.Num();
	Tear.Fade = 0.f;
	BSAaaRift::Draw(Glow, Dust, Cfg, Rip, Tear, FVector(1200, 200, 300));
	BS_EQ("Refermée : rien", Glow.Vertices.Num(), Drawn);
	BS_EQ("Aucun réglage manquant", Cfg.Missing.Num() + Rip.Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAaaGateTearTest, "BestSlayer.Aaa.Porte.Dechirure")
{
	FAll D;
	BS_TRUE("Données", D.bOk);
	const FBSVfxSheet& Cfg = D.Vfx.GateTear;
	// L'éclair tombe, puis les lèvres claquent en dépassant un peu, puis tiennent
	BS_TRUE("Rien avant l'annonce", BSAaaTear::CrackAt(Cfg, 0.f) < 0.001f && BSAaaTear::OpenAt(Cfg, -1.f) < 0.001f);
	BS_TRUE("La fêlure est posée avant l'ouverture (1 s)", BSAaaTear::CrackAt(Cfg, 0.5f) > 0.999f);
	float Most = 0.f;
	for (int32 I = 0; I < 60; ++I) { Most = FMath::Max(Most, BSAaaTear::OpenAt(Cfg, static_cast<float>(I) / 60.f)); }
	BS_TRUE("L'ouverture dépasse sans s'emballer", Most > 1.f && Most < 1.25f);
	BS_TRUE("Ouverte en moins d'une demi-seconde", BSAaaTear::OpenAt(Cfg, 0.45f) > 0.85f);
	BS_TRUE("Un souffle bref", BSAaaTear::Surge(Cfg, 0.f) > 0.99f && BSAaaTear::Surge(Cfg, 0.6f) < 0.001f && BSAaaTear::Surge(Cfg, -1.f) < 0.001f);
	const float High = BSAaaTear::HeightCm(Cfg, 1.f);
	BS_TRUE("Plus haute qu'un Tank, plus basse qu'une arcade", High > 350.f && High < 600.f);

	BSAaaTear::FTear Tear;
	Tear.Foot = FVector(300, 200, 50);
	Tear.TimeS = 2.4f;
	Tear.Seed = 7;
	const FVector Eye(1900, 200, 310);
	const auto Count = [&Cfg](const BSAaaTear::FTear& T, const FVector& From, FBSVfxMesh& Glow, FBSVfxMesh& Dust) { BSAaaTear::Draw(Glow, Dust, Cfg, T, From); return Glow.Vertices.Num() + Dust.Vertices.Num(); };
	const auto Reach = [&Tear](const FBSVfxMesh& Dust) // demi-largeur du noir au milieu
	{
		double Out = 0.0;
		for (const FVector& V : Dust.Vertices) { Out = FMath::Max(Out, FMath::Abs(V.Y - Tear.Foot.Y)); }
		return Out;
	};
	FBSVfxMesh OpenGlow, OpenDust, ShutGlow, ShutDust, RushGlow, RushDust;
	Tear.Open = 0.f;
	BS_TRUE("Fêlure dessinée", Count(Tear, Eye, ShutGlow, ShutDust) > 300);
	Tear.Open = 1.f;
	BS_TRUE("Déchirure et noir dessinés", Count(Tear, Eye, OpenGlow, OpenDust) > 1500 && OpenDust.Vertices.Num() > 100);
	BS_TRUE("Ouverte, elle s'écarte", Reach(OpenDust) > Reach(ShutDust) + 60.0);
	Tear.SurgeS = 0.05f;
	Count(Tear, Eye, RushGlow, RushDust);
	BS_TRUE("Un monstre qui sort la fait souffler", RushGlow.Vertices.Num() > OpenGlow.Vertices.Num());
	BS_TRUE("Maillages sains", Sane(OpenGlow) && Sane(OpenDust) && Sane(ShutGlow) && Sane(RushGlow) && Sane(RushDust));
	// Quatre portes au pire : le dessin est refait chaque image
	BS_TRUE("Budget de quatre portes", 4 * (RushGlow.Vertices.Num() + RushDust.Vertices.Num()) < 32000);
	// Ni cercle, ni tache, ni racine d'éclair couchée au sol, ni rien dessous
	bool bFlat = false, bUnder = false;
	for (const FBSVfxMesh* M : {&OpenGlow, &OpenDust, &RushGlow, &RushDust})
	{
		for (int32 I = 0; I + 2 < M->Triangles.Num(); I += 3)
		{
			const FVector& A = M->Vertices[M->Triangles[I]];
			const FVector& B = M->Vertices[M->Triangles[I + 1]];
			const FVector& C = M->Vertices[M->Triangles[I + 2]];
			bFlat = bFlat || (A.Z < 54.0 && B.Z < 54.0 && C.Z < 54.0 && FVector::CrossProduct(B - A, C - A).Size() > 400.0);
			if (M == &OpenGlow || M == &RushGlow) { bUnder = bUnder || A.Z < 30.0; }
		}
	}
	BS_TRUE("Rien à plat au sol", !bFlat);
	BS_TRUE("Rien de lumineux sous le sol", !bUnder);
	// De près elle s'efface : rien de lumineux ni de plein contre l'objectif
	FBSVfxMesh NearGlow, NearDust;
	BS_EQ("Rien contre l'objectif", Count(Tear, FVector(500, 200, 250), NearGlow, NearDust), 0);
	BS_TRUE("Elle revient par degrés", BSAaaTear::Near(Cfg, 375.f) > 0.2f && BSAaaTear::Near(Cfg, 375.f) < 0.8f && BSAaaTear::Near(Cfg, 600.f) > 0.999f);
	Tear.Fade = 0.f;
	BS_EQ("Refermée : rien", Count(Tear, Eye, NearGlow, NearDust), 0);
	// Option photosensible : d'une image à l'autre, la lumière totale ne saute pas
	const auto Swing = [&](bool bCalm)
	{
		BSAaaTear::FTear T;
		T.Foot = Tear.Foot;
		T.bCalm = bCalm;
		double Last = -1.0, Worst = 0.0;
		for (int32 I = 0; I < 90; ++I)
		{
			T.TimeS = 2.f + static_cast<float>(I) / 30.f;
			FBSVfxMesh G, Du;
			Count(T, Eye, G, Du);
			double Sum = 0.0;
			for (const FLinearColor& C : G.Colors) { Sum += static_cast<double>(C.A); }
			if (Last > 0.0) { Worst = FMath::Max(Worst, FMath::Abs(Sum - Last) / Last); }
			Last = Sum;
		}
		return Worst;
	};
	BS_TRUE("Photosensible : aucun claquement", Swing(true) < 0.12);
	BS_TRUE("Le rouge et le violet restent francs", Cfg.Color(TEXT("color")).R > 8.f * Cfg.Color(TEXT("color")).G && Cfg.Color(TEXT("rift_color")).B > Cfg.Color(TEXT("rift_color")).R);
	Cfg.N(TEXT("spawn_radius_m"), 0.f);
	Cfg.N(TEXT("turn_speed"), 0.f);
	BS_EQ("Aucun réglage manquant", Cfg.Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAaaPortalPaneTest, "BestSlayer.Aaa.Porte.Vitre")
{
	FAll D;
	BS_TRUE("Données", D.bOk);
	const FBSVfxSheet& Cfg = D.Vfx.GateTear;
	BSAaaTear::FTear Tear;
	Tear.Open = 1.f;
	Tear.TimeS = 3.f;
	const float Far = 1500.f;
	const BSAaaTear::FPane Full = BSAaaTear::Pane(Cfg, Tear, Far);
	BS_TRUE("Ouverte : entière et pleine", Full.Force > 0.999f && Full.From <= 0.f && Full.To >= 1.f && Full.Open > 0.99f && Full.Rush < 0.001f);
	BS_TRUE("Plus large qu'un Tank", Full.HalfM > 1.f && Full.HalfM < 1.6f && Full.HighM > 4.f);
	BS_TRUE("Contre l'objectif : rien", BSAaaTear::Pane(Cfg, Tear, 150.f).Force <= 0.f);
	Tear.OpenS = 0.f;
	BS_TRUE("L'ouverture claque", BSAaaTear::Pane(Cfg, Tear, Far).Rush > 0.9f);
	Tear.OpenS = -1.f;
	Tear.SurgeS = 0.02f;
	BS_TRUE("Un monstre sort : elle souffle", BSAaaTear::Pane(Cfg, Tear, Far).Rush > 0.8f);
	Tear.bCalm = true;
	BS_TRUE("Photosensible : un simple soupir, au ralenti", BSAaaTear::Pane(Cfg, Tear, Far).Rush < 0.35f && BSAaaTear::Pane(Cfg, Tear, Far).TimeS < 1.5f);
	Tear.bCalm = false;
	Tear.SurgeS = -1.f;
	// Elle se referme : les lèvres d'abord, le trait ensuite
	Tear.Fade = 0.3f;
	const BSAaaTear::FPane Shutting = BSAaaTear::Pane(Cfg, Tear, Far);
	BS_TRUE("Lèvres jointes, trait raccourci", Shutting.Open < 0.001f && Shutting.From > 0.01f && Shutting.To < 0.99f && Shutting.From < Shutting.To);
	Tear.Fade = 0.f;
	BS_TRUE("Refermée : rien", BSAaaTear::Pane(Cfg, Tear, Far).Force <= 0.f);
	// Annonce : l'éclair descend du ciel, lèvres closes, et la fêlure bat sans s'éteindre
	Tear.Fade = 1.f;
	Tear.Open = 0.f;
	Tear.Crack = 0.5f;
	BS_TRUE("L'éclair descend", FMath::Abs(BSAaaTear::Pane(Cfg, Tear, Far).From - 0.5f) < 0.001f);
	BS_TRUE("Temps bouclé après des heures", BSAaaTear::ShaderTime(50000.f, false) < 900.f);
	Cfg.N(TEXT("pane_wide"), 0.f);
	D.Vfx.RiftTear.N(TEXT("pane_wide"), 0.f);
	BS_TRUE("Largeur réglée", Cfg.Missing.Num() == 0 && D.Vfx.RiftTear.Missing.Num() == 0);
	// La Faille se peint comme une porte, sous son trait vers le ciel
	BSAaaRift::FTear Rift;
	Rift.AgeS = 3.f;
	const BSAaaTear::FPane Big = BSAaaTear::Pane(D.Vfx.RiftTear, BSAaaRift::AsGate(D.Vfx.MatchRift, D.Vfx.RiftTear, Rift), Far);
	BS_TRUE("Faille ouverte", Big.Open > 0.8f && Big.Force > 0.999f);
	FBSVfxMesh Whole, Dust, Beam, None;
	BSAaaRift::Draw(Whole, Dust, D.Vfx.MatchRift, D.Vfx.RiftTear, Rift, FVector(1500, 0, 250));
	Rift.bBeamOnly = true;
	BSAaaRift::Draw(Beam, None, D.Vfx.MatchRift, D.Vfx.RiftTear, Rift, FVector(1500, 0, 250));
	BS_TRUE("Vitre posée : il ne reste que le trait", Beam.Vertices.Num() > 0 && Beam.Vertices.Num() < Whole.Vertices.Num() / 4 && None.Vertices.Num() == 0);
	BS_PASS;
}

BS_TEST(FBSAaaHubPortalTest, "BestSlayer.Aaa.Porte.Parvis")
{
	BSHubPortal::FPortal Portal;
	Portal.Heart = FVector(1000, 0, 400);
	Portal.Out = FVector(-1, 0, 0);
	const FVector Front(-1500, 0, 250), Side(700, 900, 200);
	// La pierre ferme le fond : tout reste dans le plan de l'ouverture et dans l'anneau, même de biais
	for (const FVector& Eye : {Front, Side})
	{
		FBSVfxMesh Glow, Dust;
		Portal.TimeS = 3.7f;
		BSHubPortal::Draw(Glow, Dust, Portal, Eye);
		BS_TRUE("Déchirure et orage dessinés", Glow.Vertices.Num() > 800 && Dust.Vertices.Num() > 100);
		BS_TRUE("Maillages sains", Sane(Glow) && Sane(Dust));
		bool bInside = true;
		for (const FVector& V : Glow.Vertices)
		{
			const double Y = V.Y / static_cast<double>(Portal.HalfWide), Z = (V.Z - 400.0) / static_cast<double>(Portal.HalfTall);
			bInside = bInside && FMath::Abs(V.X - 1000.0) < 0.5 && Y * Y + Z * Z < 1.1;
		}
		BS_TRUE("Rien ne sort de la Porte", bInside);
	}
	// Une vraie profondeur : le fond glisse quand le héros se déplace, pas le bord
	const FVector Left(-1500, -400, 250);
	BS_TRUE("Le fond glisse", (BSHubPortal::Seen(Portal, 0.f, 0.f, 900.f, Front) - BSHubPortal::Seen(Portal, 0.f, 0.f, 900.f, Left)).Size() > 60.0);
	BS_TRUE("Le bord tient", (BSHubPortal::Seen(Portal, 1.f, 0.9f, 0.f, Front) - BSHubPortal::Seen(Portal, 1.f, 0.9f, 0.f, Left)).Size() < 0.5);
	FBSVfxMesh Glow, Dust;
	BSHubPortal::Draw(Glow, Dust, Portal, FVector(2000, 0, 400));
	BS_EQ("Rien vu de dos", Glow.Vertices.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAaaHitRulesTest, "BestSlayer.Aaa.Coups.Regles")
{
	// Parade : plusieurs bloqueurs dans la même image, oubliés à la suivante
	FBSAaaParry Parry;
	const int32 A = 1, B = 2, Other = 3;
	Parry.Note(&A, 4.f);
	Parry.Note(&B, 4.f);
	BS_TRUE("Deux Tanks bloquent ensemble", Parry.Has(&A, 4.f) && Parry.Has(&B, 4.f));
	BS_TRUE("Un voisin n'a rien bloqué", !Parry.Has(&Other, 4.f) && !Parry.Has(nullptr, 4.f));
	BS_TRUE("Parade d'il y a 0,3 s encore connue, puis oubliée", Parry.Lately(&B, 4.3f, 0.4f) && !Parry.Lately(&B, 4.5f, 0.4f));
	Parry.Note(&A, 4.016f);
	BS_TRUE("L'image suivante repart de zéro", Parry.Has(&A, 4.016f) && !Parry.Has(&B, 4.016f));
	// L'orbe reste lisible de loin sans grossir à bout portant
	BS_TRUE("Orbe grossie de loin", FBSAaaFlip::OrbScale(1400.f) > FBSAaaFlip::OrbScale(300.f) * 1.3f);
	// À l'écran, taille = échelle / distance : elle grandit d'au moins 30 % entre 13 et 7 m (V42)
	BS_TRUE("L'orbe approche à l'œil", FBSAaaFlip::OrbScale(700.f) / 700.f > 1.3f * FBSAaaFlip::OrbScale(1300.f) / 1300.f);
	BS_TRUE("Orbe plafonnée", FMath::Abs(FBSAaaFlip::OrbScale(9000.f) - FBSAaaFlip::OrbScale(1800.f)) < 0.01f);
	// L'arme ne s'efface que devant un danger mesuré à sa vraie forme (V44)
	FBSAaaZoneMark Lane;
	Lane.Shape = 1; Lane.HalfAlong = 900.f; Lane.HalfAcross = 80.f;
	BS_NEAR("Couloir : 3 m sur le côté", Lane.Gap(FVector(0, 380, 0)), 300.f, 0.1f);
	BS_TRUE("À 3 m du couloir la lame reste pleine", BSAaaZone::Presence(Lane.Gap(FVector(0, 380, 0))) <= 0.f);
	BS_TRUE("Dans le couloir elle s'efface", BSAaaZone::Presence(Lane.Gap(FVector(850, 20, 0))) >= 1.f);
	FBSAaaZoneMark Crown;
	Crown.Shape = 2; Crown.HalfAlong = 600.f; Crown.InnerCm = 400.f;
	BS_NEAR("Couronne : le centre est à l'abri", Crown.Gap(FVector(0, 0, 0)), 400.f, 0.1f);
	const FVector Forward(1, 0, 0), Feet(0, 0, 0);
	BS_NEAR("Cône : dedans", BSAaaZone::ConeGap(Feet, Forward, 300.f, 45.f, FVector(200, 50, 0)), 0.f, 0.1f);
	BS_NEAR("Cône : devant", BSAaaZone::ConeGap(Feet, Forward, 300.f, 45.f, FVector(500, 0, 0)), 200.f, 0.1f);
	BS_NEAR("Cône : derrière le Tank", BSAaaZone::ConeGap(Feet, Forward, 300.f, 45.f, FVector(-250, 0, 0)), 250.f, 0.1f);
	// Un final critique garde la planche du final
	BS_TRUE("Final critique", FBSAaaFlipConfig::HitEffect(false, true, true, false) == FBSAaaFlipConfig::HitEffect(false, false, true, false));
	// La mort porte la matière du corps, pas la couleur du héros
	const FLinearColor Teal(0.f, 0.8f, 0.7f);
	const FLinearColor Metal = BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Metal, Teal), Flesh = BSAaaRecipes::DeathTone(BSAaaRecipes::EMatter::Flesh, Teal);
	BS_TRUE("Le métal meurt chaud", Metal.R > Metal.B);
	BS_TRUE("La chair meurt autrement que le métal", FMath::Abs(Metal.R - Flesh.R) + FMath::Abs(Metal.G - Flesh.G) + FMath::Abs(Metal.B - Flesh.B) > 0.05f);
	FBSVfxMesh Hot, Cold;
	const FBSAaaView View{FVector(-600, 0, 300), FVector(1, 0, 0)};
	BSAaaRecipes::HeadHeat(Hot, View, FVector(0, 0, 100), FVector(1, 0, 0), 60.f, 0.f, 1.f, 4.f);
	BSAaaRecipes::HeadHeat(Cold, View, FVector(0, 0, 100), FVector(1, 0, 0), 60.f, 0.f, 0.f, 4.f);
	BS_TRUE("Tête rouge seulement chauffée", Hot.Vertices.Num() > 0 && Sane(Hot) && Cold.Vertices.Num() < Hot.Vertices.Num());
	BS_PASS;
}
