###############################################################################
# Add the source subdirectories
add_subdirectory(applications)
add_subdirectory(dsp)
add_subdirectory(input)
add_subdirectory(interfaces)
add_subdirectory(portaudio)
add_subdirectory(qtgui)
add_subdirectory(receivers)

###############################################################################
# The receiver without the user interface; does not use Qt
get_property(ENGINE_SOURCE GLOBAL PROPERTY ENGINE_SRCS_LIST)
add_library(gqrx-engine STATIC ${ENGINE_SOURCE})
set_target_properties(gqrx-engine PROPERTIES AUTOMOC OFF)
target_include_directories(gqrx-engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${FFTW3F_INCLUDE_DIR}
    ${PORTAUDIO_INCLUDE_DIR}
)
target_link_libraries(gqrx-engine PUBLIC
    ${FFTW3F_LIBRARY}
    ${PORTAUDIO_LIBRARY}
    SoapySDR
    Threads::Threads
    Volk::volk
)
if(WIN32)
    target_link_libraries(gqrx-engine PUBLIC ws2_32)
endif()

###############################################################################
# bring in the global properties
get_property(${PROJECT_NAME}_SOURCE GLOBAL PROPERTY SRCS_LIST)
get_property(${PROJECT_NAME}_UI_SOURCE GLOBAL PROPERTY UI_SRCS_LIST)

###############################################################################
# Process the UI files
if(Qt6_FOUND)
    QT_WRAP_UI(UIS_HDRS
        ${${PROJECT_NAME}_UI_SOURCE}
    )
else()
    QT5_WRAP_UI(UIS_HDRS
        ${${PROJECT_NAME}_UI_SOURCE}
    )
endif()

###############################################################################
# Process the resources
if(Qt6_FOUND)
    QT_ADD_RESOURCES(RESOURCES_LIST
        ../resources/icons.qrc
        ../resources/textfiles.qrc
    )
else()
    QT5_ADD_RESOURCES(RESOURCES_LIST
        ../resources/icons.qrc
        ../resources/textfiles.qrc
    )
endif()

###############################################################################
# Resource file - adds an icon to GQRX executable
if (WIN32)
    set(ICON_SOURCE ${CMAKE_SOURCE_DIR}/resources/icons/gqrx.ico)
    set(RES_FILES "${CMAKE_CURRENT_BINARY_DIR}/gqrx.rc")
    file(WRITE "${RES_FILES}" "id ICON \"${ICON_SOURCE}\"")
    set(CMAKE_RC_COMPILER_INIT windres)
    enable_language(RC)
    set(CMAKE_RC_COMPILE_OBJECT
        "<CMAKE_RC_COMPILER> <FLAGS> -O coff <DEFINES> -i <SOURCE> -o <OBJECT>")
    list(APPEND RESOURCES_LIST ${RES_FILES})
endif(WIN32)

###############################################################################
# Build the program
add_executable(${PROJECT_NAME} ${${PROJECT_NAME}_SOURCE} ${UIS_HDRS} ${RESOURCES_LIST})
target_link_libraries(${PROJECT_NAME} gqrx-engine)

# Date, time and type of the build, updated each time and not only by CMake runs
set(BUILD_TIME_DIR ${CMAKE_CURRENT_BINARY_DIR}/build_time)
add_custom_target(build_time
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${BUILD_TIME_DIR}/build_time.h -DBUILD_TYPE=$<CONFIG>
            -P ${CMAKE_SOURCE_DIR}/cmake/build_time.cmake
    BYPRODUCTS ${BUILD_TIME_DIR}/build_time.h
    VERBATIM
)
add_dependencies(${PROJECT_NAME} build_time)
target_include_directories(${PROJECT_NAME} PRIVATE ${BUILD_TIME_DIR})

if(Qt6_FOUND)
    target_link_libraries(${PROJECT_NAME}
        Qt6::Core
        Qt6::Network
        Qt6::Widgets
        Qt6::Svg
        Qt6::SvgWidgets
    )
else()
    target_link_libraries(${PROJECT_NAME}
        Qt5::Core
        Qt5::Network
        Qt5::Widgets
        Qt5::Svg
    )
endif()

if(RIG_SYNC_FOUND)
    target_link_libraries(${PROJECT_NAME} Qt6::SerialPort)
endif()

#build a win32 app, not a console app
if (WIN32)
    if (MSVC)
        set(CMAKE_EXE_LINKER_FLAGS "/entry:mainCRTStartup ${CMAKE_EXE_LINKER_FLAGS}")
    else()
        set(CMAKE_EXE_LINKER_FLAGS "-Wl,-e,mainCRTStartup ${CMAKE_EXE_LINKER_FLAGS}")
    endif(MSVC)
    set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE ON)
endif (WIN32)

set(INSTALL_DEFAULT_BINDIR "bin" CACHE STRING "Appended to CMAKE_INSTALL_PREFIX")
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${INSTALL_DEFAULT_BINDIR})
