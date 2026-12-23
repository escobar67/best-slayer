// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "IPAddress.h"
enum ESocketType { SOCKTYPE_Unknown, SOCKTYPE_Datagram, SOCKTYPE_Streaming }; namespace ESocketReceiveFlags { enum Type { None = 0, Peek = 2, WaitAll = 0x100 }; }
class FSocket { public: virtual ~FSocket(); virtual bool Shutdown(int) = 0; virtual bool Close() = 0; virtual bool Bind(const FInternetAddr& Addr) = 0; virtual bool HasPendingData(uint32& PendingDataSize) = 0; virtual bool SendTo(const uint8* Data, int32 Count, int32& BytesSent, const FInternetAddr& Destination); virtual bool RecvFrom(uint8* Data, int32 BufferSize, int32& BytesRead, FInternetAddr& Source, ESocketReceiveFlags::Type Flags = ESocketReceiveFlags::None); virtual bool SetNonBlocking(bool bIsNonBlocking = true) = 0; virtual bool SetReuseAddr(bool bAllowReuse = true) = 0; virtual bool SetRecvErr(bool bUseErrorQueue = true) = 0; virtual bool SetIPv6Only(bool bIPv6Only); virtual bool SetSendBufferSize(int32 Size, int32& NewSize) = 0; virtual bool SetReceiveBufferSize(int32 Size, int32& NewSize) = 0; virtual int32 GetPortNo() = 0; };
