
add_executable(instancing
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
)

target_compile_definitions(instancing PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/instancing/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/instancing/models"
)

target_include_directories(instancing
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(instancing
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(instancing
  shaders/terrain.vert
  shaders/terrain.frag
  shaders/heightmap.comp
  shaders/rocks.comp
  shaders/rocks.vert
  shaders/rocks.frag
)
