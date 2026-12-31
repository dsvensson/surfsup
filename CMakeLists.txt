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

# The server module. ezQuake looks for qwprogs.dll, .so or .dylib in the gamedir.
add_library(qwprogs SHARED server/main.cpp server/mover.cpp server/send.cpp server/shared.cpp server/world.cpp)
target_include_directories(qwprogs PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(qwprogs PRIVATE strict)
set_target_properties(qwprogs PROPERTIES
	PREFIX ""
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON
	MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # no DLLs that a server may lack
if(APPLE)
	set_target_properties(qwprogs PROPERTIES SUFFIX .dylib)
elseif(MINGW)
	target_link_options(qwprogs PRIVATE -static)
endif()

# The client's half
add_csprogs(csprogs client/csprogs.src SOURCES client/fteextensions.qc
	shared/defs.h shared/pmove.c shared/game.c shared/wire.c
	client/world.c client/input.c client/debug.c client/predict.c client/hud.c client/main.c)

# cmake --install <build> --prefix <gamedir>
install(TARGETS qwprogs RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/csprogs.dat" server.cfg DESTINATION .)

option(SURFSUP_TESTS "Build the tests" ON)
if(SURFSUP_TESTS)
	enable_testing()
	add_subdirectory(test)
endif()
