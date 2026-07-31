#-----------------------------------------------------------------------------
# CMakeLists.txt
#
# GEANT4 proton stopping-power validation application.
# Builds an executable ("pstarValidation") that transports monoenergetic
# proton pencil beams through thin G4_POLYETHYLENE slabs and derives the
# mass collision stopping power from simulated energy loss, for direct
# comparison against the NIST PSTAR database.
#-----------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.16)
project(pstarValidation CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

#-----------------------------------------------------------------------------
# Geant4 (vis/UI components are not required — this is a pure batch app)
#-----------------------------------------------------------------------------
find_package(Geant4 REQUIRED)
include(${Geant4_USE_FILE})

#-----------------------------------------------------------------------------
# Sources
#-----------------------------------------------------------------------------
file(GLOB sources ${PROJECT_SOURCE_DIR}/src/*.cc)
file(GLOB headers ${PROJECT_SOURCE_DIR}/include/*.hh)

add_executable(pstarValidation ${sources} ${headers})
target_include_directories(pstarValidation PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(pstarValidation PRIVATE ${Geant4_LIBRARIES})

#-----------------------------------------------------------------------------
# Copy helper scripts next to the binary for convenience
#-----------------------------------------------------------------------------

install(TARGETS pstarValidation DESTINATION bin)
