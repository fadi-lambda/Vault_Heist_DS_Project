cmake_minimum_required(VERSION 3.22)

if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
        "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>"
    )
endif()

project(Vault_Heist LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

find_package(SFML CONFIG REQUIRED COMPONENTS Graphics Audio)
find_package(GTest CONFIG REQUIRED)

# Main application
add_executable(Vault_Heist
    src/main.cpp
    src/benchmark/Benchmark.cpp
    src/events/EventLog.cpp
    src/game/Json.cpp
    src/game/LevelLoader.cpp
    src/game/Scoring.cpp
    src/game/HintSystem.cpp
    src/game/EndlessMode.cpp
    src/game/SaveManager.cpp
    src/gui/LayoutEngine.cpp
    src/gui/Renderer.cpp
    src/gui/AnimationController.cpp
    src/gui/UndoStack.cpp
    src/gui/ToastQueue.cpp
    src/gui/Ui.cpp
    src/gui/ScoreLog.cpp
    src/gui/DragDrop.cpp
    src/gui/DragDropView.cpp
    src/structures/MaxHeap.cpp
    src/structures/AVLTree.cpp
    src/structures/BinaryTree.cpp
    src/structures/BST.cpp
)

target_include_directories(Vault_Heist
    PRIVATE include
)

if(MSVC)
    target_compile_options(Vault_Heist PRIVATE /Z7 /EHsc)
endif()

target_link_libraries(Vault_Heist
    PRIVATE SFML::Graphics SFML::Audio
)

if(EXISTS "${CMAKE_SOURCE_DIR}/assets")
    add_custom_command(TARGET Vault_Heist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets"
            "${CMAKE_BINARY_DIR}/assets"
        COMMENT "Copying assets/ to ${CMAKE_BINARY_DIR}/assets/"
    )
endif()

# Benchmarks (Section 10)
add_executable(Vault_Heist_Benchmarks
    benchmarks/BenchmarkSuite.cpp
    src/structures/MaxHeap.cpp
    src/structures/AVLTree.cpp
)

target_include_directories(Vault_Heist_Benchmarks
    PRIVATE include
)

if(MSVC)
    target_compile_options(Vault_Heist_Benchmarks PRIVATE /Z7 /EHsc)
endif()

# Deliverable 02: Escape Network
file(GLOB ESCAPE_NETWORK_SOURCES CONFIGURE_DEPENDS
    "escape_network/src/*.cpp"
)

add_executable(VaultHeist_EscapeNetwork
    ${ESCAPE_NETWORK_SOURCES}
)

target_include_directories(VaultHeist_EscapeNetwork
    PRIVATE escape_network/include
)

if(MSVC)
    target_compile_options(VaultHeist_EscapeNetwork PRIVATE /Z7 /EHsc)
endif()

target_link_libraries(VaultHeist_EscapeNetwork
    PRIVATE SFML::Graphics SFML::Audio
)

# Launcher (thin 4th executable)
file(GLOB LAUNCHER_SOURCES CONFIGURE_DEPENDS
    "launcher/src/*.cpp"
)

add_executable(VaultHeistLauncher
    ${LAUNCHER_SOURCES}
)

target_include_directories(VaultHeistLauncher
    PRIVATE launcher/include include
)

if(MSVC)
    target_compile_options(VaultHeistLauncher PRIVATE /Z7 /EHsc)
endif()

target_link_libraries(VaultHeistLauncher
    PRIVATE SFML::Graphics SFML::Audio
)

# Tests
add_subdirectory(tests)
add_subdirectory(escape_network/tests)
