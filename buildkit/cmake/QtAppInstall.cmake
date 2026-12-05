# QtAppInstall.cmake
# Provides qtapp_install_targets(), qtapp_install_directory(), and qtapp_install_linux_metadata()

function(qtapp_install_targets)
    if(WIN32)
        install(TARGETS ${ARGN} RUNTIME DESTINATION ".")
    else()
        install(TARGETS ${ARGN} RUNTIME DESTINATION "bin")
    endif()
endfunction()

function(qtapp_install_directory src_dir dest_subdir)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${src_dir}")
        return()
    endif()
    if(WIN32)
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${src_dir}/"
                DESTINATION "${dest_subdir}")
    else()
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${src_dir}/"
                DESTINATION "share/${QTAPP_ID}/${dest_subdir}")
    endif()
endfunction()

function(qtapp_install_linux_metadata)
    if(NOT UNIX OR APPLE)
        return()
    endif()

    set(_cats "Utility;")
    if(QTAPP_DESKTOP_CATEGORIES)
        string(JOIN ";" _cats ${QTAPP_DESKTOP_CATEGORIES})
        set(_cats "${_cats};")
    endif()
    set(QTAPP_DESKTOP_CATEGORIES_STR "${_cats}")

    set(_kws "")
    if(QTAPP_DESKTOP_KEYWORDS)
        string(JOIN ";" _kws ${QTAPP_DESKTOP_KEYWORDS})
        set(_kws "${_kws};")
    endif()
    set(QTAPP_DESKTOP_KEYWORDS_STR "${_kws}")

    set(_desktop_out "${QTAPP_GENERATED_DIR}/${QTAPP_ID}.desktop")
    configure_file(
        "${QTAPP_BUILDKIT_DIR}/templates/app.desktop.in"
        "${_desktop_out}"
        @ONLY
    )
    install(FILES "${_desktop_out}" DESTINATION "share/applications")

    set(_svg_icon "${CMAKE_CURRENT_SOURCE_DIR}/resources/${QTAPP_ID}.svg")
    if(EXISTS "${_svg_icon}")
        install(FILES "${_svg_icon}"
                DESTINATION "share/icons/hicolor/scalable/apps"
                RENAME "${QTAPP_ID}.svg")
    endif()

    foreach(_size IN ITEMS 16 32 48 64 128 256 512)
        set(_png_icon "${CMAKE_CURRENT_SOURCE_DIR}/resources/${QTAPP_ID}-${_size}.png")
        if(EXISTS "${_png_icon}")
            install(FILES "${_png_icon}"
                    DESTINATION "share/icons/hicolor/${_size}x${_size}/apps"
                    RENAME "${QTAPP_ID}.png")
        endif()
    endforeach()
endfunction()
