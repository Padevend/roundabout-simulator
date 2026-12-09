cmake_minimum_required(VERSION 3.16)
project(rond_point LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(rb_configure_warnings target_name)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        )
    endif()
endfunction()

# Couche 1a : math/ (primitives algorithmiques sans aucune notion de rond-point)
add_library(rb_math STATIC
    src/math/petri/PetriNet.cpp
    src/math/automata/TimedAutomaton.cpp
    src/math/graph/DirectedGraph.cpp
    src/math/banker/Banker.cpp
    src/math/verification/StateSpaceExplorer.cpp
)
target_include_directories(rb_math PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/math
)
rb_configure_warnings(rb_math)

# Couche 1b : domain/ (logique métier construite sur math/)
add_library(rb_domain STATIC
    src/domain/TrafficLightCycle.cpp
    src/domain/AdmissionPolicy.cpp
    src/domain/RoundaboutBuilder.cpp
    src/domain/EmergencyProtocol.cpp
    src/domain/InvariantChecker.cpp
    src/domain/DeadlockDetector.cpp
    src/domain/Simulation.cpp
)
target_include_directories(rb_domain PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/domain
)
target_link_libraries(rb_domain PRIVATE rb_math)
rb_configure_warnings(rb_domain)

# Couche 2 : app/ (contrôleur, commandes, dépôts d'instantanés)
add_library(rb_app STATIC
    src/app/SimulationRepository.cpp
    src/app/ScenarioCatalog.cpp
    src/app/SimulationController.cpp
)
target_include_directories(rb_app PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/app
)
target_link_libraries(rb_app PRIVATE rb_domain)
rb_configure_warnings(rb_app)

# Couche 3 : ui/ (SDL2 + SDL2_ttf uniquement, dépend exclusivement de app/)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(SDL2 QUIET sdl2)
    pkg_check_modules(SDL2_TTF QUIET SDL2_ttf)
endif()

if(NOT SDL2_FOUND)
    find_package(SDL2 QUIET)
endif()
if(NOT SDL2_TTF_FOUND)
    find_package(SDL2_ttf QUIET)
endif()

if(SDL2_FOUND AND SDL2_TTF_FOUND)
    add_library(rb_ui STATIC
        src/ui/RoundaboutLayout.cpp
        src/ui/Widgets.cpp
        src/ui/Renderer.cpp
        src/ui/Panels.cpp
        src/ui/Application.cpp
    )
    target_include_directories(rb_ui PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${SDL2_INCLUDE_DIRS}
        ${SDL2_TTF_INCLUDE_DIRS}
    )
    target_link_libraries(rb_ui PRIVATE
        rb_app
        ${SDL2_LIBRARIES}
        ${SDL2_TTF_LIBRARIES}
    )
    rb_configure_warnings(rb_ui)

    add_executable(rond_point src/main.cpp)
    target_link_libraries(rond_point PRIVATE rb_ui rb_app rb_domain)
    rb_configure_warnings(rond_point)
else()
    message(STATUS "SDL2 / SDL2_ttf dev introuvables : cibles rb_ui et rond_point ignorées (rb_math, rb_domain, rb_app et rb_tests actifs).")
endif()

# Tests unitaires et d'intégration
enable_testing()
add_executable(rb_tests
    tests/test_main.cpp
    tests/test_math.cpp
    tests/test_domain.cpp
    tests/test_scenarios.cpp
)
target_link_libraries(rb_tests PRIVATE rb_app rb_domain rb_math)
rb_configure_warnings(rb_tests)
add_test(NAME rb_tests COMMAND rb_tests)
