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
	/** Part de vitesse gardée par un point qui frotte le corps ou le sol. */
	constexpr double ClothRub = 0.9;
	/** Part d'une poussée du corps qui ne devient pas de la vitesse. */
	constexpr double ClothDead = 0.85;

	/** Pli le plus fort entre deux os qui se suivent (radians). */
	constexpr double ClothMaxBend = 0.6;
	/** Montée la plus forte d'un os au-dessus de l'horizontale (sinus). */
	constexpr double ClothMaxRise = 0.3;
	/** Un dash lance l'étoffe à peine plus fort qu'une course : au-delà elle ferait le tour du héros. */
	constexpr double ClothKickCapMs = 9.0;
	/** Une capsule garde au moins cette part de son rayon. */
	constexpr double ClothClosest = 0.6;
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
	}
	const FString SheetsKey = Root + TEXT(".sheets");
	const int32 SheetCount = File.ArrayNum(SheetsKey);
	for (int32 I = 0; I < SheetCount; ++I)
	{
		const FString Key = FBSFlatJson::Key(SheetsKey, I);
		FBSClothSheet& Sheet = Sheets.AddDefaulted_GetRef();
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
				Joint.Along = At.Rot.Inverse().Rotate(To.GetSafeNormal());
				Joint.LengthM = To.Size() / Frame.UnitsPerM;
				const int32 Springs = Sheet.Stiffness.Num();
				Joint.Stiffness = Springs > 0 ? static_cast<double>(Sheet.Stiffness[FMath::Min(J, Springs - 1)]) : 10.0;
				Chain.Joints.Add(Joint);
			}
			if (Chain.Joints.Num() > 0)
			{
				Chain.Parent = Skeleton.Parents[Chain.Joints[0].Bone];
				for (int32 P = 0; P <= Chain.Joints.Num(); ++P)
				{
					X.Add(FVector::ZeroVector);
					SideA.Add(-1);
					SideB.Add(-1);
				}
				Chains.Add(Chain);
			}
		}
		// Voisines : liens au même rang, l'écart de repos vient des points de la fiche
		const int32 Count = Chains.Num() - FirstChain;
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
				Link.MaxM = Wide * 1.2;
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
	Old = X;
	V = X;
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

void FBSHeroCloth::Start(const TArray<FBSPoseBone>& Locals)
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
	for (FVector& One : BodyVel) { One = FVector::ZeroVector; }
	Felt = Eased = FVector::ZeroVector;
	DebtS = 0.0;
	bStarted = true;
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
		const double Radius = FMath::Min(Clear[I * Count + K], Clear[J * Count + K]);
		const FVector Axis = C.NowB - C.NowA;
		const double Len2 = Axis.SizeSquared();
		const double U = Len2 > 1e-9 ? FMath::Clamp(FVector::DotProduct(Out - C.NowA, Axis) / Len2, 0.0, 1.0) : 0.0;
		const FVector Away = Out - (C.NowA + Axis * U);
		const double Far = Away.Size();
		if (Far < Radius && Far > 1e-6) { Out = Out + Away * ((Radius - Far) / Far); }
	}
	return Out - P;
}

void FBSHeroCloth::Constrain(const TArray<FBSPoseQuat>& Turns)
{
	const double Ground = FloorZ + static_cast<double>(Config.ThicknessM);
	const double MaxSwing = FMath::DegreesToRadians(static_cast<double>(Config.MaxSwingDeg));
	// Ce que le corps repousse déplace l'étoffe sans la lancer : sinon chaque foulée lui donne de l'élan
	TArray<FVector> Shoved;
	for (int32 I = 0; I < X.Num(); ++I) { Shoved.Add(FVector::ZeroVector); }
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
		for (int32 C = 0; C < Chains.Num(); ++C)
		{
			const FChain& Chain = Chains[C];
			for (int32 J = 0; J < Chain.Joints.Num(); ++J)
			{
				const int32 I = Chain.First + J;
				FVector& P = X[I + 1];
				FVector Dir = (P - X[I]).GetSafeNormal();
				// L'attache ne se retourne pas par-dessus l'épaule ; plus bas, un pli reste un pli rond, jamais une charnière
				const FVector From = J == 0 ? Turns[C].Rotate(Chain.Joints[0].Along) : (X[I] - X[I - 1]).GetSafeNormal();
				const double Most = J == 0 ? MaxSwing : ClothMaxBend;
				const double Angle = std::acos(FMath::Clamp(FVector::DotProduct(From, Dir), -1.0, 1.0));
				if (Angle > Most) { Dir = FBSPoseQuat::Slerp(FBSPoseQuat(), FBSPoseQuat::Arc(From, Dir), Most / Angle).Rotate(From); }
				// Buste qui plonge ou qui roule : l'étoffe flotte derrière, elle ne se dresse pas comme une crête
				if (Dir.Z > ClothMaxRise)
				{
					const double Flat = std::sqrt(FMath::Max(Dir.X * Dir.X + Dir.Y * Dir.Y, 1e-9));
					const double Wide = std::sqrt(1.0 - ClothMaxRise * ClothMaxRise) / Flat;
					Dir = FVector(Dir.X * Wide, Dir.Y * Wide, ClothMaxRise);
				}
				P = X[I] + Dir * Chain.Joints[J].LengthM;
				// Le corps passe en dernier : aucun réglage ne fait entrer l'étoffe dedans
				const FVector Free = P;
				P = P + PushOut((X[I] + P) * 0.5, I, I + 1) * 1.5;
				P = P + PushOut(P, I + 1, I + 1);
				P.Z = FMath::Max(P.Z, Ground);
				Shoved[I + 1] = Shoved[I + 1] + (P - Free);
				P = X[I] + (P - X[I]).GetSafeNormal() * Chain.Joints[J].LengthM;
			}
		}
	}
	for (int32 I = 0; I < X.Num(); ++I)
	{
		const bool bTouched = Shoved[I].SizeSquared() > 0.0;
		const FVector Went = X[I] - Old[I] - Shoved[I] * ClothDead;
		V[I] = ClothCap(Went * (bTouched ? ClothRub / StepS : 1.0 / StepS), ClothSpeedCapMs);
	}
}

void FBSHeroCloth::Step(double U, const FBSClothWind& Wind, bool bWhip)
{
	TimeS += StepS;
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

	for (FCapsule& C : Capsules)
	{
		C.NowA = ClothMix(C.StartA, C.EndA, U);
		C.NowB = ClothMix(C.StartB, C.EndB, U);
	}
	Old = X;
	// Trame : deux chaînes voisines ne partent pas chacune de leur côté
	const double Weave = 0.5 * (1.0 - std::exp(-ClothWeave * StepS));
	const TArray<FVector> Before = V;
	for (const FLink& L : Links)
	{
		if (L.bWide) { continue; }
		const FVector Gap = (Before[L.B] - Before[L.A]) * Weave;
		V[L.A] = V[L.A] + Gap;
		V[L.B] = V[L.B] - Gap;
	}
	TArray<FBSPoseQuat> Turns;
	const double Calm = std::exp(-static_cast<double>(Config.Damping) * StepS);
	for (int32 C = 0; C < Chains.Num(); ++C)
	{
		FChain& Chain = Chains[C];
		const FVector Anchor = ClothMix(Chain.AnchorA, Chain.AnchorB, U);
		const FVector Vel = ClothCap((Anchor - X[Chain.First]) * (1.0 / StepS), ClothSpeedCapMs);
		// Le geste s'arrête, l'étoffe continue : c'est ce qui la fait claquer
		const FVector Stop = Chain.AnchorVel - Vel;
		const bool bStops = FVector::DotProduct(Stop, Chain.AnchorVel) > 0.0;
		const FVector Crack = bWhip && bStops ? Stop * static_cast<double>(Config.Whip) : FVector::ZeroVector;
		Chain.AnchorVel = Vel;
		const FBSPoseQuat Turn = FBSPoseQuat::Slerp(Chain.TurnA, Chain.TurnB, U);
		Turns.Add(Turn);
		X[Chain.First] = Anchor;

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
			Speed = Speed + (Old[I] + Rest * Joint.LengthM - Old[I + 1]) * (Joint.Stiffness * StepS);
			Speed.Z -= static_cast<double>(Config.Gravity) * StepS;
			// Vagues qui descendent l'étoffe, décalées d'une chaîne à l'autre
			const double Wave = std::sin(ClothTwoPi * (WaveTurns - Low * 0.8 + 0.09 * static_cast<double>(C)) + Phase);
			const FVector Blow = Air + Normal * (Wave * Low * static_cast<double>(Config.Ripple) * AirMs);
			Speed = Speed + (Blow - Speed) * (1.0 - std::exp(-Drag * Light * StepS));
			Speed = Speed + Normal * (FVector::DotProduct(Normal, Blow - Speed) * (1.0 - std::exp(-static_cast<double>(Config.Lift) * Light * StepS)));
			// Montée et chute : l'air pris dessous écarte l'étoffe du corps
			const FVector Out = FVector(Old[I + 1].X, Old[I + 1].Y, 0.0).GetSafeNormal();
			Speed = Speed + Out * (std::abs(Rise) * Low * Light * StepS);
			X[I + 1] = Old[I + 1] + Speed * StepS;
			Along = FBSPoseQuat::Arc(Rest, Dir) * Along;
		}
	}
	Constrain(Turns);
}

void FBSHeroCloth::Tick(float Dt, const FBSPoseBone& World, const FBSClothWind& Wind, bool bWhip, TArray<FBSPoseBone>& Locals)
{
	if (!IsActive() || Locals.Num() != Skeleton.Num())
	{
		return;
	}
	const FVector Moved = World.Pos - LastPos;
	if (bStarted && Moved.Size() > static_cast<double>(Config.TeleportM))
	{
		bStarted = false; // réapparition, relève : pas d'étoffe tirée à travers l'arène
	}
	Place(World, Locals);
	LastPos = World.Pos;
	if (!bStarted)
	{
		FloorZ = 0.0;
		Start(Locals);
		return;
	}
	const double FrameS = FMath::Clamp(static_cast<double>(Dt), 0.0, ClothMaxFrameS);
	if (FrameS <= 0.0)
	{
		Write(1.0, World, Locals);
		return;
	}
	// Le repère suit le héros ; son sol reste où il était tant qu'il est en l'air
	FrameVel = Moved / FrameS;
	FloorZ = std::abs(FrameVel.Z) < 0.15 ? 0.0 : FMath::Min(FloorZ - Moved.Z, 0.0);
	const double From = -DebtS;
	DebtS += FrameS;
	int32 Done = 0;
	while (DebtS >= StepS)
	{
		++Done;
		DebtS -= StepS;
		Step(FMath::Clamp((From + StepS * Done) / FrameS, 0.0, 1.0), Wind, bWhip);
	}
	Write(DebtS / StepS, World, Locals);
}

void FBSHeroCloth::Write(double Blend, const FBSPoseBone& World, TArray<FBSPoseBone>& Locals) const
{
	for (const FChain& Chain : Chains)
	{
		FBSPoseBone Parent = Chain.Parent < 0 ? World : World.Child(Skeleton.Global(Locals, Chain.Parent));
		for (int32 J = 0; J < Chain.Joints.Num(); ++J)
		{
			const FJoint& Joint = Chain.Joints[J];
			const int32 I = Chain.First + J;
			const FVector To = ClothMix(Old[I + 1], X[I + 1], Blend) - ClothMix(Old[I], X[I], Blend);
			const FBSPoseBone At = Parent.Child(Locals[Joint.Bone]);
			const FBSPoseQuat Turned = FBSPoseQuat::Arc(At.Rot.Rotate(Joint.Along), To.GetSafeNormal()) * At.Rot;
			Locals[Joint.Bone].Rot = (Parent.Rot.Inverse() * Turned).Normalized();
			Parent = Parent.Child(Locals[Joint.Bone]);
		}
	}
}

TArray<FVector> FBSHeroCloth::Points() const
{
	TArray<FVector> Out;
	for (const FVector& P : X) { Out.Add(P + LastPos); }
	return Out;
}

double FBSHeroCloth::DeepestM() const
{
	double Worst = 0.0;
	for (const FChain& Chain : Chains)
	{
		// Le premier point sous l'attache peut toucher : il est cousu au corps
		for (int32 P = 2; P <= Chain.Joints.Num(); ++P) { Worst = FMath::Max(Worst, PushOut(X[Chain.First + P], Chain.First + P, Chain.First + P).Size()); }
	}
	return Worst;
}
