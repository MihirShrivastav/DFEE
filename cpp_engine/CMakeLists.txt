cmake_minimum_required(VERSION 3.26)

project(DFEEEngine
    VERSION 0.1.0
    DESCRIPTION "Native C++ engine for the Deterministic Film Emulation Engine"
    LANGUAGES CXX
)

option(DFEE_BUILD_TESTS "Build native DFEE tests" ON)
option(DFEE_BUILD_PYTHON "Build Python extension module for FastAPI integration" ON)
option(DFEE_ENABLE_CUDA "Build optional CUDA acceleration target when CUDA is available" OFF)
option(DFEE_ENABLE_LIBRAW "Enable LibRaw integration when the library is discoverable" ON)
option(DFEE_REQUIRE_LIBRAW "Fail configure if LibRaw is not discoverable" OFF)
option(DFEE_ENABLE_OPENCV "Enable OpenCV integration when the library is discoverable" ON)
option(DFEE_BUILD_EXPERIMENTS "Build standalone research spikes under experiments/" OFF)
option(DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT "Enable reusable grain field (OFF restores legacy implementation)" ON)
option(DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT "Enable fine-structure grain and source-referenced preview" ON)
if(DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT AND NOT DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT)
    message(FATAL_ERROR "Grain structure candidate requires the reusable grain field")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(dfee_core STATIC
    src/analyzer.cpp
    src/bias.cpp
    src/bridge_utils.cpp
    src/characteristic_curve.cpp
    src/light_character.cpp
    src/develop_scan.cpp
    src/print_density.cpp
    src/reversal_density.cpp
    src/bw_negative_density.cpp
    src/color_spaces.cpp
    src/curve_mapping.cpp
    src/cuda_runtime.cpp
    src/dcp_developer.cpp
    src/export_memory_budget.cpp
    src/export_size.cpp
    src/export_encode.cpp
    src/export_container.cpp
    src/export_exif.cpp
    src/export_finish.cpp
    src/film_density.cpp
    src/film_density_output.cpp
    src/independent_material.cpp
    src/material_diagnostic.cpp
    src/image.cpp
    src/profile.cpp
    src/raw_decode.cpp
    src/raw_development.cpp
    src/raw_metadata.cpp
    src/film_spill.cpp
    src/geometry_map.cpp
    src/renderer.cpp
    src/session.cpp
    src/solver.cpp
    src/spots.cpp
)

if(DFEE_ENABLE_LIBRAW)
    find_path(DFEE_LIBRAW_INCLUDE_DIR
        NAMES libraw/libraw.h libraw.h
        DOC "LibRaw include directory")
    find_library(DFEE_LIBRAW_LIBRARY
        NAMES raw_r libraw_r raw libraw
        DOC "LibRaw library")

    if(DFEE_LIBRAW_INCLUDE_DIR AND DFEE_LIBRAW_LIBRARY)
        add_library(dfee_libraw INTERFACE)
        target_include_directories(dfee_libraw INTERFACE ${DFEE_LIBRAW_INCLUDE_DIR})
        target_link_libraries(dfee_libraw INTERFACE ${DFEE_LIBRAW_LIBRARY})
        target_compile_definitions(dfee_core PUBLIC DFEE_HAS_LIBRAW=1)
        target_link_libraries(dfee_core PUBLIC dfee_libraw)
        message(STATUS "DFEE: LibRaw enabled (${DFEE_LIBRAW_LIBRARY})")
    elseif(DFEE_REQUIRE_LIBRAW)
        message(FATAL_ERROR
            "DFEE: LibRaw is required but was not found.\n"
            "Install dependencies with vcpkg and configure with the vcpkg toolchain.\n"
            "Expected steps on Windows:\n"
            "  1. Set VCPKG_ROOT to your vcpkg checkout.\n"
            "  2. Run: cmake --preset windows-msvc-vcpkg\n"
            "Or disable the requirement with -DDFEE_REQUIRE_LIBRAW=OFF for scaffold-only builds.")
    else()
        target_compile_definitions(dfee_core PUBLIC DFEE_HAS_LIBRAW=0)
        message(WARNING
            "DFEE: LibRaw was not found. Native RAW decode remains disabled.\n"
            "To enable it, install dependencies through vcpkg and configure with the vcpkg toolchain.\n"
            "Suggested preset after setting VCPKG_ROOT: cmake --preset windows-msvc-vcpkg")
    endif()
else()
    target_compile_definitions(dfee_core PUBLIC DFEE_HAS_LIBRAW=0)
endif()

if(DFEE_ENABLE_OPENCV)
    find_package(OpenCV CONFIG QUIET COMPONENTS core imgcodecs imgproc photo)
    if(OpenCV_FOUND)
        target_sources(dfee_core PRIVATE src/scene_input.cpp src/scene_analysis.cpp src/film_character.cpp src/scene_spatial.cpp)
        target_link_libraries(dfee_core PUBLIC opencv_core opencv_imgcodecs opencv_imgproc opencv_photo)
        target_compile_definitions(dfee_core PUBLIC DFEE_HAS_OPENCV=1)
        message(STATUS "DFEE: OpenCV enabled")
    else()
        target_compile_definitions(dfee_core PUBLIC DFEE_HAS_OPENCV=0)
        message(WARNING
            "DFEE: OpenCV was not found. Native JPEG preview encoding remains disabled.\n"
            "To enable it, install dependencies through vcpkg and configure with the vcpkg toolchain.\n"
            "Suggested preset after setting VCPKG_ROOT: cmake --preset windows-msvc-vcpkg")
    endif()
else()
    target_compile_definitions(dfee_core PUBLIC DFEE_HAS_OPENCV=0)
endif()

# zlib decodes Camera Raw XMP look tables (Adobe Color) in the native RAW developer.
find_package(ZLIB REQUIRED)
target_link_libraries(dfee_core PUBLIC ZLIB::ZLIB)

# Export: ICC profiles (LittleCMS, MIT) and the TIFF writer (libtiff, BSD-style).
find_package(lcms2 CONFIG REQUIRED)
find_package(TIFF REQUIRED)
target_link_libraries(dfee_core PUBLIC lcms2::lcms2 TIFF::TIFF)

find_package(yaml-cpp CONFIG QUIET)
if(yaml-cpp_FOUND)
    target_link_libraries(dfee_core PUBLIC yaml-cpp::yaml-cpp)
    message(STATUS "DFEE: yaml-cpp enabled")
else()
    message(FATAL_ERROR
        "DFEE: yaml-cpp is required for native profile loading.\n"
        "Install dependencies with vcpkg and configure with the vcpkg toolchain.\n"
        "Expected steps on Windows:\n"
        "  1. Set VCPKG_ROOT to your vcpkg checkout.\n"
        "  2. Run: cmake --preset windows-msvc-vcpkg")
endif()

target_include_directories(dfee_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(dfee_core PUBLIC cxx_std_20)
target_compile_definitions(dfee_core PUBLIC DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT=$<BOOL:${DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT}>)
target_compile_definitions(dfee_core PUBLIC DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT=$<BOOL:${DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT}>)

if(MSVC)
    target_compile_options(dfee_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(dfee_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# OpenMP for CPU parallelism of the per-pixel render stages (threading only; we keep the
# default x86-64/SSE2 arch baseline and do NOT force AVX, so there is no illegal-instruction
# risk on older CPUs). Optional: without it the engine builds and runs serially.
find_package(OpenMP QUIET)
if(OpenMP_CXX_FOUND)
    target_link_libraries(dfee_core PUBLIC OpenMP::OpenMP_CXX)
    target_compile_definitions(dfee_core PUBLIC DFEE_HAS_OPENMP=1)
    message(STATUS "DFEE: OpenMP enabled (${OpenMP_CXX_FLAGS})")
else()
    target_compile_definitions(dfee_core PUBLIC DFEE_HAS_OPENMP=0)
    message(STATUS "DFEE: OpenMP not found — render stages will run single-threaded")
endif()

add_executable(dfee_cli tools/dfee_cli.cpp)
target_link_libraries(dfee_cli PRIVATE dfee_core)
target_compile_definitions(dfee_cli PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")

if(DFEE_ENABLE_LIBRAW AND DFEE_LIBRAW_LIBRARY AND DFEE_ENABLE_OPENCV AND OpenCV_FOUND)
    add_executable(dfee_scene_linear tools/dfee_scene_linear.cpp)
    target_link_libraries(dfee_scene_linear PRIVATE dfee_core)
    add_executable(dfee_density_preview tools/dfee_density_preview.cpp)
    target_link_libraries(dfee_density_preview PRIVATE dfee_core)
    target_compile_definitions(dfee_density_preview PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
endif()

# Research spikes (opt-in, isolated from the shipping engine/app). Links dfee_core
# only to inherit LibRaw + OpenCV; the spikes do not touch the production pipeline.
if(DFEE_BUILD_EXPERIMENTS)
    add_executable(dfee_record_matrix_assay tools/dfee_record_matrix_assay.cpp)
    target_link_libraries(dfee_record_matrix_assay PRIVATE dfee_core)
    target_compile_definitions(dfee_record_matrix_assay PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")

    add_executable(dfee_bespoke_portra800 experiments/bespoke_portra800.cpp)
    target_link_libraries(dfee_bespoke_portra800 PRIVATE dfee_core)
    target_compile_definitions(dfee_bespoke_portra800 PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")

    # Native-RAW parity scorer: RAW vs edit-free Lightroom TIFF references.
    add_executable(dfee_parity_score experiments/parity_score.cpp)
    target_link_libraries(dfee_parity_score PRIVATE dfee_core)
    target_compile_definitions(dfee_parity_score PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
endif()

if(DFEE_BUILD_TESTS)
    enable_testing()
    # GPL upstream research is isolated; this executable is never linked or installed with the app.
    add_executable(dfee_opposed_reference EXCLUDE_FROM_ALL tools/opposed_reference.cpp)
    target_include_directories(dfee_opposed_reference PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/research-vendor/darktable-opposed")
    add_executable(dfee_opposed_bounds_reference EXCLUDE_FROM_ALL tools/opposed_reference.cpp)
    target_compile_definitions(dfee_opposed_bounds_reference PRIVATE DFEE_OPPOSED_BOUNDS_REFERENCE=1)
    target_include_directories(dfee_opposed_bounds_reference PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/research-vendor/darktable-opposed")
    # Compile the pinned float kernels as C, without linking GPL code into dfee_core.
    enable_language(C)
    add_executable(dfee_float_demosaic_reference EXCLUDE_FROM_ALL
        tools/float_demosaic_reference.cpp tools/float_demosaic_kernel.c)
    set_property(TARGET dfee_float_demosaic_reference PROPERTY C_STANDARD 11)
    add_executable(dfee_float_xtrans_reference EXCLUDE_FROM_ALL
        tools/float_demosaic_reference.cpp tools/xtrans_demosaic_kernel.c)
    set_property(TARGET dfee_float_xtrans_reference PROPERTY C_STANDARD 11)
    target_compile_definitions(dfee_float_xtrans_reference PRIVATE DFEE_XTRANS_REFERENCE=1)
    target_include_directories(dfee_float_xtrans_reference PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/research-vendor/darktable-opposed")
    if(MSVC)
        target_compile_options(dfee_float_xtrans_reference PRIVATE /W4 /fp:precise)
    endif()
    target_include_directories(dfee_float_demosaic_reference PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/research-vendor/darktable-opposed")
    if(MSVC)
        target_compile_options(dfee_float_demosaic_reference PRIVATE /W4 /fp:precise)
    endif()
    add_executable(dfee_tests tests/test_core.cpp)
    target_link_libraries(dfee_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_tests COMMAND dfee_tests)
    add_executable(dfee_export_memory_tests tests/test_export_memory.cpp)
    target_link_libraries(dfee_export_memory_tests PRIVATE dfee_core)
    add_test(NAME dfee_export_memory_tests COMMAND dfee_export_memory_tests)
    add_executable(dfee_export_settings_tests tests/test_export_settings.cpp)
    target_link_libraries(dfee_export_settings_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_export_settings_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_export_settings_tests COMMAND dfee_export_settings_tests)
    add_executable(dfee_spatial_tests tests/test_spatial.cpp)
    target_link_libraries(dfee_spatial_tests PRIVATE dfee_core)
    add_test(NAME dfee_spatial_tests COMMAND dfee_spatial_tests)
    if(OpenCV_FOUND)
        add_executable(dfee_halation_audit EXCLUDE_FROM_ALL tools/dfee_halation_audit.cpp)
        add_executable(dfee_scene_spatial_tests tests/test_scene_spatial.cpp)
        add_executable(dfee_kodachrome64_tone_reference tools/dfee_kodachrome64_tone_reference.cpp)
        target_link_libraries(dfee_kodachrome64_tone_reference PRIVATE dfee_core)
        add_test(NAME dfee_kodachrome64_tone_tests COMMAND dfee_kodachrome64_tone_reference)
        add_executable(dfee_character_cast_reference tools/dfee_character_cast_reference.cpp)
        target_link_libraries(dfee_character_cast_reference PRIVATE dfee_core)
        add_test(NAME dfee_character_cast_tests COMMAND dfee_character_cast_reference --self-test)
        target_link_libraries(dfee_scene_spatial_tests PRIVATE dfee_core)
        add_test(NAME dfee_scene_spatial_tests COMMAND dfee_scene_spatial_tests)
        if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
            set_tests_properties(dfee_scene_spatial_tests dfee_kodachrome64_tone_tests dfee_character_cast_tests PROPERTIES ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
        endif()
        target_link_libraries(dfee_halation_audit PRIVATE dfee_core)
        if(DFEE_ENABLE_LIBRAW AND DFEE_LIBRAW_LIBRARY)
            add_executable(dfee_exposure_audit EXCLUDE_FROM_ALL tools/dfee_exposure_audit.cpp)
            target_link_libraries(dfee_exposure_audit PRIVATE dfee_core)
            add_executable(dfee_highlight_comparison EXCLUDE_FROM_ALL tools/dfee_highlight_comparison.cpp)
            target_link_libraries(dfee_highlight_comparison PRIVATE dfee_core)
            add_executable(dfee_halation_reference_input EXCLUDE_FROM_ALL tools/dfee_halation_reference_input.cpp)
            target_link_libraries(dfee_halation_reference_input PRIVATE dfee_core)
            add_executable(dfee_raw_headroom_reference EXCLUDE_FROM_ALL tools/dfee_raw_headroom_reference.cpp)
            target_link_libraries(dfee_raw_headroom_reference PRIVATE dfee_core)
            add_executable(dfee_mosaic_bridge_reference EXCLUDE_FROM_ALL tools/dfee_mosaic_bridge_reference.cpp)
            target_link_libraries(dfee_mosaic_bridge_reference PRIVATE dfee_core)
            add_executable(dfee_float_raw_reference EXCLUDE_FROM_ALL tools/dfee_float_raw_reference.cpp)
            target_link_libraries(dfee_float_raw_reference PRIVATE dfee_core)
        endif()
    endif()
    add_executable(dfee_grain_memory_assay EXCLUDE_FROM_ALL tests/test_grain_memory.cpp)
    target_link_libraries(dfee_grain_memory_assay PRIVATE dfee_core)
    if(DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT AND OpenCV_FOUND)
        add_executable(dfee_readout_grain_reference tools/dfee_readout_grain_reference.cpp)
        target_link_libraries(dfee_readout_grain_reference PRIVATE dfee_core)
        add_test(NAME dfee_readout_grain_tests COMMAND dfee_readout_grain_reference --self-test)
        if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
            set_tests_properties(dfee_readout_grain_tests PROPERTIES ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
        endif()
        add_executable(dfee_grain_structure_assay EXCLUDE_FROM_ALL tools/dfee_grain_structure_assay.cpp)
        target_link_libraries(dfee_grain_structure_assay PRIVATE dfee_core)
    endif()
    set(DFEE_GRAIN_REFERENCE_LIBRARY "" CACHE FILEPATH "Pre-extraction core library for offline memory comparison")
    if(DFEE_GRAIN_REFERENCE_LIBRARY)
        if(NOT EXISTS "${DFEE_GRAIN_REFERENCE_LIBRARY}")
            message(FATAL_ERROR "DFEE_GRAIN_REFERENCE_LIBRARY does not exist")
        endif()
        get_target_property(grain_reference_links dfee_core INTERFACE_LINK_LIBRARIES)
        get_target_property(grain_reference_definitions dfee_core INTERFACE_COMPILE_DEFINITIONS)
        add_executable(dfee_grain_memory_reference EXCLUDE_FROM_ALL tests/test_grain_memory.cpp)
        target_include_directories(dfee_grain_memory_reference PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
        target_compile_definitions(dfee_grain_memory_reference PRIVATE ${grain_reference_definitions})
        target_link_libraries(dfee_grain_memory_reference PRIVATE "${DFEE_GRAIN_REFERENCE_LIBRARY}" ${grain_reference_links})
    endif()
    add_executable(dfee_analysis_tests tests/test_analysis.cpp)
    target_link_libraries(dfee_analysis_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_analysis_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_analysis_tests COMMAND dfee_analysis_tests)
    add_executable(dfee_density_tests tests/test_density.cpp)
    target_link_libraries(dfee_density_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_density_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_density_tests COMMAND dfee_density_tests)
    add_executable(dfee_develop_scan_tests tests/test_develop_scan.cpp)
    target_link_libraries(dfee_develop_scan_tests PRIVATE dfee_core)
    add_test(NAME dfee_develop_scan_tests COMMAND dfee_develop_scan_tests)
    add_executable(dfee_density_output_tests tests/test_density_output.cpp)
    target_link_libraries(dfee_density_output_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_density_output_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_density_output_tests COMMAND dfee_density_output_tests)
    add_executable(dfee_independent_material_tests tests/test_independent_material.cpp)
    target_link_libraries(dfee_independent_material_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_independent_material_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_independent_material_tests COMMAND dfee_independent_material_tests)
    add_executable(dfee_material_reference EXCLUDE_FROM_ALL tools/dfee_material_reference.cpp)
    target_link_libraries(dfee_material_reference PRIVATE dfee_core)
    if(DFEE_ENABLE_LIBRAW AND DFEE_LIBRAW_LIBRARY AND DFEE_ENABLE_OPENCV AND OpenCV_FOUND)
        add_executable(dfee_scene_input_tests tests/test_scene_input.cpp)
        target_link_libraries(dfee_scene_input_tests PRIVATE dfee_core)
        add_test(NAME dfee_scene_input_tests COMMAND dfee_scene_input_tests)
        add_executable(dfee_scene_linear_tests tests/test_scene_linear.cpp)
        target_link_libraries(dfee_scene_linear_tests PRIVATE dfee_core)
        add_test(NAME dfee_scene_linear_tests COMMAND dfee_scene_linear_tests)
        if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
            set_tests_properties(dfee_scene_linear_tests dfee_scene_input_tests PROPERTIES ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin;PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin")
        endif()
    endif()
    # When built against vcpkg, some dependency DLLs (e.g. LibRaw's raw_r.dll) are not
    # applocal-deployed next to the exe, so ctest cannot find them. Prepend the vcpkg
    # bin directories to PATH for the test run.
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        set_tests_properties(dfee_tests dfee_export_settings_tests dfee_spatial_tests dfee_analysis_tests dfee_density_tests dfee_density_output_tests dfee_independent_material_tests PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin;PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin")
    endif()
    # Session-level tests: golden preview references, profile cache, look proxies.
    add_executable(dfee_session_tests tests/test_session.cpp)
    target_link_libraries(dfee_session_tests PRIVATE dfee_core)
    target_compile_definitions(dfee_session_tests PRIVATE DFEE_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME dfee_session_tests COMMAND dfee_session_tests)
    add_test(NAME dfee_analysis_session_tests COMMAND dfee_session_tests --analysis-v2)
    add_test(NAME dfee_spatial_session_tests COMMAND dfee_session_tests --spatial)
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        set_tests_properties(dfee_session_tests dfee_analysis_session_tests dfee_spatial_session_tests PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin;PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin")
    endif()
endif()

if(DFEE_BUILD_PYTHON)
    find_package(Python3 COMPONENTS Interpreter Development.Module QUIET)
    if(Python3_Development.Module_FOUND)
        add_library(dfee_native MODULE bindings/python/dfee_native_module.cpp)
        target_link_libraries(dfee_native PRIVATE dfee_core Python3::Module)
        target_include_directories(dfee_native PRIVATE ${Python3_INCLUDE_DIRS})
        set_target_properties(dfee_native PROPERTIES PREFIX "")
        if(WIN32)
            set_target_properties(dfee_native PROPERTIES SUFFIX ".pyd")
        endif()
    else()
        message(WARNING "Python3 development module was not found; dfee_native will not be built.")
    endif()
endif()

if(DFEE_ENABLE_CUDA)
    include(CheckLanguage)
    check_language(CUDA)
    if(CMAKE_CUDA_COMPILER)
        enable_language(CUDA)
        add_library(dfee_cuda STATIC cuda/cuda_stub.cu)
        target_link_libraries(dfee_cuda PUBLIC dfee_core)
        target_compile_features(dfee_cuda PUBLIC cxx_std_20)
        target_compile_definitions(dfee_core PUBLIC DFEE_CUDA_COMPILED=1)
    else()
        message(WARNING "DFEE_ENABLE_CUDA is ON, but no CUDA compiler was found. Building CPU engine only.")
    endif()
endif()
