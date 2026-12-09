# Plain logic/behavior tests against the TinyMaterialDesign headers - no
# board, display, or Arduino emulation needed (everything here draws into a
# real in-memory TinyGPU Surface, exactly like the desktop examples do, just
# without SDL or a window). Each test_*.cpp is its own executable and its
# own CTest case; add a new one just by dropping a file in this directory.
file(GLOB TMD_TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp")

# Optional: the TinyHID library (https://github.com/pschatzmann/TinyHID) for
# test_tinyhid_input - a checkout next to this library, or -DTINYHID_DIR=...
# Without it that test is skipped.
set(TINYHID_DIR "${CMAKE_SOURCE_DIR}/../TinyHID" CACHE PATH "TinyHID checkout (optional)")
if(EXISTS "${TINYHID_DIR}/src/TinyHID.h")
  message(STATUS "TinyHID found: ${TINYHID_DIR}")
  set(TMD_TINYHID_INCLUDE "${TINYHID_DIR}/src")
endif()

foreach(test_source ${TMD_TEST_SOURCES})
  get_filename_component(test_name ${test_source} NAME_WE)
  add_executable(${test_name} ${test_source})
  target_include_directories(${test_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  # arduino_emulator: see the top-level CMakeLists.txt comment - TinyGPU.h
  # needs its ArduinoCore-API include path even for a board-free test.
  target_link_libraries(${test_name} PRIVATE TinyMaterialDesign arduino_emulator)
  if(test_name STREQUAL "test_tinyhid_input" AND TMD_TINYHID_INCLUDE)
    target_include_directories(${test_name} PRIVATE ${TMD_TINYHID_INCLUDE})
  endif()
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
