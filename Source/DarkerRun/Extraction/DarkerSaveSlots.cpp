#include "Extraction/DarkerSaveSlots.h"
#include "Core/DarkerSaveGame.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/SecureHash.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
constexpr int64 MaxSaveBytes = 16 * 1024 * 1024;
constexpr int32 ChecksumBytes = FSHA1::DigestSize;
}

FString FDarkerSaveSlots::PathFor(int64 Generation) const
{
    return Directory / ((Generation & 1) ? TEXT("DarkerRunSlot0_A.sav") : TEXT("DarkerRunSlot0_B.sav"));
}

bool FDarkerSaveSlots::HasGenerationFiles() const
{
    return IFileManager::Get().FileExists(*PathFor(1)) || IFileManager::Get().FileExists(*PathFor(2));
}

FString FDarkerSaveSlots::LegacyPath() const { return Directory / TEXT("DarkerRunSlot0.sav"); }

UDarkerSaveGame* FDarkerSaveSlots::ReadLegacy() const
{
    const FString Path = LegacyPath();
    const int64 Size = IFileManager::Get().FileSize(*Path);
    TArray<uint8> Bytes;
    if (Size <= 0 || Size > MaxSaveBytes || !FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() != Size)
        return nullptr;
    auto* Save = Cast<UDarkerSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    // UE may omit properties equal to the old class defaults.
    return Save && (Save->SaveVersion == 1 || Save->SaveVersion == 2) && Save->Generation == 0 ? Save : nullptr;
}

UDarkerSaveGame* FDarkerSaveSlots::Read(const FString& Path, int64 SlotParity) const
{
    const int64 FileSize = IFileManager::Get().FileSize(*Path);
    if (FileSize <= ChecksumBytes || FileSize > MaxSaveBytes)
        return nullptr;

    TArray<uint8> Data;
    if (!FFileHelper::LoadFileToArray(Data, *Path) || Data.Num() != FileSize)
        return nullptr;

    const int32 PayloadSize = Data.Num() - ChecksumBytes;
    uint8 Hash[ChecksumBytes];
    FSHA1::HashBuffer(Data.GetData(), PayloadSize, Hash);
    if (FMemory::Memcmp(Hash, Data.GetData() + PayloadSize, ChecksumBytes) != 0)
        return nullptr;

    Data.SetNum(PayloadSize);
    auto* Save = Cast<UDarkerSaveGame>(UGameplayStatics::LoadGameFromMemory(Data));
    return Save && Save->Generation > 0 && (Save->Generation & 1) == SlotParity
        && Save->Revision.IsValid() && Save->Validate() ? Save : nullptr;
}

UDarkerSaveGame* FDarkerSaveSlots::ReadLatest() const
{
    auto* A = Read(PathFor(1), 1);
    auto* B = Read(PathFor(2), 0);
    return A && (!B || A->Generation > B->Generation) ? A : B;
}

bool FDarkerSaveSlots::Write(UDarkerSaveGame& Save, int64 ExpectedGeneration, FGuid ExpectedRevision) const
{
    auto& Files = FPlatformFileManager::Get().GetPlatformFile();
    if (!Files.CreateDirectoryTree(*Directory))
        return false;

    // Keep the open handle as an exclusive writer lock. The inert file can survive process termination.
    const TUniquePtr<IFileHandle> Lock(Files.OpenWrite(*(Directory / TEXT("DarkerRunSlot0.lock")), false, false));
    if (!Lock)
        return false;
    const auto* Stored = ReadLatest();
    if ((Stored ? Stored->Generation : 0) != ExpectedGeneration
        || (Stored ? Stored->Revision : FGuid()) != ExpectedRevision
        || ExpectedGeneration == MAX_int64 || Save.Generation != ExpectedGeneration + 1)
        return false;

    TArray<uint8> Data;
    if (!UGameplayStatics::SaveGameToMemory(&Save, Data) || Data.Num() > MaxSaveBytes - ChecksumBytes)
        return false;
    const int32 Size = Data.Num();
    Data.AddUninitialized(ChecksumBytes);
    FSHA1::HashBuffer(Data.GetData(), Size, Data.GetData() + Size);

    const FString Target = PathFor(Save.Generation);
    const FString Staging = Directory / TEXT("DarkerRunSlot0.pending");
    {
        const TUniquePtr<IFileHandle> File(Files.OpenWrite(*Staging, false, false));
        if (!File || !File->Write(Data.GetData(), Data.Num()) || !File->Flush(true))
            return false;
    }
    const auto* Verified = Read(Staging, Save.Generation & 1);
    if (!Verified || Verified->Generation != Save.Generation || Verified->Revision != Save.Revision)
        return false;

#if PLATFORM_WINDOWS
    const FString StagingPath = Files.ConvertToAbsolutePathForExternalAppForWrite(*Staging);
    const FString TargetPath = Files.ConvertToAbsolutePathForExternalAppForWrite(*Target);
    return ::MoveFileExW(*StagingPath, *TargetPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return IFileManager::Get().Move(*Target, *Staging, true, false, false, true);
#endif
}
