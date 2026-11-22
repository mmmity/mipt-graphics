
add_executable(tonemapping
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
)

target_compile_definitions(tonemapping PRIVATE
  COLOR_CORRECTION_DIR="${PROJECT_SOURCE_DIR}/tasks/tonemapping/color_correction"
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/tonemapping/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/tonemapping/models"
)

target_include_directories(tonemapping
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(tonemapping
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(tonemapping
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
  shaders/luminance.comp
  shaders/histogram.comp
  shaders/exposure.comp
  shaders/copy.frag
  shaders/decals.frag
)
