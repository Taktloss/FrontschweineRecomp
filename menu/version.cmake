# Writes hm_version.h: the version of the port and the day it was built. Run before every build.
file(READ "${ROOT}/VERSION" _version)
string(STRIP "${_version}" _version)
set(_number "${_version}")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD WORKING_DIRECTORY "${ROOT}"
        OUTPUT_VARIABLE _count OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no --ignore-submodules WORKING_DIRECTORY "${ROOT}"
        OUTPUT_VARIABLE _changes ERROR_QUIET)
    if(_count)
        string(APPEND _version ".${_count}")
    endif()
    if(_changes)
        string(APPEND _version "+")
    endif()
endif()
string(TIMESTAMP _day "%d.%m.%Y")
file(CONFIGURE OUTPUT "${OUT}" CONTENT "#define HM_VERSION_NUMBER \"${_number}\"\n#define HM_VERSION_TEXT \"Version ${_version} · ${_day}\"\n")
