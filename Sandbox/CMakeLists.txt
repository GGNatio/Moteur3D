add_executable(Moteur3D main.cpp)

# Place the executable at the root of the build directory
set_target_properties(Moteur3D PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

target_link_libraries(Moteur3D PRIVATE Engine)

# Copy shaders next to the executable
add_custom_command(TARGET Moteur3D POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_BINARY_DIR}/Shaders
        $<TARGET_FILE_DIR:Moteur3D>/Shaders
    COMMENT "Copying compiled shaders to output directory"
)

