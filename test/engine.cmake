# Takes ezQuake's move and collision code from the commit below and patches it,
# in the build directory. Sets ENGINE to the sources' directory.

set(EZQUAKE_COMMIT 6656ad90805269cc2f81f9d527a2e034c5a39fff)

fetch(ezquake https://github.com/QW-Group/ezquake-source.git ${EZQUAKE_COMMIT}
	"/src/*.h" /src/pmove.c /src/pmovetst.c /src/cmodel.c /src/mathlib.c)
# protocol.h is in a submodule, at the commit that ezQuake's tree names
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${ezquake}" rev-parse HEAD:src/qwprot
	OUTPUT_VARIABLE qwprot_commit OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
fetch(qwprot https://github.com/QW-Group/qwprot.git ${qwprot_commit} /src/protocol.h)

set(patches "${CMAKE_CURRENT_LIST_DIR}/pm_surffix.patch" "${CMAKE_CURRENT_LIST_DIR}/engine_float.patch"
	"${CMAKE_CURRENT_LIST_DIR}/engine_svtrace.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patches})

set(ENGINE "${CMAKE_CURRENT_BINARY_DIR}/engine")
file(REMOVE_RECURSE "${ENGINE}")
file(COPY "${ezquake}/src" DESTINATION "${ENGINE}")
file(COPY "${qwprot}/src" DESTINATION "${ENGINE}/qwprot")
# the ceiling keeps git apply from taking this project for the patched one
execute_process(
	COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
		"${GIT_EXECUTABLE}" -c core.autocrlf=false apply ${patches}
	WORKING_DIRECTORY "${ENGINE}" COMMAND_ERROR_IS_FATAL ANY)
