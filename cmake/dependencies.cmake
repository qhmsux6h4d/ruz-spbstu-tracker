include(FetchContent)

option(FETCH_DEPS "Use FetchContent instead of find_package" ON)

function(add_dependency target_name pkg_name url tag)
    if(NOT FETCH_DEPS)
        find_package(${pkg_name} REQUIRED)
    else()
        FetchContent_Declare(${target_name} GIT_REPOSITORY ${url} GIT_TAG ${tag})
        FetchContent_MakeAvailable(${target_name})
    endif()
endfunction()

if(MSVC)
    set(CMAKE_DISABLE_FIND_PACKAGE_ZLIB TRUE CACHE BOOL "" FORCE)
    set(CMAKE_DISABLE_FIND_PACKAGE_Brotli TRUE CACHE BOOL "" FORCE)
endif()

if(BUILD_SERVER)
    set(HTTPLIB_REQUIRE_OPENSSL ON CACHE BOOL "" FORCE)
else()
    set(HTTPLIB_REQUIRE_OPENSSL OFF CACHE BOOL "" FORCE)
endif()

add_dependency(
    nlohmann_json
    nlohmann_json
    https://github.com/nlohmann/json.git
    v3.12.0
)

add_dependency(
    cpp-httplib
    httplib
    https://github.com/yhirose/cpp-httplib.git
    v0.65.0
)

add_dependency(
    ftxui
    ftxui
    https://github.com/ArthurSonzogni/FTXUI.git
    v7.0.0
)

if(BUILD_SERVER)
add_dependency(
    libpqxx
    libpqxx
    https://github.com/jtv/libpqxx.git
    8.0.2
)
endif()

if(ENABLE_TESTS)
    add_dependency(
        googletest
        GTest
        https://github.com/google/googletest.git
        v1.18.0
    )
endif()
