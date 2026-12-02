set(SHIELDING_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(add_shielding_study target material study)
    if(NOT TARGET shielding_simulation)
        find_package(Geant4 REQUIRED ui_all vis_all)
        include(${Geant4_USE_FILE})

        set(source_dir "${SHIELDING_SOURCE_DIR}")
        add_library(shielding_simulation STATIC
            "${source_dir}/construction.cpp"
            "${source_dir}/ElectronicsBoard.cpp"
            "${source_dir}/generator.cpp"
            "${source_dir}/ShieldingStudy.cpp"
            "${source_dir}/SteppingAction.cpp"
            "${source_dir}/StudyOptions.cpp"
            "${source_dir}/SweepCsv.cpp"
            "${source_dir}/TrackingAction.cpp"
            "${source_dir}/TransportScoring.cpp"
            "${source_dir}/UpsetDetector.cpp"
            "${source_dir}/Visualization.cpp"
        )
        target_compile_features(shielding_simulation PUBLIC cxx_std_17)
        target_include_directories(shielding_simulation PUBLIC "${source_dir}" ${Geant4_INCLUDE_DIRS})
        target_link_libraries(shielding_simulation PUBLIC ${Geant4_LIBRARIES})
    endif()

    add_executable(${target} "${SHIELDING_SOURCE_DIR}/sim.cpp")
    target_compile_definitions(${target} PRIVATE
        SHIELDING_DEFAULT_MATERIAL="${material}"
        SHIELDING_DEFAULT_STUDY="${study}"
    )
    target_link_libraries(${target} PRIVATE shielding_simulation)
endfunction()
