cmake_minimum_required(VERSION 3.16)
project(SemestaBerbicaraSIA LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
    add_compile_options(/utf-8)
endif()

# Tambahkan path dependensi lokal jika tersedia (untuk lingkungan tanpa root)
if(EXISTS "$ENV{HOME}/.local/deps/usr")
    list(APPEND CMAKE_PREFIX_PATH
        "$ENV{HOME}/.local/deps/usr"
        "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu"
        "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu/cmake"
    )
    include_directories(SYSTEM
        "$ENV{HOME}/.local/deps/usr/include"
        "$ENV{HOME}/.local/deps/usr/include/x86_64-linux-gnu"
        "$ENV{HOME}/.local/deps/usr/include/mariadb"
    )
    link_directories(
        "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu"
    )
endif()

find_package(OpenSSL REQUIRED)
find_package(Drogon CONFIG REQUIRED)

# 1. Modul Engine Akuntansi murni (bebas HTTP)
add_library(semesta_engine STATIC
    src/engine/AccountingEngine.cpp
    src/engine/PasswordHasher.cpp
)
target_include_directories(semesta_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(semesta_engine PUBLIC
    OpenSSL::Crypto
    OpenSSL::SSL
)

# 2. Server REST API Drogon + Static File Server
add_executable(semesta_server
    src/main.cpp
    src/engine/DbJournalService.cpp
    src/engine/KronologiImporter.cpp
    src/controllers/AuthController.cpp
    src/controllers/MasterController.cpp
    src/controllers/PembelianController.cpp
    src/controllers/PenjualanController.cpp
    src/controllers/PersediaanController.cpp
    src/controllers/PenggajianController.cpp
    src/controllers/PelaporanController.cpp
)
target_include_directories(semesta_server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(semesta_server PRIVATE
    semesta_engine
    Drogon::Drogon
)
if(EXISTS "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu")
    set_target_properties(semesta_server PROPERTIES
        BUILD_RPATH "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu"
    )
    if(UNIX AND NOT APPLE)
        target_link_options(semesta_server PRIVATE "-Wl,--disable-new-dtags")
    endif()
endif()

# 3. Unit Test GoogleTest
enable_testing()
find_package(GTest CONFIG QUIET)
if(GTest_FOUND)
    add_executable(test_accounting_engine
        tests/test_accounting_engine.cpp
    )
    target_link_libraries(test_accounting_engine PRIVATE
        semesta_engine
        GTest::gtest
        GTest::gtest_main
    )
    if(EXISTS "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu")
        set_target_properties(test_accounting_engine PROPERTIES
            BUILD_RPATH "$ENV{HOME}/.local/deps/usr/lib/x86_64-linux-gnu"
        )
    endif()
    add_test(NAME AccountingEngineTests COMMAND test_accounting_engine)
endif()
