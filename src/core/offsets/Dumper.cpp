#include "Dumper.hpp"

#include "core/engine/Engine.hpp"

bool Dumper::Init() {
    return GetInstance().InitImpl();
}

bool Dumper::InitImpl() {
    auto process = Engine::GetProcess();
    auto client = Engine::GetClient();
    auto engine = Engine::GetEngine();

    DWORD64 temp = 0;

    if (!(temp = Scan(offsets::signatures::viewMatrix, client))) {
        LOGF(FATAL, "Could not find offset for 'viewMatrix'");
        return false;
    }

    offsets::viewMatrix = static_cast<DWORD>(temp - client.base);
    LOGF(VERBOSE, "Found 'viewMatrix' offset at 0x{:X}", offsets::viewMatrix);

    if (!(temp = Scan(offsets::signatures::globalVars, client))) {
        LOGF(FATAL, "Could not find offset for 'globalVars'");
    }

    offsets::globalVars = temp ? static_cast<DWORD>(temp - client.base) : 0;
    LOGF(VERBOSE, "Found 'globalVars' offset at 0x{:X}", offsets::globalVars);

    if (!(temp = Scan(offsets::signatures::entityList, client))) {
        LOGF(FATAL, "Could not find offset for 'entityList'");
        return false;
    }

    offsets::entityList = static_cast<DWORD>(temp - client.base);
    LOGF(VERBOSE, "Found 'entityList' offset at 0x{:X}", offsets::entityList);

    if (!(temp = Scan(offsets::signatures::localPlayerController, client))) {
        LOGF(FATAL, "Could not find offset for 'localPlayerController'");
        return false;
    }

    offsets::localPlayerController = static_cast<DWORD>(temp - client.base);
    LOGF(VERBOSE, "Found 'localPlayerController' offset at 0x{:X}", offsets::localPlayerController);

    if (!(temp = Scan(offsets::signatures::plantedC4, client))) {
        LOGF(FATAL, "Could not find offset for 'plantedC4'");
    }

    offsets::plantedC4 = temp ? static_cast<DWORD>(temp - client.base) : 0;
    LOGF(VERBOSE, "Found 'plantedC4' offset at 0x{:X}", offsets::plantedC4);

    if (!(temp = Scan(offsets::signatures::weaponC4, client))) {
        LOGF(FATAL, "Could not find offset for 'weaponC4 carrier'");
        return false;
    }

    offsets::weaponC4 = static_cast<DWORD>(temp - client.base);
    LOGF(VERBOSE, "Found 'weaponC4 carrier' offset at 0x{:X}", offsets::weaponC4);

    if (!(temp = Scan(offsets::signatures::buildNumber, engine))) {
        LOGF(FATAL, "Could not find offset for 'buildNumber'");
        return false;
    }

    offsets::buildNumber = static_cast<DWORD>(temp - engine.base);
    LOGF(VERBOSE, "Found 'buildNumber' offset at 0x{:X}", offsets::buildNumber);

    LOGF(INFO, "Successfully dumped offsets...");

    return true;
}

DWORD64 Dumper::Scan(const std::string& sig, ProcessModule module) {
    auto process = Engine::GetProcess();

    if (!process)
        return 0;

    DWORD offsets = 0;
    const DWORD64 scan_end = module.size ? (module.base + module.size) : (module.base + 0x4000000);
    const auto list = ScanMemory(sig, module.base, scan_end);

    if (list.empty())
        return 0;

    if (!process->read_raw(list[0] + 3, &offsets, sizeof(DWORD)))
        return 0;

    return list[0] + offsets + 7;
}

std::vector<WORD> Dumper::StrSigToArray(const std::string& sig) {
    std::istringstream iss(sig);
    std::vector<WORD> bytes;
    std::string byte_str;

    while (iss >> byte_str) {
        if (byte_str == "??" || byte_str == "?")
            bytes.push_back(256);
        else
            bytes.push_back(static_cast<WORD>(std::stoul(byte_str, nullptr, 16)));
    }
    return bytes;
}

void Dumper::GetNextArray(std::vector<short>& next, const std::vector<WORD>& signature)
{
    auto size = signature.size();
    for (int i = 0; i < size; i++)
        next[signature[i]] = i;
}

void Dumper::ScanBlock(byte* buffer, const std::vector<short>& next, const std::vector<WORD>& signature, DWORD64 start, DWORD size, std::vector<DWORD64>& result)
{
    auto process = Engine::GetProcess();

    if (!process->read_raw(start, buffer, size))
        return;

    const DWORD length = static_cast<DWORD>(signature.size());

    for (DWORD i = 0, j, k; i < size;)
    {
        j = i; k = 0;

        for (; k < length && j < size && (signature[k] == buffer[j] || signature[k] == 256); k++, j++);

        if (k == length)
            result.push_back(start + i);

        if ((i + length) >= size)
            return;

        int Num = next[buffer[i + length]];
        if (Num == -1)
            i += static_cast<DWORD>(static_cast<int>(length) - next[256]);
        else
            i += static_cast<DWORD>(static_cast<int>(length) - Num);
    }
}

std::vector<DWORD64> Dumper::ScanMemory(const std::string& sig, DWORD64 start, DWORD64 end, size_t number)
{
    std::vector<DWORD64> result;
    std::vector<short> next(260, -1);

    auto process = Engine::GetProcess();
    if (!process)
        return result;

    const auto signature = StrSigToArray(sig);
    if (signature.empty())
        return result;

    std::vector<byte> buffer(MAX_BLOCK_SIZE);
    GetNextArray(next, signature);

    MEMORY_BASIC_INFORMATION mbi{};
    while (VirtualQueryEx(process->handle_, reinterpret_cast<LPCVOID>(start), &mbi, sizeof(mbi)) != 0)
    {
        if (mbi.RegionSize == 0)
            break;

        const bool readable = (mbi.State == MEM_COMMIT)
            && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS));

        SIZE_T region_size = mbi.RegionSize;
        if (end != 0 && start + region_size > end)
            region_size = static_cast<SIZE_T>(end - start);

        if (readable && region_size > 0) {
            size_t searches = 0;
            SIZE_T remaining = region_size;

            while (remaining >= MAX_BLOCK_SIZE)
            {
                if (result.size() >= number)
                    return result;

                ScanBlock(buffer.data(), next, signature, start + (MAX_BLOCK_SIZE * searches), MAX_BLOCK_SIZE, result);

                remaining -= MAX_BLOCK_SIZE;
                searches++;
            }

            if (remaining > 0 && result.size() < number)
                ScanBlock(buffer.data(), next, signature, start + (MAX_BLOCK_SIZE * searches), static_cast<DWORD>(remaining), result);
        }

        start += mbi.RegionSize;

        if (result.size() >= number || (end != 0 && start >= end))
            break;
    }

    return result;
}
