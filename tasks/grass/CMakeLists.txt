
add_executable(grass
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
  Grass.cpp
)

target_compile_definitions(grass PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/grass/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/grass/models"
)

target_include_directories(grass
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(grass
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(grass
  shaders/terrain.vert
  shaders/terrain.frag
  shaders/heightmap.comp
  shaders/rocks.comp
  shaders/grass.comp
  shaders/grass.vert
  shaders/grass.frag
  shaders/rocks.vert
  shaders/rocks.frag
  shaders/deferred.vert
  shaders/deferred.frag
  shaders/decals.vert
  shaders/decals.frag
)
