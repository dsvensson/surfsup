# fetch(<variable> <repository> <commit> <pattern>...)
#
# Sets <variable> to a directory with the files of that commit that the
# patterns name, as git's sparse-checkout reads them. They are fetched once,
# into the build directory, and no more of the repository than they take.

function(fetch variable repository commit)
	find_package(Git REQUIRED)
	string(SHA1 key "${repository} ${commit} ${ARGN}")
	string(SUBSTRING "${key}" 0 12 key)
	set(dir "${CMAKE_BINARY_DIR}/fetched/${variable}-${key}")
	set(${variable} "${dir}" PARENT_SCOPE)
	if(EXISTS "${dir}/.fetched")
		return()
	endif()

	message(STATUS "Fetching ${repository} ${commit}")
	file(REMOVE_RECURSE "${dir}")
	file(MAKE_DIRECTORY "${dir}")
	set(git "${GIT_EXECUTABLE}" -c advice.detachedHead=false -c core.autocrlf=false)
	set(run WORKING_DIRECTORY "${dir}" COMMAND_ERROR_IS_FATAL ANY)
	execute_process(COMMAND ${git} init -q ${run})
	execute_process(COMMAND ${git} fetch -q --depth 1 --filter=blob:none "${repository}" "${commit}" ${run})
	execute_process(COMMAND ${git} sparse-checkout set --no-cone ${ARGN} ${run})
	execute_process(COMMAND ${git} checkout -q FETCH_HEAD ${run})
	file(TOUCH "${dir}/.fetched")
endfunction()
