# Takes ezQuake's move and collision code from a pinned commit and patches it,
# in the build directory. Sets ENGINE to the sources' directory, or to nothing.

set(EZQUAKE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/../ezquake-source" CACHE PATH "ezquake-source checkout")
set(EZQUAKE_REF ca1fbbd9ff9421d624a8ee2e1d5488fc001d7b90 CACHE STRING "ezquake-source commit to compare with")

set(ENGINE "")
if(NOT EXISTS "${EZQUAKE_SOURCE_DIR}/src/qwprot/src")
	return()
endif()
find_package(Git REQUIRED)

set(patches "${CMAKE_CURRENT_LIST_DIR}/pm_surffix.patch" "${CMAKE_CURRENT_LIST_DIR}/engine_float.patch"
	"${CMAKE_CURRENT_LIST_DIR}/engine_svtrace.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patches})

set(engine_dir "${CMAKE_CURRENT_BINARY_DIR}/engine")
file(REMOVE_RECURSE "${engine_dir}")
file(MAKE_DIRECTORY "${engine_dir}")

function(engine_git)
	# the ceiling keeps git apply from taking this project for the patched one
	execute_process(
		COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
			"${GIT_EXECUTABLE}" -c core.autocrlf=false ${ARGN}
		WORKING_DIRECTORY "${engine_dir}"
		OUTPUT_VARIABLE output OUTPUT_STRIP_TRAILING_WHITESPACE
		COMMAND_ERROR_IS_FATAL ANY)
	set(output "${output}" PARENT_SCOPE)
endfunction()

engine_git(-C "${EZQUAKE_SOURCE_DIR}" rev-parse "${EZQUAKE_REF}:src/qwprot")
set(qwprot "${output}")
engine_git(-C "${EZQUAKE_SOURCE_DIR}" archive -o "${engine_dir}/src.tar" "${EZQUAKE_REF}"
	"src/*.h" src/pmove.c src/pmovetst.c src/cmodel.c src/mathlib.c)
engine_git(-C "${EZQUAKE_SOURCE_DIR}/src/qwprot" archive -o "${engine_dir}/qwprot.tar" "${qwprot}" src/protocol.h)
file(ARCHIVE_EXTRACT INPUT "${engine_dir}/src.tar" DESTINATION "${engine_dir}")
file(ARCHIVE_EXTRACT INPUT "${engine_dir}/qwprot.tar" DESTINATION "${engine_dir}/qwprot")
engine_git(apply ${patches})

set(ENGINE "${engine_dir}")
