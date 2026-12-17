#include <cstdlib>

#include "core/engine/Engine.hpp"
#include "core/features/aimbot/Aimbot.hpp"
#include "core/vischeck/VisCheckManager.hpp"
#include "gui/renderer/Renderer.hpp"

#include <external/exception.hpp>

int main()
{
    c_exception_handler::setup();

    LogHelper::Init();
    int result = EXIT_FAILURE;

    if (!Engine::Init()) {
        LOGF(FATAL, "Engine failed to initialize, cannot continue execution");
        goto exit;
    }

    if (!Renderer::Init()) {
        LOGF(FATAL, "Renderer failed to initialize, cannot continue execution");
        goto exit;
    }

    Aimbot::Init();

    LOGF(INFO, "Everything setup and ready, just... make sure you are not in \"Full Screen\"!");

    Renderer::Thread();
    result = EXIT_SUCCESS;

exit:
    Aimbot::Stop();
    Engine::Stop();
    VisCheckManager::Shutdown();
    LOGF(INFO, "Overlay closed.");
    LogHelper::Destroy();
    return result;
}
