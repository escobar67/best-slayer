// Planche d'aperçu du corps des ennemis : écrit en JSON ce que BSEnemyBodyFx (le code du jeu) fait faire au modèle
// (variantes, bascule et recul au coup, quatre morts), pour que render.py le pose sur les vrais modèles en Blender.
#include <cstdio>
#include <string>
#include "Animation/BSEnemyBodyFx.h"
#include "Animation/BSCrowdVariety.h"
#include "BSEnemyBodyCfgFixture.h"

static void Look(FILE* F, const char* Type, bool bLast)
{
	const FBSEnemyBodyConfig C = BSEnemyBodyCfgFixture::Make(Type);
	std::fprintf(F, "\"%s\": [", Type);
	// Six ennemis d'une même vague : deux de chaque variante, dans l'ordre d'apparition
	int Count[3] = {0, 0, 0};
	int Written = 0;
	for (int64 Id = 1000; Written < 6 && Id < 2000000; Id += 7919)
	{
		const FBSEnemyLook L = BSEnemyBodyFx::Look(C.Looks, Id);
		int V = 0;
		for (int I = 0; I < C.Looks.Variants.Num(); ++I) { if (C.Looks.Variants[I].Name == L.Name) { V = I; } }
		if (Count[V] >= 2) { continue; }
		++Count[V];
		const FLinearColor T = L.LinearTint();
		std::fprintf(F, "%s{\"name\": \"%s\", \"tint\": [%f, %f, %f], \"rough\": %f, \"scale\": [%f, %f, %f]}", Written ? ", " : "",
			*L.Name, T.R, T.G, T.B, L.RoughnessAdd, L.Scale.X, L.Scale.Y, L.Scale.Z);
		++Written;
	}
	std::fprintf(F, "]%s\n", bLast ? "" : ",");
}

static void Hit(FILE* F, const char* Label, FVector Push, bool bHeavy, bool bElite, bool bLast)
{
	const FBSEnemyBodyConfig C = BSEnemyBodyCfgFixture::Make("faucheur");
	FBSHitBody B;
	B.Kick(C.Hit, Push, bHeavy, false, bElite);
	std::fprintf(F, "{\"label\": \"%s\", \"frames\": [", Label);
	const float Times[] = {0.f, 0.04f, 0.10f, 0.18f, 0.30f};
	float Now = 0.f;
	for (int I = 0; I < 5; ++I)
	{
		B.Tick(Times[I] - Now);
		Now = Times[I];
		const FVector2D L = B.GetLean();
		const FVector O = B.GetOffset();
		std::fprintf(F, "%s{\"t\": %f, \"lean\": [%f, %f], \"off\": [%f, %f, %f]}", I ? ", " : "", Now, L.X, L.Y, O.X, O.Y, O.Z);
	}
	std::fprintf(F, "]}%s\n", bLast ? "" : ",");
}

static void Death(FILE* F, EBSDeathStyle Want, bool bHeavy, bool bLast)
{
	const FBSEnemyBodyConfig C = BSEnemyBodyCfgFixture::Make("faucheur");
	int64 Id = 1000;
	while (BSEnemyBodyFx::DeathStyle(C.Death, Id, bHeavy) != Want) { Id += 7; }
	// Le héros (caméra) est derrière, côté +Z de Godot ; le coup arrive de biais, l'ennemi regardait le héros
	const FVector2D Push(0.42, -0.91);
	const FVector2D Face(0.0, 1.0);
	const FBSCorpseStage S = FBSCorpseStage::Make(C.Death, Id, Push, Face, bHeavy, 1.f);
	std::fprintf(F, "{\"style\": \"%s\", \"tip\": %f, \"frames\": [", BSEnemyBodyFx::StyleKey(Want), S.GetTip());
	const float Times[] = {0.f, 0.12f, 0.3f, 0.6f, 1.2f};
	float Clip = 0.f;
	float Prev = 0.f;
	for (int I = 0; I < 5; ++I)
	{
		// Temps du clip de mort : allure ralentie pendant l'agonie
		for (float T = Prev; T < Times[I]; T += 0.005f) { Clip += 0.005f * S.At(T).ClipRate; }
		Prev = Times[I];
		const FBSCorpseFrame Fr = S.At(Times[I]);
		std::fprintf(F, "%s{\"t\": %f, \"clip\": %f, \"yaw\": %f, \"tipk\": %f, \"slide\": [%f, %f], \"lift\": %f, \"shake\": [%f, %f]}",
			I ? ", " : "", Times[I], Clip, Fr.Yaw, Fr.TipK, Fr.Slide.X, Fr.Slide.Y, Fr.Lift, Fr.Shake.X, Fr.Shake.Y);
	}
	std::fprintf(F, "]}%s\n", bLast ? "" : ",");
}

int main(int Argc, char** Argv)
{
	FILE* F = std::fopen(Argc > 1 ? Argv[1] : "body.json", "w");
	std::fprintf(F, "{\"looks\": {\n");
	Look(F, "faucheur", false); Look(F, "tank", false); Look(F, "tireur", false); Look(F, "petard", true);
	std::fprintf(F, "}, \"hits\": [\n");
	Hit(F, "Coup léger, de face", FVector(0.0, 0.0, 1.0), false, false, false);
	Hit(F, "Coup lourd, de face", FVector(0.0, 0.0, 1.0), true, false, false);
	Hit(F, "Coup lourd, de côté", FVector(1.0, 0.0, 0.0), true, false, true);
	std::fprintf(F, "], \"deaths\": [\n");
	Death(F, EBSDeathStyle::Chute, false, false);
	Death(F, EBSDeathStyle::Avant, false, false);
	Death(F, EBSDeathStyle::Projete, true, false);
	Death(F, EBSDeathStyle::Agonie, false, true);
	std::fprintf(F, "]}\n");
	std::fclose(F);
	return 0;
}
