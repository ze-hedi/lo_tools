# Java binding (jar lo-tools), over lo_tools_c with the Foreign Function & Memory API: JDK 22+
find_package(Java 22 REQUIRED COMPONENTS Development)
find_program(MAVEN_EXECUTABLE mvn REQUIRED)
# Maven runs on the JDK found above
get_filename_component(LO_TOOLS_JAVA_HOME "${Java_JAVAC_EXECUTABLE}" REALPATH)
get_filename_component(LO_TOOLS_JAVA_HOME "${LO_TOOLS_JAVA_HOME}" DIRECTORY)
get_filename_component(LO_TOOLS_JAVA_HOME "${LO_TOOLS_JAVA_HOME}" DIRECTORY)

set(LO_TOOLS_MAVEN
        ${CMAKE_COMMAND} -E env JAVA_HOME=${LO_TOOLS_JAVA_HOME}
        ${MAVEN_EXECUTABLE} -q -B -f ${CMAKE_CURRENT_SOURCE_DIR}/pom.xml
        -DbuildDir=${CMAKE_CURRENT_BINARY_DIR}/target
        -Dlo_tools.library=$<TARGET_FILE:lo_tools_c>
        -Dlo_tools.test_data=${PROJECT_SOURCE_DIR}/tests/data
)

file(GLOB_RECURSE LO_TOOLS_JAVA_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/main/*.java)
set(LO_TOOLS_JAR ${CMAKE_CURRENT_BINARY_DIR}/target/lo-tools-0.1.0.jar)
add_custom_command(OUTPUT ${LO_TOOLS_JAR}
        COMMAND ${LO_TOOLS_MAVEN} -DskipTests package
        DEPENDS ${LO_TOOLS_JAVA_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/pom.xml
        COMMENT "Building the Java binding with Maven"
        VERBATIM)
add_custom_target(lo_tools_java ALL DEPENDS ${LO_TOOLS_JAR} lo_tools_c)

if (LO_TOOLS_TESTS)
    add_test(NAME java.junit COMMAND ${LO_TOOLS_MAVEN} test)
    set_tests_properties(java.junit PROPERTIES TIMEOUT 600)
endif ()
