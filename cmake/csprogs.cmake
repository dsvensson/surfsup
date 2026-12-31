# add_csprogs(<target> <dir>/<name>.src SOURCES <file>...)
#
# Compiles <name>.src into <name>.dat in the current binary directory. Paths
# are relative to the top of the source tree; SOURCES names every file the
# .src reads. fteqcc writes next to the .src, so it compiles a copy.
#
# This file is also the script that the build runs to do it.

if(NOT CMAKE_SCRIPT_MODE_FILE)
	function(add_csprogs target src)
		cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "SOURCES")
		cmake_path(GET src STEM name)
		set(dat "${CMAKE_CURRENT_BINARY_DIR}/${name}.dat")
		list(TRANSFORM arg_SOURCES PREPEND "${CMAKE_SOURCE_DIR}/" OUTPUT_VARIABLE depends)
		add_custom_command(OUTPUT "${dat}"
			COMMAND "${CMAKE_COMMAND}" "-DFTEQCC=$<TARGET_FILE:fteqcc>" "-DTOP=${CMAKE_SOURCE_DIR}"
				"-DSRC=${src}" "-DSOURCES=${arg_SOURCES}" "-DDAT=${dat}" -P "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
			DEPENDS fteqcc "${CMAKE_SOURCE_DIR}/${src}" ${depends} "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
			COMMENT "Compiling ${name}.dat"
			VERBATIM)
		add_custom_target(${target} ALL DEPENDS "${dat}")
	endfunction()
	return()
endif()

cmake_path(GET SRC PARENT_PATH dir)
cmake_path(GET SRC FILENAME src)
cmake_path(GET DAT FILENAME dat)
set(copy "${DAT}.src")

file(REMOVE_RECURSE "${copy}")
foreach(file IN LISTS SRC SOURCES)
	cmake_path(GET file PARENT_PATH parent)
	file(COPY "${TOP}/${file}" DESTINATION "${copy}/${parent}")
endforeach()

# cpriority, lo, iffloat and subscope are C's meaning of operator precedence,
# of && and ||, of a -0 condition and of block scope; QuakeC's differ. lno
# keeps line numbers for the engine's error messages and needs the filenames.
execute_process(
	COMMAND "${FTEQCC}" -srcfile "${src}" -O2 -Ono-filenames -Flno -Fcpriority -Flo -Fiffloat -Fsubscope -Wall
	WORKING_DIRECTORY "${copy}/${dir}"
	RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)

# fteqcc succeeds without writing its output, and -Werror loses to
# fteextensions.qc's "#pragma warning enable"
if(NOT result EQUAL 0 OR NOT EXISTS "${copy}/${dir}/${dat}" OR output MATCHES " warning( [A-Z][0-9]+)?:")
	message(FATAL_ERROR "fteqcc ${SRC} (${result}):\n${output}")
endif()
file(COPY_FILE "${copy}/${dir}/${dat}" "${DAT}")
