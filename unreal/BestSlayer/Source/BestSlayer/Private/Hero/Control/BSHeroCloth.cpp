#include "Hero/Control/BSHeroCloth.h"

#include <cmath>

namespace
{
	constexpr double ClothTwoPi = 6.28318530717959;
	/** Temps le plus long rattrapé en une image. */
	constexpr double ClothMaxFrameS = 0.1;
	/** Passes de contraintes par pas. */
	constexpr int32 ClothPasses = 4;
	/** Au-delà, l'air ne pousse presque plus : un dash couche l'étoffe, il ne la raidit pas à l'horizontale. */
	constexpr double ClothAirCapMs = 11.0;
	/** Au-delà de l'allure de course (m/s), part de traînée en plus par m/s. */
	constexpr double ClothRunMs = 9.0;
	constexpr double ClothDashDrag = 0.6;
	constexpr double ClothSpeedCapMs = 14.0;
	constexpr double ClothEaseS = 0.025;
	/** Vitesse à laquelle la coupe prend la pose moyenne du buste (1/s) : plus lent qu'une foulée. */
	constexpr double ClothStance = 1.5;
	/** Essais pour tenir l'allure `tip_ms` à l'image, du geste entier à la pointe retenue. */
	constexpr int32 ClothTries = 8;
	/** Part de vitesse gardée par un point qui frotte le corps ou le sol. */
	constexpr double ClothRub = 0.9;
	/** Part d'une poussée du corps qui ne devient pas de la vitesse. */
	constexpr double ClothDead = 0.85;

	/** Pli le plus fort entre deux os qui se suivent (radians). */
	constexpr double ClothMaxBend = 0.6;
	/** Essais pour sortir un os du corps en gardant sa longueur. */
	constexpr int32 ClothSettles = 10;
	/** Essais pour l'image montrée : le bras y pousse la toile contre le corps, il faut contenter les deux. */
	constexpr int32 ClothShownSettles = 40;
	/** Pas joués à vide avant la première image montrée : l'étoffe est déjà tombée (2 s : une cape souple met plus d'une seconde à se poser). */
	constexpr int32 ClothWarmSteps = 240;
	/** Freinage pendant ces pas, le même pour toutes les étoffes (1/s) : au-dessus de l'amorti critique, elles tombent sans osciller. */
	constexpr double ClothWarmDamping = 12.0;
	/** Au-delà, un demi-tour en une image emmène toute l'étoffe (radians). */
	constexpr double ClothSnapTurn = 1.2;
	/** Penché du buste sans effet sur les bornes de l'étoffe ; au-delà (héros couché), elles s'ouvrent d'autant (radians). */
	constexpr double ClothFreeTilt = 0.6;
	/** L'étoffe se recentre sur la garde du héros (1/s). */
	constexpr double ClothRecentre = 4.0;
	/** Part de sa borne qu'une étoffe couchée rend, vague après vague : tendue par un dash, elle ondule encore. */
	constexpr double ClothBreath = 0.16;
	/** Un dash lance l'étoffe à peine plus fort qu'une course : au-delà elle ferait le tour du héros. */
	constexpr double ClothKickCapMs = 9.0;
	/** Une capsule garde au moins cette part de son rayon. */
	constexpr double ClothClosest = 0.6;
	/** Pente de la toile tendue par un bras, de part et d'autre (radians). */
	constexpr double ClothTent = 1.05;
	/** Vitesse mise en commun entre chaînes voisines, en 1/s. */
	constexpr double ClothWeave = 25.0;

	FVector ClothMix(const FVector& A, const FVector& B, double T) { return A + (B - A) * T; }

	FVector ClothCap(const FVector& P, double Max)
	{
		const double Size = P.Size();
		return Size > Max ? P * (Max / Size) : P;
	}

	/** Limite douce : proportionnel au début, plafonne à Cap. */
	FVector ClothSoftCap(const FVector& P, double Cap)
	{
		return P * (1.0 / std::sqrt(1.0 + P.SizeSquared() / (Cap * Cap)));
	}

	/** Tourne P de Turn radians autour de la verticale. */
	FVector ClothSpin(const FVector& P, double Cos, double Sin) { return FVector(P.X * Cos - P.Y * Sin, P.X * Sin + P.Y * Cos, P.Z); }

	/** Dir ramené à Most radians au plus de From (unitaires). */
	FVector ClothCone(const FVector& From, const FVector& Dir, double Most)
	{
		const double Dot = FVector::DotProduct(From, Dir);
		if (Dot >= std::cos(Most)) { return Dir; }
		FVector Off = (Dir - From * Dot).GetSafeNormal();
		if (Off.SizeSquared() < 0.5) { Off = FVector::CrossProduct(From, FVector(From.Y, From.Z, From.X)).GetSafeNormal(); }
		return From * std::cos(Most) + Off * std::sin(Most);
	}

	TArray<FVector> ClothPoints(const FBSFlatJson& File, const FString& Key)
	{
		TArray<FVector> Out;
		const int32 Count = File.ArrayNum(Key);
		for (int32 I = 0; I < Count; ++I)
		{
			const TArray<float> P = File.Numbers(FBSFlatJson::Key(Key, I));
			if (P.Num() == 3) { Out.Add(FVector(P[0], P[1], P[2])); }
		}
		return Out;
	}
}

void FBSClothWind::Load(const FBSFlatJson& File, const FString& MapId)
{
	*this = FBSClothWind();
	FString Key = FString(TEXT("wind.")) + MapId;
	if (MapId.IsEmpty() || !File.HasObject(Key)) { Key = TEXT("wind.default"); }
	const float Turn = FMath::DegreesToRadians(File.NumberOr(Key + TEXT(".dir_deg"), 0.f));
	Dir = FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
	SpeedMs = File.NumberOr(Key + TEXT(".speed"), 0.f);
	GustMs = File.NumberOr(Key + TEXT(".gust"), 0.f);
	GustS = FMath::Max(File.NumberOr(Key + TEXT(".gust_s"), 4.f), 0.5f);
	UpdraftMs = File.NumberOr(Key + TEXT(".updraft"), 0.f);
}

FVector FBSClothWind::At(double TimeS, double Phase) const
{
	const double Turn = TimeS / static_cast<double>(GustS) + Phase * 0.05;
	const double In = Turn - std::floor(Turn);
	// Monte en un cinquième de la période, retombe sur le reste ; une rafale sur deux est plus faible
	const double Rise = In < 0.2 ? In / 0.2 : (1.0 - In) / 0.8;
	const double Even = std::fmod(std::floor(Turn), 2.0) < 0.5 ? 1.0 : 0.55;
	const double Gust = Rise * Rise * (3.0 - 2.0 * Rise) * Even;
	const double Veer = 0.35 * std::sin(TimeS * 0.23 + Phase);
	const FVector Side(-Dir.Y, Dir.X, 0.0);
	return (Dir + Side * Veer) * (static_cast<double>(SpeedMs) + static_cast<double>(GustMs) * Gust)
		+ FVector(0.0, 0.0, static_cast<double>(UpdraftMs) * (0.6 + 0.4 * Gust));
}

void FBSHeroClothConfig::Load(const FBSFlatJson& File, const FString& HeroId)
{
	*this = FBSHeroClothConfig();
	const FString Root = FString(TEXT("heroes.")) + HeroId;
	if (!File.HasObject(Root))
	{
		return;
	}
	const auto Num = [&File, &Root](const TCHAR* Name, float Default) { return File.NumberOr(Root + TEXT(".") + Name, Default); };
	bEnabled = File.BoolOr(Root + TEXT(".enabled"), false);
	bWaiting = File.BoolOr(Root + TEXT(".waiting"), false);
	bFreeArm = File.BoolOr(Root + TEXT(".free_arm"), false);
	Gravity = Num(TEXT("gravity"), Gravity);
	Damping = Num(TEXT("damping"), Damping);
	Drag = Num(TEXT("drag"), Drag);
	Lift = Num(TEXT("lift"), Lift);
	Ripple = Num(TEXT("ripple"), Ripple);
	Inertia = Num(TEXT("inertia"), Inertia);
	Billow = Num(TEXT("billow"), Billow);
	Whip = Num(TEXT("whip"), Whip);
	EchoS = FMath::Clamp(Num(TEXT("echo_s"), 0.f), 0.f, 0.5f);
	HemWeight = FMath::Max(Num(TEXT("hem_weight"), HemWeight), 0.1f);
	ThicknessM = Num(TEXT("thickness"), ThicknessM);
	MaxSwingDeg = Num(TEXT("max_swing_deg"), MaxSwingDeg);
	MaxSideDeg = Num(TEXT("max_side_deg"), MaxSideDeg);
	TopShare = FMath::Clamp(Num(TEXT("top_share"), TopShare), 0.1f, 1.f);
	SideDamping = Num(TEXT("side_damping"), SideDamping);
	Follow = FMath::Clamp(Num(TEXT("follow"), Follow), 0.f, 1.f);
	TurnShare = FMath::Clamp(Num(TEXT("turn_share"), TurnShare), 0.f, 1.f);
	FreeYawDeg = FMath::Clamp(Num(TEXT("free_yaw_deg"), FreeYawDeg), 0.f, 90.f);
	SpinRads = FMath::Max(Num(TEXT("spin_rads"), SpinRads), 0.f);
	Hold = FMath::Clamp(Num(TEXT("hold"), Hold), 0.f, 1.f);
	Fan = FMath::Max(Num(TEXT("fan"), Fan), 0.f);
	Face = FMath::Clamp(Num(TEXT("face"), Face), 0.f, 1.f);
	TipMs = FMath::Max(Num(TEXT("tip_ms"), TipMs), 1.f);
	TeleportM = Num(TEXT("teleport_m"), TeleportM);
	WhipClips = File.Texts(Root + TEXT(".whip_clips"));
	const FString CollidersKey = Root + TEXT(".colliders");
	const int32 ColliderCount = File.ArrayNum(CollidersKey);
	for (int32 I = 0; I < ColliderCount; ++I)
	{
		const FString Key = FBSFlatJson::Key(CollidersKey, I);
		FBSClothCollider& C = Colliders.AddDefaulted_GetRef();
		C.Bone = File.TextOr(Key + TEXT(".bone"), FString());
		C.To = File.TextOr(Key + TEXT(".to"), FString());
		C.RadiusM = File.NumberOr(Key + TEXT(".radius"), C.RadiusM);
		const TCHAR* const Fields[3] = {TEXT(".only"), TEXT(".behind"), TEXT(".ahead")};
		for (int32 W = 0; W < 3; ++W)
		{
			const FString Named = File.TextOr(Key + Fields[W], FString());
			if (!Named.IsEmpty()) { C.Sheet = Named; C.Way = W == 2 ? -1 : W; }
		}
		C.TentM = File.NumberOr(Key + TEXT(".tent"), 0.f);
		C.DeepM = File.NumberOr(Key + TEXT(".deep"), C.DeepM);
	}
	const FString SheetsKey = Root + TEXT(".sheets");
	const int32 SheetCount = File.ArrayNum(SheetsKey);
	for (int32 I = 0; I < SheetCount; ++I)
	{
		const FString Key = FBSFlatJson::Key(SheetsKey, I);
		FBSClothSheet& Sheet = Sheets.AddDefaulted_GetRef();
		Sheet.Name = File.TextOr(Key + TEXT(".name"), FString());
		Sheet.Stiffness = File.Numbers(Key + TEXT(".stiffness"));
		Sheet.bClosed = File.BoolOr(Key + TEXT(".closed"), false);
		const TArray<float> Spread = File.Numbers(Key + TEXT(".spread"));
		if (Spread.Num() == 2)
		{
			Sheet.SpreadMin = Spread[0];
			Sheet.SpreadMax = Spread[1];
		}
		const int32 ChainCount = File.ArrayNum(Key + TEXT(".chains"));
		for (int32 C = 0; C < ChainCount; ++C)
		{
			const FString ChainKey = FBSFlatJson::Key(Key + TEXT(".chains"), C);
			FBSClothChain& Chain = Sheet.Chains.AddDefaulted_GetRef();
			Chain.Points = ClothPoints(File, ChainKey + TEXT(".points"));
			const FString Name = File.TextOr(ChainKey + TEXT(".name"), FString());
			for (int32 B = 1; B < Chain.Points.Num(); ++B) { Chain.Bones.Add(Name + TEXT("_") + FString::FromInt(B)); }
		}
	}
}

TArray<FString> FBSHeroClothConfig::BoneNames() const
{
	TArray<FString> Out;
	for (const FBSClothSheet& Sheet : Sheets)
	{
		for (const FBSClothChain& Chain : Sheet.Chains)
		{
			for (const FString& Bone : Chain.Bones) { Out.Add(Bone); }
		}
	}
	return Out;
}

bool FBSHeroCloth::Setup(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame, const FBSHeroClothConfig& InConfig, float InPhase)
{
	Skeleton = InSkeleton;
	Frame = InFrame;
	Config = InConfig;
	Phase = static_cast<double>(InPhase);
	Chains.Reset();
	Links.Reset();
	Capsules.Reset();
	Missing.Reset();
	X.Reset();
	SideA.Reset();
	SideB.Reset();
	SheetOf.Reset();
	bStarted = false;
	if (!Config.bEnabled)
	{
		return false;
	}
	for (int32 S = 0; S < Config.Sheets.Num(); ++S)
	{
		const FBSClothSheet& Sheet = Config.Sheets[S];
		const int32 FirstChain = Chains.Num();
		for (const FBSClothChain& Source : Sheet.Chains)
		{
			FChain Chain;
			Chain.Sheet = S;
			Chain.First = X.Num();
			for (int32 J = 0; J < Source.Bones.Num(); ++J)
			{
				FJoint Joint;
				Joint.Bone = Skeleton.Find(Source.Bones[J]);
				if (Joint.Bone < 0)
				{
					Missing.Add(Source.Bones[J]);
					continue;
				}
				// Du modèle au repos : le dernier os n'a pas d'enfant, son bout vient de la fiche
				const FVector D = Source.Points[J + 1] - Source.Points[J];
				const FBSPoseBone At = Skeleton.Global(Skeleton.Rest, Joint.Bone);
				const int32 Next = J + 1 < Source.Bones.Num() ? Skeleton.Find(Source.Bones[J + 1]) : -1;
				const FVector To = Next >= 0 ? Skeleton.Global(Skeleton.Rest, Next).Pos - At.Pos
					: Frame.Dir(FVector(-D.X, D.Z, -D.Y)) * 100.0;
				Joint.Hang = To.GetSafeNormal();
				Joint.Along = At.Rot.Inverse().Rotate(To.GetSafeNormal());
				Joint.LengthM = To.Size() / Frame.UnitsPerM;
				Joint.Spot = (At.Pos + To) * (1.0 / Frame.UnitsPerM);
				Joint.Tip = Joint.Spot;
				Joint.Stand = At.Rot;
				const int32 Springs = Sheet.Stiffness.Num();
				Joint.Stiffness = Springs > 0 ? static_cast<double>(Sheet.Stiffness[FMath::Min(J, Springs - 1)]) : 10.0;
				Chain.Joints.Add(Joint);
			}
			if (Chain.Joints.Num() > 0)
			{
				Chain.Parent = Skeleton.Parents[Chain.Joints[0].Bone];
				Chain.Stand = Skeleton.Global(Skeleton.Rest, Chain.Joints[0].Bone).Rot;
				for (int32 P = 0; P <= Chain.Joints.Num(); ++P)
				{
					X.Add(FVector::ZeroVector);
					SideA.Add(-1);
					SideB.Add(-1);
					SheetOf.Add(S);
				}
				Chains.Add(Chain);
			}
		}
		const int32 Count = Chains.Num() - FirstChain;
		// Places de la coupe, comptées depuis le milieu des attaches et ouvertes vers le bas (`fan`)
		FVector Middle = FVector::ZeroVector;
		for (int32 C = 0; C < Count; ++C) { Middle = Middle + Skeleton.Global(Skeleton.Rest, Chains[FirstChain + C].Joints[0].Bone).Pos * (1.0 / (Count * Frame.UnitsPerM)); }
		for (int32 C = 0; C < Count; ++C)
		{
			TArray<FJoint>& Joints = Chains[FirstChain + C].Joints;
			for (int32 J = 0; J < Joints.Num(); ++J)
			{
				const FVector Off = Joints[J].Spot - Middle;
				const double Open = static_cast<double>(Config.Fan) * FMath::Min(2.0 * (J + 1) / Joints.Num(), 1.0);
				Joints[J].Spot = Off + Frame.Right * (FVector::DotProduct(Off, Frame.Right) * Open);
			}
		}
		// Voisines : liens au même rang, l'écart de repos vient des points de la fiche
		for (int32 C = 0; C < (Sheet.bClosed ? Count : Count - 1) && Missing.Num() == 0; ++C)
		{
			const int32 Other = (C + 1) % Count;
			const FChain& L = Chains[FirstChain + C];
			const FChain& R = Chains[FirstChain + Other];
			for (int32 P = 1; P <= FMath::Min(L.Joints.Num(), R.Joints.Num()); ++P)
			{
				FLink Link;
				Link.A = L.First + P;
				Link.B = R.First + P;
				const double Wide = (Sheet.Chains[C].Points[P] - Sheet.Chains[Other].Points[P]).Size() * 100.0 / Frame.UnitsPerM;
				Link.MinM = Wide * static_cast<double>(Sheet.SpreadMin);
				Link.MaxM = Wide * static_cast<double>(Sheet.SpreadMax);
				Links.Add(Link);
				SideB[Link.A] = Link.B;
				SideA[Link.B] = Link.A;
			}
		}
		// Travers de l'étoffe au repos : chaque os garde sa face tournée comme la toile, sinon la doublure perce
		for (int32 C = 0; C < Count && Missing.Num() == 0; ++C)
		{
			FChain& Chain = Chains[FirstChain + C];
			for (int32 J = 0; J < Chain.Joints.Num(); ++J)
			{
				const int32 I = Chain.First + J + 1;
				const auto Tip = [this, FirstChain, Count, J](int32 Point, const FVector& Else)
				{
					for (int32 K = FirstChain; K < FirstChain + Count; ++K) { if (Chains[K].First + J + 1 == Point) { return Chains[K].Joints[J].Tip; } }
					return Else;
				};
				const FVector Mine = Chain.Joints[J].Tip;
				Chain.Joints[J].Across = Chain.Joints[J].Stand.Inverse().Rotate(Tip(SideB[I], Mine) - Tip(SideA[I], Mine));
			}
		}
		// Une chaîne sur deux : l'étoffe garde sa largeur au lieu de se ramasser en corde
		for (int32 C = 0; C + 2 < Count && Missing.Num() == 0; ++C)
		{
			const FChain& L = Chains[FirstChain + C];
			const FChain& R = Chains[FirstChain + C + 2];
			for (int32 P = 1; P <= FMath::Min(L.Joints.Num(), R.Joints.Num()); ++P)
			{
				FLink Link;
				Link.A = L.First + P;
				Link.B = R.First + P;
				const double Wide = (Sheet.Chains[C].Points[P] - Sheet.Chains[C + 2].Points[P]).Size() * 100.0 / Frame.UnitsPerM;
				Link.MinM = Wide * static_cast<double>(Sheet.SpreadMin);
				Link.MaxM = Wide * FMath::Max(1.2, static_cast<double>(Sheet.SpreadMax));
				Link.bWide = true;
				Links.Add(Link);
			}
		}
	}
	if (Missing.Num() > 0)
	{
		Chains.Reset();
		return false;
	}
	for (const FBSClothCollider& C : Config.Colliders)
	{
		FCapsule Out;
		Out.Bone = Skeleton.Find(C.Bone);
		const int32 To = Skeleton.Find(C.To);
		if (Out.Bone >= 0 && To >= 0)
		{
			const FBSPoseBone Rest = Skeleton.Global(Skeleton.Rest, Out.Bone);
			Out.B = Rest.ToLocal(Skeleton.Global(Skeleton.Rest, To).Pos);
			Out.RadiusM = static_cast<double>(C.RadiusM) * 100.0 / Frame.UnitsPerM + static_cast<double>(Config.ThicknessM);
			for (int32 S = 0; S < Config.Sheets.Num(); ++S)
			{
				if (!C.Sheet.IsEmpty() && Config.Sheets[S].Name == C.Sheet) { Out.Sheet = S; }
			}
			Out.Way = C.Way;
			Out.DeepM = static_cast<double>(C.DeepM);
			Out.TentM = FMath::Max(static_cast<double>(C.TentM), Out.RadiusM * std::sin(ClothTent));
			Capsules.Add(Out);
		}
	}
	// Une étoffe coupée au ras du corps y reste : une capsule ne la repousse jamais plus loin que sa coupe
	Clear.Reset();
	for (const FChain& Chain : Chains)
	{
		for (int32 P = 0; P <= Chain.Joints.Num(); ++P)
		{
			const FJoint& Joint = Chain.Joints[FMath::Min(P, Chain.Joints.Num() - 1)];
			const FBSPoseBone At = Skeleton.Global(Skeleton.Rest, Joint.Bone);
			const FVector Point = P < Chain.Joints.Num() ? At.Pos : At.ToParent(Joint.Along * (Joint.LengthM * Frame.UnitsPerM));
			for (const FCapsule& C : Capsules)
			{
				const FBSPoseBone Body = Skeleton.Global(Skeleton.Rest, C.Bone);
				const FVector A = Body.ToParent(C.A);
				const FVector Axis = Body.ToParent(C.B) - A;
				const double U = FMath::Clamp(FVector::DotProduct(Point - A, Axis) / FMath::Max(Axis.SizeSquared(), 1e-9), 0.0, 1.0);
				const double Cut = (Point - A - Axis * U).Size() / Frame.UnitsPerM;
				Clear.Add(FMath::Min(C.RadiusM, FMath::Max(Cut, C.RadiusM * ClothClosest)));
			}
		}
	}
	Old = V = Before = Shoved = Seen = X;
	const int32 Memory = FMath::Max(FMath::RoundToInt(Config.EchoS / static_cast<float>(StepS)), 0) + 1;
	BodyVel.Reset();
	for (int32 I = 0; I < Memory; ++I) { BodyVel.Add(FVector::ZeroVector); }
	return IsActive();
}

void FBSHeroCloth::Place(const FBSPoseBone& World, const TArray<FBSPoseBone>& Locals)
{
	for (FChain& Chain : Chains)
	{
		const FBSPoseBone At = World.Child(Skeleton.Global(Locals, Chain.Joints[0].Bone));
		Chain.AnchorA = Chain.AnchorB;
		Chain.TurnA = Chain.TurnB;
		Chain.AnchorB = At.Pos - World.Pos;
		Chain.TurnB = At.Rot;
		const FVector Along = Chain.Joints[0].Along;
		const double Lean = FVector::DotProduct(At.Rot.Rotate(Along), (World.Rot * Chain.Stand).Rotate(Along));
		Chain.Tilt = FMath::Max(std::acos(FMath::Clamp(Lean, -1.0, 1.0)) - ClothFreeTilt, 0.0);
	}
	for (FCapsule& C : Capsules)
	{
		const FBSPoseBone At = World.Child(Skeleton.Global(Locals, C.Bone));
		C.StartA = C.EndA;
		C.StartB = C.EndB;
		C.EndA = At.ToParent(C.A) - World.Pos;
		C.EndB = At.ToParent(C.B) - World.Pos;
	}
}

void FBSHeroCloth::Start(const TArray<FBSPoseBone>& Locals, const FBSClothWind& Wind)
{
	for (FChain& Chain : Chains)
	{
		Chain.AnchorA = Chain.AnchorB;
		Chain.TurnA = Chain.TurnB;
		Chain.AnchorVel = FVector::ZeroVector;
		FBSPoseQuat Turn = Chain.TurnB;
		FVector P = Chain.AnchorB;
		X[Chain.First] = P;
		for (int32 J = 0; J < Chain.Joints.Num(); ++J)
		{
			if (J > 0) { Turn = Turn * Locals[Chain.Joints[J].Bone].Rot; }
			P = P + Turn.Rotate(Chain.Joints[J].Along) * Chain.Joints[J].LengthM;
			X[Chain.First + J + 1] = P;
		}
	}
	for (FCapsule& C : Capsules)
	{
		C.StartA = C.NowA = C.EndA;
		C.StartB = C.NowB = C.EndB;
	}
	Old = X;
	for (FVector& One : V) { One = FVector::ZeroVector; }
	for (FVector& One : BodyVel) { One = FrameVel; }
	Felt = Eased = FrameVel;
	SpinStep = 0.0;
	DebtS = 0.0;
	bStarted = true;
	// La première image montre une étoffe déjà en place, pas la coupe brute du modèle qui tombe
	bWarming = true;
	for (int32 I = 0; I < ClothWarmSteps; ++I) { Step(1.0, Wind, false); }
	bWarming = false;
	Old = X;
}

FVector FBSHeroCloth::NormalAt(const FChain& Chain, int32 J) const
{
	const int32 I = Chain.First + J;
	const FVector Down = X[FMath::Min(I + 1, Chain.First + Chain.Joints.Num())] - X[I - 1];
	const int32 L = SideA[I] >= 0 ? SideA[I] : I;
	const int32 R = SideB[I] >= 0 ? SideB[I] : I;
	return FVector::CrossProduct(Down, X[R] - X[L]).GetSafeNormal();
}

FVector FBSHeroCloth::PushOut(const FVector& P, int32 I, int32 J) const
{
	FVector Out = P;
	const int32 Count = Capsules.Num();
	for (int32 K = 0; K < Count; ++K)
	{
		const FCapsule& C = Capsules[K];
		if (C.Sheet >= 0 && C.Sheet != SheetOf[I]) { continue; }
		const double Radius = FMath::Min(Clear[I * Count + K], Clear[J * Count + K]);
		const FVector Axis = C.NowB - C.NowA;
		if (C.Way != 0)
		{
			// Vu de dos (ou de face), la toile est sur le membre : elle reste de son côté, jamais au plus court
			const FVector Back = Behind * static_cast<double>(C.Way);
			const FVector From = Out - C.NowA;
			const FVector Flat = Axis - Back * FVector::DotProduct(Axis, Back);
			const FVector Spot = From - Back * FVector::DotProduct(From, Back);
			const double Wide = Flat.SizeSquared();
			const double At = Wide > 1e-9 ? FMath::Clamp(FVector::DotProduct(Spot, Flat) / Wide, 0.0, 1.0) : 0.0;
			const double Miss = (Spot - Flat * At).Size();
			if (Miss < C.TentM)
			{
				// Le rond du membre, puis la toile tendue qui en redescend
				const double Rim = Radius * std::sin(ClothTent);
				const double Rise = Miss < Rim ? std::sqrt(Radius * Radius - Miss * Miss) : Radius * std::cos(ClothTent) - (Miss - Rim) * std::tan(ClothTent);
				const double Short = FVector::DotProduct(C.NowA + Axis * At - Out, Back) + Rise;
				if (Short > 0.0 && Short < C.DeepM) { Out = Out + Back * Short; }
			}
			continue;
		}
		const double Len2 = Axis.SizeSquared();
		const double U = Len2 > 1e-9 ? FMath::Clamp(FVector::DotProduct(Out - C.NowA, Axis) / Len2, 0.0, 1.0) : 0.0;
		const FVector Away = Out - (C.NowA + Axis * U);
		const double Far = Away.Size();
		if (Far < Radius && Far > 1e-6) { Out = Out + Away * ((Radius - Far) / Far); }
	}
	return Out - P;
}

FVector FBSHeroCloth::Bound(const FChain& Chain, int32 J, const FVector& Dir) const
{
	const double Low = static_cast<double>(J + 1) / static_cast<double>(Chain.Joints.Num());
	const FVector Rest = Heading.Rotate(Chain.Joints[J].Hang);
	const double High = Chain.Joints.Num() > 1 ? static_cast<double>(J) / static_cast<double>(Chain.Joints.Num() - 1) : 1.0;
	const double Share = FMath::Lerp(static_cast<double>(Config.TopShare), 1.0, High);
	const double Breath = 1.0 - ClothBreath * Low * (0.5 + 0.5 * std::sin(ClothTwoPi * (WaveTurns - Low * 0.8)));
	FVector Out = ClothCone(Rest, Dir, FMath::DegreesToRadians(static_cast<double>(Config.MaxSwingDeg)) * Share * Breath + Chain.Tilt);
	// De côté, la borne est plus courte : la laine d'un coureur traîne derrière lui, elle ne lui fouette pas les flancs
	const double Most = std::sin(FMath::Min(FMath::DegreesToRadians(static_cast<double>(Config.MaxSideDeg)) * Share + Chain.Tilt, 1.57));
	const double Was = FVector::DotProduct(Out, Side);
	const double Mid = FVector::DotProduct(Rest, Side);
	const double Now = FMath::Clamp(Was, FMath::Max(Mid - Most, -1.0), FMath::Min(Mid + Most, 1.0));
	if (Now != Was)
	{
		const FVector Flat = Out - Side * Was;
		const double Size = Flat.Size();
		if (Size > 1e-6) { Out = Side * Now + Flat * (std::sqrt(FMath::Max(1.0 - Now * Now, 0.0)) / Size); }
	}
	return Out;
}

void FBSHeroCloth::Settle(const FChain& Chain, TArray<FVector>& P, double GroundZ, int32 Tries) const
{
	for (int32 J = 0; J < Chain.Joints.Num(); ++J)
	{
		const int32 I = Chain.First + J;
		const double Length = Chain.Joints[J].LengthM;
		FVector At = P[I + 1];
		// Sortir puis rendre la longueur peut rentrer d'un rien : on recommence jusqu'à ce que les deux tiennent
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			FVector To = At + PushOut((P[I] + At) * 0.5, I, I + 1) * 1.5;
			To = To + PushOut(To, I + 1, I + 1) * 1.02;
			To.Z = FMath::Max(To.Z, GroundZ);
			const bool bClear = (To - At).SizeSquared() < 1e-8;
			At = P[I] + (To - P[I]).GetSafeNormal() * Length;
			if (bClear) { break; }
		}
		P[I + 1] = At;
	}
}

void FBSHeroCloth::Constrain()
{
	const double Ground = FloorZ + static_cast<double>(Config.ThicknessM);
	// Ce que le corps repousse déplace l'étoffe sans la lancer : sinon chaque foulée lui donne de l'élan
	for (FVector& One : Shoved) { One = FVector::ZeroVector; }
	for (int32 Pass = 0; Pass < ClothPasses; ++Pass)
	{
		for (const FLink& L : Links)
		{
			const FVector D = X[L.B] - X[L.A];
			const double Wide = D.Size();
			const double Want = FMath::Clamp(Wide, L.MinM, L.MaxM);
			if (Wide > 1e-6 && Want != Wide)
			{
				const FVector Fix = D * (0.5 * (Wide - Want) / Wide);
				X[L.A] = X[L.A] + Fix;
				X[L.B] = X[L.B] - Fix;
			}
		}
		// Milieu entre chaînes voisines : une jambe ne passe pas entre deux os
		for (const FLink& L : Links)
		{
			if (L.bWide) { continue; }
			const FVector Fix = PushOut((X[L.A] + X[L.B]) * 0.5, L.A, L.B);
			X[L.A] = X[L.A] + Fix;
			X[L.B] = X[L.B] + Fix;
			Shoved[L.A] = Shoved[L.A] + Fix;
			Shoved[L.B] = Shoved[L.B] + Fix;
		}
		for (const FChain& Chain : Chains)
		{
			for (int32 J = 0; J < Chain.Joints.Num(); ++J)
			{
				const int32 I = Chain.First + J;
				FVector Dir = (X[I + 1] - X[I]).GetSafeNormal();
				// Un pli reste rond, jamais une charnière ; et toute la chaîne reste sous l'horizontale, pas seulement l'attache
				if (J > 0) { Dir = ClothCone((X[I] - X[I - 1]).GetSafeNormal(), Dir, ClothMaxBend); }
				X[I + 1] = X[I] + Bound(Chain, J, Dir) * Chain.Joints[J].LengthM;
			}
		}
		// Aucun point ne file plus vite que `tip_ms` ; l'attache, elle, suit toujours l'épaule
		for (const FChain& Chain : Chains)
		{
			for (int32 I = Chain.First + 1; I <= Chain.First + Chain.Joints.Num(); ++I) { X[I] = Old[I] + ClothCap(X[I] - Old[I], static_cast<double>(Config.TipMs) * StepS); }
		}
		// Le corps passe en dernier : aucun réglage ne fait entrer l'étoffe dedans
		Before = X;
		for (const FChain& Chain : Chains) { Settle(Chain, X, Ground, ClothSettles); }
		for (int32 I = 0; I < X.Num(); ++I) { Shoved[I] = Shoved[I] + (X[I] - Before[I]); }
	}
	for (int32 I = 0; I < X.Num(); ++I)
	{
		const bool bTouched = Shoved[I].SizeSquared() > 1e-10;
		const FVector Went = X[I] - Old[I] - Shoved[I] * ClothDead;
		V[I] = ClothCap(Went * (bTouched ? ClothRub / StepS : 1.0 / StepS), ClothSpeedCapMs);
	}
}

void FBSHeroCloth::Step(double U, const FBSClothWind& Wind, bool bWhip)
{
	TimeS += StepS;
	// Le héros pivote : l'étoffe tourne presque toute avec lui, le reste de l'élan l'ouvre. Entière, la force d'un virage
	// serré (près de 4 fois son poids) l'enroulerait autour de lui.
	if (SpinStep != 0.0)
	{
		const double Cos = std::cos(SpinStep), Sin = std::sin(SpinStep);
		for (FVector& One : X) { One = ClothSpin(One, Cos, Sin); }
		for (FVector& One : V) { One = ClothSpin(One, Cos, Sin); }
		for (FVector& One : BodyVel) { One = ClothSpin(One, Cos, Sin); }
		for (FChain& Chain : Chains) { Chain.AnchorVel = ClothSpin(Chain.AnchorVel, Cos, Sin); }
		Felt = ClothSpin(Felt, Cos, Sin);
		Eased = ClothSpin(Eased, Cos, Sin);
	}
	// Le héros avance par pas de 60 Hz sous un affichage libre : sa vitesse est lissée, sinon l'étoffe tremble
	Eased = Eased + (FrameVel - Eased) * (1.0 - std::exp(-StepS / ClothEaseS));
	BodyVel[VelHead] = Eased;
	VelHead = (VelHead + 1) % BodyVel.Num();
	const FVector Now = BodyVel[VelHead]; // la plus ancienne : EchoS plus tôt
	const FVector Kick = (ClothSoftCap(Felt, ClothKickCapMs) - ClothSoftCap(Now, ClothKickCapMs)) * static_cast<double>(Config.Inertia);
	Felt = Now;
	const FVector Stream = Wind.At(TimeS, Phase) - Felt;
	const FVector Air = ClothSoftCap(Stream, ClothAirCapMs);
	// La poussée de l'air croît plus vite que l'allure : une course soulève l'étoffe, un dash la couche derrière
	const double Drag = static_cast<double>(Config.Drag) * (1.0 + ClothDashDrag * FMath::Max(Stream.Size() - ClothRunMs, 0.0));
	const double AirMs = Air.Size();
	WaveTurns += StepS * (0.35 + 0.33 * AirMs);
	const double Rise = -Air.Z * static_cast<double>(Config.Billow);

	Behind = ClothMix(BehindA, BehindB, U).GetSafeNormal();
	for (FCapsule& C : Capsules)
	{
		C.NowA = ClothMix(C.StartA, C.EndA, U);
		C.NowB = ClothMix(C.StartB, C.EndB, U);
	}
	Old = X;
	// Trame : deux chaînes voisines ne partent pas chacune de leur côté
	const double Weave = 0.5 * (1.0 - std::exp(-ClothWeave * StepS));
	Before = V;
	for (const FLink& L : Links)
	{
		if (L.bWide) { continue; }
		const FVector Gap = (Before[L.B] - Before[L.A]) * Weave;
		V[L.A] = V[L.A] + Gap;
		V[L.B] = V[L.B] - Gap;
	}
	const double Hold = static_cast<double>(Config.Hold);
	FVector Middle = FVector::ZeroVector;
	const double Calm = std::exp(-(bWarming ? ClothWarmDamping : static_cast<double>(Config.Damping)) * StepS);
	const double SideLoss = 1.0 - std::exp(-static_cast<double>(Config.SideDamping) * StepS);
	for (int32 C = 0; C < Chains.Num(); ++C)
	{
		FChain& Chain = Chains[C];
		if (C == 0 || Chains[C - 1].Sheet != Chain.Sheet)
		{
			Middle = FVector::ZeroVector;
			int32 Same = 0;
			for (const FChain& One : Chains)
			{
				if (One.Sheet == Chain.Sheet) { Middle = Middle + ClothMix(One.AnchorA, One.AnchorB, U); ++Same; }
			}
			Middle = Middle * (1.0 / Same);
		}
		const FVector Anchor = ClothMix(Chain.AnchorA, Chain.AnchorB, U);
		const FVector Vel = ClothCap((Anchor - X[Chain.First]) * (1.0 / StepS), ClothSpeedCapMs);
		// Le geste s'arrête, l'étoffe continue : c'est ce qui la fait claquer
		const FVector Stop = Chain.AnchorVel - Vel;
		const bool bStops = FVector::DotProduct(Stop, Chain.AnchorVel) > 0.0;
		const FVector Crack = bWhip && bStops ? Stop * static_cast<double>(Config.Whip) : FVector::ZeroVector;
		Chain.AnchorVel = Vel;
		X[Chain.First] = Anchor;
		// Le tissu pend du héros, pas de son buste : à chaque foulée les épaules roulent, la cape n'en prend qu'une part
		const FBSPoseQuat Turn = FBSPoseQuat::Slerp(Heading * Chain.Stand, FBSPoseQuat::Slerp(Chain.TurnA, Chain.TurnB, U), static_cast<double>(Config.Follow));

		FBSPoseQuat Along = Turn;
		const int32 Count = Chain.Joints.Num();
		for (int32 J = 0; J < Count; ++J)
		{
			const FJoint& Joint = Chain.Joints[J];
			const int32 I = Chain.First + J;
			const double Low = static_cast<double>(J + 1) / static_cast<double>(Count);
			const double Light = 1.0 / FMath::Lerp(1.0, static_cast<double>(Config.HemWeight), Low * Low);
			if (J > 0) { Along = Along * Skeleton.Rest[Joint.Bone].Rot; }
			const FVector Rest = Along.Rotate(Joint.Along);
			const FVector Dir = (Old[I + 1] - Old[I]).GetSafeNormal();
			const FVector Normal = NormalAt(Chain, J + 1);
			FVector& Speed = V[I + 1];
			Speed = Speed * Calm + Kick + Crack * (Low * Low);
			// La coupe entière, face au dos du héros : le buste se tourne pour frapper, la cape ne se met pas de profil avec lui
			const FVector Cut = Hold > 0.0 ? ClothMix(Rest, (Middle + Heading.Rotate(Joint.Spot) - Old[I]).GetSafeNormal(), Hold).GetSafeNormal() : Rest;
			Speed = Speed + (Old[I] + Cut * Joint.LengthM - Old[I + 1]) * (Joint.Stiffness * StepS);
			Speed.Z -= static_cast<double>(Config.Gravity) * StepS;
			// Vagues qui descendent l'étoffe, décalées d'une chaîne à l'autre
			const double Wave = std::sin(ClothTwoPi * (WaveTurns - Low * 0.8 + 0.09 * static_cast<double>(C)) + Phase);
			const FVector Blow = Air + Normal * (Wave * Low * static_cast<double>(Config.Ripple) * AirMs);
			Speed = Speed + (Blow - Speed) * (1.0 - std::exp(-Drag * Light * StepS));
			Speed = Speed + Normal * (FVector::DotProduct(Normal, Blow - Speed) * (1.0 - std::exp(-static_cast<double>(Config.Lift) * Light * StepS)));
			// Montée et chute : l'air pris dessous écarte l'étoffe du corps
			const FVector Out = FVector(Old[I + 1].X, Old[I + 1].Y, 0.0).GetSafeNormal();
			Speed = Speed + Out * (std::abs(Rise) * Low * Light * StepS);
			Speed = Speed - Side * (FVector::DotProduct(Speed, Side) * SideLoss);
			X[I + 1] = Old[I + 1] + Speed * StepS;
			Along = FBSPoseQuat::Arc(Rest, Dir) * Along;
		}
	}
	Constrain();
}

double FBSHeroCloth::Face(const FBSPoseBone& World, double Seconds)
{
	const auto Between = [](const FVector& A, const FVector& B) { return std::atan2(A.X * B.Y - A.Y * B.X, A.X * B.X + A.Y * B.Y); };
	const auto Flat = [](const FVector& D) { return FVector(D.X, D.Y, 0.0).GetSafeNormal(); };
	const FVector Right = Flat(World.Rot.Rotate(Frame.Right));
	const FVector Bust = Flat((Chains[0].TurnB * Chains[0].Stand.Inverse()).Rotate(Frame.Right));
	const FVector Was = Side;
	const double Twist = Bust.SizeSquared() > 0.5 ? Between(Right, Bust) : 0.0;
	// La garde du héros, elle, reste de travers : la coupe suit la pose moyenne du buste, pas chacune de ses torsions
	const double Miss = std::atan2(std::sin(Twist - Stance), std::cos(Twist - Stance));
	Stance += bStarted ? Miss * (1.0 - std::exp(-ClothStance * Seconds)) : Miss;
	const double Home = Stance * static_cast<double>(Config.Hold);
	// L'écart à cette pose se referme, puis le buste reprend ce qui dépasse
	double Off = bStarted ? Home + (Between(Right, Was) - Home) * std::exp(-ClothRecentre * Seconds) : Home;
	const double Lead = std::atan2(std::sin(Twist - Off), std::cos(Twist - Off));
	const double Free = FMath::DegreesToRadians(static_cast<double>(Config.FreeYawDeg));
	const double Pull = Lead - FMath::Clamp(Lead, -Free, Free);
	Off += bStarted ? FMath::Clamp(Pull, -static_cast<double>(Config.SpinRads) * Seconds, static_cast<double>(Config.SpinRads) * Seconds) : Pull;
	Side = ClothSpin(Right, std::cos(Off), std::sin(Off));
	Heading = FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, 1.0), Off) * World.Rot;
	BehindA = BehindB;
	BehindB = (Chains[0].TurnB * Chains[0].Stand.Inverse()).Rotate(Frame.Forward) * -1.0;
	return bStarted ? Between(Was, Side) : 0.0;
}

void FBSHeroCloth::Tick(float Dt, const FBSPoseBone& World, const FBSClothWind& Wind, bool bWhip, bool bGrounded, TArray<FBSPoseBone>& Locals)
{
	if (!IsActive() || Locals.Num() != Skeleton.Num())
	{
		return;
	}
	const FVector Moved = World.Pos - LastPos;
	const double WaitS = FMath::Max(static_cast<double>(Dt), 0.0);
	const double FrameS = FMath::Min(WaitS, ClothMaxFrameS);
	const bool bFar = Moved.Size() > static_cast<double>(Config.TeleportM);
	// Réapparition, relève, retour à l'écran : pas d'étoffe tirée à travers l'arène, elle repart déjà en place
	const bool bFresh = !bStarted || bFar || WaitS > ClothMaxFrameS * 3.0;
	const bool bWalked = bStarted && WaitS > 0.0 && Moved.Size() < ClothSpeedCapMs * WaitS;
	FrameVel = bWalked || !bFresh ? Moved * (1.0 / FMath::Max(bFresh ? WaitS : FrameS, 1e-6)) : FVector::ZeroVector;

	Place(World, Locals);
	const bool bWasStarted = bStarted;
	// Repartie de zéro, l'étoffe prend tout de suite la garde du héros : sinon une cape large se met en place sous les yeux du joueur
	bStarted = bStarted && !bFresh;
	const double Turned = Face(World, bFresh ? 1.0 : FrameS);
	LastPos = World.Pos;
	// Le repère suit le héros ; en l'air, le sol reste où il était
	FloorZ = bGrounded || !bWasStarted ? 0.0 : FMath::Min(FloorZ - Moved.Z, 0.0);
	if (bFresh)
	{
		Start(Locals, Wind);
		Write(1.0, 0.0, World, Locals);
		return;
	}
	if (FrameS <= 0.0)
	{
		Write(1.0, 0.0, World, Locals);
		return;
	}
	SpinStep = Turned * (std::abs(Turned) > ClothSnapTurn ? 1.0 : static_cast<double>(Config.TurnShare)) * StepS / FrameS;
	const double From = -DebtS;
	DebtS += FrameS;
	int32 Done = 0;
	while (DebtS >= StepS)
	{
		++Done;
		DebtS -= StepS;
		Step(FMath::Clamp((From + StepS * Done) / FrameS, 0.0, 1.0), Wind, bWhip);
	}
	Write(DebtS / StepS, std::abs(Turned) > ClothSnapTurn ? 0.0 : static_cast<double>(Config.TipMs) * FrameS, World, Locals);
}

FBSPoseQuat FBSHeroCloth::Faced(const FBSPoseQuat& Turned, const FJoint& Joint, int32 I, const FVector& Down) const
{
	const FVector Across = Seen[SideB[I] < 0 ? I : SideB[I]] - Seen[SideA[I] < 0 ? I : SideA[I]];
	const FVector Rest = Turned.Rotate(Joint.Across);
	const FVector Now = Across - Down * FVector::DotProduct(Across, Down);
	const FVector Was = Rest - Down * FVector::DotProduct(Rest, Down);
	const double Wide = Joint.Across.Size();
	if (Wide < 1e-6 || Now.Size() < 1e-6 || Was.Size() < 1e-6)
	{
		return Turned;
	}
	const double Angle = std::atan2(FVector::DotProduct(FVector::CrossProduct(Was, Now), Down), FVector::DotProduct(Was, Now));
	// Voisines ramassées en corde ou étoffe à l'envers : le travers ne dit plus rien, l'os garde sa face sans à-coup
	const double Told = FMath::Clamp(FMath::Min(Now.Size(), Was.Size()) / Wide * 3.0 - 0.3, 0.0, 1.0);
	const double Sure = FMath::Clamp((static_cast<double>(UE_PI) - std::abs(Angle)) * 1.2, 0.0, 1.0);
	return FBSPoseQuat::AroundAxis(Down, Angle * Told * Sure * static_cast<double>(Config.Face)) * Turned;
}

void FBSHeroCloth::Write(double Blend, double ReachM, const FBSPoseBone& World, TArray<FBSPoseBone>& Locals)
{
	Before = Seen;
	Behind = BehindB;
	for (FCapsule& C : Capsules)
	{
		C.NowA = C.EndA;
		C.NowB = C.EndB;
	}
	for (const FChain& Chain : Chains)
	{
		// Entre deux pas, le corps montré a de l'avance sur l'étoffe : elle est reposée à son attache et sortie de ce corps-là
		// Un geste coupé net ne fait pas sauter la pointe d'une image à l'autre : elle le rattrape, sans traverser le corps
		for (int32 Try = 0; Try <= ClothTries; ++Try)
		{
			const double Share = 1.0 - static_cast<double>(Try) / static_cast<double>(ClothTries);
			double Farthest = 0.0;
			Seen[Chain.First] = Chain.AnchorB;
			for (int32 J = 0; J < Chain.Joints.Num(); ++J)
			{
				const int32 I = Chain.First + J;
				const FVector Goal = (ClothMix(Old[I + 1], X[I + 1], Blend) - ClothMix(Old[I], X[I], Blend)).GetSafeNormal();
				const FVector Near = (Before[I + 1] - Seen[I]).GetSafeNormal();
				Seen[I + 1] = Seen[I] + (Try == 0 ? Goal : ClothMix(Near, Goal, Share).GetSafeNormal()) * Chain.Joints[J].LengthM;
			}
			Settle(Chain, Seen, FloorZ + static_cast<double>(Config.ThicknessM), ClothShownSettles);
			for (int32 J = 1; J <= Chain.Joints.Num(); ++J) { Farthest = FMath::Max(Farthest, (Seen[Chain.First + J] - Before[Chain.First + J]).Size()); }
			if (ReachM <= 0.0 || Farthest <= ReachM) { break; }
		}
	}
	for (const FChain& Chain : Chains)
	{
		FBSPoseBone Parent = Chain.Parent < 0 ? World : World.Child(Skeleton.Global(Locals, Chain.Parent));
		for (int32 J = 0; J < Chain.Joints.Num(); ++J)
		{
			const FJoint& Joint = Chain.Joints[J];
			const FVector To = Seen[Chain.First + J + 1] - Seen[Chain.First + J];
			const FBSPoseBone At = Parent.Child(Locals[Joint.Bone]);
			FBSPoseQuat Turned = FBSPoseQuat::Arc(At.Rot.Rotate(Joint.Along), To.GetSafeNormal()) * At.Rot;
			if (Config.Hold > 0.f)
			{
				// Les plis regardent derrière le héros : plus bas on est, moins ils suivent la torsion du buste
				const FBSPoseQuat Flat = Heading * Joint.Stand;
				const double Low = static_cast<double>(J + 1) / static_cast<double>(Chain.Joints.Num());
				Turned = FBSPoseQuat::Slerp(Turned, FBSPoseQuat::Arc(Flat.Rotate(Joint.Along), To.GetSafeNormal()) * Flat, static_cast<double>(Config.Hold) * FMath::Min(0.5 + Low, 1.0));
			}
			if (Config.Face > 0.f) { Turned = Faced(Turned, Joint, Chain.First + J + 1, To.GetSafeNormal()); }
			Locals[Joint.Bone].Rot = (Parent.Rot.Inverse() * Turned).Normalized();
			Parent = Parent.Child(Locals[Joint.Bone]);
		}
	}
}

TArray<FVector> FBSHeroCloth::Points() const
{
	TArray<FVector> Out;
	for (const FVector& P : Seen) { Out.Add(P + LastPos); }
	return Out;
}

double FBSHeroCloth::DeepestM() const
{
	double Worst = 0.0;
	for (const FChain& Chain : Chains)
	{
		// Le premier point sous l'attache peut toucher : il est cousu au corps
		for (int32 P = 2; P <= Chain.Joints.Num(); ++P) { Worst = FMath::Max(Worst, PushOut(Seen[Chain.First + P], Chain.First + P, Chain.First + P).Size()); }
	}
	return Worst;
}
