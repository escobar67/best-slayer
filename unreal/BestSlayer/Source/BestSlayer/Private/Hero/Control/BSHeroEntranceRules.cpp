#include "Hero/Control/BSHeroEntranceRules.h"

namespace
{
	const TCHAR* const EntrancePhaseNames[4] = {TEXT("arrival"), TEXT("death"), TEXT("respawn"), TEXT("revive")};
	const TCHAR* const EntranceFieldNames[static_cast<int32>(EBSHeroTrack::Num)] = {TEXT("up"), TEXT("back"), TEXT("spread"),
		TEXT("drop"), TEXT("yaw"), TEXT("elev"), TEXT("dist"), TEXT("fov"), TEXT("aim_up"), TEXT("aim_fwd"), TEXT("aim_side"),
		TEXT("follow"), TEXT("roll")};
	constexpr int32 EntranceMaxPoseDepth = 8;

	FVector EntranceVec(const FBSFlatJson& Json, const FString& Prefix, const FVector& Default)
	{
		const TArray<float> N = Json.Numbers(Prefix);
		return N.Num() >= 3 ? FVector(N[0], N[1], N[2]) : Default;
	}

	/** Axe d'une opération « turn » dans le repère du corps (x droite, y haut, z devant), angles directs autour de l'axe. */
	FVector EntranceTurnAxis(const FString& Name)
	{
		if (Name == TEXT("roll"))
		{
			return FVector(0.0, 0.0, 1.0);
		}
		return Name == TEXT("yaw") ? FVector(0.0, 1.0, 0.0) : FVector(1.0, 0.0, 0.0);
	}
}

void FBSHeroTrackKey::Set(EBSHeroTrack Field, float Value)
{
	Fields |= 1u << static_cast<uint32>(Field);
	Values[static_cast<int32>(Field)] = Value;
}

float FBSHeroPhaseData::DurationS() const
{
	float Last = 0.f;
	for (const FBSHeroPoseKey& K : Keys)
	{
		Last = FMath::Max(Last, K.T);
	}
	return FMath::Max(Last, 0.1f);
}

float FBSHeroEntranceRules::Curve(EBSHeroEase Ease, float U)
{
	U = FMath::Clamp(U, 0.f, 1.f);
	const float Left = 1.f - U;
	switch (Ease)
	{
	case EBSHeroEase::In: return U * U;
	case EBSHeroEase::Out: return 1.f - Left * Left;
	case EBSHeroEase::InOut: return U * U * (3.f - 2.f * U);
	case EBSHeroEase::Snap: return 1.f - Left * Left * Left * Left;
	default: return U;
	}
}

EBSHeroEase FBSHeroEntranceRules::EaseOf(const FString& Name, EBSHeroEase Default)
{
	if (Name.IsEmpty()) { return Default; }
	if (Name == TEXT("in")) { return EBSHeroEase::In; }
	if (Name == TEXT("out")) { return EBSHeroEase::Out; }
	if (Name == TEXT("inout")) { return EBSHeroEase::InOut; }
	if (Name == TEXT("snap")) { return EBSHeroEase::Snap; }
	return EBSHeroEase::Linear;
}

const TCHAR* FBSHeroEntranceRules::PhaseName(EBSHeroPhase Phase)
{
	return Phase == EBSHeroPhase::None ? TEXT("") : EntrancePhaseNames[static_cast<int32>(Phase)];
}

float FBSHeroEntranceRules::Track(const TArray<FBSHeroTrackKey>& Keys, float T, EBSHeroTrack Field, float Default)
{
	const FBSHeroTrackKey* Prev = nullptr;
	for (const FBSHeroTrackKey& K : Keys)
	{
		if (!K.Has(Field))
		{
			continue;
		}
		if (T <= K.T)
		{
			if (!Prev)
			{
				return K.Get(Field);
			}
			const float U = (T - Prev->T) / FMath::Max(K.T - Prev->T, 0.0001f);
			return FMath::Lerp(Prev->Get(Field), K.Get(Field), Curve(K.Ease, U));
		}
		Prev = &K;
	}
	return Prev ? Prev->Get(Field) : Default;
}

TArray<FBSHeroTrackKey> FBSHeroEntranceRules::ReadTrack(const FBSFlatJson& Json, const FString& Prefix)
{
	TArray<FBSHeroTrackKey> Out;
	const int32 Count = Json.ArrayNum(Prefix);
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Key = FBSFlatJson::Key(Prefix, I);
		FBSHeroTrackKey& K = Out.AddDefaulted_GetRef();
		K.T = Json.NumberOr(FBSFlatJson::Key(Key, FString(TEXT("t"))), 0.f);
		K.Ease = EaseOf(Json.TextOr(FBSFlatJson::Key(Key, FString(TEXT("ease"))), FString()), EBSHeroEase::Linear);
		for (int32 F = 0; F < static_cast<int32>(EBSHeroTrack::Num); ++F)
		{
			float Value = 0.f;
			if (Json.Number(FBSFlatJson::Key(Key, FString(EntranceFieldNames[F])), Value))
			{
				K.Set(static_cast<EBSHeroTrack>(F), Value);
			}
		}
	}
	return Out;
}

FBSFlatJson FBSHeroEntranceRules::Sub(const FBSFlatJson& Json, const FString& Prefix)
{
	const FString Dot = Prefix + TEXT(".");
	FBSFlatJson Out;
	for (const FBSFlatJson::FEntry& E : Json.Entries)
	{
		if (E.Key.StartsWith(Dot))
		{
			FBSFlatJson::FEntry Short = E;
			Short.Key = E.Key.Mid(Dot.Len(), E.Key.Len() - Dot.Len());
			Out.Entries.Add(Short);
		}
	}
	return Out;
}

FBSHeroEntranceRules::FSegment FBSHeroEntranceRules::Segment(const TArray<FBSHeroPoseKey>& Keys, float T)
{
	FSegment Out;
	for (int32 I = 0; I < Keys.Num(); ++I)
	{
		if (T <= Keys[I].T)
		{
			Out.Index = I;
			if (I > 0)
			{
				Out.Raw = (T - Keys[I - 1].T) / FMath::Max(Keys[I].T - Keys[I - 1].T, 0.0001f);
				Out.U = Curve(Keys[I].Ease, Out.Raw);
			}
			return Out;
		}
	}
	Out.Index = Keys.Num() - 1;
	return Out;
}

int32 FBSHeroEntranceConfig::FindPose(const FString& Name) const
{
	for (int32 I = 0; I < Poses.Num(); ++I)
	{
		if (Poses[I].Name == Name)
		{
			return I;
		}
	}
	return -1;
}

int32 FBSHeroEntranceConfig::ReadPose(const FBSFlatJson& Json, const FString& Key, int32 Depth)
{
	FString Named;
	if (Json.Text(Key, Named))
	{
		if (Named == TEXT("rest"))
		{
			return -1;
		}
		const int32 Known = FindPose(Named);
		const FString Source = FString(TEXT("poses.")) + Named;
		if (Known >= 0 || Depth >= EntranceMaxPoseDepth || !(Json.HasObject(Source) || Json.Has(Source)))
		{
			return Known;
		}
		FBSHeroPoseSpec Spec;
		Spec.Name = Named;
		const int32 Index = Poses.Num();
		Poses.Add(Spec);
		FillPose(Json, Source, Index, Depth + 1);
		return Index;
	}
	if (!Json.HasObject(Key) || Depth >= EntranceMaxPoseDepth)
	{
		return -1;
	}
	const int32 Index = Poses.Num();
	Poses.Add(FBSHeroPoseSpec());
	FillPose(Json, Key, Index, Depth + 1);
	return Index;
}

void FBSHeroEntranceConfig::FillPose(const FBSFlatJson& Json, const FString& Key, int32 Index, int32 Depth)
{
	const auto At = [&Key](const TCHAR* Field) { return FBSFlatJson::Key(Key, FString(Field)); };
	FString Clip;
	if (Json.Text(At(TEXT("clip")), Clip))
	{
		Poses[Index].Clip = Clip;
		Poses[Index].At = Json.NumberOr(At(TEXT("at")), 0.f);
		Poses[Index].bInPlace = Json.BoolOr(At(TEXT("in_place")), false);
		return;
	}
	if (Json.Text(At(TEXT("proc")), Clip))
	{
		// Clips fabriqués du Fantassin : « proc/x » dans Godot, « proc__x » une fois exporté
		Poses[Index].Clip = FString(TEXT("proc__")) + Clip;
		return;
	}
	const int32 Base = ReadPose(Json, Json.Has(Key) ? Key : At(TEXT("base")), Depth);
	Poses[Index].Base = Base == Index ? -1 : Base;
	const FString Ops = At(TEXT("ops"));
	const int32 Count = Json.ArrayNum(Ops);
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Op = FBSFlatJson::Key(Ops, I);
		const auto Of = [&Op](const TCHAR* Field) { return FBSFlatJson::Key(Op, FString(Field)); };
		const FString Kind = Json.TextOr(Of(TEXT("op")), FString());
		FBSHeroPoseOp Out;
		if (Kind == TEXT("hips"))
		{
			Out.Kind = FBSHeroPoseOp::EKind::Hips;
			Out.Bone = Json.TextOr(Of(TEXT("bone")), TEXT("Hips"));
			Out.Vec = FVector(Json.NumberOr(Of(TEXT("side")), 0.f), Json.NumberOr(Of(TEXT("up")), 0.f), Json.NumberOr(Of(TEXT("forward")), 0.f));
		}
		else if (Kind == TEXT("turn"))
		{
			Out.Kind = FBSHeroPoseOp::EKind::Turn;
			Out.Bone = Json.TextOr(Of(TEXT("bone")), FString());
			Out.Axis = EntranceTurnAxis(Json.TextOr(Of(TEXT("axis")), TEXT("pitch")));
			Out.Deg = Json.NumberOr(Of(TEXT("deg")), 0.f);
		}
		else if (Kind == TEXT("limb"))
		{
			Out.Kind = FBSHeroPoseOp::EKind::Limb;
			Out.Bone = Json.TextOr(Of(TEXT("root")), FString());
			Out.Mid = Json.TextOr(Of(TEXT("mid")), FString());
			Out.End = Json.TextOr(Of(TEXT("end")), FString());
			Out.From = Json.TextOr(Of(TEXT("from")), FString());
			Out.Vec = EntranceVec(Json, Of(TEXT("target")), FVector::ZeroVector);
			Out.Pole = EntranceVec(Json, Of(TEXT("pole")), FVector(0.0, 0.0, 1.0));
		}
		else if (Kind == TEXT("aim"))
		{
			Out.Kind = FBSHeroPoseOp::EKind::Aim;
			Out.Bone = Json.TextOr(Of(TEXT("bone")), FString());
			Out.End = Json.TextOr(Of(TEXT("child")), FString());
			Out.Vec = EntranceVec(Json, Of(TEXT("dir")), FVector(0.0, 0.0, 1.0));
		}
		else
		{
			continue;
		}
		Poses[Index].Ops.Add(Out);
	}
}

FBSHeroPhaseData FBSHeroEntranceConfig::ReadPhase(const FBSFlatJson& Json, const FString& Name)
{
	const auto At = [&Name](const TCHAR* Field) { return FBSFlatJson::Key(Name, FString(Field)); };
	FBSHeroPhaseData Out;
	const int32 KeyCount = Json.ArrayNum(At(TEXT("keys")));
	for (int32 I = 0; I < KeyCount; ++I)
	{
		const FString Key = FBSFlatJson::Key(At(TEXT("keys")), I);
		const auto Of = [&Key](const TCHAR* Field) { return FBSFlatJson::Key(Key, FString(Field)); };
		FBSHeroPoseKey K;
		K.T = Json.NumberOr(Of(TEXT("t")), 0.f);
		K.Ease = FBSHeroEntranceRules::EaseOf(Json.TextOr(Of(TEXT("ease")), FString()), EBSHeroEase::InOut);
		K.Clip = Json.TextOr(Of(TEXT("clip")), FString());
		K.From = Json.NumberOr(Of(TEXT("from")), 0.f);
		K.To = Json.NumberOr(Of(TEXT("to")), 1.f);
		K.BlendS = Json.NumberOr(Of(TEXT("blend")), 0.f);
		K.bInPlace = Json.BoolOr(Of(TEXT("in_place")), false);
		if (K.Clip.IsEmpty())
		{
			K.Pose = ReadPose(Json, Of(TEXT("pose")), 0);
		}
		Out.Keys.Add(K);
	}
	Out.Offset = FBSHeroEntranceRules::ReadTrack(Json, At(TEXT("offset")));
	Out.Walls = FBSHeroEntranceRules::ReadTrack(Json, At(TEXT("walls")));
	const int32 FxCount = Json.ArrayNum(At(TEXT("fx")));
	for (int32 I = 0; I < FxCount; ++I)
	{
		const FString Key = FBSFlatJson::Key(At(TEXT("fx")), I);
		FBSHeroPhaseFx Fx;
		Fx.At = Json.NumberOr(FBSFlatJson::Key(Key, FString(TEXT("at"))), 0.f);
		Fx.Kind = Json.TextOr(FBSFlatJson::Key(Key, FString(TEXT("kind"))), FString());
		Out.Fx.Add(Fx);
	}
	Out.LockS = Json.NumberOr(At(TEXT("lock_s")), 0.f);
	Out.CancelFrom = Json.NumberOr(At(TEXT("cancel_from")), -1.f);
	Out.BlendInS = Json.NumberOr(At(TEXT("blend_in")), 0.1f);
	return Out;
}

void FBSHeroEntranceConfig::UsePack(const FBSFlatJson& Hero)
{
	const FBSFlatJson Json = FBSHeroEntranceRules::Sub(Hero, TEXT("entrance"));
	for (int32 I = 0; I < 4; ++I)
	{
		FBSHeroPhaseData Own = ReadPhase(Json, FString(TEXT("pack.")) + EntrancePhaseNames[I]);
		if (Own.IsValid()) { Phases[I] = MoveTemp(Own); }
	}
}

bool FBSHeroEntranceConfig::Load(const FBSFlatJson& Hero)
{
	*this = FBSHeroEntranceConfig();
	const FBSFlatJson Json = FBSHeroEntranceRules::Sub(Hero, TEXT("entrance"));
	if (Json.Entries.Num() == 0)
	{
		return false;
	}
	Color = Json.TextOr(TEXT("color"), Color);
	bLightenAllies = Json.BoolOr(TEXT("lighten_allies"), true);
	WaitLoadingMaxS = Json.NumberOr(TEXT("wait_loading_max_s"), 2.f);
	for (int32 I = 0; I < 4; ++I)
	{
		Phases[I] = ReadPhase(Json, EntrancePhaseNames[I]);
	}
	// « from » : poses et pistes d'une autre phase, plus courtes ; les champs propres à la phase restent prioritaires
	const FBSHeroPhaseData Own[4] = {Phases[0], Phases[1], Phases[2], Phases[3]};
	for (int32 I = 0; I < 4; ++I)
	{
		const FString Name(EntrancePhaseNames[I]);
		const FString Source = Json.TextOr(FBSFlatJson::Key(Name, FString(TEXT("from"))), FString());
		int32 From = -1;
		for (int32 J = 0; J < 4; ++J)
		{
			From = J != I && Source == EntrancePhaseNames[J] ? J : From;
		}
		if (From < 0)
		{
			continue;
		}
		const float K = FMath::Max(Json.NumberOr(FBSFlatJson::Key(Name, FString(TEXT("time_scale"))), 1.f), 0.05f);
		const float F = Json.NumberOr(FBSFlatJson::Key(Name, FString(TEXT("offset_factor"))), 1.f);
		FBSHeroPhaseData& P = Phases[I];
		if (P.Keys.Num() == 0)
		{
			P.Keys = Own[From].Keys;
			for (FBSHeroPoseKey& Key : P.Keys)
			{
				Key.T *= K;
			}
		}
		if (P.Offset.Num() == 0)
		{
			P.Offset = Own[From].Offset;
			for (FBSHeroTrackKey& Key : P.Offset)
			{
				Key.T *= K;
				Key.Values[static_cast<int32>(EBSHeroTrack::Up)] *= F;
				Key.Values[static_cast<int32>(EBSHeroTrack::Back)] *= F;
			}
		}
		if (P.Walls.Num() == 0)
		{
			P.Walls = Own[From].Walls;
			for (FBSHeroTrackKey& Key : P.Walls)
			{
				Key.T *= K;
			}
		}
		if (P.Fx.Num() == 0)
		{
			P.Fx = Own[From].Fx;
		}
		if (!Json.Has(FBSFlatJson::Key(Name, FString(TEXT("blend_in")))))
		{
			P.BlendInS = Own[From].BlendInS;
		}
	}
	return true;
}

const FBSHeroPhaseData* FBSHeroEntranceConfig::Get(EBSHeroPhase Phase) const
{
	return Phase != EBSHeroPhase::None && Phases[static_cast<int32>(Phase)].IsValid() ? &Phases[static_cast<int32>(Phase)] : nullptr;
}

TArray<FString> FBSHeroEntranceConfig::ClipNames() const
{
	TArray<FString> Out;
	const auto Put = [&Out](const FString& Name)
	{
		if (!Name.IsEmpty() && !Out.Contains(Name))
		{
			Out.Add(Name);
		}
	};
	for (const FBSHeroPoseSpec& P : Poses)
	{
		Put(P.Clip);
	}
	for (const FBSHeroPhaseData& P : Phases)
	{
		for (const FBSHeroPoseKey& K : P.Keys)
		{
			Put(K.Clip);
		}
	}
	return Out;
}

void FBSHeroSequencePose::Reset(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame)
{
	Skeleton = InSkeleton;
	Frame = InFrame;
	Cache.Reset();
}

TArray<FBSPoseBone> FBSHeroSequencePose::FromClip(const FString& Clip, float At01, bool bInPlace, FBSHeroClipSampler Sample) const
{
	TArray<FBSPoseBone> Out = Skeleton.Rest;
	if (!Sample(Clip, FMath::Clamp(At01, 0.f, 1.f), Out) || Out.Num() != Skeleton.Num())
	{
		return Skeleton.Rest;
	}
	const int32 Hips = bInPlace ? Skeleton.Find(TEXT("Hips")) : -1;
	if (Hips >= 0)
	{
		// Hauteur seule : le déplacement au sol est donné par la piste offset
		const FVector Rest = Skeleton.Global(Skeleton.Rest, Hips).Pos;
		const FVector Now = Skeleton.Global(Out, Hips).Pos;
		const FVector Kept = Rest + Frame.Up * FVector::DotProduct(Now - Rest, Frame.Up);
		FBSPoseBuilder Builder(Skeleton, Out);
		Builder.MoveTo(TEXT("Hips"), Kept);
		return Builder.GetLocals();
	}
	return Out;
}

TArray<FBSPoseBone> FBSHeroSequencePose::Named(const FBSHeroEntranceConfig& Config, int32 Pose, FBSHeroClipSampler Sample)
{
	if (!Config.Poses.IsValidIndex(Pose))
	{
		return Skeleton.Rest;
	}
	while (Cache.Num() < Config.Poses.Num())
	{
		Cache.Add(TArray<FBSPoseBone>());
	}
	if (Cache[Pose].Num() == Skeleton.Num())
	{
		return Cache[Pose];
	}
	const FBSHeroPoseSpec& Spec = Config.Poses[Pose];
	TArray<FBSPoseBone> Out;
	if (!Spec.Clip.IsEmpty())
	{
		Out = FromClip(Spec.Clip, Spec.At, Spec.bInPlace, Sample);
	}
	else
	{
		FBSPoseBuilder Builder(Skeleton, Named(Config, Spec.Base, Sample));
		for (const FBSHeroPoseOp& Op : Spec.Ops)
		{
			Apply(Builder, Op);
		}
		Out = Builder.GetLocals();
	}
	Cache[Pose] = Out;
	return Out;
}

void FBSHeroSequencePose::Apply(FBSPoseBuilder& Builder, const FBSHeroPoseOp& Op) const
{
	switch (Op.Kind)
	{
	case FBSHeroPoseOp::EKind::Hips:
		Builder.MoveTo(Op.Bone, Builder.Position(Op.Bone) + Frame.Metres(Op.Vec));
		break;
	case FBSHeroPoseOp::EKind::Turn:
	{
		// Sens des données : penche vers l'avant, vers la droite, tourne vers la gauche (produits vectoriels, donc
		// indépendants de la main du repère)
		const FVector Axis = Op.Axis.X > 0.5 ? FVector::CrossProduct(Frame.Up, Frame.Forward)
			: Op.Axis.Z > 0.5 ? FVector::CrossProduct(Frame.Up, Frame.Right) : FVector::CrossProduct(Frame.Right, Frame.Forward);
		Builder.Turn(Op.Bone, Axis, static_cast<double>(FMath::DegreesToRadians(Op.Deg)));
		break;
	}
	case FBSHeroPoseOp::EKind::Limb:
	{
		const FVector From = Op.From.IsEmpty() ? FVector::ZeroVector : Builder.Position(Op.From);
		Builder.Reach(Op.Bone, Op.Mid, Op.End, From + Frame.Metres(Op.Vec), Frame.Dir(Op.Pole));
		break;
	}
	case FBSHeroPoseOp::EKind::Aim:
		Builder.Aim(Op.Bone, Op.End, Frame.Dir(Op.Vec));
		break;
	}
}

TArray<FBSPoseBone> FBSHeroSequencePose::EndOf(const FBSHeroEntranceConfig& Config, const FBSHeroPoseKey& Key, FBSHeroClipSampler Sample)
{
	return Key.Clip.IsEmpty() ? Named(Config, Key.Pose, Sample) : FromClip(Key.Clip, Key.To, Key.bInPlace, Sample);
}

TArray<FBSPoseBone> FBSHeroSequencePose::At(const FBSHeroEntranceConfig& Config, EBSHeroPhase Phase, float T, FBSHeroClipSampler Sample)
{
	const FBSHeroPhaseData* Data = Config.Get(Phase);
	if (!Data)
	{
		return Skeleton.Rest;
	}
	const FBSHeroEntranceRules::FSegment Seg = FBSHeroEntranceRules::Segment(Data->Keys, T);
	const FBSHeroPoseKey& Key = Data->Keys[Seg.Index];
	const bool bClip = !Key.Clip.IsEmpty();
	TArray<FBSPoseBone> Out = bClip ? FromClip(Key.Clip, FMath::Lerp(Key.From, Key.To, Seg.U), Key.bInPlace, Sample) : EndOf(Config, Key, Sample);
	float W = bClip ? 1.f : Seg.U;
	if (bClip && Seg.Index > 0 && Key.BlendS > 0.f)
	{
		const float Span = Key.T - Data->Keys[Seg.Index - 1].T;
		W = FBSHeroEntranceRules::Curve(EBSHeroEase::InOut, Seg.Raw * Span / Key.BlendS);
	}
	if (Seg.Index > 0 && W < 1.f)
	{
		const TArray<FBSPoseBone> Before = EndOf(Config, Data->Keys[Seg.Index - 1], Sample);
		for (int32 I = 0; I < Out.Num(); ++I)
		{
			Out[I] = FBSPoseBone::Mix(Before[I], Out[I], static_cast<double>(W));
		}
	}
	return Out;
}

void FBSHeroEntrancePlayer::Setup(const FBSHeroEntranceConfig& InConfig, const FBSFlatJson& Feedback)
{
	Config = InConfig;
	bSkipEnabled = Feedback.BoolOr(TEXT("sequence_camera.skip.enabled"), true);
	SkipMinS = Feedback.NumberOr(TEXT("sequence_camera.skip.min_s"), 0.5f);
	SkipBlendS = Feedback.NumberOr(TEXT("sequence_camera.skip.blend_s"), 0.3f);
}

const FBSHeroPhaseData* FBSHeroEntrancePlayer::Current() const
{
	return Config.Get(Shown);
}

bool FBSHeroEntrancePlayer::Play(EBSHeroPhase InPhase, bool bHidden)
{
	const FBSHeroPhaseData* Data = Config.Get(InPhase);
	if (!Data)
	{
		return false;
	}
	Phase = InPhase;
	Shown = InPhase;
	Time = 0.f;
	Length = Data->DurationS();
	Rate = 1.f;
	WaitedS = 0.f;
	NextFx = 0;
	bHoldDeath = false;
	bWaiting = InPhase == EBSHeroPhase::Arrival && bHidden;
	LockTicks = InPhase == EBSHeroPhase::Arrival ? FMath::RoundToInt(Data->LockS * 60.f) : 0;
	return true;
}

void FBSHeroEntrancePlayer::Stop()
{
	Phase = EBSHeroPhase::None;
	Shown = EBSHeroPhase::None;
	bWaiting = false;
	bHoldDeath = false;
	LockTicks = 0;
}

void FBSHeroEntrancePlayer::Finish()
{
	bHoldDeath = Phase == EBSHeroPhase::Death;
	Time = Length;
	bWaiting = false;
	Shown = bHoldDeath ? EBSHeroPhase::Death : EBSHeroPhase::None;
	Phase = EBSHeroPhase::None;
}

void FBSHeroEntrancePlayer::FireFx()
{
	const FBSHeroPhaseData* Data = Current();
	while (Data && NextFx < Data->Fx.Num() && Time >= Data->Fx[NextFx].At * Length)
	{
		Pending.Add(Data->Fx[NextFx++].Kind);
	}
}

void FBSHeroEntrancePlayer::Tick(float Dt, bool bHidden, bool bActing)
{
	const FBSHeroPhaseData* Data = Current();
	if (!IsPlaying() || !Data)
	{
		return;
	}
	if (bWaiting)
	{
		WaitedS += Dt;
		if (bHidden && WaitedS < Config.WaitLoadingMaxS)
		{
			return;
		}
		bWaiting = false;
	}
	Time = FMath::Min(Time + Dt * Rate, Length);
	FireFx();
	if (Time >= Length || (Data->CancelFrom >= 0.f && Time >= Length * Data->CancelFrom && bActing))
	{
		Finish();
	}
}

void FBSHeroEntrancePlayer::TickLock(bool bSkip)
{
	if (LockTicks <= 0 || bWaiting)
	{
		return;
	}
	const FBSHeroPhaseData* Data = Config.Get(EBSHeroPhase::Arrival);
	const int32 Total = Data ? FMath::RoundToInt(Data->LockS * 60.f) : 0;
	const int32 Blend = FMath::RoundToInt(SkipBlendS * 60.f);
	if (bSkip && bSkipEnabled && Total - LockTicks >= FMath::RoundToInt(SkipMinS * 60.f) && LockTicks > Blend + 1)
	{
		LockTicks = Blend + 1;
		// Le corps rejoint sa pose finale par le squelette, sans saut
		Rate = FMath::Max((Length - Time) / FMath::Max(SkipBlendS, 0.01f), 1.f);
	}
	--LockTicks;
}

FVector2D FBSHeroEntrancePlayer::BodyOffsetM() const
{
	const FBSHeroPhaseData* Data = Current();
	return Data ? FVector2D(FBSHeroEntranceRules::Track(Data->Offset, Time, EBSHeroTrack::Back, 0.f),
		FBSHeroEntranceRules::Track(Data->Offset, Time, EBSHeroTrack::Up, 0.f)) : FVector2D::ZeroVector;
}

void FBSHeroEntrancePlayer::GetWalls(float& OutSpread, float& OutDrop) const
{
	const FBSHeroPhaseData* Data = Current();
	OutSpread = Data ? FBSHeroEntranceRules::Track(Data->Walls, Time, EBSHeroTrack::Spread, 1.f) : 1.f;
	OutDrop = Data ? FBSHeroEntranceRules::Track(Data->Walls, Time, EBSHeroTrack::Drop, 0.f) : 0.f;
}

TArray<FString> FBSHeroEntrancePlayer::TakeFx()
{
	const TArray<FString> Out = Pending;
	Pending.Reset();
	return Out;
}
