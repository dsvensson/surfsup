cmake_minimum_required(VERSION 3.25)
project(surfsup LANGUAGES C CXX)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# For every target that compiles shared/: float arithmetic exactly as written,
# as the QuakeC VM does it, and nothing widened to double unnoticed.
add_library(strict INTERFACE)
if(MSVC)
	target_compile_options(strict INTERFACE /W4 /WX /fp:precise)
else()
	target_compile_options(strict INTERFACE
		-Wall -Wextra -Wdouble-promotion -Wfloat-conversion -Werror -ffp-contract=off)
endif()

include(cmake/fteqcc.cmake)
include(cmake/csprogs.cmake)

option(SURFSUP_TESTS "Build the tests" ON)
if(SURFSUP_TESTS)
	enable_testing()
	add_subdirectory(test)
endif()
