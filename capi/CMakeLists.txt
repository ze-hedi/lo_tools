# C interface of the multisolver interface (shared library lo_tools_c), used by the Java binding
add_library(lo_tools_c SHARED lo_tools_c.cpp)
target_include_directories(lo_tools_c PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(lo_tools_c PRIVATE antaresXpansion::solvers)
# Only the lo_* functions are exported
set_target_properties(lo_tools_c PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_compile_definitions(lo_tools_c PRIVATE LO_TOOLS_C_BUILD)

if (LO_TOOLS_TESTS)
    add_executable(lo_tools_c_tests tests/test_capi.cpp)
    target_link_libraries(lo_tools_c_tests PRIVATE lo_tools_c GTest::gtest_main)
    target_compile_definitions(lo_tools_c_tests PRIVATE TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data")
    gtest_discover_tests(lo_tools_c_tests TEST_PREFIX "capi." DISCOVERY_MODE PRE_TEST)
endif ()
