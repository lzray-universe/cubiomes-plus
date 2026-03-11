cmake_minimum_required(VERSION 3.20)
project(cubiomes LANGUAGES C CXX)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CUBIOMES_ENABLE_SIMD "Enable SIMD dispatch helpers" ON)
option(CUBIOMES_ENABLE_TESTING "Build unit tests" ON)

include(CTest)

include(CheckCXXCompilerFlag)
if (MSVC AND CUBIOMES_ENABLE_SIMD)
    check_cxx_compiler_flag("/arch:AVX2" CUBIOMES_MSVC_HAS_ARCH_AVX2)
    check_cxx_compiler_flag("/arch:AVX512" CUBIOMES_MSVC_HAS_ARCH_AVX512)
endif()

set(CUBIOMES_C_HEADERS
    include/cubiomes/biomenoise.h
    include/cubiomes/biomes.h
    include/cubiomes/finders.h
    include/cubiomes/generator.h
    include/cubiomes/layers.h
    include/cubiomes/noise.h
    include/cubiomes/quadbase.h
    include/cubiomes/rng.h
    include/cubiomes/simd.h
    include/cubiomes/util.h
)

set(CUBIOMES_CPP_HEADERS
    include/finders/CAbi.hpp
    include/finders/Filters.hpp
    include/finders/Finders.hpp
    include/finders/Properties.hpp
    include/finders/Route.hpp
    include/finders/Spawn.hpp
    include/finders/Structure.hpp
    include/finders/Types.hpp
    include/finders/Validation.hpp
)

set(CUBIOMES_CORE_SOURCES
    src/core/biomenoise.cpp
    src/core/biomes.cpp
    src/core/generator.cpp
    src/core/layers.cpp
    src/core/noise.cpp
    src/core/quadbase.cpp
    src/core/simd.cpp
    src/core/simd_avx2.cpp
    src/core/simd_avx512.cpp
    src/core/util.cpp
)

set(CUBIOMES_FINDER_SOURCES
    src/Finders/BackendFilters.cpp
    src/Finders/BackendProperties.cpp
    src/Finders/BackendSpawn.cpp
    src/Finders/BackendStructure.cpp
    src/Finders/BackendValidation.cpp
    src/Finders/BiomeRoute.cpp
    src/Finders/Filters.cpp
    src/Finders/MonumentScanner.cpp
    src/Finders/Properties.cpp
    src/Finders/Route.cpp
    src/Finders/Spawn.cpp
    src/Finders/StructureSearch.cpp
    src/Finders/Structure.cpp
    src/Finders/Validation.cpp
)

set(CUBIOMES_SOURCES
    ${CUBIOMES_CORE_SOURCES}
    ${CUBIOMES_FINDER_SOURCES}
)

set(CUBIOMES_QUERY_SOURCES
    src/query/App.cpp
    src/query/Common.cpp
    src/query/Commands.cpp
    src/query/main.cpp
)

add_library(cubiomes_obj OBJECT ${CUBIOMES_SOURCES})
set_property(TARGET cubiomes_obj PROPERTY POSITION_INDEPENDENT_CODE ON)

if (MSVC)
    set_source_files_properties(
        ${CUBIOMES_CORE_SOURCES}
        src/Finders/BackendFilters.cpp
        src/Finders/BackendProperties.cpp
        src/Finders/BackendSpawn.cpp
        src/Finders/BackendStructure.cpp
        src/Finders/BackendValidation.cpp
        PROPERTIES COMPILE_OPTIONS "/W1;/wd4245;/wd4701;/wd4702"
    )
endif()

if (MSVC AND CUBIOMES_ENABLE_SIMD)
    if (CUBIOMES_MSVC_HAS_ARCH_AVX2)
        set_property(SOURCE src/core/simd_avx2.cpp APPEND PROPERTY COMPILE_OPTIONS "/arch:AVX2")
    endif()
    if (CUBIOMES_MSVC_HAS_ARCH_AVX512)
        set_property(SOURCE src/core/simd_avx512.cpp APPEND PROPERTY COMPILE_OPTIONS "/arch:AVX512")
    endif()
endif()

target_include_directories(cubiomes_obj
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/cubiomes>
        $<INSTALL_INTERFACE:include>
        $<INSTALL_INTERFACE:include/cubiomes>
)

if (WIN32)
    target_compile_definitions(cubiomes_obj PRIVATE _WIN32 _CRT_SECURE_NO_WARNINGS)
endif()

if (MSVC)
    target_compile_options(cubiomes_obj PRIVATE
        $<$<COMPILE_LANGUAGE:C>:/W4 /wd4244 /wd4267>
        $<$<COMPILE_LANGUAGE:CXX>:/W4 /EHsc /permissive- /wd4201 /wd4244 /wd4267 /wd4305>
        $<$<CONFIG:Release>:/GL /Gw /Gy /Oi /Ot>
    )
else()
    target_compile_options(cubiomes_obj PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wpedantic>
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
    )
endif()

add_library(cubiomes SHARED $<TARGET_OBJECTS:cubiomes_obj>)
add_library(cubiomes_static STATIC $<TARGET_OBJECTS:cubiomes_obj>)

target_link_libraries(cubiomes PUBLIC cubiomes_obj)
target_link_libraries(cubiomes_static PUBLIC cubiomes_obj)

set_target_properties(cubiomes PROPERTIES OUTPUT_NAME cubiomes)
if (WIN32)
    set_target_properties(cubiomes_static PROPERTIES OUTPUT_NAME cubiomes_static)
else()
    set_target_properties(cubiomes_static PROPERTIES OUTPUT_NAME cubiomes)
endif()

if (MSVC)
    target_link_options(cubiomes PRIVATE $<$<CONFIG:Release>:/LTCG>)
endif()

add_executable(cubiomes_monument_bench tests/monument_bench.cpp)
target_link_libraries(cubiomes_monument_bench PRIVATE cubiomes_static)
target_include_directories(cubiomes_monument_bench PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/cubiomes
)
add_executable(cubiomes_structure_group_bench tests/structure_group_bench.cpp)
target_link_libraries(cubiomes_structure_group_bench PRIVATE cubiomes_static)
target_include_directories(cubiomes_structure_group_bench PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/cubiomes
)
add_executable(cubiomes_query ${CUBIOMES_QUERY_SOURCES})
target_link_libraries(cubiomes_query PRIVATE cubiomes_static)
target_include_directories(cubiomes_query PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/query
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/cubiomes
)
if (MSVC)
    target_link_options(cubiomes_monument_bench PRIVATE $<$<CONFIG:Release>:/LTCG>)
    target_link_options(cubiomes_structure_group_bench PRIVATE $<$<CONFIG:Release>:/LTCG>)
    target_link_options(cubiomes_query PRIVATE $<$<CONFIG:Release>:/LTCG>)
endif()

if (CUBIOMES_ENABLE_TESTING)
    find_package(GTest CONFIG QUIET)
    if (NOT GTest_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    include(GoogleTest)

    add_executable(cubiomes_structure_search_test tests/structure_search_driver.cpp)
    target_link_libraries(cubiomes_structure_search_test PRIVATE cubiomes_static GTest::gtest_main)
    target_include_directories(cubiomes_structure_search_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/cubiomes
    )
    gtest_discover_tests(cubiomes_structure_search_test DISCOVERY_MODE PRE_TEST)

    add_executable(cubiomes_biome_route_test tests/biome_route_driver.cpp)
    target_link_libraries(cubiomes_biome_route_test PRIVATE cubiomes_static GTest::gtest_main)
    target_include_directories(cubiomes_biome_route_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/cubiomes
    )
    gtest_discover_tests(cubiomes_biome_route_test DISCOVERY_MODE PRE_TEST)

    if (MSVC)
        target_link_options(cubiomes_structure_search_test PRIVATE $<$<CONFIG:Release>:/LTCG>)
        target_link_options(cubiomes_biome_route_test PRIVATE $<$<CONFIG:Release>:/LTCG>)
    endif()
endif()

install(TARGETS cubiomes cubiomes_static
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)
install(FILES ${CUBIOMES_C_HEADERS} DESTINATION include/cubiomes)
install(FILES ${CUBIOMES_CPP_HEADERS} DESTINATION include/finders)
