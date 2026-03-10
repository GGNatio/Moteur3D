add_library(Engine STATIC
    Core/Engine.cpp
    Core/Project.cpp
    Window/Window.cpp
    Input/Input.cpp
    Renderer/VulkanContext.cpp
    Renderer/Swapchain.cpp
    Renderer/Pipeline.cpp
    Renderer/Renderer.cpp
    Renderer/ShaderUtils.cpp
    Renderer/VulkanBuffer.cpp
    Renderer/MeshBuffer.cpp
    Renderer/EditorCamera.cpp
    ECS/Entity.cpp
    Scene/Scene.cpp
    Scene/SceneManager.cpp
    Scene/SceneSerializer.cpp
    Physics/PhysicsWorld.cpp
    Assets/AssetManager.cpp
    Scripting/ScriptGenerator.cpp
    Scripting/ScriptRuntime.cpp
    Editor/ImGuiBackend.cpp
    Editor/EditorUI.cpp
    Editor/Panels/SceneHierarchyPanel.cpp
    Editor/Panels/PropertiesPanel.cpp
    Editor/Panels/ConsolePanel.cpp
    Editor/Panels/AssetBrowserPanel.cpp
    Editor/Panels/ViewportPanel.cpp
    Editor/Panels/BlueprintPanel.cpp
)

target_include_directories(Engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(Engine PUBLIC
    Vulkan::Vulkan
    glfw
    glm::glm
    stb_image
    imgui_lib
    imguizmo_lib
    tinyfiledialogs
)

# Dynamic loading support
if(UNIX)
    target_link_libraries(Engine PUBLIC ${CMAKE_DL_LIBS})
endif()

# ── Shader compilation ────────────────────────────────────────────────────────
find_program(GLSLC glslc HINTS $ENV{VULKAN_SDK}/bin)
if(NOT GLSLC)
    message(FATAL_ERROR "glslc not found. Install the Vulkan SDK.")
endif()

set(SHADER_DIR ${CMAKE_SOURCE_DIR}/Shaders)
set(SHADER_OUT_DIR ${CMAKE_BINARY_DIR}/Shaders)
file(MAKE_DIRECTORY ${SHADER_OUT_DIR})

set(SHADER_SOURCES
    ${SHADER_DIR}/triangle.vert
    ${SHADER_DIR}/triangle.frag
    ${SHADER_DIR}/mesh.vert
    ${SHADER_DIR}/mesh.frag
)

foreach(SHADER ${SHADER_SOURCES})
    get_filename_component(SHADER_NAME ${SHADER} NAME)
    set(SPIRV_OUTPUT ${SHADER_OUT_DIR}/${SHADER_NAME}.spv)
    add_custom_command(
        OUTPUT ${SPIRV_OUTPUT}
        COMMAND ${GLSLC} ${SHADER} -o ${SPIRV_OUTPUT}
        DEPENDS ${SHADER}
        COMMENT "Compiling shader ${SHADER_NAME}"
    )
    list(APPEND SPIRV_OUTPUTS ${SPIRV_OUTPUT})
endforeach()

add_custom_target(Shaders ALL DEPENDS ${SPIRV_OUTPUTS})
add_dependencies(Engine Shaders)

