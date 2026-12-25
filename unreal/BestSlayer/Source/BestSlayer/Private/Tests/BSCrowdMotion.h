#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

#include "UI/Hud/BSFoeBars.h"
#include "UI/Hud/BSRunHudBoss.h"

/**
 * Trente et un ennemis qui bougent, dont trois Élites, sous la barre du boss : le héros balaie du regard, frappe un à cinq ennemis à
 * la fois, douze pour un coup de zone. Caméra du jeu (champ vertical 70°, recul 3,9 m). Compte ce qu'une image fixe ne montre pas :
 * barres qui clignotent, coups chargés sans rien au-dessus, noms qui battent. Mêmes nombres à chaque passage.
 */
namespace BSCrowdMotion
{
	struct FSeen
	{
		double Secs = 0.0;
		/** Barres apparues puis reparties, ou l'inverse, en moins de 0,3 s ; noms d'Élite de même (par seconde). */
		double Flash = 0.0;
		double Gap = 0.0;
		double NameFlash = 0.0;
		/** Parts (0 à 1) : coup chargé sans barre, sans barre ni marque, images où deux barres se couvrent, Élite sans barre. */
		double WindupNoBar = 0.0;
		double WindupNothing = 0.0;
		double Covered = 0.0;
		double EliteNoBar = 0.0;
		double Mean = 0.0;
		int32 Most = 0;
	};

	struct FDice
	{
		uint32 S;
		double operator()() { S = S * 1664525u + 1013904223u; return static_cast<double>(S >> 8) / 16777216.0; }
	};

	struct FBody { double X, Y, Vx = 0.0, Vy = 0.0, Tall = 1.8, Wide = 0.4, Hp = 1.0, Wind = 0.0; bool bElite = false; };

	inline FSeen Watch(const FBSFoeBarsTuning& Tuning, float W, int32 Fps, int32 Runs, double HitEveryS)
	{
		FSeen Out;
		long Frames = 0, Flash = 0, Gap = 0, NameFlash = 0, Wind = 0, NoBar = 0, Nothing = 0, Covered = 0, Elite = 0, EliteOut = 0, Sum = 0;
		constexpr int32 Many = 31;
		const double Dt = 1.0 / Fps;
		for (int32 Run = 0; Run < Runs; ++Run)
		{
			FDice U{static_cast<uint32>(Run) * 7919u + 17u};
			std::vector<FBody> Foes;
			for (int32 I = 0; I < Many; ++I)
			{
				FBody B;
				B.X = 2.0 + 18.0 * U();
				B.Y = -9.0 + 18.0 * U();
				if (I < 3) { B.bElite = true; B.Tall = 2.4; B.Wide = 0.6; }
				Foes.push_back(B);
			}
			FBSFoeBars Bars;
			Bars.Configure(Tuning);
			const FBSRunHudBoss Chief;
			const FBSMenuRect Life = Chief.Bar(W, 1.f);
			const TArray<FBSMenuRect> Shut = {FBSMenuRect{Life.X, 0.f, Life.W, Chief.Bottom(1.f) + 8.f}};
			struct FTrack { bool bOn = false; double At = -10.0; bool bNamed = false; double NameAt = -10.0; };
			std::map<uint32, FTrack> Known;
			double LastHit = 0.0;
			for (int32 F = 0; F < Fps * 20; ++F)
			{
				const double T = F * Dt;
				++Frames;
				const double Yaw = 0.25 * std::sin(T * 0.7) + 0.05 * std::sin(T * 3.1);
				int32 Struck = 0;
				if (T - LastHit > HitEveryS)
				{
					LastHit = T;
					Struck = U() < 0.15 ? 12 : 1 + static_cast<int32>(U() * 5.0);
				}
				std::vector<int32> Order(Many);
				for (int32 I = 0; I < Many; ++I) { Order[I] = I; }
				std::sort(Order.begin(), Order.end(), [&](int32 A, int32 B) { return std::hypot(Foes[A].X, Foes[A].Y) < std::hypot(Foes[B].X, Foes[B].Y); });
				for (int32 K = 0; K < Many; ++K)
				{
					FBody& B = Foes[Order[K]];
					const double D = std::hypot(B.X, B.Y);
					const double Speed = D > 2.2 ? 2.6 : 0.0;
					const double Way = std::atan2(-B.Y, -B.X) + 0.9 * std::sin(T * 0.8 + Order[K] * 1.7);
					B.Vx += (std::cos(Way) * Speed - B.Vx) * Dt * 3.0;
					B.Vy += (std::sin(Way) * Speed - B.Vy) * Dt * 3.0;
					if (D < 1.8) { B.Vx += B.X / D * 12.0 * Dt; B.Vy += B.Y / D * 12.0 * Dt; }
					B.X += B.Vx * Dt;
					B.Y += B.Vy * Dt;
					if (K < Struck && B.X > 0.0)
					{
						B.Hp -= B.bElite ? 0.03 : 0.16;
						B.X += 0.3;
						if (B.Hp <= 0.0) { B.Hp = 1.0; B.X = 14.0 + 6.0 * U(); B.Y = -9.0 + 18.0 * U(); }
					}
					if (B.Wind > 0.0) { B.Wind -= Dt; }
					else if (D < 4.0 && U() < Dt * 0.35) { B.Wind = 0.7; }
				}
				constexpr double Pitch = -10.0 * 3.14159265358979 / 180.0;
				const double Tan = std::tan(35.0 * 3.14159265358979 / 180.0);
				const double Cy = std::cos(Yaw), Sy = std::sin(Yaw);
				const double Ex = -3.9 * std::cos(Pitch) * Cy - 1.1 * Sy, Ey = -3.9 * std::cos(Pitch) * Sy + 1.1 * Cy, Ez = 1.6 - 3.9 * std::sin(Pitch);
				TArray<FBSRunHudFoe> View;
				for (int32 I = 0; I < Many; ++I)
				{
					const FBody& B = Foes[I];
					const double Dx = B.X - Ex, Dy = B.Y - Ey, Dz = B.Tall + 0.28 - Ez;
					const double Fwd = Dx * Cy + Dy * Sy, Side = -Dx * Sy + Dy * Cy;
					const double Deep = Fwd * std::cos(Pitch) + Dz * std::sin(Pitch), Up = -Fwd * std::sin(Pitch) + Dz * std::cos(Pitch);
					const double X = W * 0.5 + Side / Deep / Tan * 540.0, Y = 540.0 - Up / Deep / Tan * 540.0;
					if (Deep < 0.5 || X < 0.0 || X > W || Y < 0.0 || Y > 1080.0) { continue; }
					const double Px = 540.0 / Tan / Deep;
					FBSRunHudFoe One;
					One.Key = static_cast<uint32>(I + 1);
					One.X = static_cast<float>(X);
					One.Y = static_cast<float>(Y);
					One.Health = static_cast<float>(B.Hp);
					One.Near = FMath::Clamp(static_cast<float>(9.0 / Deep), 0.45f, 1.f);
					One.BodyW = static_cast<float>(2.0 * B.Wide * Px);
					One.BodyH = static_cast<float>((B.Tall + 0.28) * Px);
					One.bElite = B.bElite;
					One.bWindup = B.Wind > 0.0;
					if (B.bElite) { One.Title = TEXT("RAPIDE · BLINDÉ"); }
					View.Add(One);
				}
				Bars.Update(View, FBSMenuRect{W * 0.5f - 330.f, 430.f, 200.f, 420.f}, FBSMenuPoint{W * 0.5f, 540.f}, static_cast<float>(Dt), Shut);
				int32 Shown = 0;
				std::vector<FBSMenuRect> Clear;
				for (const FBSFoeBars::FBar& B : Bars.All())
				{
					Shown += B.Fade > 0.01f ? 1 : 0;
					if (B.bPicked && B.Fade > 0.5f) { Clear.push_back(Bars.Place(B)); }
					if (B.Foe.bElite) { ++Elite; EliteOut += B.bPicked ? 0 : 1; }
					if (B.Foe.bWindup) { ++Wind; NoBar += B.bPicked ? 0 : 1; Nothing += B.bPicked || B.bMarked ? 0 : 1; }
					FTrack& Mine = Known[B.Foe.Key];
					if (Mine.bOn != B.bPicked)
					{
						if (T - Mine.At < 0.3) { ++(Mine.bOn ? Flash : Gap); }
						Mine.bOn = B.bPicked;
						Mine.At = T;
					}
					const bool bNamed = B.bPicked && B.bNamed && B.Foe.bElite;
					if (Mine.bNamed != bNamed)
					{
						NameFlash += T - Mine.NameAt < 0.3 ? 1 : 0;
						Mine.bNamed = bNamed;
						Mine.NameAt = T;
					}
				}
				bool bCover = false;
				for (size_t A = 0; A < Clear.size(); ++A)
				{
					for (size_t B = A + 1; B < Clear.size(); ++B)
					{
						bCover = bCover || (Clear[A].X < Clear[B].Right() && Clear[B].X < Clear[A].Right() && Clear[A].Y < Clear[B].Bottom() && Clear[B].Y < Clear[A].Bottom());
					}
				}
				Covered += bCover ? 1 : 0;
				Sum += Shown;
				Out.Most = FMath::Max(Out.Most, Shown);
			}
		}
		Out.Secs = Frames * Dt;
		Out.Flash = Flash / Out.Secs;
		Out.Gap = Gap / Out.Secs;
		Out.NameFlash = NameFlash / Out.Secs;
		const auto Part = [](long A, long B) { return static_cast<double>(A) / static_cast<double>(B > 0 ? B : 1); };
		Out.WindupNoBar = Part(NoBar, Wind);
		Out.WindupNothing = Part(Nothing, Wind);
		Out.Covered = Part(Covered, Frames);
		Out.EliteNoBar = Part(EliteOut, Elite);
		Out.Mean = Part(Sum, Frames);
		return Out;
	}

	inline void Say(const char* Name, const FSeen& S)
	{
		std::printf("  %s : clignote %.2f/s, trou %.2f/s, nom %.2f/s ; coup chargé sans barre %.0f %%, sans rien %.0f %% ; se couvrent %.1f %% ; Élite sans barre %.0f %% ; %.1f barres, %d au plus\n",
			Name, S.Flash, S.Gap, S.NameFlash, 100.0 * S.WindupNoBar, 100.0 * S.WindupNothing, 100.0 * S.Covered, 100.0 * S.EliteNoBar, S.Mean, S.Most);
	}
}
