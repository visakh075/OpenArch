# QtAppDefaults.cmake
# Provides qtapp_init(), qtapp_add_gui_executable(), and qtapp_add_console_executable()

set(QTAPP_BUILDKIT_DIR "${CMAKE_CURRENT_LIST_DIR}/..")

function(_qtapp_json_get out_var json_str key default_val)
    string(JSON _val ERROR_VARIABLE _err GET "${json_str}" "${key}")
    if(_err)
        set(${out_var} "${default_val}" PARENT_SCOPE)
    else()
        set(${out_var} "${_val}" PARENT_SCOPE)
    endif()
endfunction()

function(_qtapp_json_get_list out_var json_str key)
    string(JSON _type ERROR_VARIABLE _err TYPE "${json_str}" "${key}")
    if(_err OR NOT "${_type}" STREQUAL "ARRAY")
        set(${out_var} "" PARENT_SCOPE)
        return()
    endif()
    string(JSON _len LENGTH "${json_str}" "${key}")
    set(_result "")
    if(_len GREATER 0)
        math(EXPR _last "${_len} - 1")
        foreach(_idx RANGE 0 ${_last})
            string(JSON _item GET "${json_str}" "${key}" ${_idx})
            list(APPEND _result "${_item}")
        endforeach()
    endif()
    set(${out_var} "${_result}" PARENT_SCOPE)
endfunction()

macro(qtapp_init)
    set(_manifest_path "${CMAKE_CURRENT_SOURCE_DIR}/qtapp.json")
    if(NOT EXISTS "${_manifest_path}")
        message(FATAL_ERROR "qtapp_init(): missing qtapp.json at ${_manifest_path}")
    endif()

    file(READ "${_manifest_path}" _qtapp_json)

    _qtapp_json_get(QTAPP_NAME "${_qtapp_json}" "name" "App")
    _qtapp_json_get(QTAPP_ID "${_qtapp_json}" "id" "app")
    _qtapp_json_get(QTAPP_VERSION "${_qtapp_json}" "version" "0.1.0")
    _qtapp_json_get(QTAPP_PUBLISHER "${_qtapp_json}" "publisher" "")
    _qtapp_json_get(QTAPP_DESCRIPTION "${_qtapp_json}" "description" "")
    _qtapp_json_get(QTAPP_MAIN_EXECUTABLE "${_qtapp_json}" "main_executable" "${QTAPP_ID}")
    _qtapp_json_get_list(QTAPP_QT_COMPONENTS "${_qtapp_json}" "qt_components")
    _qtapp_json_get_list(QTAPP_DESKTOP_CATEGORIES "${_qtapp_json}" "desktop_categories")
    _qtapp_json_get_list(QTAPP_DESKTOP_KEYWORDS "${_qtapp_json}" "desktop_keywords")

    # Tag-based versioning: DRONE_TAG env var or exact git tag on HEAD
    set(_raw_tag "$ENV{DRONE_TAG}")
    if(NOT _raw_tag)
        execute_process(
            COMMAND git describe --tags --exact-match HEAD
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE _raw_tag
            ERROR_QUIET
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
    endif()
    if(_raw_tag MATCHES "^v?([0-9]+\\.[0-9]+\\.[0-9]+.*)$")
        set(QTAPP_VERSION "${CMAKE_MATCH_1}")
    endif()

    # Parse numeric major.minor.patch for RC / Version.h
    set(QTAPP_VERSION_MAJOR 0)
    set(QTAPP_VERSION_MINOR 0)
    set(QTAPP_VERSION_PATCH 0)
    if(QTAPP_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
        set(QTAPP_VERSION_MAJOR "${CMAKE_MATCH_1}")
        set(QTAPP_VERSION_MINOR "${CMAKE_MATCH_2}")
        set(QTAPP_VERSION_PATCH "${CMAKE_MATCH_3}")
    endif()

    # Short git hash
    set(QTAPP_GIT_HASH "unknown")
    execute_process(
        COMMAND git rev-parse --short HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE _git_hash
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(_git_hash)
        set(QTAPP_GIT_HASH "${_git_hash}")
    endif()

    # Standard CMake Qt & C++ defaults
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)
    set(CMAKE_AUTOUIC ON)
    if(NOT CMAKE_CXX_STANDARD)
        set(CMAKE_CXX_STANDARD 17)
    endif()
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    # Locate Qt6 or fallback to Qt5
    if(NOT QTAPP_QT_COMPONENTS)
        set(QTAPP_QT_COMPONENTS Core Gui Widgets)
    endif()
    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS ${QTAPP_QT_COMPONENTS})
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS ${QTAPP_QT_COMPONENTS})

    # Provide Qt6::<Component> aliases when building against Qt5
    if(QT_VERSION_MAJOR EQUAL 5)
        foreach(_comp IN LISTS QTAPP_QT_COMPONENTS)
            if(TARGET "Qt5::${_comp}" AND NOT TARGET "Qt6::${_comp}")
                add_library("Qt6::${_comp}" INTERFACE IMPORTED)
                set_target_properties("Qt6::${_comp}" PROPERTIES
                    INTERFACE_LINK_LIBRARIES "Qt5::${_comp}"
                )
            endif()
        endforeach()
    endif()

    # Generate Version.h
    set(QTAPP_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
    file(MAKE_DIRECTORY "${QTAPP_GENERATED_DIR}")
    configure_file(
        "${QTAPP_BUILDKIT_DIR}/templates/Version.h.in"
        "${QTAPP_GENERATED_DIR}/Version.h"
        @ONLY
    )

    # Generate Windows .rc resource file if building for WIN32
    set(QTAPP_RC_FILE "")
    if(WIN32)
        set(_ico_path "${CMAKE_CURRENT_SOURCE_DIR}/resources/${QTAPP_ID}.ico")
        if(EXISTS "${_ico_path}")
            set(QTAPP_RC_ICON_LINE "IDI_ICON1 ICON \"${_ico_path}\"")
        else()
            set(QTAPP_RC_ICON_LINE "// No icon found at ${_ico_path}")
        endif()
        set(QTAPP_RC_FILE "${QTAPP_GENERATED_DIR}/${QTAPP_ID}.rc")
        configure_file(
            "${QTAPP_BUILDKIT_DIR}/templates/app.rc.in"
            "${QTAPP_RC_FILE}"
            @ONLY
        )
    endif()

    message(STATUS "[qt-buildkit] ${QTAPP_NAME} (${QTAPP_ID}) v${QTAPP_VERSION} [${QTAPP_GIT_HASH}] using Qt ${QT_VERSION}")
endmacro()

function(qtapp_add_gui_executable target_name)
    set(_sources ${ARGN})
    if(WIN32)
        if(QTAPP_RC_FILE AND EXISTS "${QTAPP_RC_FILE}")
            list(APPEND _sources "${QTAPP_RC_FILE}")
        endif()
        add_executable(${target_name} WIN32 ${_sources})
    else()
        add_executable(${target_name} ${_sources})
    endif()
    target_include_directories(${target_name} PRIVATE "${QTAPP_GENERATED_DIR}")
endfunction()

function(qtapp_add_console_executable target_name)
    set(_sources ${ARGN})
    add_executable(${target_name} ${_sources})
    target_include_directories(${target_name} PRIVATE "${QTAPP_GENERATED_DIR}")
endfunction()
