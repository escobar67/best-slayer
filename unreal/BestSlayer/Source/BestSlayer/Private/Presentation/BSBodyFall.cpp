#include "Presentation/BSBodyFall.h"

#include <cmath>

namespace BSBodyFallDetail
{
	const FVector FallUp(0, 0, 1);
	constexpr double FallGravityCm = 980.0;
	constexpr double FallCm = 100.0;
	constexpr double SettleS = 2.0;
	/** Part de la montée quand deux corps se touchent de flanc. */
	constexpr double ClimbShare = 0.6;
	/** Vitesse la plus vive qu'un corps prend à se dégager d'un autre. */
	constexpr double FreeCm = 120.0;
	/** Hauteur de cheville au-dessus de laquelle une patte ne cherche plus le sol. */
	constexpr double FlatRiseCm = 60.0;

	FBSPoseQuat Frame(const FVector& Across, const FVector& Along)
	{
		return FBSPoseQuat::LookAlong(Along, FVector::CrossProduct(Across, Along).GetSafeNormal());
	}

	/** Troisième côté d'un triangle, pour deux os qui se plient d'au plus BendDeg depuis la ligne droite. */
	double Folded(double A, double B, double BendDeg)
	{
		return std::sqrt(FMath::Max(A * A + B * B + 2.0 * A * B * std::cos(BendDeg * PI / 180.0), 0.0));
	}
}

TArray<FBSFallWall> BSFallWalls::Merge(const FVector& From, const TArray<FBSFallWall>& Hits, int32 RaysCount)
{
	struct FFace { FVector At, Out, Along; double Low = 0.0, High = 0.0; };
	TArray<FFace> Faces;
	for (const FBSFallWall& Hit : Hits)
	{
		const FVector Off = Hit.At - From;
		const double Far = FMath::Max(FVector(Off.X, Off.Y, 0.0).Size(), 1.0);
		// Jusqu'au rayon voisin : plus large quand le mur est loin ou pris de biais
		const double Slant = FMath::Max(FMath::Abs(FVector::DotProduct(Off, Hit.Out)) / Far, 0.25);
		const double Side = FMath::Min(Far * 2.0 * PI / RaysCount / Slant, 300.0) * 0.6 + 20.0;
		FFace* Same = nullptr;
		for (FFace& Face : Faces)
		{
			const double S = FVector::DotProduct(Hit.At - Face.At, Face.Along);
			if (FVector::DotProduct(Face.Out, Hit.Out) > 0.995 && FMath::Abs(FVector::DotProduct(Hit.At - Face.At, Face.Out)) < 8.0 && S > Face.Low - Side && S < Face.High + Side)
			{
				Same = &Face;
			}
		}
		if (!Same)
		{
			FFace Face;
			Face.At = Hit.At;
			Face.Out = Hit.Out;
			Face.Along = FVector(-Hit.Out.Y, Hit.Out.X, 0.0);
			Faces.Add(Face);
			Same = &Faces.Last();
		}
		const double S = FVector::DotProduct(Hit.At - Same->At, Same->Along);
		Same->Low = FMath::Min(Same->Low, S - Side);
		Same->High = FMath::Max(Same->High, S + Side);
	}
	TArray<FBSFallWall> Walls;
	for (const FFace& Face : Faces)
	{
		FBSFallWall Wall;
		Wall.At = Face.At + Face.Along * ((Face.Low + Face.High) * 0.5);
		Wall.Out = Face.Out;
		Wall.ReachCm = (Face.High - Face.Low) * 0.5;
		Walls.Add(Wall);
	}
	return Walls;
}

FBSFallThrow FBSFallThrow::Make(const FBSFlatJson& Json, const FString& Block, const FString& Id, const FVector& Away, bool bHeavy, const FVector& Carried, float Roll)
{
	using namespace BSBodyFallDetail;
	const auto N = [&](const FString& Key, float Fallback) { return static_cast<double>(Json.NumberOr(Block + TEXT(".") + Key, Fallback)); };
	const FString Kind = bHeavy ? TEXT("heavy.") : TEXT("light."), Type = FString(TEXT("types.")) + Id + TEXT(".");
	const double Lot = static_cast<double>(Roll), Weigh = N(Type + TEXT("push_mult"), 1.f);
	const double Off = Lot * FMath::DegreesToRadians(N(TEXT("spread_deg"), 14.f)), Vary = 1.0 + Lot * N(TEXT("vary"), 0.2f);
	const FVector Straight = FVector(Away.X, Away.Y, 0.0).GetSafeNormal();
	const FVector Flat(Straight.X * std::cos(Off) - Straight.Y * std::sin(Off), Straight.X * std::sin(Off) + Straight.Y * std::cos(Off), 0.0);
	const FVector Moving(Carried.X, Carried.Y, 0.0);
	const double Kept = FMath::Min(Moving.Size(), N(TEXT("carry_max_mps"), 3.f) * FallCm) * N(TEXT("carry"), 0.5f);
	FBSFallThrow Go;
	Go.Push = (Flat * (N(Kind + TEXT("push_mps"), 2.5f) * Vary) + FallUp * N(Kind + TEXT("lift_mps"), 1.f)) * (Weigh * FallCm) + Moving.GetSafeNormal() * Kept;
	Go.Topple = Flat * (N(Kind + TEXT("topple_mps"), 2.5f) * N(Type + TEXT("topple_mult"), static_cast<float>(Weigh)) * FallCm);
	Go.Spin = FallUp * (Lot * N(Kind + TEXT("spin_rps"), 2.f) * Weigh) + FVector::CrossProduct(FallUp, Flat) * (N(Type + TEXT("tumble_rps"), 0.f) * (bHeavy ? 1.0 : N(Type + TEXT("tumble_light"), 0.6f)));
	Go.Capsize = N(Type + TEXT("capsize_rps"), 0.f) * (Lot < 0.0 ? -1.0 : 1.0);
	return Go;
}

int32 FBSBodyFall::Find(const FString& Name) const
{
	for (int32 I = 0; I < Joints.Num(); ++I)
	{
		if (Joints[I] == Name) { return I; }
	}
	return -1;
}

int32 FBSBodyFall::Point(const FString& Name)
{
	const int32 Known = Find(Name);
	if (Known != -1) { return Known; }
	Joints.Add(Name);
	Weight.Add(0.0);
	Thick.Add(0.0);
	return Joints.Num() - 1;
}

bool FBSBodyFall::Setup(const FBSFlatJson& Json, const FString& Block, double ModelCm, const FString& Shared)
{
	using namespace BSBodyFallDetail;
	const auto Read = [&](const FString& List)
	{
		for (int32 I = 0; I < Json.ArrayNum(List); ++I)
		{
			const FString Row = FBSFlatJson::Key(List, I);
			const FString Bone = Json.TextOr(Row + TEXT(".bone"), FString()), End = Json.TextOr(Row + TEXT(".tip"), Bone + TEXT("+"));
			if (Bone.IsEmpty()) { continue; }
			FPart Part;
			Part.A = Point(Bone);
			Part.B = Point(End);
			Part.RadiusCm = static_cast<double>(Json.NumberOr(Row + TEXT(".radius"), 0.15f)) * ModelCm;
			Part.Mass = FMath::Max(static_cast<double>(Json.NumberOr(Row + TEXT(".mass"), 1.f)), 0.1);
			Part.SwingDeg = static_cast<double>(Json.NumberOr(Row + TEXT(".swing"), 180.f) * Json.NumberOr(Block + TEXT(".limb_gain.") + Bone, 1.f));
			Part.bHinge = Json.TextOr(Row + TEXT(".joint"), FString()) == TEXT("hinge");
			for (const int32 End2 : {Part.A, Part.B})
			{
				Weight[End2] += Part.Mass * 0.5;
				// Bouts arrondis : le corps se pose un peu plus bas que son rayon (cap 0,6 de boss_ragdoll.gd)
				Thick[End2] = FMath::Max(Thick[End2], Part.RadiusCm * 0.8);
			}
			Parts.Add(Part);
		}
	};
	Read(Block + TEXT(".bones"));
	Read(Block + TEXT(".more"));
	Marks.Reset();
	Slick.Reset();
	Sides.Reset();
	for (const FString& Name : Json.Texts(Block + TEXT(".slick")))
	{
		if (const int32 At = Find(Name); At >= 0) { Slick.Add(At); }
	}
	for (int32 I = 0; I < Json.ArrayNum(Block + TEXT(".marks")); ++I)
	{
		const FString Row = FBSFlatJson::Key(Block + TEXT(".marks"), I);
		const FString Name = Json.TextOr(Row + TEXT(".name"), FString());
		if (Name.IsEmpty()) { continue; }
		const int32 At = Point(Name);
		Weight[At] += FMath::Max(static_cast<double>(Json.NumberOr(Row + TEXT(".mass"), 1.f)), 0.1);
		Thick[At] = FMath::Max(Thick[At], static_cast<double>(Json.NumberOr(Row + TEXT(".radius"), 0.1f)) * ModelCm);
		Marks.Add(At);
	}
	Girth = Thick;
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		for (int32 J = 0; J < I; ++J)
		{
			if (Parts[J].B == Parts[I].A) { Parts[I].Parent = J; }
		}
	}
	Blocks.Reset();
	for (int32 I = 0; I < Json.ArrayNum(Block + TEXT(".blocks")); ++I)
	{
		FBlock One;
		for (const FString& Name : Json.Texts(FBSFlatJson::Key(Block + TEXT(".blocks"), I)))
		{
			if (const int32 At = Find(Name); At >= 0) { One.Points.Add(At); }
		}
		if (One.Points.Num() >= 4) { Blocks.Add(One); }
	}
	// Sans blocs, ce boss garde son clip de mort
	if (Blocks.Num() == 0 || Joints.Num() > 48) { Joints.Reset(); Parts.Reset(); return false; }
	KneeNames = Json.Texts(Block + TEXT(".knees"));
	ArmNames = Json.Texts(Block + TEXT(".arms"));
	FlatNames = Json.Texts(Block + TEXT(".flat_feet"));
	for (const FPart& Part : Parts)
	{
		if (ArmNames.Contains(Joints[Part.A])) { Sides.Add(Part); }
	}
	const auto N = [&](const TCHAR* Key, double Fallback)
	{
		const float Common = Shared.IsEmpty() ? static_cast<float>(Fallback) : Json.NumberOr(Shared + TEXT(".") + Key, static_cast<float>(Fallback));
		return static_cast<double>(Json.NumberOr(Block + TEXT(".") + Key, Common));
	};
	PushCm = N(TEXT("push_mps"), 0.0) * FallCm;
	DropCm = N(TEXT("drop_mps"), 0.0) * FallCm;
	ToppleCm = N(TEXT("topple_mps"), 0.0) * FallCm;
	SlumpHipsCm = N(TEXT("slump_hips_m"), 0.0) * FallCm;
	SlumpCm = N(TEXT("slump_mps"), 0.0) * FallCm;
	Slumps = static_cast<int32>(N(TEXT("slumps"), 0.0));
	Nose = Find(Json.TextOr(Block + TEXT(".slump_on"), FString()));
	Friction = N(TEXT("friction"), 0.9);
	Bounce = N(TEXT("bounce"), 0.05);
	Damp = N(TEXT("linear_damp"), 0.2);
	LimbDamp = N(TEXT("angular_damp"), 4.0);
	WatchS = N(TEXT("watch_s"), 6.0);
	LandCm = N(TEXT("landing_fall_mps"), 3.0) * FallCm;
	RiseDamp = N(TEXT("rise_damp"), 7.0);
	StrikeMass = N(TEXT("strike_mass"), 12.0);
	Grip = N(TEXT("grip"), 0.0);
	Thud = N(TEXT("thud"), 0.0);
	KnockCm = N(TEXT("wall_knock_mps"), 0.0) * FallCm;
	Powers = Json.Numbers(Block + TEXT(".landing_powers"));
	if (Powers.Num() == 0 && !Shared.IsEmpty()) { Powers = Json.Numbers(Shared + TEXT(".landing_powers")); }
	return true;
}

int32 FBSBodyFall::BlockOf(const FPart& Part) const
{
	int32 Found = -1;
	for (int32 I = 0; I < Blocks.Num(); ++I)
	{
		if (!Blocks[I].Points.Contains(Part.A)) { continue; }
		if (Blocks[I].Points.Contains(Part.B)) { return I; }
		Found = I;
	}
	return Found;
}

FBSPoseQuat FBSBodyFall::BlockTurn(int32 Block) const
{
	using namespace BSBodyFallDetail;
	const TArray<int32>& B = Blocks[Block].Points;
	return (Frame(P[B[2]] - P[B[1]], P[B[3]] - P[B[0]]) * Frame(From[B[2]] - From[B[1]], From[B[3]] - From[B[0]]).Inverse()).Normalized();
}

void FBSBodyFall::Start(const TArray<FVector>& Now, const TArray<FVector>& Was, double DtS, const FVector& Forward, double InFloorZ, const TArray<FBSFallWall>& InWalls)
{
	using namespace BSBodyFallDetail;
	if (Now.Num() != Joints.Num() || Was.Num() != Joints.Num() || Now.Num() == 0) { return; }
	P = From = Now;
	V.Reset();
	for (int32 I = 0; I < P.Num(); ++I)
	{
		const FVector Pace = DtS > 1.0e-4 ? (Now[I] - Was[I]) / DtS : FVector::ZeroVector;
		V.Add(Pace.GetSafeNormal() * FMath::Min(Pace.Size(), 600.0));
	}
	FloorZ = InFloorZ;
	Slope = FloorFrom = FVector::ZeroVector;
	bKnocked = false;
	bMoved = Grip > 0.0; // un petit pris en pleine course a parfois une patte sous le sol : elle en sort sans ruade
	Walls = InWalls;
	Face = Forward.GetSafeNormal();
	Turns.Reset();
	for (int32 I = 0; I < Parts.Num(); ++I) { Turns.Add(FBSPoseQuat()); }
	Age = Still = RootStill = 0.0;
	SinceCrash = 10.0;
	Crashes = 0;
	bRest = false;

	const auto Long = [this](int32 A, int32 B) { return (P[B] - P[A]).Size(); };
	const auto Hold = [&](int32 A, int32 B)
	{
		FTie Tie;
		Tie.A = A;
		Tie.B = B;
		Tie.Min = Tie.Max = Long(A, B);
		Ties.Add(Tie);
	};
	Ties.Reset();
	Knees.Reset();
	for (const FBlock& One : Blocks)
	{
		for (int32 I = 0; I < One.Points.Num(); ++I)
		{
			for (int32 J = I + 1; J < One.Points.Num(); ++J) { Hold(One.Points[I], One.Points[J]); }
		}
	}
	for (const FPart& Part : Parts)
	{
		const int32 Held = BlockOf(Part);
		if (Held < 0 || !Blocks[Held].Points.Contains(Part.B)) { Hold(Part.A, Part.B); }
		if (Part.Parent < 0) { continue; }
		const FPart& Up = Parts[Part.Parent];
		const double Whole = Long(Up.A, Part.B), L1 = Long(Up.A, Up.B), L2 = Long(Part.A, Part.B);
		if (KneeNames.Contains(Joints[Part.A]))
		{
			FKnee Knee;
			Knee.Hip = Up.A;
			Knee.Knee = Part.A;
			Knee.Foot = Part.B;
			Knees.Add(Knee);
		}
		if (Part.bHinge)
		{
			// Coude et genou : pliés de 110° au plus, comme les charnières de Godot
			Limit(Up.A, Part.B, FMath::Min(Folded(L1, L2, 110.0), Whole));
		}
		else if (Held >= 0 && Blocks[Held].Points.Contains(Part.B))
		{
			// Taille : le buste se plie, il ne se casse pas en deux
			Limit(Up.A, Part.B, FMath::Min(Folded(L1, L2, Part.SwingDeg), Whole));
		}
		else if (Held < 0)
		{
			// Cheville : autour de son angle de départ
			const double Bend = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Along(Up.A, Up.B), Along(Part.A, Part.B)), -1.0, 1.0)));
			Limit(Up.A, Part.B, Folded(L1, L2, FMath::Min(Bend + Part.SwingDeg, 170.0)));
			Ties.Last().Max = Folded(L1, L2, FMath::Max(Bend - Part.SwingDeg, 0.0));
		}
	}
	for (const FPart& Part : Parts)
	{
		// Épaule, hanche, cou : le membre reste dans son cône, tenu par sa distance aux autres points du bloc
		const int32 Held = BlockOf(Part);
		if (Held < 0 || Part.SwingDeg >= 175.0 || Blocks[Held].Points.Contains(Part.B)) { continue; }
		for (const int32 Mark : Blocks[Held].Points)
		{
			if (Mark == Part.A) { continue; }
			const double L1 = Long(Part.A, Mark), L2 = Long(Part.A, Part.B);
			const double Bend = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Along(Part.A, Mark), Along(Part.A, Part.B)), -1.0, 1.0)));
			Limit(Mark, Part.B, Folded(L1, L2, FMath::Min(180.0 - Bend + Part.SwingDeg, 180.0)));
			Ties.Last().Max = Folded(L1, L2, FMath::Max(180.0 - Bend - Part.SwingDeg, 0.0));
		}
	}
	for (int32 I = 1; I < Blocks.Num(); ++I)
	{
		// Le buste ne se visse pas sur le bassin
		const TArray<int32>& Low = Blocks[I - 1].Points;
		const TArray<int32>& High = Blocks[I].Points;
		for (const int32 Side : {1, 2})
		{
			Limit(High[Side], Low[Side], Long(High[Side], Low[Side]) * 0.72);
			Limit(High[Side], Low[3 - Side], Long(High[Side], Low[3 - Side]) * 0.8);
		}
	}
	if (Knees.Num() == 2)
	{
		Limit(Knees[0].Knee, Knees[1].Knee, FMath::Min(Long(Knees[0].Knee, Knees[1].Knee), 2.0 * Thick[Knees[0].Knee]));
		Limit(Knees[0].Foot, Knees[1].Foot, FMath::Min(Long(Knees[0].Foot, Knees[1].Foot), 2.0 * Thick[Knees[0].Foot]));
	}
	// Un point déjà plus bas que son épaisseur (la cheville, la main au sol) garde sa hauteur : rien ne saute au départ
	for (int32 I = 0; I < P.Num(); ++I) { Thick[I] = FMath::Clamp(P[I].Z - FloorZ, 4.0, Thick[I]); }
	ForwardSign = 1.0;
	ForwardSign = FVector::DotProduct(PelvisFront(), Face) < 0.0 ? -1.0 : 1.0;
	for (FVector& Speed : V) { Speed = Speed - Face * PushCm - FallUp * DropCm; }
	Tip(Face * ToppleCm);
}

void FBSBodyFall::Throw(const FBSFallThrow& Go)
{
	using namespace BSBodyFallDetail;
	if (!IsStarted()) { return; }
	FVector Middle = FVector::ZeroVector;
	double Whole = 0.0;
	for (int32 I = 0; I < P.Num(); ++I)
	{
		Middle = Middle + P[I] * Weight[I];
		Whole += Weight[I];
	}
	Middle = Middle * (1.0 / Whole);
	// Il chavire du côté où le coup le pousse ; coup de face ou de dos : du sien
	const double Aside = FVector::DotProduct(Go.Push.GetSafeNormal(), FVector::CrossProduct(FallUp, Face));
	const FVector Spin = Go.Spin + Face * (FMath::Abs(Aside) > 0.35 ? (Aside < 0.0 ? 1.0 : -1.0) * FMath::Abs(Go.Capsize) : Go.Capsize);
	for (int32 I = 0; I < P.Num(); ++I) { V[I] = V[I] + Go.Push + FVector::CrossProduct(Spin, P[I] - Middle); }
	Tip(Go.Topple);
}

void FBSBodyFall::AddBumps(TArray<FBSFallBump>& Out) const
{
	if (!IsStarted()) { return; }
	const auto Add = [&](int32 A, int32 B, double Radius)
	{
		FBSFallBump Bump;
		Bump.A = P[A];
		Bump.B = P[B];
		Bump.RadiusCm = Radius;
		Out.Add(Bump);
	};
	for (const FPart& Part : Parts) { Add(Part.A, Part.B, Part.RadiusCm * 0.8); }
	for (const int32 Mark : Marks)
	{
		if (Girth[Mark] >= 8.0) { Add(Mark, Mark, Girth[Mark]); } // une pointe ne porte personne
	}
}

void FBSBodyFall::SetFloor(const FVector& At, const FVector& Normal)
{
	const FVector Tilt = Normal.Z > 0.5 ? FVector(-Normal.X / Normal.Z, -Normal.Y / Normal.Z, 0.0) : FVector::ZeroVector;
	if (FMath::Abs(At.Z - FloorAt(At)) < 1.0 && (Tilt - Slope).Size() < 0.02) { return; }
	FloorZ = At.Z;
	FloorFrom = At;
	Slope = Tilt;
	bMoved = true;
	Wake();
}

void FBSBodyFall::Wake()
{
	bRest = false;
	Still = RootStill = 0.0;
	Age = FMath::Min(Age, BSBodyFallDetail::SettleS * 0.5);
}

FVector FBSBodyFall::PelvisFront() const
{
	const TArray<int32>& B = Blocks[0].Points;
	return FVector::CrossProduct(P[B[2]] - P[B[1]], P[B[3]] - P[B[0]]).GetSafeNormal() * ForwardSign;
}

void FBSBodyFall::Tip(const FVector& Speed)
{
	FVector Middle = FVector::ZeroVector;
	for (const FVector& One : P) { Middle = Middle + One * (1.0 / P.Num()); }
	const double Low = FloorAt(Middle);
	double Top = Low + 1.0;
	for (const FVector& One : P) { Top = FMath::Max(Top, One.Z); }
	for (int32 I = 0; I < P.Num(); ++I) { V[I] = V[I] + Speed * FMath::Clamp((P[I].Z - Low) / (Top - Low), 0.0, 1.0); }
}

float FBSBodyFall::Step(float Dt)
{
	using namespace BSBodyFallDetail;
	if (!IsStarted() || bRest || Dt <= 0.f) { return 0.f; }
	bKnocking = false;
	const double Whole = FMath::Min(static_cast<double>(Dt), 0.1);
	const int32 Count = FMath::Clamp(FMath::CeilToInt(static_cast<float>(Whole * 180.0)), 1, 18);
	float Power = 0.f;
	for (int32 I = 0; I < Count; ++I) { Power = FMath::Max(Power, Substep(Whole / Count)); }
	bool bDone = false;
	double Fastest = 0.0;
	for (const FVector& Speed : V) { Fastest = FMath::Max(Fastest, Speed.Size()); }
	const int32 Root = Blocks[0].Points[0];
	const FVector& Raised = P[Nose >= 0 ? Nose : Root];
	const bool bUp = Raised.Z - FloorAt(Raised) > SlumpHipsCm;
	Still = Fastest < 45.0 ? Still + Whole : 0.0;
	RootStill = V[Root].Size() < 40.0 ? RootStill + Whole : 0.0;
	if (Slumps > 0 && bUp && RootStill > (Grip > 0.0 ? 0.08 : 0.3))
	{
		// Resté à genoux en équilibre : il bascule du côté où il penche déjà
		--Slumps;
		Still = RootStill = 0.0;
		const FVector Lean = P[Blocks.Last().Points[3]] - P[Root];
		const FVector Flat(Lean.X, Lean.Y, 0.0);
		if (Nose >= 0) { Tip(FVector::CrossProduct(Face, FallUp) * ((Slumps % 2 == 0 ? 1.0 : -1.0) * SlumpCm)); }
		else { Tip((Flat.Size() > 20.0 ? Flat.GetSafeNormal() : Face) * SlumpCm); }
	}
	else if (Still > 0.25 || (RootStill > 1.0 && Age > 1.5) || Age > WatchS)
	{
		// Posé, même si une main coincée tremble encore : une dépouille ne bouge plus
		bDone = true;
	}
	bRest = Turn(Whole) && bDone;
	return Power;
}

float FBSBodyFall::Substep(double Dt)
{
	using namespace BSBodyFallDetail;
	Age += Dt;
	SinceCrash += Dt;
	const TArray<FVector> Was = P;
	// Passé l'effondrement, le fer s'immobilise ; ses genoux ne le poussent plus (cette règle seule n'a pas de contrepartie)
	const bool bSettling = Age > SettleS;
	// `thud` : le choc au sol prend l'élan d'un corps mou, il ne roule pas sur ses pointes pour se redresser
	const double Loose = Damp + (Crashes > 0 ? Thud : 0.0);
	const double Keep = std::exp(-(bSettling ? Loose + 3.0 * (Age - SettleS + 1.0) : Loose) * Dt);
	// Frottement des articulations : un membre lourd suit celui qui le porte, il ne fouette pas
	for (const FPart& Part : Parts)
	{
		const FVector Slip = (V[Part.B] - V[Part.A]) * FMath::Min(LimbDamp * 0.5 * Dt, 0.4);
		const double Share = Weight[Part.A] / (Weight[Part.A] + Weight[Part.B]);
		V[Part.B] = V[Part.B] - Slip * Share;
		V[Part.A] = V[Part.A] + Slip * (1.0 - Share);
	}
	TArray<double> Falling;
	for (int32 I = 0; I < P.Num(); ++I)
	{
		V[I] = V[I] * Keep;
		// Fer lourd : une jambe qui se relève sur l'élan du buste retombe aussitôt
		if (V[I].Z > 0.0) { V[I].Z *= std::exp(-RiseDamp * Dt); }
		V[I] = V[I] - FallUp * (FallGravityCm * Dt);
		Falling.Add(-V[I].Z);
		P[I] = P[I] + V[I] * Dt;
	}
	constexpr uint64 One = 1;
	const auto Drift = [this]()
	{
		FVector Sum = FVector::ZeroVector;
		double Whole = 0.0;
		for (int32 I = 0; I < V.Num(); ++I)
		{
			Sum = Sum + V[I] * Weight[I];
			Whole += Weight[I];
		}
		return Sum * (1.0 / Whole);
	};
	const double Carried = Drift().Size();
	const int32 Hips = Blocks[0].Points[0], Neck = Blocks.Last().Points[3];
	uint64 Down = 0, Hurled = 0, Propped = 0, Perched = 0;
	// Les dépouilles à portée de chaque point, cherchées une fois par pas
	struct FNear { int32 Point = 0, Bump = 0; double Before = 0.0; };
	TArray<FNear> Nears;
	const auto Away = [this](const FVector& At, const FBSFallBump& Bump)
	{
		const FVector Axis = Bump.B - Bump.A;
		return At - (Bump.A + Axis * FMath::Clamp(FVector::DotProduct(At - Bump.A, Axis) / FMath::Max(Axis.SizeSquared(), 1.0), 0.0, 1.0));
	};
	for (int32 I = 0; Bumps.Num() > 0 && I < P.Num(); ++I)
	{
		for (int32 K = 0; K < Bumps.Num(); ++K)
		{
			const double Gap = Away(Was[I], Bumps[K]).Size() - Girth[I] - Bumps[K].RadiusCm;
			if (Gap < 25.0)
			{
				FNear Near;
				Near.Point = I;
				Near.Bump = K;
				Near.Before = Gap;
				Nears.Add(Near);
			}
		}
	}
	TArray<double> Into; // vitesse contre le mur touché
	for (int32 I = 0; I < P.Num(); ++I) { Into.Add(0.0); }
	for (int32 Pass = 0; Pass < 14; ++Pass)
	{
		for (const FTie& Tie : Ties)
		{
			const FVector Link = P[Tie.B] - P[Tie.A];
			const double Now = FMath::Max(Link.Size(), 0.01);
			const double Want = FMath::Clamp(Now, Tie.Min, Tie.Max);
			if (Want == Now) { continue; }
			const FVector Fix = Link * ((Now - Want) / Now);
			const double Ia = 1.0 / Weight[Tie.A], Ib = 1.0 / Weight[Tie.B];
			P[Tie.A] = P[Tie.A] + Fix * (Ia / (Ia + Ib));
			P[Tie.B] = P[Tie.B] - Fix * (Ib / (Ia + Ib));
		}
		const FVector Front = PelvisFront();
		for (const FKnee& Knee : Knees)
		{
			// Un genou plie vers l'avant
			const double Back = FVector::DotProduct(P[Knee.Knee] - (P[Knee.Hip] + P[Knee.Foot]) * 0.5, Front);
			if (Back < 0.0 && !bSettling)
			{
				const double Wk = 1.0 / Weight[Knee.Knee], Wh = 0.5 / Weight[Knee.Hip], Wf = 0.5 / Weight[Knee.Foot];
				const FVector Fix = Front * (Back / (Wk + 0.5 * Wh + 0.5 * Wf));
				P[Knee.Knee] = P[Knee.Knee] - Fix * Wk;
				P[Knee.Hip] = P[Knee.Hip] + Fix * Wh;
				P[Knee.Foot] = P[Knee.Foot] + Fix * Wf;
			}
		}
		for (const FPart& Part : Sides)
		{
			// Coudes et mains restent hors du torse
			for (const int32 End : {Part.A, Part.B})
			{
				const FVector Axis = P[Neck] - P[Hips];
				const double Up = FMath::Clamp(FVector::DotProduct(P[End] - P[Hips], Axis) / FMath::Max(Axis.SizeSquared(), 1.0), 0.0, 1.0);
				const FVector Out = P[End] - (P[Hips] + Axis * Up);
				const double Far = FMath::Max(Out.Size(), 0.01), Need = Thick[Neck] * 0.75 + Part.RadiusCm * 0.8;
				if (Far < Need)
				{
					const double We = 1.0 / Weight[End], Wh = (1.0 - Up) / Weight[Hips], Wn = Up / Weight[Neck];
					const FVector Fix = Out * ((Need - Far) / Far / (We + (1.0 - Up) * Wh + Up * Wn));
					P[End] = P[End] + Fix * We;
					P[Hips] = P[Hips] - Fix * Wh;
					P[Neck] = P[Neck] - Fix * Wn;
				}
			}
		}
		for (const FNear& Near : Nears)
		{
			FVector Out = Away(P[Near.Point], Bumps[Near.Bump]);
			// Pile au cœur de l'autre : il en sort par le haut
			if (Out.Size() < 0.5) { Out = FallUp; }
			// Tombé dedans au départ : il en ressort lentement, comme d'un mur
			const double Deep = Out.Size() - Girth[Near.Point] - Bumps[Near.Bump].RadiusCm - FMath::Min(Near.Before + 0.8, 0.0);
			if (Deep < 0.0)
			{
				// Il monte dessus plus qu'il n'est écarté : les morts s'entassent au lieu de se faire de la place
				const FVector Straight = Out.GetSafeNormal();
				const FVector Climb = (Straight + FallUp * ClimbShare).GetSafeNormal();
				P[Near.Point] = P[Near.Point] - Climb * (Deep / FMath::Max(FVector::DotProduct(Climb, Straight), 0.5));
				Propped |= One << Near.Point;
				if (Climb.Z > 0.5) { Perched |= One << Near.Point; }
			}
		}
		for (int32 I = 0; I < P.Num(); ++I)
		{
			for (const FBSFallWall& Wall : Walls)
			{
				const FVector Off = P[I] - Wall.At;
				const double Before = FVector::DotProduct(Was[I] - Wall.At, Wall.Out) - Thick[I];
				// Déjà dans le mur au départ : il en ressort lentement, il n'en est pas craché
				const double Deep = FVector::DotProduct(Off, Wall.Out) - Thick[I] - FMath::Min(Before + 0.8, 0.0);
				if (Deep < 0.0 && Before > -2.0 * Thick[I] - 60.0 && FVector(Off.X, Off.Y, 0.0).Size() < Wall.ReachCm)
				{
					P[I] = P[I] - Wall.Out * Deep;
					Into[I] = FMath::Max(Into[I], -FVector::DotProduct(V[I], Wall.Out));
					Hurled |= One << I;
				}
			}
			// Un sol qui monte sous lui (rampe, trottoir) le soulève doucement, comme un mur où il serait déjà
			const double Ground = FloorAt(P[I]) + Thick[I] + (bMoved ? FMath::Min(Was[I].Z - FloorAt(Was[I]) - Thick[I] + 0.8, 0.0) : 0.0);
			if (P[I].Z < Ground)
			{
				P[I].Z = Ground;
				Down |= One << I;
			}
		}
	}
	// `grip` : tout le poids du corps freine les seuls points qui touchent le sol ; sans lui, chacun ne porte que le sien
	double Load = 1.5;
	if (Grip > 0.0)
	{
		double Whole = 0.0, Held = 0.0;
		for (int32 I = 0; I < P.Num(); ++I)
		{
			Whole += Weight[I];
			Held += ((Down | Perched) & (One << I)) ? Weight[I] : 0.0;
		}
		Load = Grip * FMath::Min(Whole / FMath::Max(Held, 0.1), 12.0);
	}
	float Power = 0.f;
	const auto Strike = [&](int32 I, double Speed)
	{
		// Un flanc sans os (`marks`) est du tronc : sa tôle sonne comme lui
		if ((Weight[I] < StrikeMass && !(Grip > 0.0 && Marks.Contains(I))) || Speed <= LandCm || SinceCrash <= 0.2 || Crashes >= Powers.Num()) { return; }
		Power = Powers[Crashes++];
		SinceCrash = 0.0;
		Crash = FVector(P[I].X, P[I].Y, FloorAt(P[I]));
	};
	const auto Knocks = [&](int32 I)
	{
		// `wall_knock_mps` : le mur a son propre choc, là où le corps le touche ; celui du sol reste à venir
		if (bKnocked || Crashes > 0 || Weight[I] < StrikeMass || Into[I] < KnockCm) { return; }
		bKnocked = bKnocking = true;
		Knock = P[I];
	};
	for (int32 I = 0; I < P.Num(); ++I)
	{
		V[I] = (P[I] - Was[I]) / Dt;
		if (Hurled & (One << I))
		{
			if (KnockCm > 0.0) { Knocks(I); }
			else { Strike(I, Into[I]); }
		}
		if ((Down & (One << I)) == 0)
		{
			if (Propped & (One << I))
			{
				// Posé sur un autre corps : la tôle accroche, il n'y glisse pas sans fin
				V[I] = V[I] * std::exp(-6.0 * Friction * Dt);
				if (Grip > 0.0 && (Perched & (One << I)))
				{
					const FVector Run(V[I].X, V[I].Y, 0.0);
					const double Hold = Friction * FallGravityCm * Load * Dt;
					const double Keeps = Run.Size() <= Hold ? 0.0 : 1.0 - Hold / Run.Size();
					V[I].X *= Keeps;
					V[I].Y *= Keeps;
				}
				Strike(I, Falling[I]);
			}
			continue;
		}
		// Le poids tient au sol ce qui y repose ; un choc rend à peine
		const FVector Slide(V[I].X, V[I].Y, 0.0);
		const double Hold = Slick.Contains(I) ? 0.0 : Friction * FallGravityCm * Load * Dt;
		const FVector Left = Slide.Size() <= Hold + 6.0 ? FVector::ZeroVector : Slide * (1.0 - Hold / Slide.Size());
		V[I] = FVector(Left.X, Left.Y, Falling[I] > LandCm ? Falling[I] * Bounce : FMath::Min(V[I].Z, 0.0));
		if (Left.IsNearlyZero()) { P[I].X = Was[I].X; P[I].Y = Was[I].Y; }
		Strike(I, Falling[I]);
	}
	if (Propped != 0)
	{
		// Né au milieu d'un tas, il s'en dégage : le tas ne le lance pas
		const FVector Now = Drift();
		const double Most = FMath::Max(Carried, FreeCm);
		if (Now.Size() > Most)
		{
			const FVector Extra = Now * (1.0 - Most / Now.Size());
			for (FVector& Speed : V) { Speed = Speed - Extra; }
		}
	}
	return Power;
}

bool FBSBodyFall::Turn(double Dt)
{
	using namespace BSBodyFallDetail;
	TArray<FBSPoseQuat> Held;
	for (int32 I = 0; I < Blocks.Num(); ++I) { Held.Add(BlockTurn(I)); }
	// Du fer lourd ne claque pas : un os rejoint son angle, il n'y saute pas
	constexpr double MostTurn = 14.0;
	bool bThere = true;
	const auto Reach = [&](int32 I, const FBSPoseQuat& Goal)
	{
		const double Gap = FBSPoseQuat::Angle(Turns[I], Goal);
		const double Share = Gap > MostTurn * Dt ? MostTurn * Dt / Gap : 1.0;
		bThere = bThere && Share >= 1.0;
		Turns[I] = FBSPoseQuat::Slerp(Turns[I], Goal, Share).Normalized();
	};
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& Part = Parts[I];
		const int32 Block = BlockOf(Part);
		if (Block >= 0 && Blocks[Block].Points.Contains(Part.B)) { Reach(I, Held[Block]); continue; }
		// Un membre suit celui qui le porte, puis s'oriente au plus court : pas de vrille
		const FBSPoseQuat Carrier = Block >= 0 ? Held[Block] : Part.Parent >= 0 ? Turns[Part.Parent] : FBSPoseQuat();
		const FVector Old = Carrier.Rotate((From[Part.B] - From[Part.A]).GetSafeNormal());
		FBSPoseQuat Goal = FBSPoseQuat::Arc(Old, Along(Part.A, Part.B)) * Carrier;
		if (FlatNames.Contains(Joints[Part.A]))
		{
			// Une patte qui touche le sol y pose sa semelle : elle roule sur son axe, le dessus vers le haut
			const FVector Axis = Along(Part.A, Part.B), Top = Goal.Rotate(FallUp);
			const FVector Seen = (Top - Axis * FVector::DotProduct(Top, Axis)).GetSafeNormal(), Want = (FallUp - Axis * FVector::DotProduct(FallUp, Axis)).GetSafeNormal();
			const double Touch = FMath::Clamp(1.0 - (P[Part.A].Z - FloorAt(P[Part.A]) - Thick[Part.A]) / FlatRiseCm, 0.0, 1.0);
			const double Roll = std::atan2(FVector::DotProduct(FVector::CrossProduct(Seen, Want), Axis), FVector::DotProduct(Seen, Want));
			if (!Seen.IsNearlyZero() && !Want.IsNearlyZero()) { Goal = (FBSPoseQuat::AroundAxis(Axis, Roll * Touch) * Goal).Normalized(); }
		}
		Reach(I, Goal);
	}
	return bThere;
}
