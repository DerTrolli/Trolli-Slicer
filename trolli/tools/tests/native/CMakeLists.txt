# Trolli Slicer: tests/libslic3r/test_gradient_bake.cpp without Catch2 (-DTROLLI_TESTS=ON).
find_package(JPEG REQUIRED)
find_package(PNG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(libnoise REQUIRED)

add_executable(trolli_gradient_tests
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_face_stack.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_gradient_faces.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_paint_transfer.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_surface_texture.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_aabb_first_hit.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_local_z_infill_filament.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_gradient_bake.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_filament_mixer_anchored.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_filament_renumber_log.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_vendor_profiles.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_mixed_gradient.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_walls.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_show_through.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_wipe_tower_toolchange.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_gradient_field.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_surface_contour.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_local_z_order_optimizer.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_wall_bridges.cpp
    ${CMAKE_SOURCE_DIR}/tests/nanosvg_impl.cpp)
target_sources(trolli_gradient_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_color_core.cpp)
target_include_directories(trolli_gradient_tests PRIVATE mini_catch)

# writes all presets as the program loads them, not part of the tests: cmake --build . --target trolli_preset_dump
add_executable(trolli_preset_dump EXCLUDE_FROM_ALL preset_dump.cpp ${CMAKE_SOURCE_DIR}/tests/nanosvg_impl.cpp)

# writes the tables of the preview, to compare two versions of PathData.cpp
set(TROLLI_PATHDATA_DIR "${CMAKE_SOURCE_DIR}/src/slic3r/GUI" CACHE PATH "folder with the PathData.cpp to test")
add_executable(trolli_preview_tables EXCLUDE_FROM_ALL preview_tables.cpp ${TROLLI_PATHDATA_DIR}/PathData.cpp ${CMAKE_SOURCE_DIR}/tests/nanosvg_impl.cpp)
target_include_directories(trolli_preview_tables PRIVATE ${TROLLI_PATHDATA_DIR} ${CMAKE_SOURCE_DIR}/src/slic3r/GUI ${CMAKE_SOURCE_DIR}/src)

# the original tests of tests/fff_print, with a stand-in for Catch2: cmake --build . --target trolli_print_tests
file(GLOB TROLLI_PRINT_TESTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/fff_print/test_*.cpp)
add_executable(trolli_print_tests EXCLUDE_FROM_ALL section_main.cpp ${TROLLI_PRINT_TESTS} ${CMAKE_SOURCE_DIR}/tests/nanosvg_impl.cpp)
target_include_directories(trolli_print_tests PRIVATE section_catch ${CMAKE_SOURCE_DIR}/tests)
target_compile_definitions(trolli_print_tests PRIVATE TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/tests/data" TEST_RESOURCES_DIR="${CMAKE_SOURCE_DIR}/resources")

# OrcaSlicer's tests of the texture tool: cmake --build . --target trolli_texture_tests
add_executable(trolli_texture_tests EXCLUDE_FROM_ALL section_main.cpp ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_texture_displacement.cpp
    ${CMAKE_SOURCE_DIR}/tests/libslic3r/test_texture_limits.cpp
    ${CMAKE_SOURCE_DIR}/tests/nanosvg_impl.cpp)
target_include_directories(trolli_texture_tests PRIVATE section_catch ${CMAKE_SOURCE_DIR}/tests)
target_compile_definitions(trolli_texture_tests PRIVATE TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/tests/data" TEST_RESOURCES_DIR="${CMAKE_SOURCE_DIR}/resources")

foreach (target trolli_gradient_tests trolli_preset_dump trolli_preview_tables trolli_print_tests trolli_texture_tests)
    if (UNIX AND NOT APPLE)
        target_link_options(${target} PRIVATE "-Wl,--no-as-needed")
    endif()
    # same libraries as the Catch2 test programs (tests/CMakeLists.txt)
    target_link_libraries(${target} PRIVATE
        libslic3r boost_libs Boost::log TBB::tbb TBB::tbbmalloc OpenSSL::Crypto clipper qhull mcut glu-libtess
        JPEG::JPEG PNG::PNG ZLIB::ZLIB noise::noise qoi semver libslic3r_cgal ${EXPAT_LIBRARIES} ${OCCT_LIBS} ${FREETYPE_LIBRARIES})
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/trolli_tests)
endforeach()
