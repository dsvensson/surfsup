# The target fteqcc, FTE's QuakeC compiler: the program FTEQCC names, else one
# built from the fteqw checkout. That checkout also gives the target qclib,
# which holds FTE's QuakeC VM for the tests.

set(FTEQW_SOURCE_DIR "${CMAKE_SOURCE_DIR}/../fteqw-clean" CACHE PATH "fteqw checkout")
set(FTEQCC "$ENV{FTEQCC}" CACHE FILEPATH "fteqcc to use instead of building one")

set(qclib "${FTEQW_SOURCE_DIR}/engine/qclib")

if(EXISTS "${qclib}/qccmain.c")
	add_library(qclib STATIC
		"${qclib}/qccmain.c" "${qclib}/qcc_pr_comp.c" "${qclib}/qcc_pr_lex.c" "${qclib}/packager.c"
		"${qclib}/decomp.c" "${qclib}/comprout.c" "${qclib}/hash.c" "${qclib}/qcc_cmdlib.c" "${qclib}/qcd_main.c"
		"${qclib}/pr_exec.c" "${qclib}/pr_edict.c" "${qclib}/pr_multi.c" "${qclib}/initlib.c" "${qclib}/qcdecomp.c")
	target_include_directories(qclib SYSTEM INTERFACE "${qclib}")
	set_target_properties(qclib PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
	target_compile_definitions(qclib PUBLIC NO_ZLIB)
	if(WIN32)
		target_compile_definitions(qclib PUBLIC
			_CRT_SECURE_NO_WARNINGS strcasecmp=_stricmp strncasecmp=_strnicmp)
	else()
		target_link_libraries(qclib PUBLIC m)
	endif()
	if(MSVC)
		target_compile_options(qclib PRIVATE /W0 /fp:precise)
	else()
		# GCC 13 at -O2 compiles fteqcc into an endless loop
		target_compile_options(qclib PRIVATE -w -O1 -ffp-contract=off)
	endif()
endif()

if(FTEQCC)
	add_executable(fteqcc IMPORTED GLOBAL)
	set_target_properties(fteqcc PROPERTIES IMPORTED_LOCATION "${FTEQCC}")
elseif(TARGET qclib)
	add_executable(fteqcc "${qclib}/qcctui.c")
	target_link_libraries(fteqcc PRIVATE qclib)
	target_compile_options(fteqcc PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)
else()
	message(FATAL_ERROR "no fteqw checkout in ${FTEQW_SOURCE_DIR}: set FTEQW_SOURCE_DIR, or FTEQCC to a fteqcc")
endif()
