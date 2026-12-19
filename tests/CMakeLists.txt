include(GoogleTest)

function(add_gtest TARGET SRC)
    add_executable(${TARGET} ${SRC})
    target_link_libraries(${TARGET} PRIVATE
        project_options
        common_lib
        $<$<BOOL:${RUZ_TRACKER_BUILD_SERVER}>:server_lib>
        $<$<BOOL:${RUZ_TRACKER_BUILD_CLIENT}>:client_lib>
        GTest::gtest_main
    )

    gtest_discover_tests(${TARGET} PROPERTIES TIMEOUT 60)
endfunction()

set(COMMON_TEST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/common/test_dto.cpp
)

if(RUZ_TRACKER_BUILD_CLIENT)
    set(CLIENT_TEST_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/client/test_config.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/client/test_file_token_storage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/client/test_http_api_client.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/client/test_async_api_client.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/client/test_controller.cpp
    )
endif()

if(RUZ_TRACKER_BUILD_SERVER)

    set(SERVER_TEST_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/server/test_config.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/server/test_dates.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/server/test_routes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/server/test_database.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/server/test_routes_with_database.cpp
    )
endif()

if(RUZ_TRACKER_BUILD_SERVER AND RUZ_TRACKER_BUILD_CLIENT)
    set(INTEGRATION_TEST_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/test_client_server.cpp
    )
endif()

foreach(TEST_FILE ${COMMON_TEST_SOURCES} ${CLIENT_TEST_SOURCES} ${SERVER_TEST_SOURCES}
        ${INTEGRATION_TEST_SOURCES})
    get_filename_component(TEST_NAME ${TEST_FILE} NAME_WE)
    get_filename_component(TEST_DIR ${TEST_FILE} DIRECTORY)
    get_filename_component(TEST_GROUP ${TEST_DIR} NAME)

    add_gtest(${TEST_GROUP}_${TEST_NAME} ${TEST_FILE})
endforeach()
