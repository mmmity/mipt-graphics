
add_executable(deferred
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
)

target_compile_definitions(deferred PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/deferred/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/deferred/models"
)

target_include_directories(deferred
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(deferred
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(deferred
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
