cmake_minimum_required(VERSION 3.20)

enable_testing()

add_executable(qsim_tests test_gates.cpp test_qasm.cpp test_vqe_qaoa.cpp test_workbench.cpp
    test_profiles.cpp test_guide.cpp test_writer.cpp test_code.cpp
    ${CMAKE_SOURCE_DIR}/ui/profiles.cpp ${CMAKE_SOURCE_DIR}/ui/explain.cpp
    ${CMAKE_SOURCE_DIR}/ui/writer.cpp ${CMAKE_SOURCE_DIR}/ui/runner.cpp)
target_include_directories(qsim_tests PRIVATE ${CMAKE_SOURCE_DIR}/ui)
find_package(Threads REQUIRED)
target_link_libraries(qsim_tests PRIVATE quantum-core Catch2::Catch2WithMain Threads::Threads)

add_executable(qsim_benchmarks benchmark_suite.cpp)
target_link_libraries(qsim_benchmarks PRIVATE quantum-core)

include(Catch)
# Tests that run real Qiskit and PennyLane code skip themselves unless QFORGE_TEST_PYTHON names a Python with both.
catch_discover_tests(qsim_tests PROPERTIES SKIP_RETURN_CODE 4)

target_compile_definitions(qsim_tests PRIVATE QFORGE_PRESETS="${CMAKE_SOURCE_DIR}/presets")
