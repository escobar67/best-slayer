#include "Presentation/BSChainSim.h"

namespace BSChainSimDetail
{
	const FVector ChainDown(0, 0, -1);
	constexpr double ChainMetre = 100.0;
	constexpr int32 PathSteps = 48;
	/** En dessous de cette vitesse, ce qui touche le sol y reste (cm/s). */
	constexpr double StickCmS = 60.0;
	/** Chaîne d'un boss à terre : freinée de côté et vers le haut (cm/s au plus) ; sa chute reste libre, le fer pèse. */
	constexpr double CalmDrag = 1.5;
	constexpr double CalmCmS = 450.0;
	/** Elle s'abat avec lui. */
	constexpr double CalmPull = 2.0;

	double Smooth(double T)
	{
		const double K = FMath::Clamp(T, 0.0, 1.0);
		return K * K * (3.0 - 2.0 * K);
	}

	FVector Mix(const FVector& A, const FVector& B, double K) { return A + (B - A) * K; }

	/** Sort P du segment épais ; vrai s'il y était. */
	bool PushOut(FVector& P, const FBSChainPost& Post, double Extra)
	{
		const FVector Axis = Post.B - Post.A;
		const double Along = FMath::Clamp(FVector::DotProduct(P - Post.A, Axis) / FMath::Max(FVector::DotProduct(Axis, Axis), 1.0), 0.0, 1.0);
		const FVector Out = P - (Post.A + Axis * Along);
		const double Far = Out.Size(), Need = Post.RadiusCm + Extra;
		if (Far >= Need) { return false; }
		P = P + (Far > 0.1 ? Out / Far : FVector(1, 0, 0)) * (Need - Far);
		return true;
	}

	double LengthOf(const TArray<FVector>& Line)
	{
		double Sum = 0.0;
		for (int32 I = 1; I < Line.Num(); ++I) { Sum += (Line[I] - Line[I - 1]).Size(); }
		return Sum;
	}

	/** Point à Cm du début de Line ; au-delà du bout, dans le prolongement. */
	FVector Walk(const TArray<FVector>& Line, double Cm)
	{
		for (int32 I = 1; I < Line.Num(); ++I)
		{
			const FVector Step = Line[I] - Line[I - 1];
			const double Long = Step.Size();
			if ((Cm <= Long || I == Line.Num() - 1) && Long > 1.0e-6) { return Line[I - 1] + Step * (Cm / Long); }
			Cm -= Long;
		}
		return Line.Last();
	}
}

void FBSChainSim::Setup(const FBSChainShape& InShape, const FBSFlatJson& BossJson, const FString& BossId)
{
	using namespace BSChainSimDetail;
	Shape = InShape;
	const auto N = [&](const TCHAR* Key, double Fallback) { return static_cast<double>(BossJson.NumberOr(BossId + TEXT(".") + Key, static_cast<float>(Fallback))); };
	GravityCm = N(TEXT("chaine_vivante.gravity"), 6.0) * ChainMetre;
	Drag = N(TEXT("chaine_vivante.drag"), 0.25);
	RadiusCm = N(TEXT("chaine_vivante.radius"), 0.05) * ChainMetre;
	TeleportCm = N(TEXT("chaine_vivante.teleport_m"), 6.0) * ChainMetre;
	Friction = N(TEXT("chaine_vivante.friction"), 0.35);
	ReelS = FMath::Max(N(TEXT("grappin_chaine.reel_s"), 0.32), 0.01);
	GripS = FMath::Max(N(TEXT("grappin_chaine.grip_s"), 0.08), 0.001);
	PlantS = FMath::Max(N(TEXT("grappin_chaine.plant_s"), 0.12), 0.01);
	WaveCm = N(TEXT("grappin_chaine.wave_m"), 0.0) * ChainMetre;
	SlackFly = N(TEXT("grappin_chaine.slack_fly"), 0.0);
	SlackTaut = N(TEXT("grappin_chaine.slack_taut"), 0.0);
	SlackHeld = N(TEXT("grappin_chaine.slack_held"), 0.0);
	bPlaced = false;
}

void FBSChainSim::Hang(const FVector& Hand)
{
	using namespace BSChainSimDetail;
	Joints.Reset();
	// Un rien de travers : posée au sol, elle s'y enroule au lieu de se plier dans un plan
	for (const double Offset : Shape.Offsets) { Joints.Add(Hand + ChainDown * Offset + FVector(0, 0.01 * Offset, 0)); }
	Joints.Add(Hand + ChainDown * Shape.LengthCm());
	Speed.Reset();
	for (int32 I = 0; I < Joints.Num(); ++I) { Speed.Add(FVector::ZeroVector); }
	Release();
	HandWas = Hand;
	bPlaced = true;
}

void FBSChainSim::Release()
{
	Mode = EMode::Hanging;
	Links.Reset();
	Path.Reset();
	ModeS = PlantedS = 0.0;
}

void FBSChainSim::Tick(const FBSChainInput& In, float Dt)
{
	using namespace BSChainSimDetail;
	if (!Shape.IsValid() || Dt <= 0.f) { return; }
	const double Step = FMath::Min(static_cast<double>(Dt), 0.1);
	if (!bPlaced || (In.Hand - HandWas).Size() > TeleportCm) { Hang(In.Hand); }
	ScrapeCm = 0.0;
	if (In.bThrown)
	{
		if (Mode != EMode::Thrown)
		{
			// Le crochet part de là où il pend, pas des pieds du boss
			From = Mode == EMode::Reeling ? Shown : Walk(Joints, Shape.Offsets.Last() + Shape.ReachCm);
			Mode = EMode::Thrown;
			ModeS = PlantedS = 0.0;
		}
		ModeS += Step;
		FVector Target = In.Hook;
		double Slack = In.bTaut ? SlackTaut : In.bFlying ? SlackFly : SlackHeld;
		if (In.bPlanted)
		{
			PlantedS += Step;
			const double K = Smooth(PlantedS / PlantS);
			Target.Z = FMath::Lerp(Target.Z, FMath::Min(Target.Z, In.FloorZ + RadiusCm + 0.25 * Shape.EndCm), K);
			Slack = FMath::Lerp(SlackFly, SlackHeld, K);
		}
		Shown = Mix(From, Target, Smooth(ModeS / GripS));
		Lay(In.Hand, Shown, (Shown - In.Hand).Size() * Slack, In.bFlying ? WaveCm : 0.0, In.FloorZ);
	}
	else if (Mode != EMode::Hanging)
	{
		if (Mode == EMode::Thrown)
		{
			Mode = EMode::Reeling;
			From = Shown;
			ModeS = 0.0;
		}
		ModeS += Step;
		// Rembobinée : elle part vite, puis finit pendue sous le poing, à sa longueur
		const double K = FMath::Min(ModeS / ReelS, 1.0);
		FVector Home = In.Hand + ChainDown * (Shape.Offsets.Last() + Shape.ReachCm);
		Home.Z = FMath::Max(Home.Z, In.FloorZ + RadiusCm);
		Shown = Mix(From, Home, 1.0 - (1.0 - K) * (1.0 - K));
		const TArray<FVector> Was = Joints;
		Lay(In.Hand, Shown, (Shown - In.Hand).Size() * SlackTaut, 0.0, In.FloorZ);
		if (K >= 1.0)
		{
			// Elle garde un peu de son élan : le crochet balance en arrivant
			for (int32 I = 0; I < Joints.Num(); ++I)
			{
				const FVector Pace = (Joints[I] - Was[I]) / Step;
				Speed[I] = Pace.GetSafeNormal() * FMath::Min(Pace.Size() * 0.5, 500.0);
			}
			Release();
		}
	}
	else
	{
		Fall(In, Step);
	}
	HandWas = In.Hand;
}

void FBSChainSim::Fall(const FBSChainInput& In, double Dt)
{
	using namespace BSChainSimDetail;
	const int32 Count = FMath::Clamp(FMath::CeilToInt(static_cast<float>(Dt * 120.0)), 1, 12);
	const FVector Was = Joints.Last();
	for (int32 I = 1; I <= Count; ++I)
	{
		Substep(Mix(HandWas, In.Hand, static_cast<double>(I) / Count), In, Dt / Count);
	}
	const FVector Tip = Joints.Last();
	if (Tip.Z < In.FloorZ + RadiusCm + 2.0)
	{
		const FVector Slide = Tip - Was;
		ScrapeCm = FVector(Slide.X, Slide.Y, 0.0).Size() / Dt;
	}
}

void FBSChainSim::Substep(const FVector& Hand, const FBSChainInput& In, double Dt)
{
	using namespace BSChainSimDetail;
	const TArray<FVector> Was = Joints;
	const double Keep = FMath::Exp(-4.0 * Drag * Dt);
	const double Aside = In.bCalm ? FMath::Exp(-4.0 * FMath::Max(Drag, CalmDrag) * Dt) : Keep;
	for (int32 I = 1; I < Joints.Num(); ++I)
	{
		Speed[I] = FVector(Speed[I].X * Aside, Speed[I].Y * Aside, Speed[I].Z * (Speed[I].Z > 0.0 ? Aside : Keep)) + ChainDown * (GravityCm * (In.bCalm ? CalmPull : 1.0) * Dt);
		Joints[I] = Joints[I] + Speed[I] * Dt;
	}
	Joints[0] = Hand;
	const double Low = In.FloorZ + RadiusCm;
	int32 Down = 0; // un bit par articulation posée au sol
	for (int32 Pass = 0; Pass < 12; ++Pass)
	{
		for (int32 I = 1; I < Joints.Num(); ++I)
		{
			const double Long = I < Shape.Offsets.Num() ? Shape.Offsets[I] - Shape.Offsets[I - 1] : Shape.EndCm;
			const FVector Link = Joints[I] - Joints[I - 1];
			const double Now = FMath::Max(Link.Size(), 0.01);
			const FVector Fix = Link * ((Now - Long) / Now);
			if (I > 1) { Joints[I - 1] = Joints[I - 1] + Fix * 0.5; }
			Joints[I] = Joints[I] - Fix * (I > 1 ? 0.5 : 1.0);
		}
		// Des maillons de fer ne se replient pas à plat l'un sur l'autre : au plus un angle droit
		for (int32 I = 2; I < Joints.Num(); ++I)
		{
			const double Open = 1.3 * FMath::Min(Shape.PitchCm(), Shape.EndCm);
			const FVector Across = Joints[I] - Joints[I - 2];
			const double Now = Across.Size();
			if (Now > 0.01 && Now < Open)
			{
				const FVector Fix = Across * ((Open - Now) / Now * 0.5);
				if (I > 2) { Joints[I - 2] = Joints[I - 2] - Fix; }
				Joints[I] = Joints[I] + Fix;
			}
		}
		for (int32 I = 1; I < Joints.Num(); ++I)
		{
			for (const FBSChainPost& Post : In.Posts) { PushOut(Joints[I], Post, RadiusCm); }
			if (Joints[I].Z < Low)
			{
				Joints[I].Z = Low;
				Down |= 1 << I;
			}
		}
	}
	for (int32 I = 1; I < Joints.Num(); ++I)
	{
		// Le poids la cloue au sol : elle ne glisse que tirée pour de bon
		const FVector Slide(Joints[I].X - Was[I].X, Joints[I].Y - Was[I].Y, 0.0);
		if ((Down & (1 << I)) != 0 && Slide.Size() < StickCmS * Dt) { Joints[I] = Joints[I] - Slide; }
		Speed[I] = (Joints[I] - Was[I]) / Dt;
		if (In.bCalm)
		{
			// Le poing qui s'abat ou se relève d'un coup la tire sans la lancer vers le ciel
			const FVector Across = FVector(Speed[I].X, Speed[I].Y, 0.0);
			Speed[I] = Across.GetSafeNormal() * FMath::Min(Across.Size(), CalmCmS) + FVector(0.0, 0.0, FMath::Min(Speed[I].Z, 0.0));
		}
		if ((Down & (1 << I)) != 0)
		{
			// Posé : il ne rebondit pas et le sol le freine
			const double Grip = FMath::Exp(-Friction * 20.0 * Dt);
			Speed[I] = FVector(Speed[I].X * Grip, Speed[I].Y * Grip, FMath::Min(Speed[I].Z, 0.0));
		}
	}
	Speed[0] = FVector::ZeroVector;
}

void FBSChainSim::Lay(const FVector& Hand, const FVector& Hook, double SagCm, double Wave, double FloorZ)
{
	using namespace BSChainSimDetail;
	const FVector Span = Hook - Hand;
	const FVector Side = FVector::CrossProduct(Span, ChainDown).GetSafeNormal();
	const double Fade = FMath::Clamp(Span.Size() / 300.0, 0.0, 1.0) * Wave;
	const auto Draw = [&](double Sag)
	{
		Path.Reset();
		for (int32 I = 0; I <= PathSteps; ++I)
		{
			const double T = static_cast<double>(I) / PathSteps;
			// L'onde du lancer court du poing vers le crochet et s'éteint sur lui
			const double Whip = Fade * FMath::Sin(PI * T) * (1.0 - 0.6 * T) * FMath::Sin(2.0 * PI * (1.6 * T - 7.0 * ModeS));
			FVector P = Hand + Span * T + ChainDown * (4.0 * Sag * T * (1.0 - T)) + Side * Whip;
			P.Z = FMath::Max(P.Z, FMath::Min(FloorZ + RadiusCm, Hand.Z));
			Path.Add(P);
		}
		return LengthOf(Path);
	};
	// Trop près pour sa longueur : le surplus pend, la chaîne ne se tasse jamais
	const double Whole = Shape.Offsets.Last() + Shape.ReachCm;
	double Length = Draw(SagCm);
	if (Length < Whole)
	{
		double Low = SagCm, High = SagCm + Whole;
		for (int32 I = 0; I < 14; ++I)
		{
			const double Middle = 0.5 * (Low + High);
			(Draw(Middle) < Whole ? Low : High) = Middle;
		}
		Length = Draw(High);
	}
	const double HookAt = FMath::Max(Length - Shape.ReachCm, Shape.Offsets.Last());
	Joints.Reset();
	const int32 Last = Shape.Offsets.Num() - 1;
	for (int32 I = 0; I < Last; ++I) { Joints.Add(Walk(Path, Shape.Offsets[I])); }
	const FVector Ring = Walk(Path, HookAt);
	Joints.Add(Ring);
	const FVector Bite = (Hook - Ring).IsNearlyZero() ? ChainDown : (Hook - Ring).GetSafeNormal();
	Joints.Add(Ring + Bite * Shape.EndCm);
	// Copies à pas égaux, jamais plus écartées que les maillons du modèle : aucun trou avant le crochet
	Links.Reset();
	const double Start = Shape.Offsets[Last - 1], Gap = HookAt - Start;
	if (Gap <= (Shape.Offsets.Last() - Shape.Offsets[Last - 1]) * 1.15) { return; }
	const double First = Start + (Shape.TailCm > 0.0 ? Shape.TailCm : Shape.PitchCm());
	const int32 Count = FMath::Clamp(FMath::CeilToInt(static_cast<float>((HookAt - First) / Shape.PitchCm() - 0.02)), 0, MaxLinks);
	const double Every = (HookAt - First) / FMath::Max(Count, 1);
	for (int32 K = 0; K < Count; ++K)
	{
		FBSChainLink Link;
		Link.At = Walk(Path, First + Every * K);
		Link.Dir = (Walk(Path, First + Every * (K + 1)) - Link.At).GetSafeNormal();
		Links.Add(Link);
	}
}
