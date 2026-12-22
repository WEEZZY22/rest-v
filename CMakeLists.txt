cmake_minimum_required(VERSION 3.10)
project(rest_c_server VERSION 1.0)

# ----------------------------------------------------------------------------
# Стандарт C++17 (нужен для inline-переменных и structured bindings)
# ----------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ----------------------------------------------------------------------------
# Собираем все .cpp и .hpp файлы проекта
# ----------------------------------------------------------------------------
file(GLOB_RECURSE SOURCES "main.cpp" "src/**/*.hpp" "src/**/*.cpp")
add_executable(rest_server ${SOURCES})

# ----------------------------------------------------------------------------
# Многопоточность (используется httplib.h)
# ----------------------------------------------------------------------------
find_package(Threads REQUIRED)
target_link_libraries(rest_server PRIVATE Threads::Threads)

# ----------------------------------------------------------------------------
# Платформенные зависимости
# ----------------------------------------------------------------------------
if(WIN32)
    # Windows: сокеты линкуются отдельно
    target_link_libraries(rest_server PRIVATE ws2_32)
else()
    # Linux / macOS: системная SQLite
    find_package(SQLite3 REQUIRED)
    # Имя импортированной цели зависит от версии CMake: старый модуль
    # FindSQLite3 (например, в CMake 3.28 из Ubuntu 24.04) создаёт только
    # SQLite::SQLite3, новый - SQLite3::SQLite3.
    if(TARGET SQLite3::SQLite3)
        set(REST_SQLITE_TARGET SQLite3::SQLite3)
    else()
        set(REST_SQLITE_TARGET SQLite::SQLite3)
    endif()
    target_link_libraries(rest_server PRIVATE ${REST_SQLITE_TARGET})
endif()

# ----------------------------------------------------------------------------
# Индивидуальное задание: тесты модуля variant_mine.hpp и консоль для проверки
# ----------------------------------------------------------------------------
foreach(tool test_variant_mine try_reserve)
    add_executable(${tool} tests/${tool}.cpp)
    target_include_directories(${tool} PRIVATE ${CMAKE_SOURCE_DIR})
    if(MSVC)
        target_compile_options(${tool} PRIVATE /utf-8)
    endif()
endforeach()

# Тесты выполняются сразу после сборки; хотя бы одна ошибка - сборка не прошла.
add_custom_command(TARGET test_variant_mine POST_BUILD
    COMMAND $<TARGET_FILE:test_variant_mine>
    COMMENT "variant_mine: unit tests")

enable_testing()
add_test(NAME reserve_module COMMAND test_variant_mine)
