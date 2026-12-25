#pragma once

#include "UI/Hud/BSFoeBars.h"

/**
 * Trente ennemis réels devant la caméra de jeu (Fonderie, héros au centre, champ 102°, recul 3,9 m), pour les essais du HUD :
 * les places de unreal/tools/arena/foule/foule.py, vue « centre », projetées à l'écran. Même foule en solo et en PvP.
 */
namespace BSCrowdField
{
	/** Écart au milieu, au-dessus de la tête, corps (largeur, hauteur) à 1920 px de large, distance (m), Élite. */
	struct FOne { float X; float Y; float W; float H; float FarM; bool bElite; };
	inline constexpr FOne Crowd[] = {
		{-97.f, 383.f, 37.f, 89.f, 26.18f, false}, // bourdon
		{-334.f, 409.f, 23.f, 67.f, 26.46f, false}, // tireur
		{604.f, 429.f, 21.f, 41.f, 34.06f, false}, // petard
		{-538.f, 465.f, 74.f, 123.f, 11.52f, false}, // fissureur
		{285.f, 409.f, 23.f, 67.f, 26.15f, false}, // tireur
		{481.f, 409.f, 23.f, 66.f, 29.33f, false}, // tireur
		{-259.f, 476.f, 55.f, 99.f, 10.85f, false}, // petard
		{475.f, 398.f, 35.f, 72.f, 31.24f, false}, // tank
		{-76.f, 433.f, 33.f, 53.f, 21.52f, false}, // fissureur
		{379.f, 433.f, 25.f, 49.f, 25.18f, false}, // petard
		{-381.f, 415.f, 25.f, 67.f, 25.43f, false}, // tireur
		{505.f, 435.f, 26.f, 51.f, 25.72f, false}, // petard
		{-377.f, 306.f, 109.f, 310.f, 9.06f, false}, // glaneur
		{209.f, 393.f, 84.f, 230.f, 8.17f, false}, // faucheur
		{-286.f, 330.f, 55.f, 195.f, 15.48f, false}, // arpenteur
		{429.f, 370.f, 28.f, 72.f, 29.41f, false}, // volant
		{-41.f, 405.f, 72.f, 187.f, 9.23f, false}, // faucheur
		{96.f, 357.f, 44.f, 108.f, 16.48f, false}, // volant
		{-504.f, 193.f, 125.f, 362.f, 13.90f, true}, // glaneur+
		{-187.f, 327.f, 77.f, 202.f, 14.48f, true}, // faucheur+
		{-407.f, 398.f, 70.f, 191.f, 10.61f, false}, // faucheur
		{57.f, 385.f, 36.f, 85.f, 26.77f, false}, // bourdon
		{-525.f, 329.f, 53.f, 191.f, 18.22f, false}, // arpenteur
		{350.f, 345.f, 68.f, 225.f, 11.53f, false}, // soigneur
		{-502.f, 399.f, 30.f, 86.f, 25.81f, false}, // faucheur
		{483.f, 398.f, 33.f, 95.f, 23.35f, false}, // faucheur
		{686.f, 406.f, 31.f, 81.f, 28.17f, false}, // faucheur
		{241.f, 398.f, 49.f, 136.f, 14.17f, false}, // faucheur
		{-110.f, 404.f, 40.f, 106.f, 16.81f, false}, // faucheur
		{22.f, 244.f, 204.f, 385.f, 7.85f, true}, // tank+
	};
	/** Tous blessés, sauf les Élites ; en 4:3 le même champ se resserre. */
	inline TArray<FBSRunHudFoe> Foes(float ScreenW)
	{
		const float K = ScreenW > 1500.f ? 1.f : ScreenW / 1920.f;
		TArray<FBSRunHudFoe> Out;
		uint32 Key = 0;
		for (const FOne& One : Crowd)
		{
			FBSRunHudFoe F;
			F.Key = ++Key;
			F.X = ScreenW * 0.5f + One.X * K;
			F.Y = 540.f - (540.f - One.Y) * K;
			F.BodyW = One.W * K;
			F.BodyH = One.H * K;
			F.Near = FMath::Clamp(9.f / One.FarM, 0.45f, 1.f);
			F.Health = 0.2f + 0.7f * FMath::Fmod(0.37f * static_cast<float>(Key), 1.f);
			F.bElite = One.bElite;
			F.Tint = FBSMenuColor::Hex(0x6FB8FFu);
			Out.Add(F);
		}
		return Out;
	}
	/** Barres montrées qui touchent une autre barre montrée, cadre compris. */
	inline int32 Touching(const FBSFoeBars& Bars)
	{
		int32 Bad = 0;
		for (int32 I = 0; I < Bars.All().Num(); ++I)
		{
			bool bMeet = false;
			for (int32 J = 0; J < Bars.All().Num(); ++J)
			{
				if (I == J || Bars.All()[I].Fade <= 0.f || Bars.All()[J].Fade <= 0.f) { continue; }
				const FBSMenuRect A = Bars.Place(Bars.All()[I]).Grow(4.f);
				const FBSMenuRect B = Bars.Place(Bars.All()[J]).Grow(4.f);
				bMeet = bMeet || (A.X < B.Right() && B.X < A.Right() && A.Y < B.Bottom() && B.Y < A.Bottom());
			}
			Bad += bMeet ? 1 : 0;
		}
		return Bad;
	}
	inline int32 Shown(const FBSFoeBars& Bars)
	{
		int32 Seen = 0;
		for (const FBSFoeBars::FBar& B : Bars.All()) { Seen += B.Fade > 0.f ? 1 : 0; }
		return Seen;
	}
}
