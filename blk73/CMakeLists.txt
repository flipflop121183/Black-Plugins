# ── BLK-73 DSP core (header-only, JUCE-free) ─────────────────────────────────
add_library(blk73_dsp INTERFACE)
target_include_directories(blk73_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/dsp)

# ── Unit tests ───────────────────────────────────────────────────────────────
file(GLOB BLK73_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
add_executable(blk73_tests ${BLK73_TEST_SOURCES})
target_link_libraries(blk73_tests PRIVATE blk73_dsp)
target_include_directories(blk73_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
if(MSVC)
    target_compile_options(blk73_tests PRIVATE /W4)
else()
    target_compile_options(blk73_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME blk73_tests COMMAND blk73_tests)

if(NOT BLK73_TESTS_ONLY)
    add_subdirectory(plugin)
endif()
