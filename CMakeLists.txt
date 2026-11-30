# CMakeList.txt : Top-level CMake project file, do global configuration
# and include sub-projects here.
#
cmake_minimum_required (VERSION 3.21)

# Embed debug information in object files. This avoids shared PDB manager issues
# with the MSVC toolchain while keeping Debug builds debuggable.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>,$<CONFIG:Debug,RelWithDebInfo>>:Embedded>")
endif()

project ("SoftBodyPhysicsEnginePrototype")

# Keep the testbed's input mesh configurable so large user assets can stay outside
# the repository while the default regional prototype remains easy to build.
set (
  SOFTPHYSICS_TESTBED_MESH_ASSET
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/meshes/RegionalTorsoTest.glb"
  CACHE FILEPATH
  "GLB mesh staged beside the testbed executable"
)
if (NOT EXISTS "${SOFTPHYSICS_TESTBED_MESH_ASSET}")
  message (FATAL_ERROR
    "SOFTPHYSICS_TESTBED_MESH_ASSET does not exist: ${SOFTPHYSICS_TESTBED_MESH_ASSET}")
endif ()
get_filename_component (
  SOFTPHYSICS_TESTBED_MESH_FILENAME
  "${SOFTPHYSICS_TESTBED_MESH_ASSET}"
  NAME
)

# Enable standard C++ exception unwinding for every C++ target in this build,
# including the test-bed host and any dependencies that compile C++ sources.
add_compile_options ("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CXX>>:/EHsc>")

include (FetchContent)

set (SDL_TESTS OFF CACHE BOOL "" FORCE)
set (SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare (
  SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.4.20
  GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable (SDL3)

# cgltf is a small single-header glTF 2.0 parser used by the engine's asset loader.
FetchContent_Declare (
  cgltf
  GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
  GIT_TAG v1.15
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable (cgltf)

# Include sub-projects.
add_subdirectory ("SoftBodyPhysicsEnginePrototype" "engine")
