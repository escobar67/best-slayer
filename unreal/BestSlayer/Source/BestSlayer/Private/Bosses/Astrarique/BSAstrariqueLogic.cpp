// Logique pure de l'Astrarique : reprise de astrarique.gd, boss_guard.gd, boss_guard_shell.gd et boss_zones.gd
// (GDD design/gdd/boss-scriptes.md > L'Astrarique).

#include "Bosses/Astrarique/BSAstrariqueLogic.h"

namespace
{
	constexpr float AstraTwoPi = 6.28318530718f;
	/** Alignement (astrarique.gd > _windup_visual) : la droite se dessine sur les 40 derniers % de la préparation. */
	constexpr float AstraLineFrom = 0.6f;
	/** Coque : part d'opacité que l'éclat d'un coup garde quand elle est ouverte (boss_guard_shell.gd). */
	constexpr float AstraFlashAlphaShare = 0.6f;

	float AstraFlatDist(const FVector& A, const FVector& B)
	{
		return static_cast<float>(FVector2D(A.X - B.X, A.Y - B.Y).Size());
	}

	float AstraSmooth(float U)
	{
		const float C = FMath::Clamp(U, 0.f, 1.f);
		return C * C * (3.f - 2.f * C);
	}
}

float BSAstrariqueMath::GuardMult(bool bClosed, float ClosedMult)
{
	return bClosed ? FMath::Clamp(ClosedMult, 0.f, 1.f) : 1.f;
}

float BSAstrariqueMath::Approach(float Current, float Target, float Dt, float FadeS)
{
	if (FadeS <= 0.f)
	{
		return Target;
	}
	const float Step = FMath::Max(Dt, 0.f) / FadeS;
	return Current < Target ? FMath::Min(Current + Step, Target) : FMath::Max(Current - Step, Target);
}

FVector BSAstrariqueMath::DirFromAngle(float AngleRad)
{
	return FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.f);
}

bool BSAstrariqueMath::InCorridor(const FVector& P, const FVector& Origin, const FVector& Dir, float Length, float HalfWidth)
{
	const FVector2D D = FVector2D(Dir.X, Dir.Y).GetSafeNormal();
	const FVector2D Rel(P.X - Origin.X, P.Y - Origin.Y);
	const float Along = static_cast<float>(FVector2D::DotProduct(Rel, D));
	const float Across = static_cast<float>(FVector2D::DotProduct(Rel, FVector2D(-D.Y, D.X)));
	return Along >= 0.f && Along <= Length && FMath::Abs(Across) <= HalfWidth;
}

bool BSAstrariqueMath::InSector(const FVector& P, const FVector& Center, float Start, float Width, float Radius)
{
	const float D = AstraFlatDist(P, Center);
	if (D > Radius)
	{
		return false;
	}
	if (D < Radius * 1e-4f)
	{
		return true; // au centre exact : dans tous les quartiers
	}
	float A = FMath::Fmod(FMath::Atan2(static_cast<float>(P.Y - Center.Y), static_cast<float>(P.X - Center.X)) - Start, AstraTwoPi);
	if (A < 0.f)
	{
		A += AstraTwoPi;
	}
	return A <= Width;
}

bool BSAstrariqueMath::InDialStage(int32 Index, int32 Stage)
{
	return (Index % 2 == 0) == (Stage == 0);
}

TArray<FVector> BSAstrariqueMath::DialDirs(float Start, int32 Sectors, int32 Stage)
{
	const float Width = AstraTwoPi / static_cast<float>(FMath::Max(Sectors, 1));
	TArray<FVector> Out;
	for (int32 i = 0; i < Sectors; ++i)
	{
		if (InDialStage(i, Stage))
		{
			Out.Add(DirFromAngle(Start + Width * (static_cast<float>(i) + 0.5f)));
		}
	}
	return Out;
}

bool BSAstrariqueMath::DialHits(const FVector& P, const FVector& Center, float Start, int32 Sectors, float Radius, int32 Stage)
{
	const float Width = AstraTwoPi / static_cast<float>(FMath::Max(Sectors, 1));
	for (int32 i = 0; i < Sectors; ++i)
	{
		if (InDialStage(i, Stage) && InSector(P, Center, Start + Width * static_cast<float>(i), Width, Radius))
		{
			return true;
		}
	}
	return false;
}

float BSAstrariqueMath::VisualHash(int32 Value)
{
	uint32 H = static_cast<uint32>(Value) * 2654435761u;
	H ^= H >> 15;
	H *= 2246822519u;
	H ^= H >> 13;
	return static_cast<float>(H & 0xFFFFu) / 65535.f;
}

float BSAstrariqueMath::BrokenEdge(int32 Plate, float MaxInset)
{
	return 1.f - FMath::Clamp(MaxInset, 0.f, 1.f) * VisualHash(Plate);
}

FVector BSAstrariqueMath::AlignMark(const FVector& Through, const FVector& Dir, int32 Index, int32 Count, float Gap)
{
	return Through + Dir * (Gap * (static_cast<float>(Index) - static_cast<float>(Count - 1) * 0.5f));
}

int32 BSAstrariqueMath::AlignMarksLit(float T, int32 Count)
{
	int32 Lit = 0;
	while (Lit < Count && T >= static_cast<float>(Lit) / static_cast<float>(Count + 1))
	{
		++Lit;
	}
	return Lit;
}

float BSAstrariqueMath::AlignLineProgress(float T)
{
	return T >= AstraLineFrom ? FMath::Clamp((T - AstraLineFrom) / (1.f - AstraLineFrom), 0.f, 1.f) : -1.f;
}

float BSAstrariqueMath::FeltTrauma(float Trauma, float RadiusM, float DistM, float MinShare)
{
	if (Trauma <= 0.f)
	{
		return 0.f;
	}
	const float K = FMath::Clamp(1.f - DistM / FMath::Max(RadiusM, 0.01f), 0.f, 1.f);
	return Trauma * FMath::Max(K * K, FMath::Clamp(MinShare, 0.f, 1.f));
}

// --- Orbites --------------------------------------------------------------------------------------------------------

void FBSAstrariqueOrbits::Begin(const FVector& InCenter, const TArray<FBSAstrariqueRing>& InRings)
{
	Center = InCenter;
	Rings = InRings;
	Orbs.Reset();
	for (int32 r = 0; r < Rings.Num(); ++r)
	{
		for (int32 i = FMath::Max(Rings[r].Gaps, 0); i < Rings[r].Count; ++i)
		{
			FOrb& Orb = Orbs.AddDefaulted_GetRef();
			Orb.Ring = r;
			Orb.Index = i;
		}
	}
}

void FBSAstrariqueOrbits::Clear()
{
	Orbs.Reset();
	Rings.Reset();
}

FVector FBSAstrariqueOrbits::Position(int32 OrbIndex, float Time) const
{
	const FOrb& Orb = Orbs[OrbIndex];
	const FBSAstrariqueRing& Ring = Rings[Orb.Ring];
	const float Angle = StartAngle + FMath::DegreesToRadians(Ring.SpeedDeg) * Time
		+ AstraTwoPi * static_cast<float>(Orb.Index) / static_cast<float>(FMath::Max(Ring.Count, 1));
	return Center + BSAstrariqueMath::DirFromAngle(Angle) * Ring.Radius;
}

FVector FBSAstrariqueOrbits::Tangent(int32 OrbIndex, float Time) const
{
	const FVector Out = (Position(OrbIndex, Time) - Center).GetSafeNormal();
	const float Side = Rings[Orbs[OrbIndex].Ring].SpeedDeg >= 0.f ? 1.f : -1.f;
	return FVector(-Out.Y, Out.X, 0.f) * Side;
}

int32 FBSAstrariqueOrbits::Touching(const FVector& P, float Time, float Reach) const
{
	for (int32 i = 0; i < Orbs.Num(); ++i)
	{
		if (AstraFlatDist(Position(i, Time), P) <= Reach)
		{
			return i;
		}
	}
	return -1;
}

// --- Pendule --------------------------------------------------------------------------------------------------------

const FBSAstrariquePendulum::FLine& FBSAstrariquePendulum::Add(const FVector& Through, float AngleRad, float MadeAt, float StrikeAt)
{
	FLine& L = Lines.AddDefaulted_GetRef();
	L.Id = NextId++;
	L.Dir = BSAstrariqueMath::DirFromAngle(AngleRad);
	L.From = Through - L.Dir * (Length * 0.5f);
	L.MadeAt = MadeAt;
	L.StrikeAt = StrikeAt;
	return L;
}

const FBSAstrariquePendulum::FLine& FBSAstrariquePendulum::AddFirst(const FVector& Through, float AngleRad, float WindupS)
{
	Clear();
	return Add(Through, AngleRad, -WindupS, 0.f);
}

bool FBSAstrariquePendulum::WantsLine(float Clock) const
{
	return Lines.Num() < Total && Clock >= static_cast<float>(Lines.Num() - 1) * Gap;
}

const FBSAstrariquePendulum::FLine& FBSAstrariquePendulum::AddNext(const FVector& Through, float AngleRad, float Clock)
{
	return Add(Through, AngleRad, Clock, Clock + Telegraph);
}

TArray<FBSAstrariquePendulum::FLine> FBSAstrariquePendulum::TakeDue(float Clock)
{
	TArray<FLine> Due;
	for (FLine& L : Lines)
	{
		if (!L.bStruck && Clock >= L.StrikeAt)
		{
			L.bStruck = true;
			Due.Add(L);
		}
	}
	return Due;
}

float FBSAstrariquePendulum::Progress(const FLine& Line, float Clock)
{
	return FMath::Clamp((Clock - Line.MadeAt) / FMath::Max(Line.StrikeAt - Line.MadeAt, 0.01f), 0.f, 1.f);
}

bool FBSAstrariquePendulum::HasPending() const
{
	for (const FLine& L : Lines)
	{
		if (!L.bStruck)
		{
			return true;
		}
	}
	return false;
}

bool FBSAstrariquePendulum::IsFinished(bool bHasTarget) const
{
	return !HasPending() && (Lines.Num() >= Total || !bHasTarget);
}

bool FBSAstrariquePendulum::WeightAt(float Clock, float SwingS, FVector& OutAt, float& OutHeight) const
{
	if (Lines.IsEmpty())
	{
		return false;
	}
	const float Half = FMath::Max(SwingS, 0.01f) * 0.5f;
	int32 Next = 0; // première ligne dont le balayage n'est pas fini
	while (Next < Lines.Num() && Clock > Lines[Next].StrikeAt + Half)
	{
		++Next;
	}
	OutHeight = 1.f;
	if (Next == Lines.Num())
	{
		const FLine& Last = Lines[Lines.Num() - 1];
		OutAt = Last.From + Last.Dir * Length;
		return true;
	}
	const FLine& L = Lines[Next];
	const float SwingStart = L.StrikeAt - Half;
	if (Clock >= SwingStart)
	{
		const float U = FMath::Clamp((Clock - SwingStart) / (Half * 2.f), 0.f, 1.f);
		OutAt = L.From + L.Dir * (Length * U);
		OutHeight = FMath::Square(U * 2.f - 1.f);
		return true;
	}
	if (Next == 0)
	{
		OutAt = L.From;
		return true;
	}
	// Entre deux balayages : du bout de la ligne passée au départ de la suivante
	const FLine& Prev = Lines[Next - 1];
	const float GlideFrom = FMath::Max(Prev.StrikeAt + Half, L.MadeAt);
	const FVector End = Prev.From + Prev.Dir * Length;
	const float U = FMath::Clamp((Clock - GlideFrom) / FMath::Max(SwingStart - GlideFrom, 0.01f), 0.f, 1.f);
	OutAt = End + (L.From - End) * AstraSmooth(U);
	// Plateau : il est déjà haut quand il repasse près du héros
	OutHeight = 1.f + (GlideHeight - 1.f) * (1.f - FMath::Square(FMath::Square(U * 2.f - 1.f)));
	return true;
}

FVector FBSAstrariquePendulum::AnchorAt(float Clock, float SwingS) const
{
	if (Lines.IsEmpty())
	{
		return FVector::ZeroVector;
	}
	const float Half = FMath::Max(SwingS, 0.01f) * 0.5f;
	FVector Anchor = Lines[0].From + Lines[0].Dir * (Length * 0.5f);
	for (int32 i = 1; i < Lines.Num(); ++i)
	{
		const float Start = FMath::Max(Lines[i - 1].StrikeAt + Half, Lines[i].MadeAt);
		const float Stop = Lines[i].StrikeAt - Half;
		const FVector Middle = Lines[i].From + Lines[i].Dir * (Length * 0.5f);
		Anchor += (Middle - Anchor) * AstraSmooth((Clock - Start) / FMath::Max(Stop - Start, 0.01f));
	}
	return Anchor;
}

float FBSAstrariquePendulum::LastSwingEnd(float SwingS) const
{
	return Lines.IsEmpty() ? 0.f : Lines[Lines.Num() - 1].StrikeAt + SwingS * 0.5f;
}

// --- Débris ---------------------------------------------------------------------------------------------------------

void FBSAstrariqueDebris::Reserve(int32 Count)
{
	Pieces.Reset();
	for (int32 i = 0; i < Count; ++i)
	{
		Pieces.Add(FPiece());
	}
	NextSlot = 0;
}

void FBSAstrariqueDebris::Throw(const FVector& At, float SpeedCm, float SizeCm, int32 Seed)
{
	if (Pieces.IsEmpty())
	{
		return;
	}
	FPiece& P = Pieces[NextSlot];
	NextSlot = (NextSlot + 1) % Pieces.Num();
	const FVector Out = BSAstrariqueMath::DirFromAngle(AstraTwoPi * BSAstrariqueMath::VisualHash(Seed));
	const float Up = 0.7f + 0.6f * BSAstrariqueMath::VisualHash(Seed + 101);
	P.At = At;
	P.Speed = (Out * (0.25f + 0.45f * BSAstrariqueMath::VisualHash(Seed + 211)) + FVector(0.f, 0.f, Up)) * SpeedCm;
	P.Size = SizeCm * (0.45f + 0.9f * BSAstrariqueMath::VisualHash(Seed + 307));
	P.Spin = 4.f + 9.f * BSAstrariqueMath::VisualHash(Seed + 401);
	P.Turn = 0.f;
	P.Age = 0.f;
	P.Life = 0.8f + 0.7f * BSAstrariqueMath::VisualHash(Seed + 503);
}

void FBSAstrariqueDebris::Tick(float Dt, float GroundZ)
{
	for (FPiece& P : Pieces)
	{
		if (P.Age >= P.Life)
		{
			continue;
		}
		P.Age += Dt;
		P.Turn += P.Spin * Dt;
		P.Speed.Z -= Gravity * Dt;
		P.At += P.Speed * Dt;
		if (P.At.Z < GroundZ && P.Speed.Z < 0.f)
		{
			P.At.Z = GroundZ;
			P.Speed = FVector(P.Speed.X * 0.45f, P.Speed.Y * 0.45f, -P.Speed.Z * 0.3f);
			P.Spin *= 0.5f;
		}
	}
}

bool FBSAstrariqueDebris::AnyAlive() const
{
	for (const FPiece& P : Pieces)
	{
		if (P.Age < P.Life)
		{
			return true;
		}
	}
	return false;
}

float FBSAstrariqueDebris::ShownSize(const FPiece& Piece)
{
	// Pleine taille, puis elle se résorbe sur le dernier tiers de sa vie.
	return Piece.Age >= Piece.Life ? 0.f : Piece.Size * FMath::Min((Piece.Life - Piece.Age) / (Piece.Life * 0.33f), 1.f);
}

// --- Coque de garde -------------------------------------------------------------------------------------------------

void FBSAstrariqueShell::Tick(bool bClosed, bool bStaged, bool bDead, bool bHit, float Dt)
{
	const bool bShown = bClosed && !bStaged && !bDead;
	if (bWasClosed && !bShown && !bDead && !bStaged)
	{
		Flash = FMath::Max(Flash, OpenBurst); // elle s'ouvre : éclat bref, puis la coque s'efface
	}
	bWasClosed = bShown || bStaged;
	if (bShown && bHit)
	{
		Flash = FMath::Max(Flash, 1.f);
	}
	Alpha = BSAstrariqueMath::Approach(Alpha, bShown ? 1.f : 0.f, Dt, FadeS);
	Flash = FMath::Max(Flash - Dt / FMath::Max(HitFlashS, 0.01f), 0.f);
}

float FBSAstrariqueShell::ShownAlpha() const
{
	return FMath::Max(Alpha, FMath::Min(Flash, 1.f) * AstraFlashAlphaShare);
}
