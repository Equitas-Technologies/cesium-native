add_library(CesiumAsync "")

configure_cesium_library(CesiumAsync)

cesium_glob_files(CESIUM_ASYNC_SOURCES src/*.cpp)
cesium_glob_files(CESIUM_ASYNC_HEADERS src/*.h)
cesium_glob_files(CESIUM_ASYNC_PUBLIC_HEADERS include/CesiumAsync/*.h)
cesium_glob_files(CESIUM_ASYNC_TEST_SOURCES test/*.cpp)
cesium_glob_files(CESIUM_ASYNC_TEST_HEADERS test/*.h)

if(CESIUM_DISABLE_SQLITE)
    list(FILTER CESIUM_ASYNC_SOURCES EXCLUDE REGEX "/Sqlite(Cache|Helper)\\.cpp$")
    list(FILTER CESIUM_ASYNC_PUBLIC_HEADERS EXCLUDE REGEX "/(SqliteCache|SqliteHelper|cesium-sqlite3)\\.h$")
    list(FILTER CESIUM_ASYNC_TEST_SOURCES EXCLUDE REGEX "/TestDiskCache\\.cpp$")
endif()

set_target_properties(CesiumAsync
    PROPERTIES
        TEST_SOURCES "${CESIUM_ASYNC_TEST_SOURCES}"
        TEST_HEADERS "${CESIUM_ASYNC_TEST_HEADERS}"
)

set_target_properties(CesiumAsync
    PROPERTIES
    PUBLIC_HEADER "${CESIUM_ASYNC_PUBLIC_HEADERS}"
)

target_sources(
    CesiumAsync
    PRIVATE
        ${CESIUM_ASYNC_SOURCES}
        ${CESIUM_ASYNC_HEADERS}
        ${CESIUM_ASYNC_PUBLIC_HEADERS}
)

cesium_target_include_directories(
    TARGET
        CesiumAsync
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src/
)

target_link_libraries(CesiumAsync
    PUBLIC
        CesiumUtility
        spdlog::spdlog
        Async++
)

if(NOT CESIUM_DISABLE_SQLITE)
    target_link_libraries(CesiumAsync PRIVATE unofficial::sqlite3::sqlite3)
endif()

if(NOT CESIUM_DISABLE_LMDB)
    target_link_libraries(CesiumAsync PRIVATE unofficial::lmdb::lmdb)
    target_compile_definitions(CesiumAsync PRIVATE CESIUM_ASYNC_LMDB)
endif()


if (PRIVATE_CESIUM_SQLITE)
  target_compile_definitions(CesiumAsync PUBLIC PRIVATE_CESIUM_SQLITE)
endif()
