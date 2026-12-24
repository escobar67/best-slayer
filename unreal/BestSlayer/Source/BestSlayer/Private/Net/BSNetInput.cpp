#include "Net/BSNetInput.h"
#include "Net/BSNetWire.h"

namespace BSNetInputCodec
{
	namespace
	{
		int32 AxisQ(double V)
		{
			return BSNetWire::Finite(V) ? FMath::Clamp(BSNetWire::RoundAway(FMath::Clamp(V, -2.0, 2.0) * 127.0), -127, 127) : 0;
		}

		int32 YawQ(double Yaw)
		{
			const double Safe = BSNetWire::Finite(Yaw) ? Yaw : 0.0;
			return BSNetWire::RoundAway((BSNetWire::WrapPi(Safe) + BSNetWire::OnePi) / BSNetWire::TwoPi * 65536.0) & 0xFFFF;
		}

		int32 PitchQ(double Pitch)
		{
			const double Part = BSNetWire::Finite(Pitch) ? Pitch / (BSNetWire::OnePi * 0.5) : 0.0;
			return BSNetWire::RoundAway(FMath::Clamp(Part, -1.0, 1.0) * 32767.0);
		}

		bool HasStep(const FBSNetInputFrame& F) { return BSNetWire::Finite(F.StepRoomM) && F.StepRoomM >= 0.0; }

		int32 Signed8(int32 V) { return V >= 128 ? V - 256 : V; }
		int32 Signed16(int32 V) { return V >= 32768 ? V - 65536 : V; }
	}

	TArray<uint8> Encode(const TArray<FBSNetInputFrame>& Frames)
	{
		FBSNetWriter W;
		if (Frames.Num() == 0)
		{
			return W.Bytes;
		}
		int32 First = Frames.Num() - 1;
		while (First > 0 && Frames.Num() - First < MaxFrames && Frames[First - 1].Tick + 1u == Frames[First].Tick)
		{
			--First;
		}
		W.U8(Frames.Num() - First);
		W.U32(Frames[First].Tick);
		for (int32 I = First; I < Frames.Num(); ++I)
		{
			const FBSNetInputFrame& F = Frames[I];
			W.U8(AxisQ(F.Move.X));
			W.U8(AxisQ(F.Move.Y));
			W.U16(YawQ(F.Yaw));
			W.U8(F.Buttons);
			W.U8((F.Held & FBSNetInputFrame::AllButtons) | (HasStep(F) ? StepBit : 0));
			W.U16(YawQ(F.bHasAim ? F.AimYaw : F.Yaw));
			W.U16(PitchQ(F.bHasAim ? F.AimPitch : 0.0));
		}
		for (int32 I = First; I < Frames.Num(); ++I)
		{
			// Arrondie vers le bas : jamais plus loin que ce que le joueur a mesuré
			if (HasStep(Frames[I])) { W.U8(FMath::Clamp(FMath::FloorToInt(Frames[I].StepRoomM / StepUnitM + 1.0e-6), 0, StepMax)); }
		}
		return W.Bytes;
	}

	bool Decode(const TArray<uint8>& Bytes, TArray<FBSNetInputFrame>& Out)
	{
		Out.Reset();
		if (Bytes.Num() < HeaderBytes)
		{
			return false;
		}
		FBSNetReader R(Bytes);
		const int32 Count = R.U8();
		if (Count < 1 || Count > MaxFrames || Bytes.Num() < HeaderBytes + Count * FrameBytes)
		{
			return false;
		}
		const uint32 Tick = R.U32();
		TArray<int32> Steps;
		for (int32 I = 0; I < Count; ++I)
		{
			FBSNetInputFrame F;
			F.Tick = Tick + static_cast<uint32>(I);
			const double X = static_cast<double>(Signed8(R.U8())) / 127.0;
			const double Y = static_cast<double>(Signed8(R.U8())) / 127.0;
			const double Length = FMath::Sqrt(X * X + Y * Y);
			const double Scale = Length > 1.0 ? 1.0 / Length : 1.0;
			F.Move = FVector2D(X * Scale, Y * Scale);
			F.Yaw = static_cast<double>(R.U16()) / 65536.0 * BSNetWire::TwoPi - BSNetWire::OnePi;
			F.Buttons = R.U8() & FBSNetInputFrame::AllButtons;
			const int32 Held = R.U8();
			F.Held = Held & FBSNetInputFrame::AllButtons;
			if ((Held & StepBit) != 0) { Steps.Add(I); }
			F.AimYaw = static_cast<double>(R.U16()) / 65536.0 * BSNetWire::TwoPi - BSNetWire::OnePi;
			F.AimPitch = FMath::Max(static_cast<double>(Signed16(R.U16())) / 32767.0, -1.0) * BSNetWire::OnePi * 0.5;
			F.bHasAim = true;
			Out.Add(F);
		}
		if (Bytes.Num() != HeaderBytes + Count * FrameBytes + Steps.Num())
		{
			Out.Reset();
			return false;
		}
		for (const int32 I : Steps) { Out[I].StepRoomM = static_cast<double>(R.U8()) * StepUnitM; }
		return true;
	}

	FBSNetInputFrame AsReceived(const FBSNetInputFrame& Frame)
	{
		TArray<FBSNetInputFrame> One;
		One.Add(Frame);
		TArray<FBSNetInputFrame> Read;
		return Decode(Encode(One), Read) ? Read[0] : Frame;
	}
}

TArray<uint8> FBSNetInputSender::Push(const FBSNetInputFrame& Frame)
{
	if (History.Num() > 0 && Frame.Tick != History.Last().Tick + 1u)
	{
		History.Reset();   // nouveau héros : compteur reparti
	}
	History.Add(Frame);
	while (History.Num() > FMath::Clamp(FramesPerPacket, 1, BSNetInputCodec::MaxFrames))
	{
		History.RemoveAt(0);
	}
	return BSNetInputCodec::Encode(History);
}

int32 FBSNetInputReceiver::Receive(const TArray<uint8>& Bytes, int64 HostTick)
{
	TArray<FBSNetInputFrame> Frames;
	if (!BSNetInputCodec::Decode(Bytes, Frames))
	{
		++Malformed;
		return 0;
	}
	int32 Added = 0;
	for (const FBSNetInputFrame& F : Frames)
	{
		const int64 T = static_cast<int64>(F.Tick);
		if (T <= LastTick && T >= LastTick - BSNetInputCodec::ResetGap)
		{
			++Duplicates;
			continue;
		}
		if (HostTick >= 0 && MaxLeadTicks > 0 && !LeadOk(T, HostTick))
		{
			continue;
		}
		LastTick = T;
		Buffer.Add(F);
		++Added;
	}
	while (Buffer.Num() > BSNetInputCodec::MaxPending)
	{
		MergeOldest();
	}
	Received += Added;
	return Added;
}

bool FBSNetInputReceiver::LeadOk(int64 Tick, int64 HostTick)
{
	const int64 Offset = Tick - HostTick;
	if (!bHasLeadBase || Tick < LastTick - BSNetInputCodec::ResetGap)
	{
		LeadBase = Offset;
		bHasLeadBase = true;
	}
	else if (Offset > LeadBase + MaxLeadTicks)
	{
		if (AheadSince < 0)
		{
			AheadSince = HostTick;
		}
		if (HostTick - AheadSince < MaxLeadTicks)
		{
			++Ahead;
			return false;
		}
		LeadBase = Offset;   // en avance depuis longtemps : c'est l'hôte qui a perdu des ticks
		++Reanchored;
	}
	else
	{
		LeadBase = Offset < LeadBase ? Offset : LeadBase;
	}
	AheadSince = -1;
	return true;
}

void FBSNetInputReceiver::MergeOldest()
{
	Buffer[1].Buttons |= Buffer[0].Buttons;   // l'appui survit, la direction est remplacée
	Buffer.RemoveAt(0);
	++Merged;
}

bool FBSNetInputReceiver::Pop(FBSNetInputFrame& Out)
{
	while (Buffer.Num() > FMath::Max(BufferTicks, 1))
	{
		MergeOldest();
	}
	if (Buffer.Num() == 0)
	{
		return false;
	}
	Out = Buffer[0];
	Buffer.RemoveAt(0);
	return true;
}

FBSNetHostInputs BSNetHostInputRules::Take(FBSNetInputReceiver& Rx, bool bPredicted, int32 HeldBefore, const FTuning& T)
{
	if (bPredicted)
	{
		Rx.BufferTicks = T.JitterTicks;
	}
	const int32 Margin = FMath::Max(T.BudgetMargin, 0);
	int32 Credit = Rx.StepCredit >= 0 ? FMath::Min(Rx.StepCredit, Margin) : Margin;
	FBSNetHostInputs Out;
	FBSNetInputFrame Frame;
	const bool bGot = Rx.Pop(Frame);
	if (bGot)
	{
		Out.Frames.Add(Frame);
		if (bPredicted && Rx.Pending() > T.CatchupAbove)
		{
			if (Credit > 0)
			{
				FBSNetInputFrame Extra;
				if (Rx.Pop(Extra))
				{
					Out.Frames.Add(Extra);
					--Credit;
				}
			}
			else
			{
				++Rx.BudgetDenied;
			}
		}
	}
	Out.Held = !bGot && bPredicted ? HeldBefore + 1 : 0;
	Out.bHold = Out.Held > 0 && Out.Held <= T.HoldMaxTicks;
	if (Out.bHold)
	{
		Credit = FMath::Min(Credit + 1, Margin);   // un tick sans pas rend un pas de rattrapage
	}
	Rx.StepCredit = Credit;
	return Out;
}
