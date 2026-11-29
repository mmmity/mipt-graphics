
add_executable(shadowmap
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
)

target_compile_definitions(shadowmap PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/shadowmap/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/shadowmap/models"
)

target_include_directories(shadowmap
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(shadowmap
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(shadowmap
  shaders/terrain.vert
  shaders/terrain.frag
  shaders/heightmap.comp
  shaders/rocks.comp
  shaders/rocks.vert
  shaders/rocks.frag
  shaders/deferred.vert
  shaders/deferred.frag
  shaders/decals.vert
  shaders/decals.frag
)
