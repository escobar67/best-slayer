#pragma once

#include "CoreMinimal.h"

/**
 * Passage entre le repère du protocole (mètres, axes de Godot : x à droite, y en haut, −z devant ; angles en radians) et
 * celui d'Unreal (centimètres, x devant, y à droite, z en haut ; angles en degrés). Mêmes axes que BSArenaSpace. Toute la
 * couche réseau pure reste dans le premier ; seuls les fichiers qui touchent au moteur passent ici.
 */
namespace BSNetSpace
{
	inline constexpr double CmPerM = 100.0;

	inline FVector ToCm(const FVector& P) { return FVector(-P.Z * CmPerM, P.X * CmPerM, P.Y * CmPerM); }
	inline FVector ToNet(const FVector& Cm) { return FVector(Cm.Y / CmPerM, Cm.Z / CmPerM, -Cm.X / CmPerM); }
	/** Direction : mêmes axes, sans changement d'échelle. */
	inline FVector DirToUnreal(const FVector& D) { return FVector(-D.Z, D.X, D.Y); }
	inline FVector DirToNet(const FVector& D) { return FVector(D.Y, D.Z, -D.X); }

	/** Lacet : zéro devant dans les deux repères, sens inverse. */
	inline double YawToDeg(double Rad) { return -Rad * (180.0 / 3.14159265358979323846); }
	inline double YawToRad(double Deg) { return -Deg * (3.14159265358979323846 / 180.0); }
	/** Tangage : positif vers le haut dans les deux repères. */
	inline double PitchToDeg(double Rad) { return Rad * (180.0 / 3.14159265358979323846); }
	inline double PitchToRad(double Deg) { return Deg * (3.14159265358979323846 / 180.0); }

	/** Direction du monde Unreal, à plat, d'une trame : Move (x à droite, y derrière) tourné par le lacet de la caméra. */
	inline FVector MoveToUnreal(const FVector2D& Move, double YawRad)
	{
		const double A = YawToDeg(YawRad) * (3.14159265358979323846 / 180.0);
		const double C = FMath::Cos(A);
		const double S = FMath::Sin(A);
		return FVector(-S * Move.X - C * Move.Y, C * Move.X - S * Move.Y, 0.0);
	}
	/** Inverse de MoveToUnreal. */
	inline FVector2D MoveToNet(const FVector& Dir, double YawRad)
	{
		const double A = YawToDeg(YawRad) * (3.14159265358979323846 / 180.0);
		const double C = FMath::Cos(A);
		const double S = FMath::Sin(A);
		return FVector2D(C * Dir.Y - S * Dir.X, -C * Dir.X - S * Dir.Y);
	}
}
