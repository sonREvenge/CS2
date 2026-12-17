#include "Engine.hpp"

#include "core/offsets/Dumper.hpp"
#include "core/engine/cache/Cache.hpp"

bool Engine::Init() {
    return GetInstance().InitImpl();
}

ProcessModule Engine::GetClient() {
    return GetInstance().client;
}

ProcessModule Engine::GetEngine() {
    return GetInstance().engine;
}

std::shared_ptr<pProcess> Engine::GetProcess() {
    return GetInstance().process;
}

bool Engine::InitImpl() {
    process = std::make_shared<pProcess>();

    if (!this->AwaitProcess()) {
        LOGF(FATAL, "Could not find process, please make sure the game is open");
        return false;
    }

    if (!this->AwaitModules()) {
        LOGF(FATAL, "Game took too long to load, please open me again once its fully loaded");
        return false;
    }

    if (!Dumper::Init()) {
        LOGF(FATAL, "Failed to dump game offsets");
        return false;
    }

    if (!Config::Read())
        LOGF(WARNING, "Failed to parse config, using default values");

#ifdef _DEBUG
    if (!cfg::dev::console)
        LogHelper::Free();
#endif

    worker = std::jthread([this](std::stop_token stop) { Thread(stop); });

    LOGF(INFO, "Successfully initialized engine...");
    return true;
}

void Engine::Stop() {
    auto& worker = GetInstance().worker;
    if (worker.joinable()) {
        worker.request_stop();
        worker.join();
    }
}

void Engine::Thread(std::stop_token stop) {

    while (!stop.stop_requested()) {
        auto start = steady_clock::now();

        Cache::Refresh();

        bool free_cpu;
        {
            std::lock_guard lock(cfg::mutex);
            free_cpu = cfg::settings::free_cpu;
        }
        if (free_cpu)
            std::this_thread::sleep_until(start + 1ms);
    }
}

bool Engine::AwaitProcess() {
    if (!process || process->handle_)
        return false;

    int attempts = 0;
    do {
        if (process->AttachProcess("cs2.exe"))
            break;

        if (process->pid_ && !process->handle_) {
            LOGF(FATAL, "Insufficient permissions to open a handle to the process. Try running as Administrator.");
            return false;
        }

        if (!attempts)
            LOGF(INFO, "Waiting 50s for the game to open...");

        if (attempts > 10)
            return false;
        attempts++;

        std::this_thread::sleep_for(5s);
    } while (true);

    return true;
}

bool Engine::AwaitModules() {
    if (!process || !process->handle_)
        return false;

    LOGF(INFO, "Waiting for the game to open...");

    int attempts = 0;
    do {
        this->client = process->GetModule("client.dll");
        this->engine = process->GetModule("engine2.dll");

        if (this->client.base && this->engine.base)
            break;

        if (attempts > 10)
            return false;
        attempts++;

        std::this_thread::sleep_for(5s);
    } while (true);

    return true;
}
