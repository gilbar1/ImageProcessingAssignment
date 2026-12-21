cmake_minimum_required(VERSION 3.15)
project(Assignment1 LANGUAGES C CXX)

# The bundled archive contains the lecturer's GLFW, GLAD and GLM headers.
# stb is copied unchanged from that same repository into include/stb.
set(COURSE "${CMAKE_CURRENT_BINARY_DIR}/course")
file(MAKE_DIRECTORY "${COURSE}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${CMAKE_CURRENT_SOURCE_DIR}/BasicOpenGL-dependencies.zip"
                WORKING_DIRECTORY "${COURSE}" RESULT_VARIABLE unpack)
if(unpack)
    message(FATAL_ERROR "Cannot unpack the course dependencies")
endif()

add_executable(assignment1 src/main.cpp src/Shader.cpp src/Debugger.cpp
               src/glad.c src/stb_image.cpp src/stb_image_write.cpp)
target_compile_features(assignment1 PRIVATE cxx_std_17)
target_include_directories(assignment1 PRIVATE src include "${COURSE}/include")
target_compile_definitions(assignment1 PRIVATE
    ASSIGNMENT1_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/image_compute.glsl")

if(MSVC)
    target_compile_options(assignment1 PRIVATE /utf-8)
    file(WRITE "${COURSE}/glfw.def" "LIBRARY glfw3.dll\nEXPORTS\nglfwInit\nglfwTerminate\nglfwWindowHint\nglfwCreateWindow\nglfwDestroyWindow\nglfwMakeContextCurrent\nglfwGetProcAddress\n")
    add_custom_command(OUTPUT "${COURSE}/glfw3.lib"
        COMMAND "${CMAKE_AR}" /nologo /machine:x64 "/def:${COURSE}/glfw.def" "/out:${COURSE}/glfw3.lib"
        DEPENDS "${COURSE}/glfw.def" VERBATIM)
    add_custom_target(glfw_import DEPENDS "${COURSE}/glfw3.lib")
    add_dependencies(assignment1 glfw_import)
    target_link_libraries(assignment1 PRIVATE "${COURSE}/glfw3.lib" opengl32 user32 gdi32)
    add_custom_command(TARGET assignment1 POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${COURSE}/lib/windows/glfw3.dll" "$<TARGET_FILE_DIR:assignment1>")
else()
    find_package(glfw3 REQUIRED)
    target_link_libraries(assignment1 PRIVATE glfw ${CMAKE_DL_LIBS})
endif()
