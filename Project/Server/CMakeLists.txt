cmake_minimum_required(VERSION 3.16)

project(CustomGit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


add_library(server_core STATIC
    src/ServerDatabase.cpp
    src/ServerCommandExecutor.cpp
    src/ServerListener.cpp
)

target_include_directories(server_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(WIN32)
    target_link_libraries(server_core PUBLIC ws2_32)
    target_compile_definitions(server_core PUBLIC _WIN32_WINNT=0x0601)
endif()

add_executable(customgit_server
    src/Server.cpp
)

target_link_libraries(customgit_server PRIVATE server_core)

find_package(Threads REQUIRED)
target_link_libraries(customgit_server PRIVATE Threads::Threads)


include(CTest)

if(BUILD_TESTING)
 
    find_package(Catch2 3 QUIET)

    if(Catch2_FOUND)
        set(CATCH2_TARGET Catch2::Catch2WithMain)
        message(STATUS "Catch2 v3 found: ${Catch2_VERSION}")
    else()
        find_package(Catch2 2 QUIET)
        if(Catch2_FOUND)
            set(CATCH2_TARGET Catch2::Catch2)
            message(STATUS "Catch2 v2 found: ${Catch2_VERSION}")
        endif()
    endif()

    if(NOT Catch2_FOUND)
        message(STATUS "Catch2 not found, fetching via FetchContent...")
        include(FetchContent)
        FetchContent_Declare(
            Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG        v3.5.2
        )
        FetchContent_MakeAvailable(Catch2)
        list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
        set(CATCH2_TARGET Catch2::Catch2WithMain)
    endif()

   
    add_executable(unit_tests
        tests/test_server_db.cpp
        tests/test_endian.cpp
        # tests/test_parser.cpp   
    )

    target_link_libraries(unit_tests PRIVATE
        server_core
        ${CATCH2_TARGET}
    )

   
    include(Catch)
    catch_discover_tests(unit_tests
        TEST_PREFIX "unit."
        PROPERTIES LABELS "unit"
    )
endif()