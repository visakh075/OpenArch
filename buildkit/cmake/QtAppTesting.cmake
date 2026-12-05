# QtAppTesting.cmake
# Provides qtapp_enable_testing() and qtapp_add_test()

macro(qtapp_enable_testing)
    enable_testing()
endmacro()

function(qtapp_add_test test_name)
    set(_sources ${ARGN})
    add_executable(${test_name} ${_sources})
    target_include_directories(${test_name} PRIVATE "${QTAPP_GENERATED_DIR}")
    if(MSVC)
        target_compile_options(${test_name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_name} PRIVATE -UNDEBUG)
    endif()
    if(TARGET Qt6::Test)
        target_link_libraries(${test_name} PRIVATE Qt6::Test)
    endif()
    add_test(
        NAME "${test_name}"
        COMMAND "${test_name}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    set_tests_properties("${test_name}" PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()
