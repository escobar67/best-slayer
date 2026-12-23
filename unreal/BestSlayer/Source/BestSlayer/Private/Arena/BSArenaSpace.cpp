// Repère des arènes et découpe des arcades : logique pure (sans JSON), compilée aussi par les tests cloud.
#include "Arena/BSArenaLayout.h"

// ---------------------------------------------------------------------------------------------------------------------
// Repère
// ---------------------------------------------------------------------------------------------------------------------

FVector BSArenaSpace::ToUnreal(const FVector& Godot)
{
	return FVector(-Godot.Z, Godot.X, Godot.Y) * 100.0;
}

FVector BSArenaSpace::GroundToUnreal(const FVector2D& GodotXZ, float GodotY)
{
	return ToUnreal(FVector(GodotXZ.X, GodotY, GodotXZ.Y));
}

float BSArenaSpace::YawToUnreal(float GodotYawDeg)
{
	return -GodotYawDeg;
}

FVector BSArenaSpace::SidePointGodot(int32 Side, float Half, const FVector& Local)
{
	const double A = FMath::DegreesToRadians(SideYawGodotDeg(Side));
	const double X = Local.X;
	const double Z = Local.Z + Half;
	return FVector(X * FMath::Cos(A) + Z * FMath::Sin(A), Local.Y, -X * FMath::Sin(A) + Z * FMath::Cos(A));
}

float BSArenaSpace::SideYawGodotDeg(int32 Side)
{
	return 90.f * static_cast<float>(Side);
}

FVector BSArenaSpace::GodotLightDirectionToUnreal(const FVector& RotationDeg)
{
	// Godot : Basis.from_euler(YXZ) = Ry * Rx * Rz ; la lumière éclaire le long de son -Z local (Rz n'y change rien).
	const double Rx = FMath::DegreesToRadians(RotationDeg.X);
	const double Ry = FMath::DegreesToRadians(RotationDeg.Y);
	const FVector AfterX(0.0, FMath::Sin(Rx), -FMath::Cos(Rx));
	const FVector Godot(AfterX.Z * FMath::Sin(Ry), AfterX.Y, AfterX.Z * FMath::Cos(Ry));
	return FVector(-Godot.Z, Godot.X, Godot.Y).GetSafeNormal();
}

float BSArenaSpace::MoonShadowAngleForCover(float Cover)
{
	const float T = FMath::Clamp((Cover - 0.3f) / 0.6f, 0.f, 1.f);
	return FMath::Lerp(0.5f, 2.0f, T);
}

int32 FBSArenaLayout::BayCount() const
{
	using namespace BSArenaDecor;
	const float MaxSpan = (WallTop - 1.f - Spring) / FMath::Sqrt(0.85f * 0.85f - 0.35f * 0.35f);
	return FMath::Max(WantedBays, FMath::CeilToInt(Half * 2.f / (MaxSpan + Pier)));
}
