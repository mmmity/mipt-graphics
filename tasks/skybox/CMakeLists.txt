
add_executable(skybox
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
)

target_compile_definitions(skybox PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/skybox/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/skybox/models"
)

target_include_directories(skybox
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(skybox
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(skybox
  shaders/terrain.vert
  shaders/terrain.frag
  shaders/heightmap.comp
  shaders/skybox.comp
  shaders/cloud_noise.comp
  shaders/rocks.comp
  shaders/rocks.vert
  shaders/rocks.frag
  shaders/deferred.vert
  shaders/deferred.frag
  shaders/decals.frag
)
