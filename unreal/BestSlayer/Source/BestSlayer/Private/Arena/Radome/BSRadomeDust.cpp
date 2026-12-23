#include "Arena/Radome/BSRadomeDust.h"

#include <cmath>

namespace BSRadomeDustImpl
{
	constexpr double RadomeDustPi = 3.14159265358979323846;

	double RadomeDustFrac(double V) { return V - std::floor(V); }

	/** Rampe de `arena_atmosphere.gd` : montée sur 15 % de la vie, descente sur le dernier quart. */
	double RadomeDustFade(double Age)
	{
		return FMath::Clamp(Age / 0.15, 0.0, 1.0) * FMath::Clamp((1.0 - Age) / 0.25, 0.0, 1.0);
	}

	double RadomeDustLife(const FBSRadomeMotes& System) { return System.Lifetime > 0.1f ? System.Lifetime : 0.1; }
}

void FBSRadomeDust::Build(const FBSRadomeMotes& System, float AmountScale, FBSRadomeMoteMesh& Out)
{
	using namespace BSRadomeDustImpl;
	Out = FBSRadomeMoteMesh();
	const int32 Count = FMath::Clamp(static_cast<int32>(System.Amount * AmountScale + 0.5f), 0, MaxMotes);

	// repère autour de la dérive : l'écart de direction (`spread`) s'ouvre en cône
	const double Speed = System.Drift.Size();
	const FVector Way = Speed > 0.001 ? System.Drift / Speed : FVector(0.0, 1.0, 0.0);
	const FVector Side0 = std::abs(Way.Y) < 0.9 ? FVector(-Way.Z, 0.0, Way.X) : FVector(1.0, 0.0, 0.0);
	const FVector Side = Side0 / Side0.Size();
	const FVector Lift(Way.Y * Side.Z - Way.Z * Side.Y, Way.Z * Side.X - Way.X * Side.Z, Way.X * Side.Y - Way.Y * Side.X);

	for (int32 i = 0; i < Count; ++i)
	{
		auto Rand = [i](double Salt) { return BSRadomeSpace::Hash(i * 1.37 + Salt * 17.31 + 0.71); };
		const FVector Birth(System.Center.X + (Rand(1.0) * 2.0 - 1.0) * System.Extents.X,
			System.Center.Y + (Rand(2.0) * 2.0 - 1.0) * System.Extents.Y,
			System.Center.Z + (Rand(3.0) * 2.0 - 1.0) * System.Extents.Z);
		const double Tilt = Rand(4.0) * System.SpreadDeg * RadomeDustPi / 180.0;
		const double Turn = Rand(5.0) * 2.0 * RadomeDustPi;
		const FVector Heading = Way * std::cos(Tilt) + (Side * std::cos(Turn) + Lift * std::sin(Turn)) * std::sin(Tilt);
		const FVector Velocity = Heading * (Speed * (0.6 + 0.8 * Rand(6.0)));
		const double Swirl = System.Turbulence * 0.8 * (Rand(7.0) * 2.0 - 1.0);
		const double Phase = Rand(8.0);
		const double Scale = 0.5 + 0.8 * Rand(9.0);

		const int32 First = Out.Vertices.Num();
		const FVector At = BSRadomeSpace::ToUnreal(Birth);
		for (int32 c = 0; c < 4; ++c)
		{
			Out.Vertices.Add(At);
			Out.Corner.Add(FVector2D(c == 1 || c == 2 ? 1.0 : 0.0, c >= 2 ? 1.0 : 0.0));
			Out.PhaseScale.Add(FVector2D(Phase, Scale));
			Out.VelocityXY.Add(FVector2D(Velocity.X, Velocity.Y));
			Out.VelocityZSwirl.Add(FVector2D(Velocity.Z, Swirl));
		}
		for (const int32 Offset : {0, 1, 2, 0, 2, 3})
		{
			Out.Triangles.Add(First + Offset);
		}
	}
}

FVector FBSRadomeDust::PositionAt(const FBSRadomeMotes& System, const FBSRadomeMoteMesh& Mesh, int32 Mote, double TimeS)
{
	using namespace BSRadomeDustImpl;
	const int32 V = Mote * 4;
	const double Life = RadomeDustLife(System);
	const double Turns = TimeS / Life + Mesh.PhaseScale[V].X;
	const double Cycle = std::floor(Turns);
	const double Age = Turns - Cycle;
	const FVector& Rest = Mesh.Vertices[V];
	const FVector Birth(Rest.Y * 0.01, Rest.Z * 0.01, -Rest.X * 0.01);
	// renaît ailleurs dans la boîte à chaque vie (suite à faible discordance) : pas de ballet qui se répète
	auto Again = [Cycle](double At, double Mid, double Half, double Step)
	{
		return Half > 0.001 ? Mid + (RadomeDustFrac((At - Mid) / (2.0 * Half) + 0.5 + Cycle * Step) - 0.5) * 2.0 * Half : At;
	};
	const double Swirl = Mesh.VelocityZSwirl[V].Y;
	const double Angle = Age * 2.0 * RadomeDustPi + Mesh.PhaseScale[V].X * 40.0;
	return FVector(
		Again(Birth.X, System.Center.X, System.Extents.X, 0.618034) + Mesh.VelocityXY[V].X * Age * Life + Swirl * std::sin(Angle),
		Again(Birth.Y, System.Center.Y, System.Extents.Y, 0.754878) + Mesh.VelocityXY[V].Y * Age * Life + Swirl * 0.35 * std::sin(Angle * 1.7),
		Again(Birth.Z, System.Center.Z, System.Extents.Z, 0.569840) + Mesh.VelocityZSwirl[V].X * Age * Life + Swirl * std::cos(Angle));
}

double FBSRadomeDust::FadeAt(const FBSRadomeMotes& System, const FBSRadomeMoteMesh& Mesh, int32 Mote, double TimeS)
{
	using namespace BSRadomeDustImpl;
	return RadomeDustFade(RadomeDustFrac(TimeS / RadomeDustLife(System) + Mesh.PhaseScale[Mote * 4].X));
}
