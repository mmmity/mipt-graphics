
add_executable(terrain
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
)

target_compile_definitions(terrain PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/terrain/materials"
)

target_include_directories(terrain
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(terrain
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(terrain
  shaders/terrain.vert
  shaders/terrain.frag
  shaders/heightmap.comp
)
