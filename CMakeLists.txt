cmake_minimum_required(VERSION 3.20)
project(textbased_rogue_like CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(/utf-8 /W4)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

include(FetchContent)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_MakeAvailable(json)

add_executable(textbased_rogue_like src/main.cpp src/Hud.cpp src/Sight.cpp)
target_link_libraries(textbased_rogue_like PRIVATE nlohmann_json::nlohmann_json)

enable_testing()
add_executable(wrap_test tests/wrap_test.cpp)
add_test(NAME wrap_test COMMAND wrap_test)
