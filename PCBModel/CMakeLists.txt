cmake_minimum_required(VERSION 3.16)

project(materialTest LANGUAGES CXX)

find_package(Geant4 REQUIRED ui_all vis_all)
include(${Geant4_USE_FILE})

add_executable(matTest
    matTest.cc
    action.cc
    detector.cc
    ElectronicsBoard.cc
    ElectronicsStudy.cc
    generator.cc
    PcbConstruction.cc
    physics.cc
    StudyOptions.cc
    Visualization.cc
)
target_compile_features(matTest PRIVATE cxx_std_17)
target_link_libraries(matTest PRIVATE ${Geant4_LIBRARIES})

add_custom_target(materialTest DEPENDS matTest)
