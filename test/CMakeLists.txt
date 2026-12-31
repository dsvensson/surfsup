if(NOT TARGET qclib)
	message(STATUS "tests: not built, they need a fteqw checkout in FTEQW_SOURCE_DIR")
	return()
endif()

add_library(vm STATIC vm.cpp builtins.cpp)
target_include_directories(vm PUBLIC "${CMAKE_SOURCE_DIR}")
target_link_libraries(vm PUBLIC strict qclib)
if(MINGW)
	target_link_options(vm INTERFACE -static) # not whichever libstdc++ the PATH has
endif()

add_csprogs(dialect_dat test/dialect.src SOURCES client/fteextensions.qc shared/defs.h test/dialect.c)
add_executable(dialect dialect.cpp)
target_link_libraries(dialect PRIVATE vm)
add_dependencies(dialect dialect_dat)
add_test(NAME dialect COMMAND dialect "${CMAKE_CURRENT_BINARY_DIR}/dialect.dat")

add_executable(portable portable.cpp)
target_link_libraries(portable PRIVATE vm)
add_test(NAME csprogs COMMAND portable "${CMAKE_BINARY_DIR}/csprogs.dat")

include(engine.cmake)
if(NOT ENGINE)
	message(STATUS "pmove_diff: not built, it needs an ezquake-source checkout in EZQUAKE_SOURCE_DIR")
	return()
endif()

add_library(engine STATIC engine.c
	"${ENGINE}/src/pmove.c" "${ENGINE}/src/pmovetst.c" "${ENGINE}/src/cmodel.c" "${ENGINE}/src/mathlib.c")
target_include_directories(engine PRIVATE "${ENGINE}/src" "${ENGINE}/qwprot/src")
target_compile_definitions(engine PRIVATE SERVERONLY)
if(MSVC)
	target_compile_options(engine PRIVATE /W0 /fp:precise)
else()
	target_compile_options(engine PRIVATE -w -ffp-contract=off)
endif()

add_csprogs(pmove_dat test/pmove.src SOURCES client/fteextensions.qc shared/defs.h shared/pmove.c shared/game.c
	test/pmove_entry.c)
add_executable(pmove_diff pmove_diff.cpp world.cpp)
target_link_libraries(pmove_diff PRIVATE vm engine)
add_dependencies(pmove_diff pmove_dat)

set(QUAKE_MAPS_DIR "" CACHE PATH "directory whose surf_*.bsp pmove_diff walks")
if(QUAKE_MAPS_DIR)
	file(GLOB maps CONFIGURE_DEPENDS "${QUAKE_MAPS_DIR}/surf_*.bsp")
	foreach(map IN LISTS maps)
		cmake_path(GET map STEM name)
		add_test(NAME "pmove_${name}" COMMAND pmove_diff "${CMAKE_CURRENT_BINARY_DIR}/pmove.dat" "${map}")
	endforeach()
endif()
