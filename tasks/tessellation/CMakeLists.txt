
add_executable(tessellation
  main.cpp
  App.cpp
  Renderer.cpp
  Textures.cpp
  WorldRenderer.cpp
  Rocks.cpp
  Grass.cpp
)

target_compile_definitions(tessellation PRIVATE
  MATERIALS_DIR="${PROJECT_SOURCE_DIR}/tasks/tessellation/materials"
  MODELS_DIR="${PROJECT_SOURCE_DIR}/tasks/tessellation/models"
)

target_include_directories(tessellation
  PRIVATE
  ${stb_SOURCE_DIR}
)

target_link_libraries(tessellation
  PRIVATE glfw etna glm::glm wsi gui scene render_utils)

target_add_shaders(tessellation
  shaders/terrain.vert
  shaders/terrain.frag
  shaders/heightmap.comp
  shaders/rocks.comp
  shaders/grass.comp
  shaders/grass.vert
  shaders/grass.tesc
  shaders/grass.tese
  shaders/grass.frag
  shaders/rocks.vert
  shaders/rocks.frag
  shaders/deferred.vert
  shaders/deferred.frag
  shaders/decals.vert
  shaders/decals.frag
)
