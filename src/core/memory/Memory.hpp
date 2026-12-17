#pragma once

#include <Windows.h>
#include <cstdint>

struct ProcessModule
{
	uintptr_t base, size;
};

class pProcess
{
public:
    pProcess() = default;
    pProcess(const pProcess&) = delete;
    pProcess& operator=(const pProcess&) = delete;
    ~pProcess() { if (handle_) CloseHandle(handle_); }

    DWORD pid_{};
    HANDLE handle_{};
    HWND hwnd_{};

    bool AttachProcess(const char* process_name);
    bool UpdateHWND();
    ProcessModule GetModule(const char* module_name);

    bool read_raw(uintptr_t address, void* buffer, size_t size) const {
        SIZE_T count = 0;
        return ReadProcessMemory(handle_, reinterpret_cast<const void*>(address), buffer, size, &count)
            && count == size;
    }

    template<class T>
    T read(uintptr_t address) const {
        T value{};
        return read_raw(address, &value, sizeof(value)) ? value : T{};
    }

private:
	uint32_t FindProcessIdByProcessName(const char* process_name);
	HWND GetWindowHandleFromProcessId(DWORD ProcessId);
};
