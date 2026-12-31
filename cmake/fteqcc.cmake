# The target fteqcc, FTE's QuakeC compiler: the program that the environment
# variable FTEQCC names, else one on the PATH, else one built here from FTEQW
# at the commit below. That source also gives the target qclib, which holds
# FTE's QuakeC VM for the tests.

set(FTEQW_COMMIT f937b9d88f71fc4429db5fe56c6a98d922711b2e)

# cached either way, so one configure with FTEQCC set is enough
if(NOT "$ENV{FTEQCC}" STREQUAL "")
	set(FTEQCC "$ENV{FTEQCC}" CACHE FILEPATH "fteqcc to use instead of building one" FORCE)
else()
	find_program(FTEQCC NAMES fteqcc64 fteqcc DOC "fteqcc to use instead of building one")
endif()

if(FTEQCC)
	message(STATUS "fteqcc: ${FTEQCC}")
	add_executable(fteqcc IMPORTED GLOBAL)
	set_target_properties(fteqcc PROPERTIES IMPORTED_LOCATION "${FTEQCC}")
	if(NOT SURFSUP_TESTS)
		return()
	endif()
endif()

fetch(fteqw https://github.com/fte-team/fteqw.git ${FTEQW_COMMIT} /engine/qclib/)
set(qclib "${fteqw}/engine/qclib")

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

if(NOT FTEQCC)
	message(STATUS "fteqcc: none in FTEQCC or on the PATH, so one is built")
	add_executable(fteqcc "${qclib}/qcctui.c")
	target_link_libraries(fteqcc PRIVATE qclib)
	target_compile_options(fteqcc PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)
endif()
