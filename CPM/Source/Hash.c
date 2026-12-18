// CPM/Source/Hash.c
// CPM Project

#include <StdInc.h>
#include <Hash.h>

STATIC CONST UINT32 CPMHashConstants[64] = {0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U, 0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U, 0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U, 0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};

STATIC UINT32 RotateRight(UINT32 Value, UINT32 Bits)
{
    return (Value >> Bits) | (Value << (32 - Bits));
}

STATIC VOID Transform(CPM_SHA256 *Hash, CONST UINT8 Block[64])
{
    UINT32 Words[64];
    for (USIZE Index = 0; Index < 16; Index++)
    {
        Words[Index] = ((UINT32) Block[Index * 4] << 24) | ((UINT32) Block[Index * 4 + 1] << 16) | ((UINT32) Block[Index * 4 + 2] << 8) | Block[Index * 4 + 3];
    }
    for (USIZE Index = 16; Index < 64; Index++)
    {
        UINT32 A     = RotateRight(Words[Index - 15], 7) ^ RotateRight(Words[Index - 15], 18) ^ (Words[Index - 15] >> 3);
        UINT32 B     = RotateRight(Words[Index - 2], 17) ^ RotateRight(Words[Index - 2], 19) ^ (Words[Index - 2] >> 10);
        Words[Index] = Words[Index - 16] + A + Words[Index - 7] + B;
    }

    UINT32 A = Hash->State[0], B = Hash->State[1], C = Hash->State[2], D = Hash->State[3];
    UINT32 E = Hash->State[4], F = Hash->State[5], G = Hash->State[6], H = Hash->State[7];
    for (USIZE Index = 0; Index < 64; Index++)
    {
        UINT32 Sum1     = RotateRight(E, 6) ^ RotateRight(E, 11) ^ RotateRight(E, 25);
        UINT32 Choice   = (E & F) ^ (~E & G);
        UINT32 First    = H + Sum1 + Choice + CPMHashConstants[Index] + Words[Index];
        UINT32 Sum0     = RotateRight(A, 2) ^ RotateRight(A, 13) ^ RotateRight(A, 22);
        UINT32 Majority = (A & B) ^ (A & C) ^ (B & C);
        UINT32 Second   = Sum0 + Majority;
        H               = G;
        G               = F;
        F               = E;
        E               = D + First;
        D               = C;
        C               = B;
        B               = A;
        A               = First + Second;
    }
    Hash->State[0] += A;
    Hash->State[1] += B;
    Hash->State[2] += C;
    Hash->State[3] += D;
    Hash->State[4] += E;
    Hash->State[5] += F;
    Hash->State[6] += G;
    Hash->State[7] += H;
}

VOID CPMHashInit(CPM_SHA256 *Hash)
{
    *Hash = (CPM_SHA256) {
        .State = {0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU, 0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U}
    };
}

VOID CPMHashUpdate(CPM_SHA256 *Hash, PCVOID Data, USIZE Length)
{
    CONST UINT8 *Bytes = Data;
    Hash->Bytes += Length;
    while (Length)
    {
        USIZE Count = sizeof(Hash->Block) - Hash->Used;
        if (Count > Length)
        {
            Count = Length;
        }
        memcpy(Hash->Block + Hash->Used, Bytes, Count);
        Hash->Used += Count;
        Bytes += Count;
        Length -= Count;
        if (Hash->Used == sizeof(Hash->Block))
        {
            Transform(Hash, Hash->Block);
            Hash->Used = 0;
        }
    }
}

VOID CPMHashFinish(CPM_SHA256 *Hash, UINT8 Digest[32])
{
    UINT64 Bits               = Hash->Bytes * 8;
    Hash->Block[Hash->Used++] = 0x80;
    if (Hash->Used > 56)
    {
        memset(Hash->Block + Hash->Used, 0, 64 - Hash->Used);
        Transform(Hash, Hash->Block);
        Hash->Used = 0;
    }
    memset(Hash->Block + Hash->Used, 0, 56 - Hash->Used);
    for (USIZE Index = 0; Index < 8; Index++)
    {
        Hash->Block[56 + Index] = (UINT8) (Bits >> (56 - Index * 8));
    }
    Transform(Hash, Hash->Block);
    for (USIZE Index = 0; Index < 8; Index++)
    {
        Digest[Index * 4]     = (UINT8) (Hash->State[Index] >> 24);
        Digest[Index * 4 + 1] = (UINT8) (Hash->State[Index] >> 16);
        Digest[Index * 4 + 2] = (UINT8) (Hash->State[Index] >> 8);
        Digest[Index * 4 + 3] = (UINT8) Hash->State[Index];
    }
}

BOOLEAN CPMHashFile(FILE *File, UINT8 Digest[32])
{
    CPM_SHA256 Hash;
    CPMHashInit(&Hash);
    UINT8 Buffer[8192];
    USIZE Count;
    while ((Count = fread(Buffer, 1, sizeof(Buffer), File)))
    {
        CPMHashUpdate(&Hash, Buffer, Count);
    }
    if (ferror(File))
    {
        return FALSE;
    }
    CPMHashFinish(&Hash, Digest);
    return TRUE;
}

VOID CPMHashHex(CONST UINT8 Digest[32], CHAR8 Hex[65])
{
    CSTRING8 Digits = "0123456789abcdef";
    for (USIZE Index = 0; Index < 32; Index++)
    {
        Hex[Index * 2]     = Digits[Digest[Index] >> 4];
        Hex[Index * 2 + 1] = Digits[Digest[Index] & 15];
    }
    Hex[64] = '\0';
}
