find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)
find_package(OpenGL REQUIRED)

set_property(
    DIRECTORY
    APPEND
    PROPERTY CMAKE_CONFIGURE_DEPENDS
        Grid.frag
        Grid.vert
)

file(READ Grid.frag FRAGMENT_SHADER)
file(READ Grid.vert VERTEX_SHADER)

configure_file(
    Shaders.hpp.in
    generated/Shaders.hpp
    @ONLY
)

add_executable(
    game-of-life
    Renderer.cpp
    Viewer.cpp
    Window.cpp
    main.cpp
)

target_include_directories(
    game-of-life
    PRIVATE
        .
        ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(
    game-of-life
    PRIVATE
        GLEW::GLEW
        Life
        OpenGL::GL
        glfw
)
