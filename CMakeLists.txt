cmake_minimum_required(VERSION 3.25)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "14.4" CACHE STRING
        "Minimum macOS version supported by STG Evolved")
endif()

project(stg_evolved_feasibility VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32)
    # Windows' min/max macros conflict with std::min and std::max.
    add_compile_definitions(NOMINMAX)
endif()

if(WIN32)
    find_package(Qt6 6.12.1 EXACT REQUIRED COMPONENTS Core Test Widgets Concurrent)
else()
    find_package(Qt6 6.12...<6.13 REQUIRED COMPONENTS Core Test Widgets Concurrent)
endif()
qt_standard_project_setup()

if(WIN32)
    # Conan's imported target supplies Net-SNMP and its transitive dependencies.
    find_package(net-snmp CONFIG REQUIRED)
    set(STG_SNMP_LIBRARIES net-snmp::net-snmp ws2_32)
    find_program(NETSNMPD_EXECUTABLE NAMES snmpd)
else()
    set(NETSNMP_ROOT "" CACHE PATH "Net-SNMP installation prefix")
    set(_netsnmp_hints ${NETSNMP_ROOT})
    if(APPLE)
        list(APPEND _netsnmp_hints /opt/homebrew/opt/net-snmp /usr/local/opt/net-snmp)
    endif()
    find_path(NETSNMP_INCLUDE_DIR NAMES net-snmp/net-snmp-config.h
        HINTS ${_netsnmp_hints} PATH_SUFFIXES include NO_DEFAULT_PATH)
    find_library(NETSNMP_LIBRARY NAMES netsnmp
        HINTS ${_netsnmp_hints} PATH_SUFFIXES lib NO_DEFAULT_PATH)
    find_program(NETSNMPD_EXECUTABLE NAMES snmpd
        HINTS ${_netsnmp_hints} PATH_SUFFIXES sbin NO_DEFAULT_PATH)
    find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    if(NOT NETSNMP_INCLUDE_DIR OR NOT NETSNMP_LIBRARY)
        message(FATAL_ERROR "Net-SNMP headers and libnetsnmp are required for the feasibility prototype.")
    endif()
    set(STG_SNMP_LIBRARIES ${NETSNMP_LIBRARY} OpenSSL::Crypto)
endif()
if(NETSNMPD_EXECUTABLE)
    file(TO_CMAKE_PATH "${NETSNMPD_EXECUTABLE}" STG_SNMPD_PATH)
else()
    set(STG_SNMPD_PATH "")
    message(STATUS "snmpd not found: simulator-dependent tests will be skipped")
endif()

add_library(stg_snmp_probe
    prototype/src/net_snmp_probe.cpp
    prototype/src/interface_discovery.cpp
    prototype/src/rate_engine.cpp
)
target_include_directories(stg_snmp_probe
    PUBLIC prototype/include
    PRIVATE ${NETSNMP_INCLUDE_DIR}
)
target_link_libraries(stg_snmp_probe PUBLIC ${STG_SNMP_LIBRARIES})
target_compile_features(stg_snmp_probe PUBLIC cxx_std_17)

qt_add_executable(stg_feasibility_probe
    prototype/src/main.cpp
)
target_link_libraries(stg_feasibility_probe PRIVATE Qt6::Core stg_snmp_probe)

qt_add_executable(stg_evolved prototype/src/window.cpp)
target_link_libraries(stg_evolved PRIVATE Qt6::Widgets Qt6::Concurrent stg_snmp_probe)

enable_testing()
qt_add_executable(stg_feasibility_tests
    prototype/tests/test_counter64.cpp
)
target_link_libraries(stg_feasibility_tests PRIVATE Qt6::Test stg_snmp_probe)
add_test(NAME stg_feasibility_tests COMMAND stg_feasibility_tests)

qt_add_executable(stg_cancellation_tests
    prototype/tests/test_cancellation.cpp
)
target_link_libraries(stg_cancellation_tests PRIVATE Qt6::Test stg_snmp_probe)
add_test(NAME stg_cancellation_tests COMMAND stg_cancellation_tests)

if(NETSNMPD_EXECUTABLE)
    qt_add_executable(stg_snmp_integration_tests prototype/tests/test_snmp_integration.cpp)
    target_compile_definitions(stg_snmp_integration_tests PRIVATE
        STG_SNMPD_EXECUTABLE="${STG_SNMPD_PATH}"
        STG_SNMPD_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/prototype/fixtures/snmpd.conf")
    target_link_libraries(stg_snmp_integration_tests PRIVATE Qt6::Test Qt6::Core stg_snmp_probe)
    add_test(NAME stg_snmp_integration_tests COMMAND stg_snmp_integration_tests)
else()
    add_test(NAME stg_snmp_integration_tests COMMAND ${CMAKE_COMMAND} -E echo "snmpd is not available")
    set_tests_properties(stg_snmp_integration_tests PROPERTIES DISABLED TRUE)
endif()

qt_add_executable(stg_response_oid_tests prototype/tests/test_response_oid.cpp)
target_include_directories(stg_response_oid_tests PRIVATE prototype/include ${NETSNMP_INCLUDE_DIR})
target_link_libraries(stg_response_oid_tests PRIVATE Qt6::Test ${STG_SNMP_LIBRARIES})
add_test(NAME stg_response_oid_tests COMMAND stg_response_oid_tests)

qt_add_executable(stg_rate_engine_tests prototype/tests/test_rate_engine.cpp)
target_link_libraries(stg_rate_engine_tests PRIVATE Qt6::Test stg_snmp_probe)
add_test(NAME stg_rate_engine_tests COMMAND stg_rate_engine_tests)

qt_add_executable(stg_rate_timing_tests prototype/tests/test_rate_timing.cpp)
target_link_libraries(stg_rate_timing_tests PRIVATE Qt6::Test stg_snmp_probe)
add_test(NAME stg_rate_timing_tests COMMAND stg_rate_timing_tests)

qt_add_executable(stg_window_tests prototype/tests/test_window.cpp)
target_link_libraries(stg_window_tests PRIVATE Qt6::Test Qt6::Widgets Qt6::Concurrent stg_snmp_probe)
target_compile_definitions(stg_window_tests PRIVATE
    STG_SNMPD_EXECUTABLE="${STG_SNMPD_PATH}"
    STG_SNMPD_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/prototype/fixtures/snmpd.conf")
add_test(NAME stg_window_tests COMMAND stg_window_tests)
set_tests_properties(stg_window_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

qt_add_executable(stg_discovery_tests prototype/tests/test_discovery.cpp)
target_include_directories(stg_discovery_tests PRIVATE prototype/include ${NETSNMP_INCLUDE_DIR})
target_link_libraries(stg_discovery_tests PRIVATE Qt6::Test ${STG_SNMP_LIBRARIES})
add_test(NAME stg_discovery_tests COMMAND stg_discovery_tests)

if(APPLE)
    qt_add_executable(stg_startup_tests prototype/tests/test_startup.cpp)
    target_link_libraries(stg_startup_tests PRIVATE Qt6::Test Qt6::Core)
    target_compile_definitions(stg_startup_tests PRIVATE STG_APP_PATH="$<TARGET_FILE:stg_evolved>")
    add_dependencies(stg_startup_tests stg_evolved)
    add_test(NAME stg_startup_tests COMMAND stg_startup_tests)
endif()
