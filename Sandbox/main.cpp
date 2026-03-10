#include "Core/Engine.h"
#include "Core/Log.h"

#include <exception>

int main() {
    try {
        Engine::EngineApp app(1280, 720, "Moteur3D - Sandbox");
        app.run();
    } catch (const std::exception& e) {
        LOG_ERROR("Fatal: " << e.what());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

