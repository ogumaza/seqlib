# SPDX-License-Identifier: MIT

# A project that uses seqlib, to check the CMake package. SEQLIB_ROUTE selects how the project gets seqlib:
# "subdirectory" adds the source folder, "fetchcontent" declares it with FetchContent, and "find_package" finds an
# installed copy. To check a route, configure this folder with -DSEQLIB_ROUTE=<route>, build it and run ctest.
cmake_minimum_required(VERSION 3.20)
project(seqlib_package_test LANGUAGES CXX)

set(SEQLIB_ROUTE "find_package" CACHE STRING "How to get seqlib: subdirectory, fetchcontent or find_package")
set(SEQLIB_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "seqlib's source folder")

if(SEQLIB_ROUTE STREQUAL "subdirectory")
  add_subdirectory(${SEQLIB_SOURCE_DIR} seqlib EXCLUDE_FROM_ALL)
elseif(SEQLIB_ROUTE STREQUAL "fetchcontent")
  include(FetchContent)
  FetchContent_Declare(seqlib SOURCE_DIR ${SEQLIB_SOURCE_DIR})
  FetchContent_MakeAvailable(seqlib)
elseif(SEQLIB_ROUTE STREQUAL "find_package")
  find_package(seqlib 1.5 REQUIRED)
else()
  message(FATAL_ERROR "SEQLIB_ROUTE is ${SEQLIB_ROUTE}: use subdirectory, fetchcontent or find_package")
endif()

add_executable(package_test main.cpp)
target_link_libraries(package_test PRIVATE seqlib::seqlib seqlib::testing seqlib::reproducible_fp)
set_target_properties(package_test PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

enable_testing()
add_test(NAME package_test COMMAND package_test)
