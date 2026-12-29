# Python bindings of the multisolver interface (module lo_tools)
include(FetchContent)
FetchContent_Declare(pybind11
        URL https://github.com/pybind/pybind11/archive/refs/tags/v2.13.6.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(PYBIND11_FINDPYTHON ON)
FetchContent_MakeAvailable(pybind11)

pybind11_add_module(lo_tools lo_tools.cpp)
target_link_libraries(lo_tools PRIVATE antaresXpansion::solvers)

if (LO_TOOLS_TESTS)
    add_test(NAME python.pytest COMMAND ${Python_EXECUTABLE} -m pytest -q -p no:cacheprovider ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    set_tests_properties(python.pytest PROPERTIES ENVIRONMENT "PYTHONPATH=$<TARGET_FILE_DIR:lo_tools>")
endif ()
