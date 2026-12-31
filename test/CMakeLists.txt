if(NOT TARGET qclib)
	message(STATUS "pmove_diff: not built, needs a fteqw checkout in FTEQW_SOURCE_DIR")
	return()
endif()

add_csprogs(dialect_dat test/dialect.src SOURCES client/fteextensions.qc shared/defs.h test/dialect.c)

add_executable(pmove_diff pmove_diff.cpp vm.cpp builtins.cpp)
target_include_directories(pmove_diff PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(pmove_diff PRIVATE strict qclib)
if(MINGW)
	target_link_options(pmove_diff PRIVATE -static) # not whichever libstdc++ the PATH has
endif()
add_dependencies(pmove_diff dialect_dat)

add_test(NAME dialect COMMAND pmove_diff "${CMAKE_CURRENT_BINARY_DIR}/dialect.dat")
